#!/bin/sh
# Run a disposable read-only Geany process. The caller supplies GTK_MODULES.
set -eu
umask 077
command -v geany >/dev/null || { echo "Geany is required for this demo." >&2; exit 1; }
base=${TMPDIR:-/tmp}
case "$base" in /*) ;; *) echo "Use an absolute TMPDIR." >&2; exit 1 ;; esac
demo=$(mktemp -d "$base/padtouch-editor.XXXXXXXX")
trap 'rm -rf -- "$demo"' EXIT
trap 'exit 1' HUP INT TERM

export XDG_CONFIG_HOME="$demo/config" XDG_DATA_HOME="$demo/data" XDG_CACHE_HOME="$demo/cache"
export PADTOUCH_SOCKET=
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
case "${LANGUAGE:-${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}}" in
    zh*) message="单指滑动浏览，轻点刹停，长按选词。横向滑动查看这一行的末尾。" ;;
    *)   message="Flick to scroll, tap to stop, hold to select. Swipe left to read the end." ;;
esac
awk -v message="$message" 'BEGIN {
    for (i = 1; i <= 1300; i++) {
        printf "%04d    %s    ", i, message
        for (j = 1; j <= 12; j++) printf "sample_word_%02d    ", j
        printf "[%04d]\n", i
    }
}' > "$demo/PadTouch.txt"
geany -i -m -s -n -p -t -r -l 350 -c "$demo/profile" "$demo/PadTouch.txt"
