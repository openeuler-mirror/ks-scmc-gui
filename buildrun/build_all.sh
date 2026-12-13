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
if [[ "\${OS_VERSION:0:2}" == "3-" ]];then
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
    if [[ "\${OS_VERSION}" == "3.4-4" ]]; then
        RPM_PATH=\${CURR_PATH}/"3.4-4"/\${ARCH_TYPE}    
    elif [[ "\${OS_VERSION}" == "3.3-6" || "\${OS_VERSION}" > "3.3-6" ]] && [[ "\${ARCH_TYPE}" == "x86_64" ]]; then
        RPM_PATH=\${CURR_PATH}/"3.3-6"/\${ARCH_TYPE}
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

# upgrade kiran-log
rpm -Uvh kiran-log* zlog* --nodeps --force
rm -rf kiran-log* zlog*

# upgrade ks-license
rpm -Uvh ks-license* --nodeps --force
rm -rf ks-license*

deppgs=\$(ls | grep -v '^$g_software_name')
kspkgs=\$(ls | grep -E "^$g_software_name")
if [[ ! \$deppgs == "" ]];then
    yum localinstall \$deppgs -y --nogpgcheck --disablerepo=*
    if [[ \$? -ne 0 ]];then
        echo "please make sure the repo is valid or remove all invalid repo"
        exit 1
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
