#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# ===================== 配置项（KY3.4 GUI 依赖集） =====================
# ks-scmc-gui.spec 运行时 Requires + yum localinstall --disablerepo=* 所需传递依赖
WGET_TIMEOUT=30
WGET_RETRY=3
DEPS_DISPLAY_NAME="KY3.4 GUI"
JFROG_RPM_BASE="https://jfrog.kylinsec.com.cn/artifactory/dev-OS/ks-scmc-gui-depends/3.4-4/x86_64/"

RPM_URLS=(
    # kiran-log
    "kiran-log-2.4.0-5.kb6.ky3_4.x86_64.rpm"
    "kiran-log-gtk3-2.4.0-5.kb6.ky3_4.x86_64.rpm"
    "kiran-log-qt5-2.4.0-5.kb6.ky3_4.x86_64.rpm"
    "zlog-1.2.15-8.kb2.ky3_4.x86_64.rpm"
    # ks-license
    "ks-license-client-2.7.9-35.ky3_4.x86_64.rpm"
    "ks-license-gui-client-2.7.8-8.ky3_4.x86_64.rpm"
)

# shellcheck source=gui-deps-x86_64-rpm-common.sh
source "${SCRIPT_DIR}/gui-deps-x86_64-rpm-common.sh"

require_deps_local
