#!/bin/bash
set -euo pipefail
export PATH=/usr/bin:/bin
dir=/etc/gamesir-bridge
if [[ $EUID != 0 || ! -f $dir/uninstall.sh ]] || ! [[ $0 -ef $dir/uninstall.sh ]]; then
    echo 'Run sudo /etc/gamesir-bridge/uninstall.sh' >&2
    exit 1
fi
systemctl disable --now gamesir-bridge.service
rm -f -- /etc/systemd/system/gamesir-bridge.service /etc/udev/rules.d/70-gamesir-bridge.rules
systemctl daemon-reload
udevadm control --reload-rules
rm -f -- "$dir/gamesir-bridge" "$dir/uninstall.sh" "$dir/steam-shortcuts"
rmdir "$dir" || echo "Kept other files in $dir"
echo 'Bridge removed. Replug the receiver if the Xbox controller does not reappear.'
