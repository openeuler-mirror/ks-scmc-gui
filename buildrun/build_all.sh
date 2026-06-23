#!/bin/bash

set -e

g_basedir=$(cd $(dirname $0); pwd -P)
cd $g_basedir

# Compatibility:
#  "PG-NS-3.3-6C-2211-249003"
#  "PG-3.4-4A-2203-031747"

g_software_name=ks-scmc-gui
declare -a support_archs=(x86_64 aarch64)

function process_install_shell()
{
    local projname=$1
    local osversion=$2

    installsh=$g_basedir/ks-run/$projname/$osversion/install-${projname}.sh
    echo "process install shell: $installsh"
    cat > $installsh <<EOF
#!/bin/bash

# check the os version
# has checked in ks-run/install.sh

# check arch type
ARCH_TYPE=\$(cat /etc/.kyinfo | sed 's/ //g' | grep ^arch= | awk -F= '{ print \$2 }')
OS_VERSION="\$(cat /etc/.kyinfo | sed 's/ //g' | grep ^milestone | awk -F= '{print \$2}')"
# task 46273, support new version format
# milestone 有两种格式：x86 为 "3-241114-2015"，ARM 为 "3.4-4A-2203-031747"
# 先检查 milestone 前缀（ARM 直接判断），再 fallback 到 dist_id 提取（x86 用）
if [[ "\${OS_VERSION}" == 3.4* ]]; then
    OS_VERSION="3.4-4"
elif [[ "\${OS_VERSION}" == 3.3* ]]; then
    OS_VERSION="3.3-6"
elif [[ "\${OS_VERSION:0:2}" == "3-" ]]; then
    TMP_VERSION="\$(cat /etc/.kyinfo | sed 's/ //g' | grep dist_id | tr '-' '\n' | tail -n 2 | head -n 1)"
    if [[ "\$TMP_VERSION" == "44"* ]];then
        OS_VERSION="3.4-4"
    elif [[ "\$TMP_VERSION" == "36"* ]];then
	OS_VERSION="3.3-6"
    fi
fi

if [ -d "\$1" ]; then
    CURR_PATH=\$1
else
    CURR_PATH=\$(pwd)
fi

if [[ "\${OS_VERSION}" && "\${ARCH_TYPE}" ]]; then
    echo "Current os is \${OS_VERSION}, arch is \${ARCH_TYPE}"
    # 前缀匹配：3.4-4* 归到 3.4-4，3.3-6* 归到 3.3-6
    if [[ "\${OS_VERSION}" == 3.4-4* ]]; then
        OS_DIR="3.4-4"
    elif [[ "\${OS_VERSION}" == 3.3-6* ]]; then
        OS_DIR="3.3-6"
    else
        echo "Cannot find os or arch"
        exit 1
    fi
    if [[ "\${ARCH_TYPE}" == "x86_64" || "\${ARCH_TYPE}" == "aarch64" ]]; then
        RPM_PATH=\${CURR_PATH}/"\${OS_DIR}"/\${ARCH_TYPE}
    else
        echo "Cannot find os or arch"
        exit 1
    fi
else
    echo "Cannot find os or arch"
    exit 1
fi

if [ -d "\${RPM_PATH}" ]; then
    echo "The rpm path \${RPM_PATH}"
else
    echo "Cannot find path \${RPM_PATH}"
    exit 1
fi

# install pkg one by one, mariadb-server cannot be started
cd \$RPM_PATH

# Skip RPMs whose NEVRA is already installed.
filter_installed_rpms() {
    local out="" pkg nevra pkg_name
    for pkg in "\$@"; do
        [[ -f "\$pkg" ]] || continue
        pkg_name=\$(rpm -qp --queryformat '%{NAME}\n' "\$pkg" 2>/dev/null | head -1)
        if [[ "\$pkg_name" == "sshpass" ]] && rpm -q sshpass >/dev/null 2>&1; then
            echo "软件包 sshpass 已安装 (\$(rpm -q sshpass))，跳过 bundled 安装。" >&2
            continue
        fi
        nevra=\$(rpm -qp --queryformat '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n' "\$pkg" 2>/dev/null | head -1)
        if [[ -n "\$nevra" ]] && rpm -q "\$nevra" >/dev/null 2>&1; then
            echo "软件包 \$nevra 已安装，跳过安装。" >&2
            continue
        fi
        out="\$out \$pkg"
    done
    echo "\${out# }"
}

# upgrade kiran-log then ks-license (two steps)
# 第 1 个参数：0 正常安装，1 强制安装；其余为 RPM 文件/通配符
install_preflight_rpms() {
    local force_install=\$1
    shift
    local rpms
    rpms=\$(filter_installed_rpms "\$@")
    if [[ -n "\$rpms" ]]; then
        if [[ "\$force_install" -eq 1 ]]; then
            rpm -Uvh \$rpms --nodeps --force
        else
            rpm -Uvh \$rpms
        fi
        if [[ \$? -ne 0 ]]; then
            echo "[ERROR] 预装 RPM 失败: \$rpms" >&2
            return 1
        fi
    fi
    rm -rf "\$@"
    return 0
}

if [[ "\${OS_DIR}" == "3.4-4" && "\${ARCH_TYPE}" == "aarch64" ]]; then
    # ARM344：系统常带 kiran 2.1（libklog.so.1），须先强制升级 kiran-log 2.4（libklog.so.2）
    install_preflight_rpms 1 kiran-log* || exit 1
    if ! rpm -q kiran-log-gtk3 kiran-log-qt5 >/dev/null 2>&1; then
        echo "[ERROR] kiran-log-gtk3 / kiran-log-qt5 未就绪，无法升级 kiran 2.4 组件" >&2
        exit 1
    fi
else
    install_preflight_rpms 0 kiran-log* || exit 1
fi
install_preflight_rpms 1 ks-license* || exit 1

deppgs=\$(ls | grep -v '^$g_software_name')
kspkgs=\$(ls | grep -E "^$g_software_name")
if [[ ! \$deppgs == "" ]];then
    deppgs=\$(filter_installed_rpms \$deppgs)
    if [[ -n "\$deppgs" ]]; then
        if [[ "\${OS_DIR}" == "3.4-4" && "\${ARCH_TYPE}" == "aarch64" ]]; then
            yum localinstall \$deppgs -y --nogpgcheck --disablerepo=* --allowerasing
        else
            yum localinstall \$deppgs -y --nogpgcheck --disablerepo=*
        fi
        if [[ \$? -ne 0 ]];then
            echo "please make sure the repo is valid or remove all invalid repo"
            exit 1
        fi
    else
        echo "依赖包均已安装，跳过 yum localinstall。"
    fi
fi

sudo rpm -Uvh \$kspkgs --nodeps --force

cd -

EOF

}

function process_uninstall_shell()
{
    local projname=$1
    local osversion=$2

    uninstallsh=$g_basedir/ks-run/$projname/$osversion/uninstall-${projname}.sh
    echo "process uninstall shell: $uninstallsh"
    cat > $uninstallsh <<EOF
#!/bin/bash

shelldir=\$(cd "\$(dirname "\$0")";pwd)
shellname=\$(basename "\$0")
kspkgs="\$(rpm -qa | grep -E '^$g_software_name')"

echo "sudo rpm -e \$kspkgs --nodeps"
sudo rpm -e \$kspkgs --nodeps

echo "sudo rm -rf \$shelldir/\$shellname"
sudo rm -rf \$shelldir/\$shellname

EOF

}

ls $g_basedir/ks-run | grep ^$g_software_name | while read proj; do
    ls $g_basedir/ks-run/$proj | while read ksver; do

        rm -f $g_basedir/ks-run/$proj/$ksver/*.sh
        process_install_shell $proj $ksver
        process_uninstall_shell $proj $ksver
        if [ -e $g_basedir/ks-run/$proj/$ksver ];then
            cmd="sh ./generate-run.sh $proj $ksver"
            echo $cmd
            $cmd
        fi
    done
done
