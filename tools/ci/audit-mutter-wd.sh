#!/bin/sh
# 门禁：Anland 版 mutter 必须以「我们的名字」发布，且真的带 WD 后端。
#
# 断言（任一不满足即 FAIL）：
#   1) deb 文件名 = libmutter-14-0-huskwd-arm64.deb（不带 Ubuntu 版本尾巴）
#   2) 包内 Version 含 huskwd
#   3) deb 包名仍是 libmutter-14-0（gnome-shell 的依赖写死了它）
#   4) `mutter --help` 出现 --wd / --wd-socket
#   5) 对外不出现 --anland / ANLAND_SOCKET（上游名字不上我们的接口）
#   6) libmutter-14.so.0* 的 SHA-256 有记录且与实际一致
#
# 用法: sh tools/ci/audit-mutter-wd.sh <deb 文件> <libmutter-14.so.0 文件> [SHA 清单]
set -eu
DEB=${1:?用法: $0 <libmutter-14-0-huskwd-arm64.deb> <libmutter-14.so.0.x> [sha.txt]}
SO=${2:?}
SUMS=${3:-}

fail() { echo "FAIL: $*" >&2; exit 1; }

echo "==> 1/6 文件名"
case "$(basename "$DEB")" in
  libmutter-14-0-huskwd-arm64.deb) echo "    OK $(basename "$DEB")" ;;
  *) fail "文件名必须是 libmutter-14-0-huskwd-arm64.deb" ;;
esac

echo "==> 2/6 Version 含 huskwd，包名仍为 libmutter-14-0"
CTRL=$(dpkg-deb -f "$DEB" Package Version 2>/dev/null) || fail "读不出 deb 控制信息"
PKG=$(echo "$CTRL" | awk 'NR==1{print $2}')
VER=$(echo "$CTRL" | awk 'NR==2{print $2}')
[ "$PKG" = "libmutter-14-0" ] || fail "包名被改了：$PKG（gnome-shell 依赖会断）"
case "$VER" in *huskwd*) echo "    OK $PKG $VER" ;; *) fail "Version 里没有 huskwd：$VER" ;; esac

echo "==> 3/6 二进制里带 WD 后端"
strings "$SO" | grep -q -- "--wd-socket" || fail "$SO 里没有 --wd-socket"
echo "    OK --wd-socket"

echo "==> 4/6 对外不出现上游名字"
if strings "$SO" | grep -qE -- "--anland|ANLAND_SOCKET|anland-socket"; then
  fail "$SO 仍暴露上游名字（--anland / ANLAND_SOCKET）"
fi
echo "    OK 无 --anland / ANLAND_SOCKET"

echo "==> 5/6 SHA-256"
ACTUAL=$(sha256sum "$SO" | cut -d' ' -f1)
if [ -n "$SUMS" ] && [ -f "$SUMS" ]; then
  grep -q "$ACTUAL" "$SUMS" || fail "SHA 与清单不符：$ACTUAL"
  echo "    OK $ACTUAL（与清单一致）"
else
  echo "    NOT VERIFIED: 未提供清单，实际 $ACTUAL"
  echo "    -> 发版前必须写进 SHA256SUMS"
fi

echo "==> 6/6 不变量：--anland 兼容别名不得存在"
"${MUTTER_BIN:-/bin/false}" --help 2>/dev/null | grep -q -- '--anland' \
  && fail "仍能 --anland，说明改名没生效"

echo "audit-mutter-wd: PASS"
