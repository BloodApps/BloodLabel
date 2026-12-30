# Changelog

## Unreleased

### Added

- The app has its look and its first pages: a roster with a card for each band, a page for each band, and a player bar. New bands are signed in a dialog and stored in your music folder. Everything works with the keyboard, in English and German.
- On a computer with two graphics chips, the window uses the strong one.
- The package `scene`, which draws lit 3D scenes in the window, and an example with an invented record that is turned with the mouse or the keyboard. Without a usable graphics driver it shows a still picture.
- The package `writer`, which suggests artists, lyrics and style prompts through the Claude API or a model on this computer. The app does not use it yet.
- `check.sh`, which type-checks, lints, tests and opens the window on hidden X11 and Wayland desktops.
