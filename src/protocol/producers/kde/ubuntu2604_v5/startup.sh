#!/bin/bash
#
# startup.sh — start KWin with the HuskWD anland backend.
#
# Deliberately no ANLAND_DRM_DEVICE: this backend never opens a DRM node.
# The consumer (Android) owns the buffers; KWin renders into them through
# anland_de_backend.
#
set -u

export ANLAND=1
export ANLAND_SOCKET="${ANLAND_SOCKET:-/run/husk/display.sock}"
export ANLAND_SKIP_IMPLICIT_SYNC_WAIT=1
export QT_QPA_PLATFORM=wayland
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=KDE
export KWIN_USE_BUFFER_AGE=0
export QT_QUICK_BACKEND="${QT_QUICK_BACKEND:-rhi}"

exec kwin_wayland \
    --no-lockscreen \
    --no-global-shortcuts \
    "$@"
