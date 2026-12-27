#!/data/data/com.termux/files/usr/bin/bash
# Run a paired build. The expected digest comes from your own local build.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
: "${PREFIX:?Run inside Termux}"
if [[ $# != 1 || ! $1 =~ ^[a-f0-9]{64}$ ]]; then
    echo "Usage: bash start.sh <your-built-apk-sha256>" >&2
    exit 2
fi
bin="$PWD/native/demand"
test -x "$bin/pad-x" && test -s "$bin/libXlorie.so" || { echo "Build native first" >&2; exit 1; }
apk=$(/system/bin/pm path io.padwork.x11 </dev/null | sed -n 's/^package://p')
[[ -f "$apk" && "$apk" == /data/app/*/io.padwork.x11-*/base.apk ]] || { echo "Expected one installed Pad X11 APK" >&2; exit 1; }
[[ $(sha256sum "$apk" | cut -d' ' -f1) == "$1" ]] || { echo "APK mismatch" >&2; exit 1; }
if [[ -e "$PREFIX/tmp/.X1-lock" || -e "$PREFIX/tmp/.X11-unix/X1" ]]; then
    echo "Display :1 already in use. Leave it running or log out normally." >&2
    exit 1
fi
command -v dbus-launch >/dev/null
command -v xfce4-session >/dev/null
export PAD_X_APK="$apk" PAD_X11_CLIENT=io.padwork.x11
exec -a termux-x11 "$bin/pad-x" :1 -nolisten tcp -xstartup 'dbus-launch --exit-with-session xfce4-session'
