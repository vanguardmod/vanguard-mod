#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# banlist-live-check.sh — live end-to-end check of the signed global ban
# list on a real dedicated server with one real client: the 60 s on-disk
# re-check, the adoption rule and the last-good copy (banlist.good).
#
# WHY A LIVE CHECK: tests/vg_banlist covers every decision SDK-free, but
# only a running server shows that the game glue really re-checks the
# file every minute, drops an already connected player with the normal
# ban message, refuses him at connect, and keeps the bans across a map
# restart when only a bad file is on disk.
#
# NEEDS a qagame built with -DVG_BANLIST_TEST_ROOT=ON (never a release
# build) and the mod pk3 (BUILD_MOD_PK3=ON) in $VG_BL_BUILD/vanguard,
# the engine binaries in $VG_ENGINE_DIR, the WET assets in
# $VG_BL_ETMAIN, cc, python3 and an Xvfb binary. Lists are signed with
# the throw-away TEST keys of tests/vg_banlist/blsign.c - never a
# production key.
#
# ISOLATION: own Xvfb display, own UDP port, own base/home paths under
# $VG_BL_RUN; it kills ONLY the PIDs it started (never by process name,
# other rigs may run the same binaries). The shared ET rig has one owner
# at a time - take it before running this.
#
# Steps (each prints PASS/FAIL, exit 0 only when all pass):
#   1. list 100 (client not on it) loads at map start; client connects
#   2. list 101 with the client's GUID lands on disk while the match is
#      PLAYING (no warmup restart can hide the re-check): client dropped
#      within 65 s by the re-check, with the normal ban message
#   3. reconnect refused at connect
#   4. garbage / older serial / expired newer file / deleted file: the
#      ban stays (status still 101, client still refused)
#   5. list 104 without the GUID lifts the ban; client joins again
#   6. list 105 with the GUID, then a correctly shaped but badly signed
#      106 without it, then map_restart: the last-good copy (105) keeps
#      the ban; client refused
#
# Usage: scripts/testserver/banlist-live-check.sh   (env overrides below)

# ok() always returns 0, so every "check && ok ... || bad ..." line is a
# real if/else; the SC2015 note does not apply here.
# shellcheck disable=SC2015
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/testserver/rig-env.sh
. "$SCRIPT_DIR/rig-env.sh"

VG_BL_BUILD="${VG_BL_BUILD:-${VG_REPO}/build}"          # dir with vanguard/qagame + pk3
VG_BL_ETMAIN="${VG_BL_ETMAIN:-${VG_REPO}/etmain}"       # WET assets (pak0-2)
VG_BL_XVFB="${VG_BL_XVFB:-Xvfb}"                       # Xvfb binary
VG_BL_DISPLAY="${VG_BL_DISPLAY:-:31}"
VG_BL_PORT="${VG_BL_PORT:-27996}"
VG_BL_RCON="${VG_BL_RCON:-blcheck}"
VG_BL_RUN="${VG_BL_RUN:-${VG_RIG_DIR}/banlist-run}"     # scratch; recreated each run

R="$VG_BL_RUN"
SB="$R/srvbase"; CB="$R/clibase"; SH="$R/srvhome"; CH="$R/clihome"
LIST="$SH/vanguard/vanguardmod/banlist.txt"
GLOG="$SH/vanguard/games.log"
SLOG="$R/server.log"; CLOG="$R/client.log"
BLSIGN="$R/blsign"
PIDS=()
PASS=0; FAIL=0

ok()  { PASS=$((PASS + 1)); echo "PASS: $*"; }
bad() { FAIL=$((FAIL + 1)); echo "FAIL: $*"; }

# rcon against THIS server (rcon.py reads port and password from env).
rcon() { VG_PORT="$VG_BL_PORT" VG_RCON_PASSWORD="$VG_BL_RCON" python3 "$SCRIPT_DIR/rcon.py" "$@"; }

# Kill exactly the processes this run started, then drop the X lock of
# our own display if its owner is gone (a SIGKILLed Xvfb leaves it).
cleanup() {
	local p lock
	for p in "${PIDS[@]}"; do kill -9 "$p" 2>/dev/null || true; done
	lock="/tmp/.X${VG_BL_DISPLAY#:}-lock"
	if [ -f "$lock" ] && ! kill -0 "$(tr -d ' ' <"$lock")" 2>/dev/null; then
		rm -f "$lock" "/tmp/.X11-unix/X${VG_BL_DISPLAY#:}"
	fi
}
trap cleanup EXIT

# wait_log <file> <fixed string> <seconds>: 0 once the string is there.
wait_log() {
	local i
	for ((i = 0; i < $3 * 2; i++)); do
		grep -qF -- "$2" "$1" 2>/dev/null && return 0
		sleep 0.5
	done
	return 1
}

# wait_more <file> <fixed string> <count before> <seconds>: 0 once the
# string occurs more often than <count before> (for repeated lines).
wait_more() {
	local i
	for ((i = 0; i < $4 * 2; i++)); do
		[ "$(grep -cF -- "$2" "$1" 2>/dev/null)" -gt "$3" ] && return 0
		sleep 0.5
	done
	return 1
}

# Is the client on the server? (rcon status lists its name)
on_server() { rcon status 2>/dev/null | grep -q BLTester; }
wait_on_server() {
	local i
	for ((i = 0; i < $1; i++)); do on_server && return 0; sleep 1; done
	return 1
}

start_client() {
	DISPLAY="$VG_BL_DISPLAY" setsid "$VG_ENGINE_DIR/etl.x86_64" +set fs_basepath "$CB" \
		+set fs_homepath "$CH" +set fs_game vanguard +set r_mode -1 +set r_customwidth 800 \
		+set r_customheight 600 +set r_fullscreen 0 +set s_initsound 0 +set com_introplayed 1 \
		+set cl_autoupdate 0 +set in_nograb 1 +set name BLTester \
		+connect "127.0.0.1:$VG_BL_PORT" >>"$CLOG" 2>&1 &
	CPID=$!
	PIDS+=("$CPID")
}
stop_client() { kill -9 "$CPID" 2>/dev/null; wait "$CPID" 2>/dev/null; }

# ---- setup ---------------------------------------------------------------
for f in "$VG_BL_BUILD/vanguard/qagame.mp.x86_64.so" "$VG_ENGINE_DIR/etlded.x86_64" \
	"$VG_ENGINE_DIR/etl.x86_64" "$VG_BL_ETMAIN/pak0.pk3"; do
	[ -e "$f" ] || { echo "error: $f missing (see the header)" >&2; exit 2; }
done
rm -rf "$R"
mkdir -p "$SB" "$CB" "$SH/vanguard/vanguardmod" "$CH/vanguard"
ln -s "$VG_BL_ETMAIN" "$SB/etmain"; ln -s "$VG_BL_ETMAIN" "$CB/etmain"
ln -s "$VG_BL_BUILD/vanguard" "$SB/vanguard"
cp "$VG_BL_BUILD"/vanguard/vanguard_*.pk3 "$CH/vanguard/"   # client = server pk3 (sv_pure 0)
cc -std=c99 -O2 -I"$VG_REPO/src/game" -I"$VG_REPO/vendor/monocypher" \
	"$VG_REPO/tests/vg_banlist/blsign.c" "$VG_REPO/src/game/vg_banlist.c" \
	"$VG_REPO/src/game/vg_hash.c" "$VG_REPO/vendor/monocypher/monocypher.c" \
	"$VG_REPO/vendor/monocypher/optional/monocypher-ed25519.c" -o "$BLSIGN" || exit 2
ROOTHEX="$("$BLSIGN" rootpub)"

"$BLSIGN" 100 3600 "$LIST" SOMEONE-ELSE >/dev/null
"$VG_BL_XVFB" "$VG_BL_DISPLAY" -screen 0 800x600x24 +extension GLX >"$R/xvfb.log" 2>&1 &
PIDS+=($!)
sleep 2
# timelimit 0: no intermission (map change) in the middle of the run.
setsid "$VG_ENGINE_DIR/etlded.x86_64" +set fs_basepath "$SB" +set fs_homepath "$SH" \
	+set fs_game vanguard +set net_port "$VG_BL_PORT" +set dedicated 1 +set sv_pure 0 \
	+set omnibot_enable 0 +set rconpassword "$VG_BL_RCON" +set vg_banlist_testroot "$ROOTHEX" \
	+set g_logsync 1 +set g_log games.log +set timelimit 0 +map oasis >"$SLOG" 2>&1 &
PIDS+=($!)

# ---- 1. map start, client not listed --------------------------------------
wait_log "$GLOG" "global ban list serial 100 loaded" 60 && ok "serial 100 loaded at map start" \
	|| bad "serial 100 not loaded"
start_client
wait_on_server 120 && ok "client connected (not on list 100)" || bad "client did not connect"
GUID="$(rcon dumpuser BLTester | awk '$1=="cl_guid"{print $2}')"
echo "client cl_guid=$GUID"
[ -n "$GUID" ] && ok "got cl_guid" || bad "no cl_guid"

# Wait for the match to be PLAYING (gamestate 0; rcon prints
# `"gamestate" is: "0^7"`): the warmup's map_restart would otherwise
# reload the list through the map-start path and hide the re-check.
for ((i = 0; i < 120; i++)); do
	rcon gamestate | grep -qE 'is: ?"0' && break
	sleep 1
done
rcon gamestate | grep -qE 'is: ?"0' && ok "match is playing" || bad "match not playing"
sleep 3
INITS="$(grep -c "InitGame:" "$GLOG")"

# ---- 2. new ban while connected: the 60 s re-check drops him --------------
t0=$(date +%s)
"$BLSIGN" 101 3600 "$LIST" SOMEONE-ELSE "$GUID" >/dev/null
if wait_log "$GLOG" "removed 1 listed player(s)" 75; then
	dt=$(($(date +%s) - t0))
	[ "$dt" -le 65 ] && ok "client dropped ${dt}s after the file changed (<= 65)" \
		|| bad "drop took ${dt}s"
else
	bad "client not dropped within 75 s"
fi
grep -q "file changed on disk - verifying" "$GLOG" && ok "loaded by the on-disk re-check" \
	|| bad "re-check line missing"
[ "$(grep -c "InitGame:" "$GLOG")" = "$INITS" ] && ok "no map restart in between" \
	|| bad "a map restart happened (step not conclusive)"
wait_log "$CLOG" "Banned from all VanguardMod servers" 10 && ok "client saw the normal ban message" \
	|| bad "no ban message on client"
stop_client

# ---- 3. reconnect refused ------------------------------------------------
: >"$CLOG"; start_client
wait_log "$CLOG" "Banned from all VanguardMod servers" 60 && ok "reconnect refused" \
	|| bad "reconnect not refused"
stop_client

# ---- 4. bad files keep the ban -------------------------------------------
printf '<html>502</html>\n' >"$LIST.tmp" && mv -f "$LIST.tmp" "$LIST"
wait_log "$GLOG" "file on disk ignored" 75 && ok "garbage ignored" || bad "garbage not reported"
"$BLSIGN" 100 3600 "$LIST" SOMEONE-ELSE >/dev/null
wait_log "$GLOG" "(rollback) - ignored" 75 && ok "older serial refused" || bad "rollback not reported"
"$BLSIGN" 103 0 "$LIST" SOMEONE-ELSE >/dev/null
wait_log "$GLOG" "keeping the enforced serial 101" 75 && ok "expired newer file kept 101" \
	|| bad "stale not reported"
rm -f "$LIST"
wait_log "$GLOG" "is gone - still enforcing serial 101" 75 && ok "deleted file keeps 101" \
	|| bad "gone not reported"
rcon vg_banlist_status | grep -q "serial 101" && ok "status still serial 101" || bad "status lost 101"
: >"$CLOG"; start_client
wait_log "$CLOG" "Banned from all VanguardMod servers" 60 && ok "still refused after bad files" \
	|| bad "unbanned by a bad file"
stop_client

# ---- 5. lift ---------------------------------------------------------------
"$BLSIGN" 104 3600 "$LIST" SOMEONE-ELSE >/dev/null
wait_log "$GLOG" "global ban list serial 104 loaded" 75 && ok "serial 104 loaded live" \
	|| bad "104 not loaded"
: >"$CLOG"; start_client
wait_on_server 120 && ok "client joins again after the lift" || bad "client still refused"

# ---- 6. bad-signature file + map restart: the last-good copy keeps the ban
"$BLSIGN" 105 3600 "$LIST" SOMEONE-ELSE "$GUID" >/dev/null
wait_log "$GLOG" "global ban list serial 105 loaded" 75 && ok "serial 105 (ban again) loaded" \
	|| bad "105 not loaded"
stop_client
IGN="$(grep -c "file on disk ignored" "$GLOG")"
BLSIGN_BADSIG=1 "$BLSIGN" 106 3600 "$LIST" SOMEONE-ELSE >/dev/null
wait_more "$GLOG" "file on disk ignored" "$IGN" 75 && ok "bad-signature 106 ignored live" \
	|| bad "bad signature not reported"
rcon map_restart >/dev/null
wait_log "$GLOG" "using the last good copy" 60 && ok "map restart fell back to the last-good copy" \
	|| bad "no last-good fallback after map restart"
rcon vg_banlist_status | grep -q "serial 105" && ok "status serial 105 after the restart" \
	|| bad "status not 105 after the restart"
: >"$CLOG"; start_client
wait_log "$CLOG" "Banned from all VanguardMod servers" 60 && ok "still refused after the restart" \
	|| bad "unbanned by a bad file across a map restart"
stop_client

grep -n "VanguardMod.*ban list" "$GLOG" | tail -25
grep -qE "Segmentation|SIGSEGV|ERROR:" "$SLOG" && bad "crash or error in the server log" \
	|| ok "no crash/error in the server log"
echo "== $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
