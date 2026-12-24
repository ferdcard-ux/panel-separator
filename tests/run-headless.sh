#!/bin/sh
# Runs a GTK program on a private Broadway display with a throwaway config
# directory, so neither the desktop nor the settings of the user are touched.
set -e

if ! command -v broadwayd >/dev/null; then
    echo "broadwayd not found (package libgtk-3-bin)" >&2
    exit 1
fi

dir=$(mktemp -d)
display=$(($$ % 10000 + 100))
pid=
trap 'test -z "$pid" || kill "$pid" 2>/dev/null || true; rm -rf "$dir"' EXIT
trap 'exit 1' INT TERM

export XDG_RUNTIME_DIR="$dir"
export XDG_CONFIG_HOME="$dir/config"
export GDK_BACKEND=broadway BROADWAY_DISPLAY=":$display"
export GSETTINGS_BACKEND=memory NO_AT_BRIDGE=1 GTK_THEME=Adwaita
export DBUS_SESSION_BUS_ADDRESS=disabled:
mkdir "$XDG_CONFIG_HOME"

broadwayd --unixsocket="$dir/http" ":$display" >"$dir/log" 2>&1 &
pid=$!

tries=0
until grep -q Listening "$dir/log"; do
    tries=$((tries + 1))
    if [ $tries -gt 50 ]; then
        cat "$dir/log" >&2
        exit 1
    fi
    sleep 0.1
done

"$@"
