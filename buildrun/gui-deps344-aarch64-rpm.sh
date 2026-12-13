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
    "alsa-plugins-1.1.6-5.kb1.ky3.aarch64.rpm"
    "alsa-topology-1.2.3-1.kb1.ky3.noarch.rpm"
    "alsa-ucm-1.2.3-1.kb1.ky3.noarch.rpm"
    "alsa-utils-1.2.2-2.kb1.ky3.aarch64.rpm"
    "breeze-icon-theme-5.50.0-3.kb1.ky3.noarch.rpm"
    "cryptopp-8.2.0-3.kb2.ky3.aarch64.rpm"
    "cryptopp-devel-8.2.0-3.kb2.ky3.aarch64.rpm"
    "dbusmenu-qt5-0.9.3-0.19.20150604.kb1.ky3.aarch64.rpm"
    "gflags-2.2.2-1.kb1.ky3.aarch64.rpm"
    "glibmm24-2.58.0-2.kb3.ky3_4.aarch64.rpm"
    "glibmm24-devel-2.58.0-2.kb3.ky3_4.aarch64.rpm"
    "glibmm24-help-2.58.0-2.kb3.ky3_4.noarch.rpm"
    "grpc-1.31.0-4.kb6.ky3_4.aarch64.rpm"
    "grpc-devel-1.31.0-4.kb6.ky3_4.aarch64.rpm"
    "gsettings-qt-3.9.4-1.kb3.ky3.aarch64.rpm"
    "gsettings-qt-devel-3.9.4-1.kb3.ky3.aarch64.rpm"
    "gstreamer1-plugins-bad-free-1.16.2-4.kb1.ky3_4.aarch64.rpm"
    "jsoncpp-1.9.3-2.kb1.ky3.aarch64.rpm"
    "kde-filesystem-4-63.kb1.ky3.aarch64.rpm"
    "kde-settings-29.1-3.kb1.ky3.noarch.rpm"
    "kf5-filesystem-5.59.0-2.kb1.ky3.aarch64.rpm"
    "kf5-karchive-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kauth-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kcodecs-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kcompletion-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kconfig-core-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kconfig-gui-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kconfigwidgets-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kcoreaddons-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kcrash-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kdbusaddons-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kdoctools-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kguiaddons-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-ki18n-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kiconthemes-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kidletime-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kio-core-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kio-core-libs-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kio-help-5.55.0-1.kb1.ky3.noarch.rpm"
    "kf5-kio-ntlm-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kio-widgets-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kio-widgets-libs-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kitemviews-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kjobwidgets-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-knotifications-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kservice-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-ktextwidgets-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kwallet-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kwallet-libs-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-kwidgetsaddons-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-kwindowsystem-5.55.0-2.kb1.ky3.aarch64.rpm"
    "kf5-networkmanager-qt-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-solid-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-sonnet-core-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kf5-sonnet-ui-5.55.0-1.kb1.ky3.aarch64.rpm"
    "kiran-applets-2.3.0-33.kb1.ky3_4.aarch64.rpm"
    "kiran-authentication-service-2.2.3-1.kb4.ky3_4.aarch64.rpm"
    "kiran-biometrics-2.2.3-1.kb4.ky3_4.aarch64.rpm"
    "kiran-calculator-2.3.0-1.kb4.ky3_4.aarch64.rpm"
    "kiran-calendar-2.3.1-2.kb4.ky3_4.aarch64.rpm"
    "kiran-cc-daemon-common-2.4.1-22.kb1.ky3_4.aarch64.rpm"
    "kiran-control-panel-2.4.4-13.ky3_4.kb1.aarch64.rpm"
    "kiran-cpanel-launcher-2.4.4-13.ky3_4.kb1.aarch64.rpm"
    "kiran-flameshot-2.2.4-1.kb5.ky3_4.aarch64.rpm"
    "kiran-gtk-theme-2.3.0-6.kb6.ky3_4.noarch.rpm"
    "kiran-icon-theme-2.2.1-1.kb4.ky3_4.noarch.rpm"
    "kiran-log-2.4.0-5.kb6.ky3_4.aarch64.rpm"
    "kiran-log-gtk3-2.4.0-3.kb10.ky3_4.aarch64.rpm"
    "kiran-log-gtk3-devel-2.4.0-3.kb10.ky3_4.aarch64.rpm"
    "kiran-log-qt5-2.4.0-3.kb10.ky3_4.aarch64.rpm"
    "kiran-panel-1.22.4-6.kb24.ky3_4.aarch64.rpm"
    "kiran-panel-libs-1.22.4-6.kb24.ky3_4.aarch64.rpm"
    "kiran-qt5-integration-2.4.0-14.ky3_4.kb6.aarch64.rpm"
    "kiran-screensaver-2.2.3-8.ky3_4.kb3.aarch64.rpm"
    "kiran-screensaver-dialog-2.4.1-7.ky3_4.kb2.aarch64.rpm"
    "kiran-session-daemon-2.4.1-22.kb1.ky3_4.aarch64.rpm"
    "kiran-session-manager-2.4.1-4.ky3_4.kb1.aarch64.rpm"
    "kiran-system-daemon-2.4.1-22.kb1.ky3_4.aarch64.rpm"
    "kiran-widgets-qt5-2.4.2-1.kb2.ky3_4.aarch64.rpm"
    "kiran-widgets-qt5-devel-2.4.2-1.kb2.ky3_4.aarch64.rpm"
    "ks-license-client-2.7.11-8.ky3_3.aarch64.rpm"
    "ks-license-devel-2.7.11-8.ky3_3.aarch64.rpm"
    "ks-license-gui-client-2.7.9-4.ky3_3.aarch64.rpm"
    "kylinsec-lsb-5.0-1.ky3_4.kb4.pg.aarch64.rpm"
    "ldns-1.7.0-26.kb1.ky3.aarch64.rpm"
    "libnice-0.1.14-10.kb1.ky3.aarch64.rpm"
    "libreswan-4.12-1.kb1.ky3_4.aarch64.rpm"
    "libreswan-help-4.12-1.kb1.ky3_4.aarch64.rpm"
    "libsigc++20-devel-2.10.1-2.kb1.ky3.aarch64.rpm"
    "libsodium-1.0.18-1.kb1.ky3.aarch64.rpm"
    "libxml++-2.40.1-8.kb1.ky3.aarch64.rpm"
    "lightdm-1.30.0-9.kb1.ky3.aarch64.rpm"
    "lightdm-gobject-1.30.0-9.kb1.ky3.aarch64.rpm"
    "lightdm-kiran-greeter-2.4.1-7.ky3_4.kb2.aarch64.rpm"
    "lightdm-qt5-1.30.0-9.kb1.ky3.aarch64.rpm"
    "lunar-date-2.9.3-2.kb3.ky3_4.aarch64.rpm"
    "NetworkManager-l2tp-1.20.4-1.kb2.ky3_4.aarch64.rpm"
    "openpgm-5.2.122-16.kb1.ky3.aarch64.rpm"
    "polkit-qt5-1-0.113.0-2.kb1.ky3.aarch64.rpm"
    "protobuf-3.14.0-6.kb1.ky3_4.aarch64.rpm"
    "protobuf-c-1.3.2-5.kb1.ky3_4.aarch64.rpm"
    "protobuf-compiler-3.14.0-6.kb1.ky3_4.aarch64.rpm"
    "protobuf-devel-3.14.0-6.kb1.ky3_4.aarch64.rpm"
    "qt5-qtbase-5.11.1-18.kb1.ky3_4.aarch64.rpm"
    "qt5-qtbase-common-5.11.1-18.kb1.ky3_4.noarch.rpm"
    "qt5-qtbase-devel-5.11.1-18.kb1.ky3_4.aarch64.rpm"
    "qt5-qtbase-gui-5.11.1-18.kb1.ky3_4.aarch64.rpm"
    "qt5-qtcharts-5.11.1-5.kb1.ky3.aarch64.rpm"
    "qt5-qtmultimedia-5.11.1-6.kb1.ky3.aarch64.rpm"
    "qt5-qtscript-5.11.1-5.kb1.ky3.aarch64.rpm"
    "qt5-qtx11extras-devel-5.11.1-6.kb1.ky3.aarch64.rpm"
    "qt5-rpm-macros-5.14.2-1.kb1.ky3.noarch.rpm"
    "re2-20200801-1.kb1.ky3.aarch64.rpm"
    "re2-devel-20200801-1.kb1.ky3.aarch64.rpm"
    "xcb-util-devel-0.4.0-13.kb1.ky3.aarch64.rpm"
    "xerces-c-3.2.2-3.kb2.ky3.aarch64.rpm"
    "xl2tpd-1.3.16-1.kb2.ky3_4.aarch64.rpm"
    "zeromq-4.3.3-1.kb1.ky3.aarch64.rpm"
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
