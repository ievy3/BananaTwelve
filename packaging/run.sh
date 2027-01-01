#!/bin/bash
# Runs the app (after banana-os-app-dev-guide's launcher, MIT); started by launch.sh. Two ways in: the tile on the Apps shelf (BananaOS's
# run-store-app: both panels lit) and the script beside this folder on the Ports shelf (run-port: the bottom backlight off,
# so it's turned on again here).
D="$(cd "$(dirname "$0")" && pwd)"
. "$D/names.sh"

if [ -f /run/banana/panel-off ]; then
	# (its first line: in BananaOS 0.8.1 a second one names the panel's connector)
	read -r BL < /run/banana/panel-off
	rm -f /run/banana/panel-off
	case "$BL" in /sys/class/backlight/*) [ -w "$BL/bl_power" ] && echo 0 > "$BL/bl_power" ;; esac
fi

STATE="${XDG_CONFIG_HOME:-/data/home/.config}/$APP_ID"
mkdir -p "$STATE"

# In the background and waited for, so that a TERM to the launcher (BananaOS ending the session) reaches the app.
# launcher.txt keeps what comes before the app's own log.txt can: a missing library, and the exit status.
"$D/bin/$APP_ID" "$@" > "$STATE/launcher.txt" 2>&1 &
PID=$!
trap 'kill -TERM $PID 2>/dev/null' TERM INT HUP
wait $PID
RC=$?
while kill -0 $PID 2>/dev/null; do wait $PID; RC=$?; done
# 128 + the signal: 137 a SIGKILL, 139 a segfault, 134 an abort
echo "launcher: $APP_ID ended with $RC" >> "$STATE/launcher.txt"
# 75: "Restart now" with an update waiting. From the top, which puts it in place
[ $RC = 75 ] && exec bash "$D/launch.sh" "$@"
exit $RC
