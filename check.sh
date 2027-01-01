#!/usr/bin/env bash
# Runs every check of the code. Run it before each pull request; CI runs it, too.
# Needs Clang with lld: 19 or newer on Linux (or set BLOOD_WINDOW_CC), 16 or newer elsewhere (or set BLOOD_CC).
set -euo pipefail
cd "$(dirname "$0")"
PATH="$(./setup.sh):$PATH"
# On Linux ui.sh made a wrapper that knows where wgpu-native is.
if [ -x build/cc/clang ]; then export BLOOD_CC="$PWD/build/cc/clang"; fi

# The workspace first: the checks of the single files below then reuse its results, which is much faster.
blood check
# Blood silently skips files outside the packages in `members`, unless they are named. android/ is
# outside on purpose: it needs `ui.android`, and android/build.sh checks it.
for file in $(find . \( -path ./build -o -path ./android \) -prune -o -name '*.blood' ! -name package.blood ! -name workspace.blood -print); do
  blood check "${file#./}" >/dev/null || { echo "${file#./} has an error or is in no package of workspace.blood" >&2; exit 1; }
done
# A package without its own `caps` gets every right. Deeper `caps` belong to a dependency.
for manifest in $(find . -path ./build -prune -o -name package.blood -print); do
  grep -q '^    caps:' "$manifest" || { echo "${manifest#./} has no caps" >&2; exit 1; }
done
# scene/ compiles against its own copy of the header that ui-patch/ puts into ui.
cmp ui-patch/files/linux/br_scene_host.h scene/linux/br_scene_host.h || { echo "The two copies of br_scene_host.h differ" >&2; exit 1; }
# No package may use raw memory.
if grep -rl --include='*.blood' --exclude-dir=build 'std\.Unsafe' .; then
  echo "std.Unsafe is not allowed" >&2; exit 1
fi
# The client file from Google stays outside the repository. Prints only the names of the files.
if grep -rlE --exclude-dir=build --exclude-dir=.git '[0-9]{6,}-[a-z0-9]{20,}\.apps\.googleusercontent\.com' .; then
  echo "A Google client id must not be in the repository" >&2; exit 1
fi
# web must not change libcurl's certificate checks. It names options by number, so only the
# numbers it needs are allowed. None of them concerns certificates.
options=$(sed -n 's/^ *# *define *OPT_[A-Z_]* *//p' web/http.c | sort -n | tr '\n' ' ')
if [ "$options" != "19 20 32 47 52 80 84 99 155 156 181 265 10001 10002 10018 10023 10029 10036 10165 10177 20011 20079 30120 " ]; then
  echo "web/http.c has other libcurl options than check.sh allows: $options" >&2; exit 1
fi
if grep -n 'SET(\|curl_easy_setopt' web/http.c | grep -v 'SET(OPT_[A-Z_]*, \|SET(option, value)\|curl_easy_setopt(r->easy, \(OPT_URL\|option\), \|X(int, curl_easy_setopt, '; then
  echo "web/http.c must name each libcurl option as OPT_..." >&2; exit 1
fi
# Which certificates are trusted stays the system's. Only tests of web/tls may bring their own,
# through `Unrooted` or `std.sys.TlsRoots.Test`.
if grep -rnE --include='*.blood' --exclude-dir=build 'Unrooted|TlsRoots\.Test' . |
  grep -vE '^\./web/tls/([a-z0-9_]+_tests\.blood|probe/[^:]+):|^\./web/tls/transport\.blood:[0-9]+:(///|pub bundle (Unrooted|Blood) = )'; then
  echo "Only the tests of web/tls may trust other certificates than the system's" >&2; exit 1
fi
# Only our packages: ui is checked by its own project.
ours=$(sed '/^ *\/\//d' workspace.blood | tr -d '\r\n' | sed 's/.*members: *\[\([^]]*\)\].*/\1/' | tr ',' '\n' | tr -d ' "' | grep -v '^build/deps/' | tr '\n' ' ')
[ -n "$ours" ] || { echo "Cannot read our packages from workspace.blood" >&2; exit 1; }
blood lint $ours

# The device tests of sound/ need a sound server. With `pulseaudio` installed they get
# private, throwaway ones that no real speaker or microphone is part of.
sound=skipped
sound_dir=
sound_pids=
cleanup_sound() {
  local status=$?
  # A failed test leaves its null devices behind, which matters only on a server of your own.
  if [ "$sound" = yours ]; then
    { pactl list modules short | awk '/_name=br_/ { print $1 }' | sort -rn | while read -r module; do
      pactl unload-module "$module" || true
    done; } || true
  fi
  # SIGKILL, because a test may have left a server frozen.
  for pid in $sound_pids; do kill -9 "$pid" 2>/dev/null || true; done
  if [ -n "$sound_dir" ]; then rm -rf "$sound_dir"; fi
  exit "$status"
}
trap cleanup_sound EXIT
# start_sound_server NAME: a server on the socket $sound_dir/NAME/socket, its process in $!.
start_sound_server() {
  local dir="$sound_dir/$1"
  mkdir -p "$dir"
  HOME="$dir" XDG_RUNTIME_DIR="$dir" XDG_CONFIG_HOME="$dir" pulseaudio -n --daemonize=no \
    --exit-idle-time=-1 --disable-shm=yes --use-pid-file=no \
    -L "module-native-protocol-unix auth-anonymous=1 socket=$dir/socket" \
    -L module-rescue-streams -L "module-null-sink sink_name=br_$1" >"$dir/log" 2>&1 &
  sound_pids="$sound_pids $!"
  disown "$!" # no "Killed" message at the end
  for _ in $(seq 50); do
    PULSE_SERVER="unix:$dir/socket" pactl info >/dev/null 2>&1 && return
    sleep 0.1
  done
  cat "$dir/log" >&2
  echo "pulseaudio did not start" >&2
  exit 1
}
if [ "$(uname -s)" = Linux ] && command -v pactl >/dev/null; then
  if command -v pulseaudio >/dev/null; then
    sound=private
    sound_dir=$(mktemp -d)
    start_sound_server main
  elif pactl info >/dev/null 2>&1; then
    sound=yours
  fi
fi

case "$sound" in
  private) PULSE_SERVER="unix:$sound_dir/main/socket" BR_SOUND_REQUIRE=1 BR_SOUND_PRIVATE=1 blood test $ours ;;
  yours) BR_SOUND_REQUIRE=1 blood test $ours ;;
  skipped) blood test $ours ;;
esac
if [ "$sound" = private ]; then
  # One more server, for the tests that need it to themselves, the last of which kills it.
  start_sound_server kill
  PULSE_SERVER="unix:$sound_dir/kill/socket" BR_SOUND_ALONE=1 blood test sound -k "too many streams"
  PULSE_SERVER="unix:$sound_dir/kill/socket" BR_SOUND_KILL_PID="$!" blood test sound -k "frozen or killed"
fi
if [ "$(uname -s)" = Linux ]; then
  PULSE_SERVER=unix:/nonexistent blood test sound -k "no sound server"
fi
case "$sound" in
  private) echo "Sound: device tests ran against private PulseAudio servers" ;;
  yours) echo "Sound: device tests ran against your sound server; SKIPPED the default device and dead server tests (they need pulseaudio)" ;;
  skipped) echo "Sound: device tests SKIPPED (they need Linux, pactl and a sound server or pulseaudio)" ;;
esac

# FL Studio is closed through its window. The test for that opens windows on a desktop that nobody sees.
if [ "$(uname -s)" = Linux ] && command -v xvfb-run >/dev/null; then
  WAYLAND_DISPLAY= xvfb-run -a env BL_DESK=1 blood test flstudio -k desk
  echo "FL Studio: the window tests ran on a hidden desktop"
else
  echo "FL Studio: window tests SKIPPED (they need Linux and xvfb-run)"
fi

# The keyring tests of secrets/ get private, throwaway keyrings.
./secrets/check.sh

# Only a build compiles the C code and links, so build and run every `main`.
# `blood map` prints "// file - namespace" above each one.
programs=$(blood map '*.main' --kind fn | tr -d '\r' | sed -n 's|^// .* ||p')
[ -n "$programs" ] || { echo "No programs found" >&2; exit 1; }
case "$(uname -s)" in MINGW* | MSYS*) exe=.exe ;; *) exe= ;; esac
mkdir -p build/bin
has() { local tool; for tool in "$@"; do command -v "$tool" >/dev/null || return 1; done; }

# Ends a program that hangs, and what it started.
limited() {
  # macOS has no `timeout`.
  if ! has timeout; then perl -e 'alarm 120; exec @ARGV' "$@"; return; fi
  local code=0; timeout 120 "$@" || code=$?
  [ "$code" != 124 ] || echo "Stopped after 120 seconds: $*" >&2
  return "$code"
}
# Runs the window in its own X11 and its own Wayland desktop that nobody sees.
on_both_desktops() {
  echo "X11:"
  WAYLAND_DISPLAY= limited xvfb-run -a -s "-screen 0 1280x800x24" "$1" --check
  echo "Wayland:"
  local run code=0; run=$(mktemp -d)
  XDG_RUNTIME_DIR="$run" weston --backend=headless --socket=bloodlabel --idle-time=0 >"$run/log" 2>&1 & local weston=$!
  for _ in $(seq 50); do [ -S "$run/bloodlabel" ] && break; sleep 0.1; done
  DISPLAY= XDG_RUNTIME_DIR="$run" WAYLAND_DISPLAY=bloodlabel limited "$1" --check || { code=$?; cat "$run/log" >&2; }
  kill "$weston" 2>/dev/null || true; wait "$weston" 2>/dev/null || true; rm -rf "$run"
  return "$code"
}
for program in $programs; do
  out="build/bin/$program$exe"
  blood build "$program.main" -o "$out"
  case "$program" in
    app) ;;
    # scene/ has no renderer outside Linux yet, so there it is only built.
    scene.example) [ "$(uname -s)" = Linux ] || continue ;;
    flstudio_try)
      limited "$out" </dev/null
      limited "$out" midi </dev/null
      # The only Python here. It runs inside FL Studio, so this finds no more than wrong syntax.
      "$out" script >build/device_BloodLabel.py
      "$out" roll >build/piano_roll.py
      if ! has python3; then echo "FL Studio: the scripts were NOT compiled (that needs python3)"
      else python3 -I -m py_compile build/device_BloodLabel.py build/piano_roll.py; echo "FL Studio: the scripts compile"; fi
      continue ;;
    *) limited "$out" </dev/null; continue ;;
  esac
  if has xvfb-run weston; then on_both_desktops "$out"
  elif [ "$(uname -s)" = Linux ] && [ -n "${CI:-}" -o -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then echo "Cannot test the window: install xvfb and weston, or run this on a desktop" >&2; exit 1
  else limited "$out" --check; fi
  if [ "$program" = scene.example ] && has xvfb-run; then
    echo "Without a graphics driver:"
    said=$(WAYLAND_DISPLAY= VK_ICD_FILENAMES=/nonexistent VK_DRIVER_FILES=/nonexistent limited xvfb-run -a -s "-screen 0 1280x800x24" "$out" --check 2>&1) || { echo "$said" >&2; exit 1; }
    echo "$said"
    case "$said" in *"the still picture was on the screen"*) ;; *) echo "FAIL: no still picture without a graphics driver" >&2; exit 1 ;; esac
  fi
done
# The package for Arch and CachyOS: its scripts, then the package itself, built from the program
# above and searched for private data and files that do not belong in it.
if [ "$(uname -s)" = Linux ]; then
  ./packaging/linux/test.sh
  if has bsdtar zstd; then
    rm -rf build/package
    ./packaging/linux/stage.sh build/bin/app build/package
    mkdir -p build/dist
    ./packaging/linux/pack.sh build/package 0.1.0-1 build/dist/check.pkg.tar.zst
    ./packaging/linux/check-package.sh build/dist/check.pkg.tar.zst
    rm -rf build/package build/dist/check.pkg.tar.zst
  elif [ -n "${CI:-}" ]; then echo "Cannot build the package: install libarchive-tools and zstd" >&2; exit 1
  else echo "Package: SKIPPED (it needs bsdtar and zstd)"; fi
fi
echo "All checks passed"
