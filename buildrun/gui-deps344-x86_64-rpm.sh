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
    # ks-license
    "ks-license-gui-client-2.7.9-4.ky3_3.x86_64.rpm"
    "ks-license-client-2.7.11-8.ky3_3.x86_64.rpm"
    # container terminal (mate-terminal -e sshpass ...)
    "sshpass-1.06-1.kb1.ky3.x86_64.rpm"
)

# shellcheck source=gui-deps-x86_64-rpm-common.sh
source "${SCRIPT_DIR}/gui-deps-x86_64-rpm-common.sh"

require_deps_local
