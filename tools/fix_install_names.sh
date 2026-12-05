#!/bin/bash
# Rewrite a freshly built Avidemux binary (dylib or executable) so it loads inside the official
# Avidemux 2.8.1 macOS app bundle: every Avidemux/Qt/third-party library it
# links to is referenced as @executable_path/../Frameworks/..., like the
# libraries shipped in the app.
set -euo pipefail
LIB="$1"
NAME=$(basename "$LIB")

# Only dylibs have an install id; executables do not
if otool -l "$LIB" | grep -q LC_ID_DYLIB; then
    install_name_tool -id "@executable_path/../Frameworks/$NAME" "$LIB"
fi

otool -L "$LIB" | tail -n +2 | awk '{print $1}' | while read -r dep; do
    case "$dep" in
        /System/*|/usr/lib/*) continue ;;          # system libraries stay as they are
        "@executable_path/../Frameworks/"*) continue ;;
    esac
    base=$(basename "$dep")
    if [[ "$dep" == *.framework/* ]]; then
        fw=$(echo "$dep" | sed -E 's#.*/([^/]+)\.framework/.*#\1#')
        new="@executable_path/../Frameworks/${fw}.framework/Versions/A/${fw}"
    else
        new="@executable_path/../Frameworks/${base}"
    fi
    echo "  $dep -> $new"
    install_name_tool -change "$dep" "$new" "$LIB"
done

# Drop build-machine rpaths (not needed with @executable_path references)
otool -l "$LIB" | awk '/LC_RPATH/{getline; getline; print $2}' | while read -r rp; do
    install_name_tool -delete_rpath "$rp" "$LIB" || true
done

# install_name_tool invalidates any existing signature; re-sign ad hoc
codesign --force -s - "$LIB"
