#!/bin/bash
# ============================================
#   WerkLauncher Debian / Ubuntu (.deb) Builder
# ============================================

set -e

APP_NAME="WerkLauncher"
PKG_NAME="werklauncher"
ARCH="amd64"
BUILD_DIR="${BUILD_DIR:-out/build/x64-Release}"
OUTPUT_DIR="out/installer"

echo "============================================"
echo "  ${APP_NAME} .deb Package Builder"
echo "============================================"
echo ""

# Ensure release build exists
if [ ! -f "${BUILD_DIR}/${APP_NAME}" ]; then
    echo "Release binary not found. Building now..."
    cmake -S . -B "${BUILD_DIR}" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
    cmake --build "${BUILD_DIR}"
    echo ""
fi

APP_VERSION="${APP_VERSION:-}"
if [ -z "${APP_VERSION}" ] && [ -f "${BUILD_DIR}/version.txt" ]; then
    APP_VERSION=$(tr -d '[:space:]' < "${BUILD_DIR}/version.txt")
fi
APP_VERSION="${APP_VERSION:-1.1.5}"
STAGE_DIR="out/build/deb_staging/${PKG_NAME}_${APP_VERSION}_${ARCH}"

# Clean previous staging
rm -rf "out/build/deb_staging"
mkdir -p "${STAGE_DIR}/DEBIAN"
mkdir -p "${STAGE_DIR}/opt/${PKG_NAME}"
mkdir -p "${STAGE_DIR}/usr/bin"
mkdir -p "${STAGE_DIR}/usr/share/applications"
mkdir -p "${STAGE_DIR}/usr/share/metainfo"
mkdir -p "${STAGE_DIR}/usr/share/icons/hicolor/scalable/apps"

# Generate DEBIAN/control
cat << EOF > "${STAGE_DIR}/DEBIAN/control"
Package: werklauncher
Version: ${APP_VERSION}
Section: games
Priority: optional
Architecture: amd64
Maintainer: Vorwerkua Studio <support@werklauncher.com>
Depends: libc6 (>= 2.31), libqt6core6, libqt6gui6, libqt6widgets6, libqt6network6, libqt6qml6, libqt6quick6, libqt6quickwidgets6, zlib1g, default-jre (>= 2:1.17) | openjdk-17-jre | openjdk-21-jre
Recommends: mesa-vulkan-drivers, libvulkan1
Homepage: https://werklauncher.com
Description: Fast, lightweight, and modern Minecraft launcher
 WerkLauncher is an optimized, modern Minecraft launcher featuring a sleek
 QML interface, seamless instance management, modpack downloads from Modrinth,
 and ultra-low RAM consumption.
EOF

# Copy binaries and assets to /opt/werklauncher
cp -r "${BUILD_DIR}/${APP_NAME}" "${STAGE_DIR}/opt/${PKG_NAME}/"
if [ -d "${BUILD_DIR}/jars" ]; then
    cp -r "${BUILD_DIR}/jars" "${STAGE_DIR}/opt/${PKG_NAME}/"
fi
cp -r "${BUILD_DIR}"/*.so* "${STAGE_DIR}/opt/${PKG_NAME}/" 2>/dev/null || true

# If AppDir was populated with Qt runtime by build_appimage.sh, bundle it so the .deb is distro-independent
if [ -d "AppDir/usr/lib" ]; then
    mkdir -p "${STAGE_DIR}/opt/${PKG_NAME}/lib"
    cp -a AppDir/usr/lib/* "${STAGE_DIR}/opt/${PKG_NAME}/lib/" 2>/dev/null || true
fi
if [ -d "AppDir/usr/plugins" ]; then
    mkdir -p "${STAGE_DIR}/opt/${PKG_NAME}/plugins"
    cp -a AppDir/usr/plugins/* "${STAGE_DIR}/opt/${PKG_NAME}/plugins/" 2>/dev/null || true
fi
if [ -d "AppDir/usr/qml" ]; then
    mkdir -p "${STAGE_DIR}/opt/${PKG_NAME}/qml"
    cp -a AppDir/usr/qml/* "${STAGE_DIR}/opt/${PKG_NAME}/qml/" 2>/dev/null || true
fi
if [ -d "${BUILD_DIR}/translations" ]; then
    mkdir -p "${STAGE_DIR}/opt/${PKG_NAME}/translations"
    cp -a "${BUILD_DIR}/translations/"* "${STAGE_DIR}/opt/${PKG_NAME}/translations/" 2>/dev/null || true
fi

# Symlink / launcher wrapper in /usr/bin/werklauncher
cat << 'EOF' > "${STAGE_DIR}/usr/bin/werklauncher"
#!/bin/sh
export LD_LIBRARY_PATH="/opt/werklauncher/lib:/opt/werklauncher${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="/opt/werklauncher/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
export QML2_IMPORT_PATH="/opt/werklauncher/qml${QML2_IMPORT_PATH:+:$QML2_IMPORT_PATH}"
exec /opt/werklauncher/WerkLauncher "$@"
EOF
chmod +x "${STAGE_DIR}/usr/bin/werklauncher"

# Install .desktop file
cp WerkLauncher.desktop "${STAGE_DIR}/usr/share/applications/werklauncher.desktop"

# Install icon
if [ -f "branding/logo.svg" ]; then
    cp "branding/logo.svg" "${STAGE_DIR}/usr/share/icons/hicolor/scalable/apps/werklauncher.svg"
    cp "branding/logo.svg" "${STAGE_DIR}/opt/${PKG_NAME}/icon.svg"
fi

# Install AppStream metainfo
if [ -f "launcher/package/ubuntu/com.werklauncher.WerkLauncher.metainfo.xml" ]; then
    cp "launcher/package/ubuntu/com.werklauncher.WerkLauncher.metainfo.xml" "${STAGE_DIR}/usr/share/metainfo/"
fi

# Build .deb package
mkdir -p "${OUTPUT_DIR}"
dpkg-deb --build --root-owner-group "${STAGE_DIR}" "${OUTPUT_DIR}/${PKG_NAME}_${APP_VERSION}_${ARCH}.deb"

echo ""
echo "============================================"
echo "  SUCCESS! Debian package created in:"
echo "  ${OUTPUT_DIR}/${PKG_NAME}_${APP_VERSION}_${ARCH}.deb"
echo "============================================"
