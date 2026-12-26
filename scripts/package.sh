#!/bin/sh
# Puts the built program, its fonts and its icon together the way each system expects an app.
# usage: package.sh PROGRAM OUT_DIR    Prints the path of the program inside the package.
set -eu
bin=$1; out=$2
cd "$(dirname "$0")/.."
version=$(sed -n 's/^pub const VERSION: str = "\(.*\)"/\1/p' core/name.blood)
rm -rf "$out"; mkdir -p "$out"
case "$(uname -s)" in
Linux) # copy its contents into /usr/local or ~/.local
    mkdir -p "$out/bin" "$out/share/orlok/fonts" "$out/share/applications" "$out/share/icons"
    cp "$bin" "$out/bin/orlok"
    cp assets/fonts/* "$out/share/orlok/fonts/"
    cp LICENSE NOTICE.md "$out/share/orlok/"
    cp -r assets/icon/linux/hicolor "$out/share/icons/"
    # No Linux system brings this library, so the app does, and looks for it beside itself.
    mkdir -p "$out/lib/orlok"
    cp "$(ldconfig -p | sed -n 's/.*libwgpu_native.so .*=> //p' | head -1)" "$out/lib/orlok/"
    cp assets/licenses/Apache-2.0.txt "$out/share/orlok/"
    patchelf --set-rpath '$ORIGIN/../lib/orlok' "$out/bin/orlok"
    cat > "$out/share/applications/orlok.desktop" <<END
[Desktop Entry]
Type=Application
Name=Orlok
GenericName=Launcher
Comment=Open apps from the keyboard
Exec=orlok
Icon=orlok
Categories=Utility;
Keywords=launcher;search;
END
    echo "$out/bin/orlok"
    ;;
Darwin)
    app="$out/Orlok.app/Contents"
    mkdir -p "$app/MacOS" "$app/Resources/fonts"
    cp "$bin" "$app/MacOS/orlok"
    cp assets/fonts/* "$app/Resources/fonts/"
    cp LICENSE NOTICE.md assets/icon/macos/* "$app/Resources/"
    # Blood builds for the macOS it runs on. The app has to say so, or an older Mac would start it and fail.
    oldest=$(otool -l "$app/MacOS/orlok" | sed -n 's/^ *minos //p' | head -1)
    # LSUIElement: like Tinycast, it lives in the menu bar, not in the Dock.
    cat > "$app/Info.plist" <<END
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Orlok</string>
<key>CFBundleIdentifier</key><string>io.github.thehaseebahmed.orlok</string>
<key>CFBundleExecutable</key><string>orlok</string>
<key>CFBundleIconFile</key><string>Orlok</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$version</string>
<key>CFBundleVersion</key><string>$version</string>
<key>LSMinimumSystemVersion</key><string>$oldest</string>
<key>LSUIElement</key><true/>
<key>NSHighResolutionCapable</key><true/>
<key>NSCalendarsUsageDescription</key><string>Orlok shows a card before your next meeting and lists the week in My Schedule.</string>
<key>CFBundleURLTypes</key><array><dict><key>CFBundleURLName</key><string>io.github.thehaseebahmed.orlok</string><key>CFBundleURLSchemes</key><array><string>orlok</string></array></dict></array>
<key>NSCalendarsFullAccessUsageDescription</key><string>Orlok shows a card before your next meeting and lists the week in My Schedule.</string>
</dict></plist>
END
    plutil -lint -s "$app/Info.plist"
    # Signed by nobody in particular, which a Mac still needs before it runs anything.
    codesign --force --sign - "$out/Orlok.app" 2>/dev/null
    codesign --verify "$out/Orlok.app"
    echo "$app/MacOS/orlok"
    ;;
*)
    mkdir -p "$out/fonts" "$out/icons"
    cp assets/icon/windows/orlok-tray-*.ico "$out/icons/"
    cp "$bin" "$out/orlok.exe"
    cp assets/fonts/* "$out/fonts/"
    cp LICENSE NOTICE.md "$out/"
    pwsh -NoProfile -File scripts/set-icon.ps1 -Program "$out/orlok.exe" -Icon assets/icon/windows/orlok.ico >&2
    echo "$out/orlok.exe"
    ;;
esac
