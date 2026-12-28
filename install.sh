#!/bin/bash
set -euo pipefail
export PATH=/usr/bin:/bin
cd -- "$(dirname -- "$0")"
die() { echo "$*" >&2; exit 1; }
usage='Usage: sudo ./install.sh [--steam-shortcuts]'
shortcuts=0
(( $# <= 1 )) || die "$usage"
case ${1-} in
    '') ;;
    --steam-shortcuts) shortcuts=1 ;;
    -h|--help)
        echo "$usage"
        echo '  --steam-shortcuts   Capture takes a Steam screenshot. Tap M for Quick Access.'
        exit 0 ;;
    *) die "$usage" ;;
esac
[[ $EUID == 0 ]] || die 'Run sudo ./install.sh'
[[ $(uname -m) == x86_64 ]] || die 'Requires x86-64.'
grep -qxE 'ID="?steamos"?' /etc/os-release || die 'Requires SteamOS.'
id deck >/dev/null 2>&1 || die 'Requires the deck user.'
getent group deck >/dev/null || die 'Requires the deck group.'
for cmd in modprobe setpriv systemctl udevadm; do
    command -v "$cmd" >/dev/null || die "Missing $cmd"
done
dir=/etc/gamesir-bridge
unit=/etc/systemd/system/gamesir-bridge.service
rule=/etc/udev/rules.d/70-gamesir-bridge.rules
for target in "$dir" "$unit" "$rule"; do
    [[ ! -e $target && ! -L $target ]] || die "Already exists: $target. Remove the earlier build first."
done
[[ -f gamesir-bridge ]] || die 'Download the Linux release or run make first.'
if [[ -f SHA256SUMS ]]; then sha256sum --check --strict SHA256SUMS; fi
modprobe uhid
[[ -c /dev/uhid ]] || die 'Cannot open /dev/uhid on this system.'
mkdir -m 755 "$dir"
rollback() {
    trap - ERR
    systemctl disable --now gamesir-bridge.service 2>/dev/null || true
    rm -f -- "$unit" "$rule" "$dir/gamesir-bridge" "$dir/uninstall.sh" "$dir/steam-shortcuts"
    rmdir "$dir" || true
    systemctl daemon-reload
    udevadm control --reload-rules
}
trap rollback ERR
install -m 755 gamesir-bridge uninstall.sh "$dir/"
setpriv --reuid=deck --regid=deck --init-groups --no-new-privs "$dir/gamesir-bridge" --self-test
if (( shortcuts )); then
    touch "$dir/steam-shortcuts"
fi
install -m 644 gamesir-bridge.service "$unit"
install -m 644 70-gamesir-bridge.rules "$rule"
systemctl daemon-reload
udevadm control --reload-rules
systemctl enable --now gamesir-bridge.service
systemctl is-active --quiet gamesir-bridge.service
trap - ERR
echo 'Bridge enabled. Open Steam and connect the 2.4 GHz receiver in XInput mode.'
if (( shortcuts )); then
    echo 'Steam shortcuts enabled. Capture takes a screenshot. Tap M for Quick Access.'
fi
echo 'To remove it, run sudo /etc/gamesir-bridge/uninstall.sh'
