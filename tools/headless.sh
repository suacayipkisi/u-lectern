#!/bin/bash
# Runs a command (default: U-Lectern with the fake claude) on a display, session bus and home of its own, does the
# steps, and takes all of it down again.
#   tools/headless.sh [-e 'steps'] [-- command...]      steps: shell code; shot NAME, key KEYS, click X Y, $PID
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
steps='sleep 3; shot window'
[ "${1:-}" = -e ] && { steps=$2; shift 2; }
[ "${1:-}" = -- ] && shift
export OUT=${OUT:-$root/build/shots}
mkdir -p "$OUT"
work=$(mktemp -d /tmp/u-lectern-test.XXXXXX)
mkdir -p "$work/run" "$work/project"; chmod 700 "$work/run"
printf 'int main(void)\n{\n  return 0;\n}\n' >"$work/project/main.c"
[ $# -eq 0 ] && set -- "$root/build/u-lectern" "$work/project"
exec {fd}<> <(:)
Xvfb -displayfd "$fd" -screen 0 1440x900x24 -nolisten tcp >/dev/null 2>&1 & xvfb=$!
read -r -t 10 number <&"$fd"
export DISPLAY=:$number XDG_RUNTIME_DIR=$work/run GDK_BACKEND=x11 GSK_RENDERER=${GSK_RENDERER:-cairo} GTK_A11Y=none
export GSETTINGS_BACKEND=memory GTK_USE_PORTAL=0 GIO_USE_VFS=local NO_AT_BRIDGE=1
[ -n "${REAL_HOME:-}" ] || export HOME=$work XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data
[ -n "${REAL_CLAUDE:-}" ] || export PATH=$root/tests/fake:$PATH
unset WAYLAND_DISPLAY
eval "$(dbus-daemon --session --fork --print-address=1 --print-pid=1 | { read -r a; read -r p; echo "bus=$p; export DBUS_SESSION_BUS_ADDRESS='$a'"; })"
shot() { import -window root "$OUT/$1.png"; }
key() { xdotool key --clearmodifiers "$@"; sleep 0.4; }
click() { xdotool mousemove "$1" "$2" click "${3:-1}"; sleep 0.4; }
"$@" >"$OUT/log" 2>&1 & PID=$!
eval "$steps"
if kill -0 $PID 2>/dev/null; then echo "running at the end"; kill $PID; else wait $PID; echo "ended by itself: $?"; fi
wait $PID 2>/dev/null
[ -s "$OUT/log" ] && { echo "--- log"; head -30 "$OUT/log"; }
pkill -P "$bus" 2>/dev/null
kill "$bus" $xvfb 2>/dev/null
rm -rf "$work"
exit 0
