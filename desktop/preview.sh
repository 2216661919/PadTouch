#!/usr/bin/env bash
# Run manually inside an existing, trusted X11 session. No autostart or Xfce edits.
set -euo pipefail
umask 077
: "${DISPLAY:?Set DISPLAY to your active X11 display}"
: "${PREFIX:?Start from Termux}"
cd "$(dirname "$0")"
test -x ../build/desktop/pad-shell || { echo 'Run bash desktop/build.sh first.' >&2; exit 1; }
case "$PWD" in *' '*|*':'*) echo 'Use a private checkout without spaces or colons.' >&2; exit 1;; esac
state="$HOME/.local/share/padtouch-preview"
if [[ -L "$state" || ( -e "$state" && ( ! -d "$state" || ! -O "$state" ) ) ]]; then
    echo "Invalid preview state directory" >&2
    exit 1
fi
mkdir -p "$state"
chmod 700 "$state"
export QT_QPA_PLATFORM=xcb
exec ../build/desktop/pad-shell
