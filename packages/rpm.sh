#!/bin/sh
# Fedora: packages/rpm.sh OUT. Needs what the package itself needs, and rpm-build
umask 022; set -e
here=$(cd "$(dirname "$0")" && pwd); out=$(mkdir -p "$1" && cd "$1" && pwd); v=$(sed -n "s/^## //p" "$here/../CHANGELOG.md" | head -1); box=$(mktemp -d); trap 'rm -rf "$box"' EXIT; . "$here/hooks.sh"
cat > "$box/lucemotion.spec" <<X
Name: lucemotion
Version: $v
Release: 1%{?dist}
Summary: Window motion for KDE Plasma
License: GPL-2.0-or-later
URL: https://github.com/jessie-llch/lucemotion
Requires: kwin >= 6.6, kwin-devel, gcc-c++, cmake, extra-cmake-modules, qt6-qtdeclarative-devel, kf6-kconfig-devel, kf6-kcoreaddons-devel, kf6-kwindowsystem-devel, kf6-ki18n-devel, libepoxy-devel, libdrm-devel, vulkan-headers, vulkan-loader-devel, systemd
%global debug_package %{nil}
%description
Windows open, close, minimize and resize like things with weight.
%install
sh "$here/place.sh" "%{buildroot}"
%files
/usr/bin/lucemotion
/usr/lib/lucemotion
/usr/share/lucemotion
/usr/lib/systemd/system/lucemotion*
/usr/share/applications/lucemotion.desktop
%doc /usr/share/doc/lucemotion
%post
$start
%preun
[ \$1 -gt 0 ] || { $stop; }
%postun
systemctl daemon-reload || :
X
rpmbuild -bb --quiet --define "_topdir $box/top" --define "_rpmdir $box/rpms" --define "__os_install_post %{nil}" "$box/lucemotion.spec"; cp "$box"/rpms/*/lucemotion-*.rpm "$out/"
