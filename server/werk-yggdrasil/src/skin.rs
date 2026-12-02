use std::io::Cursor;

pub const MAX_SKIN_BYTES: usize = 512 * 1024; // 512 KiB

/// Validates that `data` is a genuine, non-corrupted PNG with valid Minecraft skin dimensions.
/// Supported dimensions: 64x32, 64x64, 128x64, 128x128, 256x128, 256x256, 512x256, 512x512, 1024x512, 1024x1024.
pub fn validate_skin_png(data: &[u8]) -> Result<(u32, u32), &'static str> {
    if data.is_empty() {
        return Err("Skin file is empty.");
    }
    if data.len() > MAX_SKIN_BYTES {
        return Err("Skin file exceeds maximum size of 512 KiB.");
    }
    if !data.starts_with(&[0x89, b'P', b'N', b'G', 0x0D, 0x0A, 0x1A, 0x0A]) {
        return Err("Invalid PNG signature.");
    }

    let decoder = png::Decoder::new(Cursor::new(data));
    let mut reader = decoder.read_info().map_err(|_| "Corrupted PNG header.")?;
    let info = reader.info();
    let w = info.width;
    let h = info.height;

    let valid_width = matches!(w, 64 | 128 | 256 | 512 | 1024);
    let valid_aspect = h == w || h * 2 == w;
    if !valid_width || !valid_aspect {
        return Err("Invalid skin dimensions. Expected 64x64, 64x32, or HD 1:1 / 2:1 multiples.");
    }

    // Decode first frame to ensure image data & CRCs are valid (rejects polyglots/truncated PNGs)
    let buf_size = reader.output_buffer_size();
    if buf_size > 8 * 1024 * 1024 {
        return Err("Decoded skin buffer too large.");
    }
    let mut buf = vec![0u8; buf_size];
    reader
        .next_frame(&mut buf)
        .map_err(|_| "Corrupted PNG image data.")?;

    Ok((w, h))
}

/// Strictly validates a skin filename to prevent any path traversal.
/// Accepts only `<hex_or_alnum_underscore>.png` with no directory separators or `..`.
pub fn is_safe_skin_filename(name: &str) -> bool {
    if name.len() < 5 || name.len() > 96 || !name.ends_with(".png") {
        return false;
    }
    let stem = &name[..name.len() - 4];
    !stem.is_empty()
        && stem
            .chars()
            .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '_')
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rejects_path_traversal_filenames() {
        assert!(is_safe_skin_filename("abcdef123456_1700000000_01.png"));
        assert!(!is_safe_skin_filename("../secret.png"));
        assert!(!is_safe_skin_filename("..\\secret.png"));
        assert!(!is_safe_skin_filename("a/b.png"));
        assert!(!is_safe_skin_filename("shell.php"));
        assert!(!is_safe_skin_filename(".png"));
    }

    #[test]
    fn rejects_non_png_payload() {
        assert!(validate_skin_png(b"<html><script>alert(1)</script></html>").is_err());
    }
}
