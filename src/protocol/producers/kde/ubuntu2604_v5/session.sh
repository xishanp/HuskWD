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

# A session bus is required for portal/polkit activation. The App normally
# provides one; this script starts its own when none is present.
if [ -z "${DBUS_SESSION_BUS_ADDRESS:-}" ]; then
    exec dbus-run-session -- "$0" "$@"
fi

mkdir -p "${XDG_RUNTIME_DIR:-/tmp/runtime-kde}"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp/runtime-kde}"

kwin_wayland --no-lockscreen --no-global-shortcuts &
KWIN_PID=$!
sleep 2

plasmashell --replace &
PLASMA_PID=$!

xdg-desktop-portal-kde &
PORTAL_PID=$!

POLKIT_AGENT="$(command -v polkit-kde-authentication-agent-1 || echo /usr/libexec/polkit-kde-authentication-agent-1)"
"$POLKIT_AGENT" 2>/dev/null &
POLKIT_PID=$!

trap 'kill $KWIN_PID $PLASMA_PID $PORTAL_PID $POLKIT_PID 2>/dev/null' EXIT INT TERM

wait $KWIN_PID
