#!/bin/sh
# Ubuntu, Debian: packages/deb.sh OUT. Needs what the package itself needs, and dpkg-dev
umask 022; set -e
here=$(cd "$(dirname "$0")" && pwd); out=$(mkdir -p "$1" && cd "$1" && pwd); v=$(sed -n "s/^## //p" "$here/../CHANGELOG.md" | head -1); box=$(mktemp -d); trap 'rm -rf "$box"' EXIT; . "$here/hooks.sh"
arch=$(dpkg --print-architecture); chmod 0755 "$box"; sh "$here/place.sh" "$box"; mkdir "$box/DEBIAN"; mv "$box/usr/share/doc/lucemotion/LICENSE" "$box/usr/share/doc/lucemotion/copyright"
cat > "$box/DEBIAN/control" <<X
Package: lucemotion
Version: $v
Architecture: $arch
Maintainer: Lucelabs <332544174+jessie-llch@users.noreply.github.com>
Section: kde
Priority: optional
Installed-Size: $(du -sk "$box/usr" | cut -f1)
Depends: kwin-wayland (>= 4:6.6), kwin-dev, g++, cmake, extra-cmake-modules, qt6-declarative-dev, libkf6config-dev, libkf6coreaddons-dev, libkf6windowsystem-dev, libkf6i18n-dev, libepoxy-dev, libdrm-dev, libvulkan-dev, systemd, qml6-module-qtquick-controls, qml6-module-qtquick-layouts
Homepage: https://github.com/jessie-llch/lucemotion
Description: Window motion for KDE Plasma
 Windows open, close, minimize and resize like things with weight.
X
printf '#!/bin/sh\n[ "$1" != configure ] || { %s; }\nexit 0\n' "$start" > "$box/DEBIAN/postinst"
printf '#!/bin/sh\n[ "$1" != remove ] || { %s; }\nexit 0\n' "$stop" > "$box/DEBIAN/prerm"
printf '#!/bin/sh\n[ ! -d /run/systemd/system ] || systemctl daemon-reload || true\nexit 0\n' > "$box/DEBIAN/postrm"
chmod 0755 "$box"/DEBIAN/p*; dpkg-deb --root-owner-group -Zxz -b "$box" "$out/lucemotion_${v}_$arch.deb"
