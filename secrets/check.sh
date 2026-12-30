#!/usr/bin/env bash
# Runs the keyring tests of secrets/ against throwaway keyrings on a private D-Bus.
# Nothing here reaches the keyring or the session bus of the person who runs it.
# check.sh calls this. `blood` must be on the PATH.
set -euo pipefail
cd "$(dirname "$0")/.."

has() { local tool; for tool in "$@"; do command -v "$tool" >/dev/null || return 1; done; }
if [ "$(uname -s)" != Linux ] || ! has dbus-daemon dbus-send gnome-keyring-daemon || [[ "$(ldconfig -p 2>/dev/null || true)" != *libsecret-1.so.0* ]]; then
  echo "Keyring: device tests SKIPPED (they need Linux, dbus, gnome-keyring and libsecret)"
  exit 0
fi

dir=$(mktemp -d)
pids=
cleanup() {
  local status=$? pid
  # SIGKILL, because one of them is frozen.
  for pid in $pids; do kill -9 "$pid" 2>/dev/null || true; done
  rm -rf "$dir"
  exit "$status"
}
trap cleanup EXIT

# start_bus NAME: a bus that starts no service by itself, its address in $address.
start_bus() {
  mkdir -p "$dir/$1"
  cat >"$dir/$1/bus.conf" <<END
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:path=$dir/$1/bus</listen>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
END
  dbus-daemon --config-file="$dir/$1/bus.conf" --nofork >"$dir/$1/bus.log" 2>&1 &
  pids="$pids $!"
  disown "$!"
  address="unix:path=$dir/$1/bus"
  for _ in $(seq 50); do [ -S "$dir/$1/bus" ] && return; sleep 0.1; done
  cat "$dir/$1/bus.log" >&2
  echo "dbus-daemon did not start" >&2
  exit 1
}

# start_keyring NAME PASSWORD: a keyring on the bus of $address, open if there is a password.
start_keyring() {
  local options=(--foreground --components=secrets)
  if [ -n "$2" ]; then options+=(--unlock); fi
  mkdir -p "$dir/data" "$dir/$1/run"
  chmod 700 "$dir/$1/run"
  printf '%s' "$2" >"$dir/password"
  HOME="$dir" XDG_DATA_HOME="$dir/data" XDG_RUNTIME_DIR="$dir/$1/run" XDG_CONFIG_HOME="$dir" \
    DBUS_SESSION_BUS_ADDRESS="$address" DISPLAY= WAYLAND_DISPLAY= \
    gnome-keyring-daemon "${options[@]}" <"$dir/password" >"$dir/$1/keyring.log" 2>&1 &
  keyring=$!
  pids="$pids $keyring"
  disown "$keyring"
  for _ in $(seq 100); do
    answer=$(DBUS_SESSION_BUS_ADDRESS="$address" dbus-send --session --print-reply --dest=org.freedesktop.DBus / \
      org.freedesktop.DBus.NameHasOwner string:org.freedesktop.secrets 2>/dev/null || true)
    [[ "$answer" == *"boolean true"* ]] && return
    sleep 0.1
  done
  cat "$dir/$1/keyring.log" >&2
  echo "gnome-keyring-daemon did not start" >&2
  exit 1
}

# run STATE: the tests for this state of the keyring. They read it from BL_KEYRING.
run() {
  echo "Keyring: $1"
  BL_KEYRING="$1" DBUS_SESSION_BUS_ADDRESS="$address" XDG_RUNTIME_DIR="$dir/empty" blood test secrets -k keyring
}
mkdir -p "$dir/empty"

start_bus open
start_keyring open "fake-password"
run open
kill -9 "$keyring"
# A desktop session writes this file. Without it the locked keyring is not the default one.
printf login >"$dir/data/keyrings/default"

# The same data folder, but nobody has given the password.
start_bus locked
start_keyring locked ""
run locked
kill -STOP "$keyring"
run frozen

start_bus none
run none

address=
run nobus
echo "Keyring: tests ran against private keyrings"
