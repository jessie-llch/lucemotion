#!/bin/sh
# Builds the settings and puts all files where a package of the system has them: packages/place.sh DESTINATION
umask 022; set -e
cd "$(dirname "$0")/.."; to=$1; work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cmake -S src -B "$work" -DWHAT=window -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr >/dev/null; cmake --build "$work" --parallel >/dev/null
install -d "$to/usr/share/lucemotion/src" "$to/usr/lib/lucemotion" "$to/usr/lib/systemd/system" "$to/usr/share/applications" "$to/usr/share/doc/lucemotion"
install -Ds -m 0755 "$work/lucemotion" "$to/usr/bin/lucemotion"; install -m 0755 lib/fit "$to/usr/lib/lucemotion/"
install -m 0644 src/CMakeLists.txt src/*.h src/*.cpp src/*.json src/*.kcfg src/*.kcfgc "$to/usr/share/lucemotion/src/"
install -m 0644 units/*.service units/*.path "$to/usr/lib/systemd/system/"; install -m 0644 units/lucemotion.desktop "$to/usr/share/applications/"; install -m 0644 README.md CHANGELOG.md LICENSE "$to/usr/share/doc/lucemotion/"
