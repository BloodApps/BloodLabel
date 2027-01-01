#!/usr/bin/env sh
# Builds the website of BloodLabel with the template of BloodTheme: site/build.sh [folder]
# The texts are in site/app.json, the pictures of the app in site/light.png and site/dark.png.
set -eu
BLOODTHEME=61594b24c86b1ce86b3da10347e269753a9e3c8f
cd "$(dirname "$0")/.."
template=$(mktemp -d)
trap 'rm -rf "$template"' EXIT
git init -q "$template"
git -C "$template" fetch -q --depth 1 https://github.com/BloodApps/BloodTheme "$BLOODTHEME"
git -C "$template" checkout -q FETCH_HEAD
node "$template/web/build.mjs" site "${1:-_site}"
