#!/bin/sh
# lib/fit with stand-ins for KWin, cmake and the folders of the system: sh tests/fit.sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -u; here=$(cd "$(dirname "$0")/.." && pwd); t=$(mktemp -d); trap 'rm -rf "$t"' EXIT; wrong=0
mkdir -p "$t/bin" "$t/usr/lib/qt6/plugins/platforms" "$t/usr/include/kwin" "$t/usr/share/lucemotion/src" "$t/var/cache/lucemotion" "$t/usr/bin"
sed -e "s#/usr/lib#$t/usr/lib#g; s#/usr/include#$t/usr/include#g; s#/usr/share#$t/usr/share#g; s#/var/#$t/var/#g; s#/usr/bin/kwin_wayland#$t/usr/bin/kwin_wayland#g; s#sleep 5#sleep 0#" "$here/lib/fit" > "$t/fit"
printf '#!/bin/sh\necho "kwin $(cat %s/v)"\n' "$t" > "$t/bin/kwin_wayland"; printf '#!/bin/sh\nexit 0\n' > "$t/bin/restorecon"
printf '#!/bin/sh\n[ ! -e %s/bad ] || exit 1\n[ ! -e %s/late ] || { rm %s/late; echo 6.8.5 > %s/v; echo "#define KWIN_PLUGIN_VERSION_STRING \\"6.8.5\\"" > %s/usr/include/kwin/config-kwin.h; }\n[ "$1" != --build ] || { mkdir -p "$2/bin/kwin/effects/plugins"; echo x > "$2/bin/kwin/effects/plugins/lucemotion.so"; }\n' "$t" "$t" "$t" "$t" "$t" > "$t/bin/cmake"; chmod +x "$t"/bin/*
version() { echo "$1" > "$t/v"; echo "#define KWIN_PLUGIN_VERSION_STRING \"$1\"" > "$t/usr/include/kwin/config-kwin.h"; echo "$1" > "$t/usr/bin/kwin_wayland"; }
fit() { PATH="$t/bin:$PATH" sh "$t/fit" "$@" >/dev/null 2>&1; }
go() { fit needed || return 9; fit begins; if fit build && fit put; then SERVICE_RESULT=success fit ended; else SERVICE_RESULT=exit-code fit ended; fi; }     # what systemd does
is() { got="$(head -1 "$t/var/lib/lucemotion/state")"; if [ "$got" = "$2" ]; then echo "ok    $1"; else echo "WRONG $1: $got"; wrong=1; fi; }
echo a > "$t/usr/share/lucemotion/src/a"; so=$t/usr/lib/qt6/plugins/kwin/effects/plugins/lucemotion.so
version 6.8.4; go; is "fits itself" "ready 6.8.4"; [ -f "$so" ] || { echo "WRONG no effect"; wrong=1; }
fit needed && { echo "WRONG builds again without need"; wrong=1; }
version 6.9.0; go; is "a new KWin" "ready 6.9.0"
echo b > "$t/usr/share/lucemotion/src/a"; go; is "a new Lucemotion" "ready 6.9.0"; rm "$so"; fit needed || { echo "WRONG does not miss the effect"; wrong=1; }; go
version 6.9.1; touch "$t/bad"; for i in 1 2 3; do go; is "does not build, $i" again; done; go; is "does not build, 4" "failed 6.9.1"; go; [ $? = 9 ] || { echo "WRONG goes on without end"; wrong=1; }; is "stays so" "failed 6.9.1"
rm "$t/bad"; version 6.9.2; go; is "the next KWin is fine" "ready 6.9.2"
version 6.9.3; rm -rf "$t/usr/lib/qt6/plugins/kwin"; : > "$t/usr/lib/qt6/plugins/kwin"; for i in 1 2 3 4; do go; done; is "cannot be put in place" "failed 6.9.3"; go; [ $? = 9 ] || { echo "WRONG goes on without end"; wrong=1; }; rm "$t/usr/lib/qt6/plugins/kwin"
version 6.8.4; touch "$t/late"; go; is "KWin changes while it builds" again; go; is "and then" "ready 6.8.5"
version 6.8.6; for i in 1 2 3 4; do fit needed && fit begins; done; go; [ $? = 9 ] || { echo "WRONG stopped builds do not count"; wrong=1; }; is "stopped from outside each time" "failed 6.8.6"
fit away; [ ! -e "$t/var/lib/lucemotion" ] && [ ! -e "$so" ] || { echo "WRONG something stays"; wrong=1; }
[ $wrong = 0 ] && echo "all fine"; exit $wrong
