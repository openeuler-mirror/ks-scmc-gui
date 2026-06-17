#!/bin/bash
set -euo pipefail

# ===================== 架构检查 =====================
if [[ "$(uname -m)" != "aarch64" ]] && [[ "$(uname -m)" != "arm64" ]]; then
    echo "[ERROR] 本脚本仅适用于 aarch64 架构，当前架构为 $(uname -m)"
    exit 1
fi

# ===================== 配置项（KY3.4 GUI 依赖集 - aarch64） =====================
# 仅本地 RPM 包名，校验当前目录是否存在这些文件
# ks-scmc-gui 主包由 build_all.sh 单独 cp，不在此列表
RPM_NAMES=(
    "cryptopp-8.2.0-3.kb2.ky3.aarch64.rpm"
    "gflags-2.2.2-1.kb1.ky3.aarch64.rpm"
    "grpc-1.31.0-4.kb6.ky3_4.aarch64.rpm"
    "grpc-devel-1.31.0-4.kb6.ky3_4.aarch64.rpm"
    "gsettings-qt-devel-3.9.4-1.kb3.ky3.aarch64.rpm"
    "kiran-log-2.4.0-5.kb6.ky3_4.aarch64.rpm"
    "kiran-qt5-integration-2.4.0-14.ky3_4.kb6.aarch64.rpm"
    "kiranwidgets-qt5-devel-2.1.1-.kb1.ky3.aarch64.rpm"
    "ks-license-client-2.7.11-8.ky3_3.aarch64.rpm"
    "ks-license-gui-client-2.7.9-4.ky3_3.aarch64.rpm"
    "protobuf-3.14.0-6.kb1.ky3_4.aarch64.rpm"
    "protobuf-c-1.3.2-5.kb1.ky3_4.aarch64.rpm"
    "protobuf-compiler-3.14.0-6.kb1.ky3_4.aarch64.rpm"
    "protobuf-devel-3.14.0-6.kb1.ky3_4.aarch64.rpm"
    "qt5-qtbase-5.11.1-18.kb1.ky3_4.aarch64.rpm"
    "qt5-qtbase-common-5.11.1-18.kb1.ky3_4.noarch.rpm"
    "qt5-qtbase-devel-5.11.1-18.kb1.ky3_4.aarch64.rpm"
    "qt5-qtbase-gui-5.11.1-18.kb1.ky3_4.aarch64.rpm"
    "qt5-qtcharts-5.11.1-5.kb1.ky3.aarch64.rpm"
    "qt5-qtx11extras-devel-5.11.1-6.kb1.ky3.aarch64.rpm"
    "qt5-rpm-macros-5.14.2-1.kb1.ky3.noarch.rpm"
    "re2-20200801-1.kb1.ky3.aarch64.rpm"
    "re2-devel-20200801-1.kb1.ky3.aarch64.rpm"
    "xcb-util-devel-0.4.0-13.kb1.ky3.aarch64.rpm"
    "zlog-1.2.15-8.kb2.ky3_4.aarch64.rpm"
)

# ===================== 校验逻辑 =====================

is_valid_rpm_file() {
    [[ -f "$1" && -s "$1" ]]
}

check_local_rpms() {
    local -n _list=$1
    local _label=$2
    local _missing=()

    for fn in "${_list[@]}"; do
        if ! is_valid_rpm_file "$fn"; then
            _missing+=("$fn")
        fi
    done

    if [[ ${#_missing[@]} -gt 0 ]]; then
        echo "[ERROR] ${_label} 缺少下列文件（共 ${#_list[@]} 个，缺 ${#_missing[@]} 个）:"
        for m in "${_missing[@]}"; do
            echo "  - $m"
        done
        return 1
    fi
    echo "[OK] ${_label} 齐全（${#_list[@]} 个）"
    return 0
}

# ===================== 主流程 =====================
# 不 cd 到脚本目录！
# 由上游 build_all.sh 通过 pushd $deps_dir 之后再 bash 调用本脚本
# （或手动在目标目录中直接运行）

check_local_rpms RPM_NAMES "主目录" || exit 1

echo "[OK] 所有依赖包齐全，总计 ${#RPM_NAMES[@]} 个"
