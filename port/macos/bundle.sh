#!/bin/sh
# Makes "build/Vyper Player.app" from build/player, with SDL3 inside.  Run by "make app".
set -e
cd "$(dirname "$0")/../.."
APP="build/Vyper Player.app"; C="$APP/Contents"
rm -rf "$APP"; mkdir -p "$C/MacOS" "$C/Frameworks" "$C/Resources"
cp build/player "$C/MacOS/VyperPlayer"
LIB=$(otool -L build/player | awk '/libSDL3/{print $1}')
cp -L "$LIB" "$C/Frameworks/libSDL3.0.dylib"; chmod u+w "$C/Frameworks/libSDL3.0.dylib"
install_name_tool -id @rpath/libSDL3.0.dylib "$C/Frameworks/libSDL3.0.dylib" 2>/dev/null
install_name_tool -change "$LIB" @executable_path/../Frameworks/libSDL3.0.dylib "$C/MacOS/VyperPlayer" 2>/dev/null
SDLLIC="$(dirname "$LIB")/../LICENSE.txt"; [ -f "$SDLLIC" ] && cp "$SDLLIC" "$C/Resources/SDL3-LICENSE.txt"
cp LICENSE "$C/Resources/LICENSE.txt"
MINOS=$(otool -l "$C/Frameworks/libSDL3.0.dylib" | awk '/minos/{print $2; exit}')
python3 port/macos/icon.py build/icon.png
rm -rf build/icon.iconset; mkdir build/icon.iconset
for s in 16 32 128 256 512; do
  sips -z $s $s build/icon.png --out build/icon.iconset/icon_${s}x${s}.png >/dev/null
  sips -z $((s*2)) $((s*2)) build/icon.png --out build/icon.iconset/icon_${s}x${s}@2x.png >/dev/null
done
iconutil -c icns build/icon.iconset -o "$C/Resources/icon.icns"
cat > "$C/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Vyper Player</string>
<key>CFBundleIdentifier</key><string>io.github.thepublicer.vyperplayer</string>
<key>CFBundleExecutable</key><string>VyperPlayer</string>
<key>CFBundleIconFile</key><string>icon</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>CFBundleVersion</key><string>1</string>
<key>LSMinimumSystemVersion</key><string>$MINOS</string>
<key>LSApplicationCategoryType</key><string>public.app-category.games</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
P
codesign --force -s - "$C/Frameworks/libSDL3.0.dylib" 2>/dev/null
codesign --force -s - "$APP" 2>/dev/null
codesign --verify --deep --strict "$APP"
echo "made $APP (needs macOS $MINOS or later, $(uname -m))"
