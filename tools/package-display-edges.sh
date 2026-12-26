#!/bin/bash
# Created for Deskflow Edges by Albert7519 on 2026-12-27.
# SPDX-FileCopyrightText: 2026 Albert7519
# SPDX-License-Identifier: MIT
# Package a local, ad-hoc signed development build. No distribution credentials.
set -euo pipefail
build=${1:?Provide the CMake build directory}
out=${2:?Provide a new destination directory}
mkdir "$out"
ditto "$build/bin/Deskflow.app" "$out/Deskflow.app"
resource="$out/Deskflow.app/Contents/Resources"
cp LICENSE "$resource/LICENSE"
cp LICENSES/LicenseRef-OpenSSL-Exception.txt "$resource/LICENSE_EXCEPTION"
ditto LICENSES "$resource/LICENSES"
mkdir -p "$resource/docs"
cp docs/DisplayEdges.md "$resource/docs/"
cp "$build"/docs/*.md "$resource/docs/"
source_dir="$(pwd -P)"
cd "$out"
app=Deskflow.app
info=$app/Contents/Info.plist
plutil -replace CFBundleIdentifier -string com.github.albert7519.deskflowedges "$info"
plutil -insert CFBundleDisplayName -string "Deskflow Edges" "$info"
plutil -replace CFBundleShortVersionString -string "0.4.0" "$info"
plutil -replace CFBundleName -string "Deskflow Edges" "$info"
# Homebrew installs QtSvg outside the QtBase prefix. Provide a local rpath lookup.
mkdir lib
ln -s "$(brew --prefix qtsvg)/lib/QtSvg.framework" lib/QtSvg.framework
macdeployqt "$app" -executable="$app/Contents/MacOS/deskflow-core" \
  -libpath="$(brew --prefix qtsvg)/lib" -codesign=- >deploy.log 2>&1
unlink lib/QtSvg.framework
rmdir lib
if grep 'ERROR:' deploy.log; then exit 1; fi
# Fail before signing if a local pairing, profile or Homebrew dependency leaked into the bundle.
if [[ -n "$(find "$app" -type f \( -iname '*.pem' -o -iname '*.key' -o -iname '*.p12' -o -iname '*.crt' \
    -o -iname 'Deskflow.conf' -o -iname '*-server.conf' -o -iname '*fingerprints*.txt' \) -print -quit)" ]]; then
  echo 'Unexpected local settings or credential file in bundle' >&2
  exit 1
fi
find "$app/Contents/MacOS" "$app/Contents/Frameworks" "$app/Contents/PlugIns" -type f \
  \( -perm -100 -o -name '*.dylib' \) -exec otool -L {} + >linked-libraries.log
if grep -E '^[[:space:]]+/(opt/|usr/local/|Users/|private/)' linked-libraries.log; then
  echo 'Found an absolute path to a development library' >&2
  exit 1
fi
# Inspect file contents as well as dynamic library references. A compiled
# __FILE__ string can contain the builder's home even in a release executable.
for prefix in "$source_dir" "$HOME"; do
  if [[ -z "$prefix" || "$prefix" == "/" ]]; then
    echo 'Cannot determine a safe path prefix for bundle inspection' >&2
    exit 1
  fi
  if LC_ALL=C grep -arFq -- "$prefix/" "$app"; then
    echo 'Found a private build path in the app. Use a clean Release build.' >&2
    exit 1
  else
    result=$?
    if [[ "$result" != 1 ]]; then
      echo 'Unable to inspect app for private build paths' >&2
      exit 1
    fi
  fi
done
codesign --force --deep -s - "$app"
codesign --verify --strict --deep "$app"
"$app/Contents/MacOS/deskflow-core" --version
mv "$app" "Deskflow Edges.app"
ditto -c -k --sequesterRsrc --keepParent "Deskflow Edges.app" Deskflow-Edges.zip
unzip -tq Deskflow-Edges.zip
shasum -a 256 Deskflow-Edges.zip
