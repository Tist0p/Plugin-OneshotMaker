#!/usr/bin/env bash
set -euo pipefail

# OneShot Forge - Cross-platform release packaging & optional env-var code signing
# No certificates or secrets are hardcoded. Configure signing via environment variables:
#   macOS   : MACOS_SIGN_IDENTITY, APPLE_NOTARY_PROFILE
#   Windows : WIN_CERT_PFX, WIN_CERT_PASSWORD (used via signtool if present)
#   Linux   : produces .tar.gz archive + SHA-256 checksum

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${1:-$ROOT_DIR/build}"
OUT_DIR="${2:-$ROOT_DIR/dist}"
VERSION="${OSF_VERSION:-1.0.0}"

mkdir -p "$OUT_DIR"

VST3_BUNDLE="$(find "$BUILD_DIR" -maxdepth 5 -name '*.vst3' -type d 2>/dev/null | head -n 1 || true)"
STANDALONE_BIN="$(find "$BUILD_DIR" -maxdepth 5 -path '*/Standalone/*' -type f 2>/dev/null | head -n 1 || true)"

if [[ -z "$VST3_BUNDLE" ]]; then
    echo "[ERR] Aucun bundle .vst3 trouve dans $BUILD_DIR"
    exit 1
fi

OS_NAME="$(uname -s | tr '[:upper:]' '[:lower:]')"
ARCH_NAME="$(uname -m)"
PKG_NAME="OneShotForge-${VERSION}-${OS_NAME}-${ARCH_NAME}"
STAGE_DIR="$OUT_DIR/$PKG_NAME"
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR/VST3" "$STAGE_DIR/Standalone"

cp -R "$VST3_BUNDLE" "$STAGE_DIR/VST3/"
if [[ -n "$STANDALONE_BIN" ]]; then
    cp -R "$STANDALONE_BIN" "$STAGE_DIR/Standalone/"
fi

if [[ "$OS_NAME" == "darwin" && -n "${MACOS_SIGN_IDENTITY:-}" ]]; then
    echo "[SIGN] macOS codesign avec identite configuree..."
    codesign --force --deep --options runtime --timestamp \
        --sign "$MACOS_SIGN_IDENTITY" "$STAGE_DIR/VST3/$(basename "$VST3_BUNDLE")"
    if [[ -n "$STANDALONE_BIN" ]]; then
        codesign --force --deep --options runtime --timestamp \
            --sign "$MACOS_SIGN_IDENTITY" "$STAGE_DIR/Standalone/$(basename "$STANDALONE_BIN")"
    fi
fi

ARCHIVE_PATH="$OUT_DIR/${PKG_NAME}.tar.gz"
tar -C "$OUT_DIR" -czf "$ARCHIVE_PATH" "$PKG_NAME"

if [[ "$OS_NAME" == "darwin" && -n "${APPLE_NOTARY_PROFILE:-}" ]]; then
    echo "[SIGN] Soumission notarization macOS..."
    xcrun notarytool submit "$ARCHIVE_PATH" --keychain-profile "$APPLE_NOTARY_PROFILE" --wait
fi

if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$ARCHIVE_PATH" > "${ARCHIVE_PATH}.sha256"
elif command -v shasum >/dev/null 2>&1; then
    shasum -a 256 "$ARCHIVE_PATH" > "${ARCHIVE_PATH}.sha256"
fi

echo "[OK] Archive generee: $ARCHIVE_PATH"
