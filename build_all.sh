#!/bin/bash

set -e

SHELL_FOLDER=$(cd "$(dirname "$0")";pwd)
cd $SHELL_FOLDER

pkgname=ks-scmc-gui
pkgver=1.2
current_arch=$(uname -m)
[[ "$current_arch" == "x86_64" || "$current_arch" == "amd64" ]] && current_arch="x86_64"
[[ "$current_arch" == "aarch64" || "$current_arch" == "arm64" ]] && current_arch="aarch64"
declare -a supported_arch=($current_arch)
# x86_64 适配 3.3 和 3.4，其他架构（aarch64）只适配 3.4
if [[ "$current_arch" == "x86_64" ]]; then
    declare -a supported_os=(3.3-6)
else
    declare -a supported_os=(3.4-4)
fi
#declare -a supported_os=(3.3-6)

dobuild() {
	for os in ${supported_os[*]};do
		for arch in ${supported_arch[*]};do
			rm -f $SHELL_FOLDER/buildrun/ks-run/$pkgname/$pkgver/$os/$arch/${pkgname}*
			if [[ $arch == "$(uname -i)" ]];then
				pushd $SHELL_FOLDER/buildrpm
				bash ./build.sh "$1" $os
				popd

				deps_dir=$SHELL_FOLDER/buildrun/ks-run/$pkgname/$pkgver/$os/$arch
				mkdir -p "$deps_dir"
				\cp -aR $SHELL_FOLDER/buildrpm/_buildres/${pkgname}-*.$arch.rpm "$deps_dir"
				# for 3.3-6, also build for 3.4-4
				if [[ "$os" == "3.3-6" && "$arch" == "x86_64" ]]; then
				    rm -f $SHELL_FOLDER/buildrun/ks-run/$pkgname/$pkgver/3.4-4/${pkgname}*
				    \cp -aR $SHELL_FOLDER/buildrpm/_buildres/${pkgname}-*.$arch.rpm $SHELL_FOLDER/buildrun/ks-run/$pkgname/$pkgver/3.4-4/$arch
					pushd "$deps_dir"
					bash $SHELL_FOLDER/buildrun/gui-deps336-x86_64-rpm.sh
					popd

					deps_dir=$SHELL_FOLDER/buildrun/ks-run/$pkgname/$pkgver/3.4-4/$arch
					pushd "$deps_dir"
					bash $SHELL_FOLDER/buildrun/gui-deps344-x86_64-rpm.sh
					popd
				elif [[ "$os" == "3.4-4" && "$arch" == "aarch64" ]]; then
					pushd "$deps_dir"
					bash $SHELL_FOLDER/buildrun/gui-deps344-aarch64-rpm.sh
					popd
				fi
			fi
		done
	done

	pushd $SHELL_FOLDER/buildrun
	bash ./build_all.sh
	popd
}

usage() {
        echo "Usage:"
        echo "    $0 [--help|-h|\$pkgversion]"
}

if [[ $1 == "--help" || $1 == "-h" ]];then
        usage
else
	dobuild $1
fi
