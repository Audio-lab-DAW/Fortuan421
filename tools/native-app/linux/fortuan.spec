# Fortuan's .rpm (Fedora, openSUSE) out of the finished tree; package.sh calls rpmbuild with version and tree. The libraries
# the program is linked to are found by rpmbuild itself, under names that every distribution's packages answer to.
%global debug_package %{nil}
%global __strip /bin/true
%global __brp_mangle_shebangs %{nil}
%define _build_id_links none
Name: fortuan
Version: %{fn_version}
Release: 1
Summary: Record, make beats and melodies, mix and play live
License: GPL-3.0-or-later
URL: https://github.com/Fortuan-Audio/Fortuan
Requires: libGL.so.1()(64bit)
Recommends: libcurl.so.4()(64bit)
Recommends: xdg-desktop-portal
Recommends: xdg-utils

%description
Fortuan is an open source music studio, now in alpha.

%install
mkdir -p %{buildroot}
cp -a %{fn_tree}/usr %{buildroot}/

%files
/usr/bin/fortuan
/usr/lib/fortuan
/usr/share/applications/com.fortuan.Fortuan.desktop
/usr/share/metainfo/com.fortuan.Fortuan.metainfo.xml
/usr/share/mime/packages/com.fortuan.Fortuan.xml
/usr/share/icons/hicolor/*/apps/com.fortuan.Fortuan.png
