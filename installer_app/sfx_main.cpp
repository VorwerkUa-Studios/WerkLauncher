#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr char kMagic[8] = { 'W', 'E', 'R', 'K', 'S', 'F', 'X', '!' };

struct Footer {
    uint64_t payloadSize;
    char magic[8];
};

bool readAtOffset(HANDLE file, uint64_t offset, void* dst, DWORD size)
{
    LARGE_INTEGER pos{};
    pos.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(file, pos, nullptr, FILE_BEGIN)) {
        return false;
    }
    DWORD got = 0;
    return ReadFile(file, dst, size, &got, nullptr) && got == size;
}

// Authenticode signatures (WIN_CERTIFICATE) are appended after any SFX overlay at the end of the PE file.
// Returning the PE Certificate Table offset lets us locate the SFX footer cleanly on both signed and unsigned builds.
uint64_t getOverlayEndOffset(HANDLE file, uint64_t fileSize)
{
    IMAGE_DOS_HEADER dos{};
    if (!readAtOffset(file, 0, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < static_cast<LONG>(sizeof(dos))) {
        return fileSize;
    }

    const uint64_t ntOffset = static_cast<uint64_t>(dos.e_lfanew);
    if (ntOffset + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) + sizeof(WORD) > fileSize) {
        return fileSize;
    }

    DWORD peSig = 0;
    IMAGE_FILE_HEADER fileHeader{};
    WORD optMagic = 0;
    if (!readAtOffset(file, ntOffset, &peSig, sizeof(peSig)) || peSig != IMAGE_NT_SIGNATURE) {
        return fileSize;
    }
    if (!readAtOffset(file, ntOffset + sizeof(DWORD), &fileHeader, sizeof(fileHeader))) {
        return fileSize;
    }
    const uint64_t optOffset = ntOffset + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER);
    if (!readAtOffset(file, optOffset, &optMagic, sizeof(optMagic))) {
        return fileSize;
    }

    IMAGE_DATA_DIRECTORY securityDir{};
    if (optMagic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        IMAGE_OPTIONAL_HEADER64 opt64{};
        if (optOffset + sizeof(opt64) > fileSize || !readAtOffset(file, optOffset, &opt64, sizeof(opt64))) {
            return fileSize;
        }
        if (opt64.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_SECURITY) {
            return fileSize;
        }
        securityDir = opt64.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY];
    } else if (optMagic == IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        IMAGE_OPTIONAL_HEADER32 opt32{};
        if (optOffset + sizeof(opt32) > fileSize || !readAtOffset(file, optOffset, &opt32, sizeof(opt32))) {
            return fileSize;
        }
        if (opt32.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_SECURITY) {
            return fileSize;
        }
        securityDir = opt32.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY];
    } else {
        return fileSize;
    }

    // Unlike other data directories, IMAGE_DIRECTORY_ENTRY_SECURITY.VirtualAddress is a raw file offset.
    if (securityDir.VirtualAddress > sizeof(Footer) &&
        securityDir.Size > 0 &&
        static_cast<uint64_t>(securityDir.VirtualAddress) + securityDir.Size <= fileSize) {
        return static_cast<uint64_t>(securityDir.VirtualAddress);
    }
    return fileSize;
}

bool locateFooter(HANDLE file, uint64_t overlayEnd, Footer& outFooter, uint64_t& outFooterOffset)
{
    // signtool pads the overlay with 0..7 zero bytes to 8-byte-align WIN_CERTIFICATE.
    for (uint64_t pad = 0; pad <= 7; ++pad) {
        if (overlayEnd < sizeof(Footer) + pad) {
            break;
        }
        const uint64_t candidateOffset = overlayEnd - sizeof(Footer) - pad;
        uint8_t buf[sizeof(Footer) + 7]{};
        if (!readAtOffset(file, candidateOffset, buf, static_cast<DWORD>(sizeof(Footer) + pad))) {
            continue;
        }

        bool paddingZero = true;
        for (uint64_t i = 0; i < pad; ++i) {
            if (buf[sizeof(Footer) + i] != 0) {
                paddingZero = false;
                break;
            }
        }
        if (!paddingZero) {
            continue;
        }

        Footer candidate{};
        std::memcpy(&candidate, buf, sizeof(Footer));
        if (std::memcmp(candidate.magic, kMagic, sizeof(kMagic)) == 0 &&
            candidate.payloadSize > 0 &&
            candidate.payloadSize <= candidateOffset) {
            outFooter = candidate;
            outFooterOffset = candidateOffset;
            return true;
        }
    }
    return false;
}

std::wstring resolveSystemTarPath()
{
    wchar_t sysDir[MAX_PATH]{};
    UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::wstring candidate = std::wstring(sysDir) + L"\\tar.exe";
        if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return candidate;
        }
    }
    return L"tar.exe";
}

void removeDirRecursive(const std::wstring& dir)
{
    std::wstring search = dir + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(search.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removeDirRecursive(full);
            } else {
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(full.c_str());
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    RemoveDirectoryW(dir.c_str());
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    wchar_t selfPath[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, selfPath, MAX_PATH) == 0) {
        return 1;
    }

    HANDLE hSelf = CreateFileW(selfPath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hSelf == INVALID_HANDLE_VALUE) {
        MessageBoxW(nullptr, L"Failed to open installer executable.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hSelf, &fileSize) || fileSize.QuadPart <= static_cast<LONGLONG>(sizeof(Footer))) {
        CloseHandle(hSelf);
        MessageBoxW(nullptr, L"Installer payload is missing.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    const uint64_t overlayEnd = getOverlayEndOffset(hSelf, static_cast<uint64_t>(fileSize.QuadPart));
    Footer footer{};
    uint64_t footerOffset = 0;
    if (!locateFooter(hSelf, overlayEnd, footer, footerOffset)) {
        CloseHandle(hSelf);
        MessageBoxW(nullptr, L"Installer payload is corrupted.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    wchar_t tempBase[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tempBase);
    std::wstring tempDir = std::wstring(tempBase) + L"WerkSetup_" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(tempDir.c_str(), nullptr);

    std::wstring archivePath = tempDir + L"\\bundle.tar.gz";
    HANDLE hArchive = CreateFileW(archivePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hArchive == INVALID_HANDLE_VALUE) {
        CloseHandle(hSelf);
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Failed to write temporary setup files.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    LARGE_INTEGER payloadStart{};
    payloadStart.QuadPart = static_cast<LONGLONG>(footerOffset - footer.payloadSize);
    SetFilePointerEx(hSelf, payloadStart, nullptr, FILE_BEGIN);

    std::vector<char> buffer(1024 * 1024);
    uint64_t remaining = footer.payloadSize;
    while (remaining > 0) {
        DWORD toRead = static_cast<DWORD>(remaining < buffer.size() ? remaining : buffer.size());
        DWORD got = 0;
        if (!ReadFile(hSelf, buffer.data(), toRead, &got, nullptr) || got == 0) {
            break;
        }
        DWORD written = 0;
        WriteFile(hArchive, buffer.data(), got, &written, nullptr);
        remaining -= got;
    }
    CloseHandle(hArchive);
    CloseHandle(hSelf);

    // Extract bundle.tar.gz silently using built-in Windows tar.exe
    const std::wstring tarExe = resolveSystemTarPath();
    std::wstring tarCmd = L"\"" + tarExe + L"\" -xf \"" + archivePath + L"\" -C \"" + tempDir + L"\"";
    STARTUPINFOW siTar{};
    siTar.cb = sizeof(siTar);
    siTar.dwFlags = STARTF_USESHOWWINDOW;
    siTar.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION piTar{};
    const wchar_t* tarApp = (tarExe != L"tar.exe") ? tarExe.c_str() : nullptr;
    if (!CreateProcessW(tarApp, tarCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, tempDir.c_str(), &siTar, &piTar)) {
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Failed to extract setup archive.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }
    WaitForSingleObject(piTar.hProcess, INFINITE);
    DWORD tarExit = 1;
    GetExitCodeProcess(piTar.hProcess, &tarExit);
    CloseHandle(piTar.hProcess);
    CloseHandle(piTar.hThread);
    DeleteFileW(archivePath.c_str());

    if (tarExit != 0) {
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Setup archive extraction failed.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    std::wstring setupExe = tempDir + L"\\WerkSetup.exe";
    STARTUPINFOW siSetup{};
    siSetup.cb = sizeof(siSetup);
    PROCESS_INFORMATION piSetup{};
    if (!CreateProcessW(setupExe.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, tempDir.c_str(), &siSetup, &piSetup)) {
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Failed to launch WerkSetup.exe.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }
    WaitForSingleObject(piSetup.hProcess, INFINITE);
    CloseHandle(piSetup.hProcess);
    CloseHandle(piSetup.hThread);

    removeDirRecursive(tempDir);
    return 0;
}
