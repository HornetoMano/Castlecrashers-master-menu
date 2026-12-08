#!/usr/bin/env bash
# Monta os assets de release do CastleCrashers Master Menu em dist/:
#   CastleCrashersMasterMenu-<ver>-Windows-Installer.exe  (instalador Windows, DLL embutida)
#   CastleCrashersMasterMenu-<ver>-windows.zip            (portatil: dll + .bat + LEIA-ME)
#   CastleCrashersMasterMenu-<ver>-linux.tar.gz           (dll + install/uninstall-linux.sh)
#   SHA256SUMS.txt
# Uso: tools/make-release.sh [v0.9.0] [--rebuild]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

VERSION="v0.9.0"
REBUILD=0
for a in "$@"; do
  case "$a" in
    --rebuild) REBUILD=1 ;;
    v*) VERSION="$a" ;;
    *) echo "argumento desconhecido: $a (uso: make-release.sh [vX.Y.Z] [--rebuild])" >&2; exit 2 ;;
  esac
done

[ "$REBUILD" = 1 ] && ./build.sh
DLL="$ROOT/out/dinput8.dll"
[ -f "$DLL" ] || { echo "out/dinput8.dll nao existe: rode ./build.sh antes." >&2; exit 1; }

CC=i686-w64-mingw32-g++
WINDRES=i686-w64-mingw32-windres
DIST="$ROOT/dist"
STAGE="$DIST/stage"
rm -rf "$STAGE" "$DIST"/CastleCrashersMasterMenu-"$VERSION"-windows "$DIST"/CastleCrashersMasterMenu-"$VERSION"-linux
mkdir -p "$DIST" "$STAGE" "$ROOT/build"

# ---- instalador Windows (.exe com a DLL embutida) ----
printf '101 RCDATA "%s"\r\n' "$DLL" > "$ROOT/build/win_installer.rc"
"$WINDRES" -O coff -o "$ROOT/build/win_installer.res" "$ROOT/build/win_installer.rc"
"$CC" -O2 -m32 -march=i686 -std=c++17 -mwindows \
  -o "$DIST/CastleCrashersMasterMenu-$VERSION-Windows-Installer.exe" \
  "$ROOT/src/win_installer.cpp" "$ROOT/build/win_installer.res" \
  -static -static-libgcc -static-libstdc++ -lshell32 -lole32 -lcomdlg32
echo "installer: $DIST/CastleCrashersMasterMenu-$VERSION-Windows-Installer.exe ($(stat -c %s "$DIST/CastleCrashersMasterMenu-$VERSION-Windows-Installer.exe") bytes)"

# ---- pacote Windows portatil (.zip) ----
WIN_DIR="$STAGE/CastleCrashersMasterMenu-$VERSION-windows"
mkdir -p "$WIN_DIR"
cp -a "$DLL" "$WIN_DIR/dinput8.dll"
cp -a packaging/instalar.bat packaging/desinstalar.bat packaging/LEIA-ME.txt "$WIN_DIR/"
cp -a castlebots.ini.example LICENSE "$WIN_DIR/"
(cd "$WIN_DIR" && zip -qr "$DIST/CastleCrashersMasterMenu-$VERSION-windows.zip" ./*)
echo "windows zip: $DIST/CastleCrashersMasterMenu-$VERSION-windows.zip ($(stat -c %s "$DIST/CastleCrashersMasterMenu-$VERSION-windows.zip") bytes)"

# ---- pacote Linux (.tar.gz) ----
LIN_DIR="$STAGE/CastleCrashersMasterMenu-$VERSION-linux"
mkdir -p "$LIN_DIR"
cp -a "$DLL" "$LIN_DIR/dinput8.dll"
cp -a install-linux.sh uninstall-linux.sh packaging/LEIA-ME.txt "$LIN_DIR/"
cp -a castlebots.ini.example LICENSE "$LIN_DIR/"
chmod +x "$LIN_DIR/install-linux.sh" "$LIN_DIR/uninstall-linux.sh"
tar -czf "$DIST/CastleCrashersMasterMenu-$VERSION-linux.tar.gz" -C "$STAGE" "CastleCrashersMasterMenu-$VERSION-linux"
echo "linux tarball: $DIST/CastleCrashersMasterMenu-$VERSION-linux.tar.gz ($(stat -c %s "$DIST/CastleCrashersMasterMenu-$VERSION-linux.tar.gz") bytes)"

# ---- checksums ----
(cd "$DIST" && sha256sum \
  "CastleCrashersMasterMenu-$VERSION-Windows-Installer.exe" \
  "CastleCrashersMasterMenu-$VERSION-windows.zip" \
  "CastleCrashersMasterMenu-$VERSION-linux.tar.gz" > SHA256SUMS.txt)
cat "$DIST/SHA256SUMS.txt"
echo "Assets em: $DIST"
