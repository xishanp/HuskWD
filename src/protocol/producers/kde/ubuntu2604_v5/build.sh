#!/bin/bash
#
# build.sh — rebuild KWin 6.6 with the HuskWD anland backend.
#
# Run this INSIDE the Ubuntu 26.04 container. It fetches the distro KWin source,
# copies the backend overlay in, applies the two-hunk integration patch, then
# builds with CMake and installs into the container.
#
# It deliberately does NOT use dpkg-buildpackage: dpkg 1.23 on a glibc 2.43
# tree under the Husk shim currently dies in the forked dpkg-split child with
# "cannot canonicalize pathname : File name too long" (see LEDGER §67), and
# packaging is not needed to verify the backend. Set USE_DPKG=1 to try the
# distro packaging path instead.
#
# It never touches DRM: the backend talks to anland_de_backend (HuskWD's
# presentation chain) instead of /dev/dri.
#
# Override the patch with KWIN_PATCH=... if needed.
#
set -u

if [ "$(id -u)" -eq 0 ]; then
    SUDO=""
else
    SUDO="sudo"
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OVERLAY="$(cd "$SCRIPT_DIR/../anland_backend/kwin/src/backends/anland" && pwd)"
PATCH="${KWIN_PATCH:-$SCRIPT_DIR/kwin.patch}"
WORKDIR="${WORKDIR:-$HOME/anland-kwin-build}"
JOBS="${JOBS:-$(nproc)}"

log()  { printf '\n\033[1;34m==> %s\033[0m\n' "$*"; }
warn() { printf '\033[1;33m[warn] %s\033[0m\n' "$*"; }
die()  { printf '\033[1;31m[error] %s\033[0m\n' "$*" >&2; exit 1; }

[ -f "$PATCH" ] || die "patch not found: $PATCH"
[ -d "$OVERLAY" ] || die "overlay not found: $OVERLAY"

if ! $SUDO grep -rqsE '^Types:.*deb-src|^deb-src ' /etc/apt/sources.list /etc/apt/sources.list.d/ 2>/dev/null; then
    log "Enabling deb-src repositories"
    if [ -f /etc/apt/sources.list.d/ubuntu.sources ]; then
        $SUDO sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/ubuntu.sources
    else
        die "no /etc/apt/sources.list.d/ubuntu.sources; cannot enable deb-src"
    fi
fi
$SUDO apt-get update -qq || warn "apt-get update reported issues"

mkdir -p "$WORKDIR"
cd "$WORKDIR" || die "cannot enter $WORKDIR"

log "Fetching kwin source"
$SUDO apt-get source --download-only kwin || die "apt-get source kwin failed"
$SUDO apt-get source kwin || die "apt-get source kwin failed"

TREE="$(find "$WORKDIR" -maxdepth 1 -type d -name 'kwin-6*' | sort | tail -1)"
[ -n "$TREE" ] || die "no kwin-* source tree in $WORKDIR"

log "Staging backend overlay into $TREE/src/backends/anland"
# -L follows the protocol symlinks so the source tree gets real sources, not
# dangling links into the husk-wd checkout.
rm -rf "$TREE/src/backends/anland"
cp -aL "$OVERLAY" "$TREE/src/backends/anland" || die "overlay copy failed"

log "Applying integration patch"
( cd "$TREE" && patch -p1 --forward < "$PATCH" ) || die "kwin.patch failed"

if [ "${USE_DPKG:-0}" = "1" ]; then
    log "Installing build dependencies (dpkg path)"
    $SUDO apt-get build-dep -y kwin || warn "build-dep had issues; continuing"

    log "Building kwin with dpkg-buildpackage"
    ( cd "$TREE" && DEB_BUILD_OPTIONS="nocheck parallel=$JOBS" \
        dpkg-buildpackage -b -uc -us -d ) || die "dpkg-buildpackage failed"

    DEBS="$(find "$WORKDIR" -maxdepth 1 -name 'kwin*.deb' -newer "$TREE/debian/changelog" 2>/dev/null)"
    printf '%s\n' "$DEBS"
    if [ "${ANLAND_INSTALL:-0}" = "1" ]; then
        log "Installing built kwin .debs"
        # shellcheck disable=SC2086
        $SUDO dpkg -i $DEBS || die "dpkg -i failed"
    fi
    exit 0
fi

log "Configuring kwin with CMake"
BUILDDIR="$TREE/build-anland"
cmake -S "$TREE" -B "$BUILDDIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DKDE_INSTALL_USE_QT_SYS_PATHS=ON \
    -DBUILD_TESTING=OFF || die "cmake configure failed"

log "Building kwin"
cmake --build "$BUILDDIR" --parallel "$JOBS" --target kwin_wayland \
    || die "cmake build failed"

log "Install target (ANLAND_INSTALL=${ANLAND_INSTALL:-0})"
if [ "${ANLAND_INSTALL:-0}" = "1" ]; then
    $SUDO cmake --install "$BUILDDIR" || die "cmake install failed"
else
    log "Build only: binary at $BUILDDIR/bin/kwin_wayland"
fi
