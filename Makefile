# husk-wd —— Wayland 直连呈现链（GPL-3.0）
SHELL := /bin/sh
VERSION := $(shell cat VERSION)
SRC ?=
BUILD ?= build/mutter-46

.PHONY: all check audit patch probe clean audit-mutter

all: check

check: audit
	@echo "husk-wd $(VERSION): check PASS"

audit:
	@sh tools/ci/audit-wd-bundle.sh

# 用我们的名字发布，并断言真的带 WD 后端
#   make audit-mutter DEB=... SO=...
audit-mutter:
	@test -n "$(DEB)" -a -n "$(SO)" || { echo "用法: make audit-mutter DEB=<deb> SO=<libmutter-14.so.0.x> [SUMS=sha256sums]" >&2; exit 2; }
	@MUTTER_BIN="$(MUTTER_BIN)" sh tools/ci/audit-mutter-wd.sh "$(DEB)" "$(SO)" "$(SUMS)"

patch:
	@test -n "$(SRC)" || { echo "用法: make patch SRC=/path/to/mutter-46.2 [BUILD=dir]" >&2; exit 2; }
	@sh tools/build/mutter-46-huskwd.sh "$(SRC)" "$(BUILD)"

probe:
	@$(MAKE) -C tools/probe

clean:
	@rm -rf build
