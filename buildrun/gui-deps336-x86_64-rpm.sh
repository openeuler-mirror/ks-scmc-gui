#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# ===================== 配置项（KY3.3 GUI 依赖集） =====================
# spec 无条件 Requires + run 包实践（kiran-log 元包，b:105411）
WGET_TIMEOUT=30
WGET_RETRY=3
DEPS_DISPLAY_NAME="KY3.3 GUI"
JFROG_RPM_BASE="https://jfrog.kylinsec.com.cn/artifactory/dev-OS/ks-scmc-gui-depends/3.3-6/x86_64/"

RPM_URLS=(
	# kiran-log
	"kiran-log-2.4.0-5.kb3.x86_64.rpm"
	"kiran-log-gtk3-2.4.0-5.kb3.x86_64.rpm"
	"kiran-log-qt5-2.4.0-5.kb3.x86_64.rpm"
	"zlog-1.2.15-5.kb11.x86_64.rpm"
	# ks-license
	"ks-license-client-2.7.9-8.ky3_3.x86_64.rpm"
	"ks-license-gui-client-2.7.9-8.ky3_3.x86_64.rpm"
)

# shellcheck source=gui-deps-x86_64-rpm-common.sh
source "${SCRIPT_DIR}/gui-deps-x86_64-rpm-common.sh"

require_deps_local
