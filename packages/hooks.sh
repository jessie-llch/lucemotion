# What the packages do after installing and before removing. The three package files take it from here
start='rm -f /var/lib/lucemotion/tries; [ ! -d /run/systemd/system ] || { systemctl daemon-reload; systemctl enable lucemotion-fit.service; systemctl enable --now lucemotion-fit.path; systemctl restart --no-block lucemotion-fit.service; } || true'
stop='[ ! -d /run/systemd/system ] || { systemctl disable lucemotion-fit.service; systemctl disable --now lucemotion-fit.path; systemctl stop lucemotion-fit.service; } || true; /usr/lib/lucemotion/fit away || true'
