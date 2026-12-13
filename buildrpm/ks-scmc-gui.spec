%global pkg_name ks-scmc-gui
%global pkg_ver 1.2.1
%global pkg_rel 26

%global _is_grpc_plugins 1
%global _is_generate_to_run 0

%global enable_set_palette 0

%global hide_container_in_node 1

# %if (0%{?kylin_major_version} == 3 && 0%{?kylin_minor_version} == 4 && 0%{?kylin_sub_minor_version} >= 4) || \
#     (0%{?kylin_major_version} == 3 && 0%{?kylin_minor_version} >= 5) ||  \
#     (0%{?kylin_major_version} == 3 && 0%{?kylin_minor_version} == 3 && 0%{?kylin_sub_minor_version} == 6)
# %global enable_set_palette 1
# %endif

%if (0%{?kylin_major_version} == 3 && 0%{?kylin_minor_version} == 4 && 0%{?kylin_sub_minor_version} >= 4)
%global enable_set_palette 1
%endif

%if (0%{?kylin_major_version} == 3 && 0%{?kylin_minor_version} >= 5)
%global enable_set_palette 1
%endif

%if (0%{?kylin_major_version} == 3 && 0%{?kylin_minor_version} == 3 && 0%{?kylin_sub_minor_version} == 6)
%global enable_set_palette 1
%endif

Name:           %{pkg_name}
Version:        %{pkg_ver}
Release:        %{pkg_rel}
Summary:        KylinSec security container magic cube gui

License:        No license
URL:            http://gitlab.kylinsec.com.cn/ks-scmc-gui.git
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  libarchive
BuildRequires:  protobuf-devel
BuildRequires:  qt5-linguist
BuildRequires:  qt5-qtcharts
BuildRequires:  qt5-qtcharts-devel
BuildRequires:  qt5-qtbase-devel
BuildRequires:  pkgconfig(Qt5Widgets)
BuildRequires:  gcc-c++
BuildRequires:  gcc
BuildRequires:  xsd
BuildRequires:  grpc-devel
BuildRequires:  ks-license-devel >= 2.7
BuildRequires:  qrencode-devel
BuildRequires:  c-ares-devel
BuildRequires:  libnotify-devel
BuildRequires:  libarchive-devel
BuildRequires:  pkgconfig(klog-qt5)
%if "%{kylin_version}" == "3.3"
BuildRequires:  pkgconfig(kiranwidgets-qt5) >= 2.1.1
%else
BuildRequires:  kiranwidgets-qt5-devel >= 2.1.1
%endif

%if 0%{?enable_set_palette}
BuildRequires:  kiran-qt5-integration-devel
%endif

%if 0%{?_is_grpc_plugins}
BuildRequires:  grpc-plugins
%endif

BuildRequires:  cryptopp-devel

%if "%{kylin_version}" == "3.3"
%global _is_generate_to_run 1
BuildRequires: qt5-qtsvg
BuildRequires: fcitx-qt5
%endif

Requires:       ks-license-client
Requires:       iputils
Requires:       sshpass

%if %{_is_generate_to_run} == 0
%if "%{kylin_version}" == "3.3"
Requires:       kiran-widgets-qt5 >= 2.1.1
%else
Requires:       pkgconfig(kiranwidgets-qt5) >= 2.1.1
%endif
Requires:       kiran-log-qt5
Requires:       qt5-qtbase
Requires:       qt5-qtsvg
Requires:       protobuf
Requires:       libnotify
Requires:       qt5-qtcharts
Requires:       c-ares
Requires:       fcitx-qt5
Requires:       libarchive
Requires:       kiran-log

%if 0%{?enable_set_palette}
Requires:	kiran-qt5-integration >= 2.4
%endif
%endif

%description
KylinSec security container magic cube gui

%prep
%autosetup -p1

%build
mkdir build; cd build
%if %{_is_generate_to_run}

%if %{hide_container_in_node}
    %cmake .. -DHIDE_CONTAINER_IN_NODE:BOOL=ON \
%else
    %cmake ..
%endif

%else

%if %{hide_container_in_node}
    %cmake .. -DHIDE_CONTAINER_IN_NODE:BOOL=ON -DGENERATE_TO_RUN:BOOL=OFF \
%else
    %cmake .. -DGENERATE_TO_RUN:BOOL=OFF \
%endif

%endif

make %{?_smp_mflags}


%install
rm -rf $RPM_BUILD_ROOT
cd build
%make_install
cd -
%if %{_is_generate_to_run}
deps_dir=%{buildroot}/usr/local/ks-scmc-gui
extract_file=./extract-libs/extract-libs.py
python $extract_file $deps_dir --need_qt_plugins
%endif

%post
echo %{version}-%{release} > %{_datadir}/ks-scmc-gui/ks-scmc-gui.version
chmod 0744 %{_datadir}/ks-scmc-gui/ks-scmc-gui.version > /dev/null || :

gtk-update-icon-cache -f /usr/share/icons/hicolor/
xdg-desktop-icon uninstall --novendor %{_datadir}/applications/ks-scmc-gui.desktop > /dev/null 2>&1 || :
xdg-desktop-icon install --novendor %{_datadir}/applications/ks-scmc-gui.desktop

if [ ! -f /etc/kiran-qt5-integration/kiran-qt5-integration.ini ]; then
    echo "Creating /etc/kiran-qt5-integration/kiran-qt5-integration.ini..."
    mkdir -p /etc/kiran-qt5-integration
    cat << EOF > /etc/kiran-qt5-integration/kiran-qt5-integration.ini
[Style]
# 启用kiran style的应用列表,已内置部分kiran桌面环境的组件，eg: kiran-*,kiran-panel
kiran-style-apps=ksl-os-gui,ksl-server-gui,ks-scmc-gui,ks-ssr-gui
EOF
    chmod 644 /etc/kiran-qt5-integration/kiran-qt5-integration.ini
    echo "File created successfully."
fi


%postun
# 升级时 $1=1，勿卸载桌面图标，否则会删掉新包 %post 刚安装的图标
if [ "$1" -eq 0 ]; then
    xdg-desktop-icon uninstall --novendor %{_datadir}/applications/ks-scmc-gui.desktop
fi
killall ks-scmc-gui > /dev/null 2>&1 || true

%files
%{_datadir}/ks-scmc-gui/*
%{_datadir}/applications/ks-scmc-gui.desktop
%{_bindir}/ks-scmc-gui
%if %{_is_generate_to_run}
	%{_libexecdir}/ks-scmc-gui
    /usr/local/ks-scmc-gui/*
%endif
%{_datadir}/icons/hicolor/*/apps/*.*
%{_sysconfdir}/ks-scmc-gui/*

%changelog
* Sun Jun  8 2026 zhangxiaoqi<zhangxiaoqi@kylinsec.com.cn> - 1.2.1-26.ky3
- Extend virtual NIC create/delete timeout. (b:156325)
- Fix container app operation issues. (b:158140)
- Fix image search failure. (b:157358)
- Fix image list not refresh on node switch in create container dialog. (b:158308)
- Fix container shortcut button states. (158137)

* Sun Jun  8 2026 zhangxiaoqi<zhangxiaoqi@kylinsec.com.cn> - 1.2.1-24.ky3
- Bundle sshpass in GUI run package for container terminal. (b:156003)
- Skip bundled sshpass install when sshpass is already present.

* Mon Jun 1 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-23.ky3
- Fix freeze on dragging container security level description (b:146099)
- Move ks-license dependency to ks-scmc-gui (b:154692)
- Replace create time with alarm time for log list (b:143289)

* Mon May 25 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-22.ky3
- Fix missing progress for container image export (b:126742)
- Support modification of security level configuration description (b:144272)
- Fix inaccurate container monitoring chart (b:144264)
- Fix page freeze on folder drag in upload & backup page (b:143839)

* Mon May 11 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-21.ky3
- Fix audadm container log page can not refresh (b:140316)
- Fix incomplete disk capacity display (b:140624)
- Fix abnormal max Y-axis value of CPU usage in monitoring (b:140320)
- Optimize based on macvlan virtual NIC (b:138455)

* Mon Apr 27 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-20.ky3
- Fix missing prompt when creating an app with duplicate name. (b:138468)
- Show disk info in container template basic config. (b:138407)
- fix X button issue of container root disk. (b:134779)

* Thu Apr 16 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-19.ky3
- Merge branch 'master' into 1.2. (b:124683)
- implement extra disk feature. (b:127210)
- Remove password prompt for ks-scmc on container terminal login. (b:129513)

* Fri Mar 20 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-18.ky3
- Fix kiran-log not installed on 3.3-6. (b:105411)
- Fix issue with mirror list item sorting change. (b:128773)

* Wed Mar 18 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-17.ky3
- Fix sorting issue for duplicate image names in list. (b:128416)
- Limit virtual network interface name to at most 4 characters (b:126989)
- resolve approval issue when check err. (b.127184)
- Disable muti-click when create container. (b.126590)

* Fri Mar 6 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-16.ky3
- Support environment variable nesting settings (b:120263)
- Unified floating window style. (b:120663)
- Fix subnet mask unsaved change reset leading to deployment failure. (b.121296)
- Fix issue where image name and tag are missing during image export. (b.120897)

* Mon Feb 9 2026 yubin<yubin@kylinsec.com.cn> - 1.2.1-15.ky3
- Implement username display via dropdown. (b:116463)
- Optimize Security Container operation prompts. (b:116427)
- Fix loading status not refreshing in real-time when uploading container images. (b:116429)
- Fix freezing issue when saving after uploading image. (b:116428)
- Fix issue where GUI application closes when client exits. (b:116503)
- Fix incomplete display of shared directory environment variables and occasional crashes. (b:115732)

* Tue Jan 27 2026 yubin <yubin@kylinos.com.cn> - 1.2.1-14
- Fix the application crash issue. (b:116527)

* Fri Dec 12 2025 yubin <yubin@kylinos.com.cn> - 1.2.1-13
- KYOS-F: Upgrade from 1.2.1-12 to 1.2.1-13. (#108371)

* Mon Dec 1 2025 yubin <yubin@kylinos.com.cn> - 1.2.1-12
- KYOS-F: Upgrade from 1.2.1-11 to 1.2.1-12. (#106480)

* Fri Nov 21 2025 yubin <yubin@kylinos.com.cn> - 1.2.1-11
- KYOS-F: Upgrade from 1.2.1-10 to 1.2.1-11. (#104713)

* Thu Jul 31 2025 yuanxing <yuanxing@kylinos.com.cn> - 1.2.1-10
- KYOS-F: Upgrade from 1.1.1 to 1.2.1. (#82292)

* Mon Jul 28 2025 yuanxing <yuanxing@kylinos.com.cn> -1.1.1-10
- KYOS-F: add config file to enable envs and volumes of container setting(#89345)

* Wed Jul 02 2025 yuanxing <yuanxing@kylinos.com.cn> -1.1.1-9
- KYOS-F: add hide_container_in_node build option and fix some bugs

* Mon May 06 2024 zhenggongping <zhenggongping@kylinos.com.cn> -1.1.1-7
- KYOS-F: Remove sudo from the spec file. (#36753)

* Thu Aug 17 2023 yuanxing <yuanxing@kylinos.com.cn> -1.1.1-3
- KYOS-F: fix bugs of ks-scmc-gui-1.1

* Thu Aug 17 2023 yuanxing <yuanxing@kylinos.com.cn> -1.1.1-2
- KYOS-F: add build to run option and set theme don't change with system kiran theme

* Wed Feb 22 2023 yuanxing <yuanxing@kylinos.com.cn> -1.1.1-1
- KYOS-F: add ScatterSeries in chart(#65359)
- KYOS-F: improve image info worker and don't popup message dialog when user cancel image tranmission(#65466)
- KYOS-F: adjust quick action item width to show compelte when window in small(#65291)
- KYOS-F: update page num when user read last page info(65420)
- KYOS-F: don't set network ip when user generate template from container(#65335)
- KYOS-F: add help manual function(#65591)
- KYOS-F: update container of it's node id when operate container (#65288)
- KYOS-F: show button in mainwindow according to user authority(#65515)
- KYOS-F: use sys::dashboard to get information in outline (#65287)
- KYOS-F: add dialog of input reason when user reject image(#65243)
- KYOS-F: exit client when session expired second(#65528)
- KYOS-F: update error prompt of cpu and memory in container setting(##65519 #65523)
- KYOS-F: fix the error of check status of network access in container setting(#65531)
- KYOS-F: don't popup confirm dialog when user cancle image transmission(#65469) 
- KYOS-F: limit the lenth of virt network card name to 200 when create virt network (#65280)
- KYOS-F: fix the error of operate result in audit log(#65276)
- KYOS-F: update some translate(#65273)

* Fri Jan 06 2023 yuanxing <yuanxing@kylinos.com.cn> -1.1.0-1
- KYOS-F: generate image from container backup (#61181)
- KYOS-F: export container template from container (#61179)
- KYOS-F: add global security switch (#61180)
- KYOS-F: add configuration of network card of node (#61183)
- KYOS-F: improve the session expire prompt (#58484)
- KYOS-F: remove mac config in container setting (#61184)
- KYOS-F: set node warning threshold (#61186)
- KYOS-F: reclassify tab menu (#61169)

* Wed Aug 10 2022 yuanxing <yuanxing@kylinos.com.cn> -1.0.7-1
- KYOS-F: show monitor data when user click quick operation in container list page,clear point of charts when user change container and show 0 if value <0 when hover in QSplineSeries. (#58494)
- KYOS-F: add check and improve tips when image download if image is broken in database. (#59395)
- KYOS-F: Optimize the audit log, and fix the inconsistency of the number to be audited in the toolbar. (#59536,#57412)

* Tue Jul 12 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.6-1
- KYOS-F: add deadline of request , popup reaponse time out tip when don't get response ,and set loading in every page.(#57436)
- KYOS-F: set search col of table.(#57412)
- KYOS-F: Optimize paging input box.(#57412)
- KYOS-F: fix the data setting of host path and container path.(#57384)
- KYOS-F: change the node edit window title.(#56642)

* Fri Jun 24 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.5-1
- KYOS-F: Fix some bugs.

* Wed Jun 08 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.4-1
- KYOS-F: Fix some bugs(#55961,#55960,#55959,#55958,#55882,#55957,#55956,#55955,#55954,#55827,#55902,#55776,#55824,#55766,#55764,#55952,#55953,#55828,#55903,#55825,#55826,#55887,#55876,#55830,#55817,#55626,#55631,#55796,#55742,#55743,#55741,#55740,#55790).

* Fri May 20 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.3-1
- KYOS-F: Fix some bugs.

* Wed Apr 27 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.2-1
- KYOS-F: Fix the bug of abnormal jump of overview page.
- KYOS-F: Add audit list.

* Tue Apr 26 2022 yuanxing <yuanxing@kylinos.com.cn> -1.0.1-1
- KYOS-F:fix some bug in monitor and image, improve ui

* Thu Apr 21 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.0-2
- rebuild for KY3.4-4

* Wed Apr 20 2022 chendingjian <chendingjian@kylinos.com.cn> -1.0.0-1
- KYOS-F: First commit.


