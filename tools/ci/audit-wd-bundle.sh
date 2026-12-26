#!/bin/sh
# Gate for the vendored Anland snapshot (Wayland display protocol + producers).
#
# Why a byte-level gate: the Anland protocol is a fixed-size message stream over
# a Unix socket. Mixing components from different upstream revisions does not
# fail loudly — the receiver desynchronises and frames simply stop appearing.
# Two revisions are in the wild (V2 on `legacy`, V3 on `main`, ABI-incompatible),
# so assert the pinned snapshot, its constants, and its checksums.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
V="$ROOT/src/protocol"
PROTO="$V/common/protocol.h"
SUMS="$V/SHA256SUMS"
PROV="$V/PROVENANCE.md"
PIN=c1f3916fc10f1c13b862e0672b7d2ed5c7d7b80d

fail() { echo "wd bundle: FAIL: $*" >&2; exit 1; }

hash_file() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | cut -d' ' -f1
    else
        shasum -a 256 "$1" | cut -d' ' -f1
    fi
}

# --- snapshot identity -------------------------------------------------------
for f in LICENSE PROVENANCE.md SHA256SUMS common/protocol.h common/socket_utils.c \
         daemon/daemon.c libdisplay_consumer/display_consumer.c \
         libdisplay_producer/display_producer.c libdisplay_daemon/display_daemon.c \
         producers/gnome/anland_backend/mutter/src/backends/anland/meta-backend-anland.c \
         producers/gnome/Ubuntu2604_v5/mutter.patch; do
    [ -f "$V/$f" ] || fail "missing $f"
done

grep -q "$PIN" "$PROV" || fail "PROVENANCE does not pin commit $PIN"
grep -qi 'GPL-3.0' "$PROV" || fail "PROVENANCE does not record the GPL-3.0 license"
grep -q 'GNU GENERAL PUBLIC LICENSE' "$V/LICENSE" || fail "LICENSE is not the GPL text"

# The vendored branch must be the V2 (`legacy`) generation. V3 flips the
# clipboard direction and sends variable-length events, which old consumers
# cannot drain: silent stream corruption, not an error.
grep -q 'legacy' "$PROV" || fail "PROVENANCE does not record the vendored branch"

# --- protocol constants ------------------------------------------------------
grep -Eq '^#define[[:space:]]+MAX_BUFS[[:space:]]+20$' "$PROTO" \
    || fail "MAX_BUFS is not 20: buffer ring contract changed"

for id in 'CTRL_MSG_CONSUMER_HELLO[[:space:]]+1' 'CTRL_MSG_PRODUCER_HELLO[[:space:]]+2' \
          'CTRL_MSG_SCREEN_INFO[[:space:]]+7' 'CTRL_MSG_REJECT[[:space:]]+8' \
          'CTRL_MSG_PICKUP_FDS[[:space:]]+9' 'CTRL_MSG_FDS_READY[[:space:]]+10' \
          'CTRL_MSG_CONSUMER_CHANGED[[:space:]]+11'; do
    grep -Eq "^#define[[:space:]]+$id$" "$PROTO" || fail "control message changed: $id"
done

for id in 'DATA_MSG_BUF_READY[[:space:]]+100' 'DATA_MSG_REFRESH_DONE[[:space:]]+101' \
          'DATA_MSG_INPUT_EVENT[[:space:]]+102' 'DATA_MSG_OUTPUT_EVENT[[:space:]]+103' \
          'DATA_MSG_INPUT_EXTEND_FDS[[:space:]]+104' 'DATA_MSG_BUFS_READY[[:space:]]+200'; do
    grep -Eq "^#define[[:space:]]+$id$" "$PROTO" || fail "data message changed: $id"
done

grep -Eq 'INPUT_TYPE_TOUCH[[:space:]]+1' "$PROTO" || fail "input type table changed"
grep -Eq 'INPUT_TYPE_TABLET_FRAME[[:space:]]+16' "$PROTO" || fail "tablet input types changed"

# 8-byte framing header: { uint32 type; uint32 size; payload[] }
grep -A4 '^struct ctrl_msg' "$PROTO" | grep -q 'uint32_t type' \
    || fail "ctrl_msg header is not {type,size}"
grep -A4 '^struct data_msg' "$PROTO" | grep -q 'uint32_t size' \
    || fail "data_msg header is not {type,size}"

# --- byte identity ----------------------------------------------------------
[ -s "$SUMS" ] || fail "SHA256SUMS is empty"
missing=0
while read -r want path; do
    [ -n "${path:-}" ] || continue
    [ -f "$V/$path" ] || { echo "wd bundle: FAIL: listed but missing: $path" >&2; missing=1; continue; }
    have=$(hash_file "$V/$path")
    [ "$have" = "$want" ] || { echo "wd bundle: FAIL: sha256 mismatch: $path" >&2; missing=1; }
done < "$SUMS"
[ "$missing" -eq 0 ] || exit 1

# --- no build artifacts in the snapshot ------------------------------------
if find "$V" -name '*.o' -o -name '*.a' -o -name '__pycache__' | grep -q .; then
    fail "build artifacts committed into the vendor snapshot"
fi

# --- negative test: phantom variables must not leak into the WD path -------
# `ANLAND_NO_DRM_DEVICE` / `ANLAND_DRM_DEVICE` have zero hits in the upstream C
# sources: they exist only in the downstream docs/scripts (and startgnome-anland
# .sh even unsets them). A session that sets them looks configured while
# changing nothing. (TURNIP_KMD / FD_FORCE_KGSL are also no-ops upstream, but
# they are still set by the existing Adreno gpu-env chain — tracked as H66, not
# a gate here, so this check stays scoped to the WD variables.)
for name in ANLAND_NO_DRM_DEVICE ANLAND_DRM_DEVICE; do
    if grep -rn --exclude-dir=src --exclude-dir=dist --exclude-dir=target \
            "$name" "$ROOT/tools" "$ROOT/host" "$ROOT/src" 2>/dev/null \
            | grep -v 'audit-wd-bundle.sh' | grep -q .; then
        fail "invalid variable $name is referenced outside the gate"
    fi
done

echo "wd bundle: PASS (vendored 61 files, pinned $PIN)"
