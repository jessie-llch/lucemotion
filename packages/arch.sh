#!/bin/sh
# Arch: packages/arch.sh OUT, as an ordinary user. Needs base-devel and what the package itself needs
umask 022; set -e
here=$(cd "$(dirname "$0")" && pwd); out=$(mkdir -p "$1" && cd "$1" && pwd); v=$(sed -n "s/^## //p" "$here/../CHANGELOG.md" | head -1); box=$(mktemp -d); trap 'rm -rf "$box"' EXIT; . "$here/hooks.sh"
cat > "$box/PKGBUILD" <<X
pkgname=lucemotion
pkgver=$v
pkgrel=1
pkgdesc='Window motion for KDE Plasma'
arch=(x86_64 aarch64)
url='https://github.com/jessie-llch/lucemotion'
license=(GPL-2.0-or-later)
depends=(kwin qt6-declarative kconfig gcc make cmake extra-cmake-modules vulkan-headers systemd)
options=(!debug)
install=lucemotion.install
package() { sh "$here/place.sh" "\$pkgdir"; }
X
cat > "$box/lucemotion.install" <<X
post_install() { $start; }
post_upgrade() { $start; }
pre_remove() { $stop; }
post_remove() { systemctl daemon-reload || true; }
X
cd "$box" && PKGDEST="$out" makepkg -df --noconfirm
