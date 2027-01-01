#!/bin/bash
# The app's start: the Store's tile on the Apps shelf runs it, and so does the script beside this folder on the Ports shelf.
# An update the app has downloaded and checked (src/update.cpp) waits in .update; the new version's own put.sh puts it in
# place here, while nothing of the app is open. This file stays this small and as it is from one version to the next, so
# that no power cut can catch it half written. (Braces: the shell has read all of it before anything is replaced.)
{
	D="$(cd "$(dirname "$0")" && pwd)"
	N="$(head -n 1 "$D/.update/ready" 2>/dev/null)" P=
	[ -z "$N" ] || for P in "$D"/.update/*/put.sh; do [ -f "$P" ] && bash "$P" "$D"; break; done
	exec bash "$D/run.sh" "$@"
}
