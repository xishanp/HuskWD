#!/bin/bash
#
# session.sh — bring up one Plasma 6 session on the HuskWD anland backend.
#
# This is a bring-up tool, not the App entry point. It exists so the four
# acceptance gates (kwin frame -> plasmashell -> animations -> app entry) can be
# walked one at a time on a real device.
#
set -u

export ANLAND=1
export ANLAND_SOCKET="${ANLAND_SOCKET:-/run/husk/display.sock}"
export ANLAND_SKIP_IMPLICIT_SYNC_WAIT=1
export QT_QPA_PLATFORM=wayland
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=KDE
export XDG_SESSION_DESKTOP=KDE
export KWIN_USE_BUFFER_AGE=0
export QT_QUICK_BACKEND="${QT_QUICK_BACKEND:-rhi}"
export WAYLAND_DISPLAY="${WAYLAND_DISPLAY:-wayland-0}"

# A session bus is required for portal/polkit activation. The App normally
# provides one; this script starts its own when none is present.
if [ -z "${DBUS_SESSION_BUS_ADDRESS:-}" ]; then
    exec dbus-run-session -- "$0" "$@"
fi

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-${NR_ROOTFS:-/tmp}/tmp/runtime-kde}"
mkdir -p "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"

kwin_wayland --no-lockscreen --no-global-shortcuts &
KWIN_PID=$!

# KWin owns the Wayland socket. Do not launch Plasma into a dead compositor.
i=0
while [ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ] && [ "$i" -lt 50 ]; do
    kill -0 "$KWIN_PID" 2>/dev/null || break
    sleep 0.1
    i=$((i + 1))
done
if ! kill -0 "$KWIN_PID" 2>/dev/null || [ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]; then
    echo "session: KWin failed before publishing $WAYLAND_DISPLAY" >&2
    wait "$KWIN_PID"
    exit $?
fi

plasmashell --replace &
PLASMA_PID=$!

PORTAL_BIN="$(command -v xdg-desktop-portal-kde || true)"
[ -n "$PORTAL_BIN" ] || PORTAL_BIN="$(find /usr/lib -path "*/libexec/xdg-desktop-portal-kde" -type f -print -quit)"
if [ -n "$PORTAL_BIN" ]; then
    "$PORTAL_BIN" &
    PORTAL_PID=$!
else
    PORTAL_PID=0
fi

POLKIT_AGENT="$(command -v polkit-kde-authentication-agent-1 || true)"
[ -n "$POLKIT_AGENT" ] || POLKIT_AGENT="$(find /usr/lib -path "*/libexec/polkit-kde-authentication-agent-1" -type f -print -quit)"
if [ -n "$POLKIT_AGENT" ]; then
    "$POLKIT_AGENT" 2>/dev/null &
    POLKIT_PID=$!
else
    POLKIT_PID=0
fi

trap 'kill $KWIN_PID $PLASMA_PID $PORTAL_PID $POLKIT_PID 2>/dev/null' EXIT INT TERM

wait $KWIN_PID
