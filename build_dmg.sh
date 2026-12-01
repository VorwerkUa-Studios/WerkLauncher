#!/bin/bash
# ============================================
#   WerkLauncher macOS DMG Builder
#   Creates a sleek, branded drag-and-drop DMG
# ============================================

set -e

APP_NAME="WerkLauncher"
BUILD_DIR="${BUILD_DIR:-out/build/macos-Release}"
DMG_DIR="out/installer"

echo "============================================"
echo "  ${APP_NAME} macOS DMG Installer Builder"
echo "============================================"
echo ""

# Check if .app bundle exists
if [ ! -d "${BUILD_DIR}/${APP_NAME}.app" ]; then
    echo "Building macOS Release bundle..."
    cmake -S . -B "${BUILD_DIR}" -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build "${BUILD_DIR}" --target "${APP_NAME}"
    echo ""
fi

APP_VERSION="${APP_VERSION:-}"
if [ -z "${APP_VERSION}" ] && [ -f "${BUILD_DIR}/version.txt" ]; then
    APP_VERSION=$(tr -d '[:space:]' < "${BUILD_DIR}/version.txt")
fi
APP_VERSION="${APP_VERSION:-1.1.5}"
DMG_NAME="${APP_NAME}_macOS_${APP_VERSION}.dmg"
VOL_NAME="${APP_NAME} ${APP_VERSION}"

mkdir -p "${DMG_DIR}"
rm -f "${DMG_DIR}/${DMG_NAME}"

# Stage DMG contents
DMG_STAGE="out/build/dmg_staging"
rm -rf "${DMG_STAGE}"
mkdir -p "${DMG_STAGE}"

echo "Staging ${APP_NAME}.app..."
cp -R "${BUILD_DIR}/${APP_NAME}.app" "${DMG_STAGE}/"

# Create symlink to /Applications
ln -s /Applications "${DMG_STAGE}/Applications"

# Volume icon if available
if [ -f "branding/WerkLauncher.icns" ]; then
    cp "branding/WerkLauncher.icns" "${DMG_STAGE}/.VolumeIcon.icns"
fi

echo "Creating DMG..."
if command -v create-dmg &> /dev/null; then
    # Professional branded DMG layout with create-dmg
    create-dmg \
        --volname "${VOL_NAME}" \
        --volicon "branding/WerkLauncher.icns" \
        --window-pos 200 120 \
        --window-size 660 400 \
        --icon-size 128 \
        --icon "${APP_NAME}.app" 180 190 \
        --hide-extension "${APP_NAME}.app" \
        --app-drop-link 480 190 \
        --no-internet-enable \
        "${DMG_DIR}/${DMG_NAME}" \
        "${DMG_STAGE}"
else
    # Fallback using native macOS hdiutil
    hdiutil create -volname "${VOL_NAME}" -srcfolder "${DMG_STAGE}" -ov -format UDZO "${DMG_DIR}/${DMG_NAME}"
fi

rm -rf "${DMG_STAGE}"

echo ""
echo "============================================"
echo "  SUCCESS! macOS DMG created in:"
echo "  ${DMG_DIR}/${DMG_NAME}"
echo "============================================"
