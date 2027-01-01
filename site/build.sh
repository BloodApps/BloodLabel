#!/usr/bin/env sh
# Builds the website of BloodLabel with the template of BloodTheme: site/build.sh [folder]
# The texts are in site/app.json, the pictures of the app in site/light.png and site/dark.png.
set -eu
BLOODTHEME=d018909d942ccc7bf44dafda6f5614869b2b1286
cd "$(dirname "$0")/.."
template=$(mktemp -d)
trap 'rm -rf "$template"' EXIT
git init -q "$template"
git -C "$template" fetch -q --depth 1 https://github.com/BloodApps/BloodTheme "$BLOODTHEME"
git -C "$template" checkout -q FETCH_HEAD
node "$template/web/build.mjs" site "${1:-_site}"
