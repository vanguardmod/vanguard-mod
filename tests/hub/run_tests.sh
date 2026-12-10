#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit tests of the server hub main menu's SDK-free core
# (src/ui/ui_vg_hub_core.c, design in docs/MAIN_MENU.md): update badge
# version compare, getstatus parsing, the address check that guards the
# console command line, the news file format, the ping queue slot
# detection and the map-name check / picture names of the shared map
# preview (vg_HubMapNameOk, vg_HubMapShotCandidate: no path traversal
# from a server's map name); the downloaded-pk3 levelshot reader
# (ui_vg_zipshot.c, crafted and broken zips, ASan/UBSan when available); the server browser's core (src/ui/ui_vg_browser_core.c,
# tests/hub/test_vg_browser.c). Plus: the shipped server list and textures are what the
# generators / parser expect.
#
# Built as C90 with -pedantic -Werror like tests/admin, because the ui
# module compiles the core as C90. Needs only cc and python3. CI runs it
# in the build-linux job.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/ui" -c \
	"${ROOT}/src/ui/ui_vg_hub_core.c" -o "${WORK}/core.o"
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/ui" -c \
	"${ROOT}/tests/hub/test_vg_hub.c" -o "${WORK}/test.o"
"${CC}" "${WORK}/test.o" "${WORK}/core.o" -o "${WORK}/test_vg_hub"
if "${WORK}/test_vg_hub" > "${WORK}/out.txt"; then
	tail -n 1 "${WORK}/out.txt"
else
	grep -v '^ok' "${WORK}/out.txt"
	exit 1
fi

# Server browser core (menu redesign stage 2, src/ui/ui_vg_browser_core.c):
# MOD column, ping bars, IPv6/ports, CONNECT TO IP line, player names.
# It uses vg_HubAddressOk, so the hub core is linked in.
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/ui" -c \
	"${ROOT}/src/ui/ui_vg_browser_core.c" -o "${WORK}/brcore.o"
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/ui" -c \
	"${ROOT}/tests/hub/test_vg_browser.c" -o "${WORK}/brtest.o"
"${CC}" "${WORK}/brtest.o" "${WORK}/brcore.o" "${WORK}/core.o" -o "${WORK}/test_vg_browser"
if "${WORK}/test_vg_browser" > "${WORK}/brout.txt"; then
	tail -n 1 "${WORK}/brout.txt"
else
	grep -v '^ok' "${WORK}/brout.txt"
	exit 1
fi

# The hub textures are generated: the committed .tga files must match
# assets-source/hub/gen_hub_textures.py.
# Downloaded-pk3 levelshot reader (src/ui/ui_vg_zipshot.c). The core is
# built strict C90 like the other hub cores; the test itself and the
# engine tree's puff.c (raw inflate, needs q_shared.h) are built gnu99.
# Fixture zips come from Python's zipfile so the deflate data is real;
# test_vg_zipshot.c then breaks them on purpose. With ASan + UBSan (if
# the compiler has them) a read outside a buffer fails the run.
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/ui" -fsyntax-only \
	"${ROOT}/src/ui/ui_vg_zipshot.c"
SAN=""
if echo 'int main(void){return 0;}' | "${CC}" -x c -fsanitize=address,undefined -o "${WORK}/san" - 2>/dev/null; then
	SAN="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
fi
mkdir -p "${WORK}/zip"
python3 - "${WORK}/zip" <<'PY'
import os, random, struct, sys, zipfile
d = sys.argv[1]
rnd = random.Random(7)
# not a real JPEG, only its magic + compressible bytes: the reader never
# decodes pictures (the renderer does), it checks the magic only
jpg = b"\xff\xd8\xff\xe0" + bytes(rnd.choice(b"abcdefgh") for _ in range(6000))
tga = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, 4, 4, 24, 0) + bytes(range(48))
open(os.path.join(d, "shot.jpg"), "wb").write(jpg)
def mk(name, entries, comment=b""):
    with zipfile.ZipFile(os.path.join(d, name), "w") as z:
        for n, data, method in entries:
            z.writestr(zipfile.ZipInfo(n), data, compress_type=method)
        z.comment = comment
D, S = zipfile.ZIP_DEFLATED, zipfile.ZIP_STORED
mk("good.zip", [("levelshots/testmap.jpg", jpg, D), ("levelshots/testmap_cc.tga", tga, S),
                ("maps/testmap.bsp", b"IBSP" + bytes(200), D)])
mk("cc_only.zip", [("maps/testmap.bsp", b"IBSP", S), ("LEVELSHOTS/TestMap_CC.tga", tga, S)])
mk("evil.zip", [(n, jpg, D) for n in (
    "levelshots/../testmap.jpg", "../levelshots/testmap.jpg", "/levelshots/testmap.jpg",
    "levelshots\\testmap.jpg", "x/levelshots/testmap.jpg", "levelshots/testmap.jpg.exe",
    "levelshots/testmap.pk3", "levelshots/testmap")])
mk("comment.zip", [("levelshots/testmap.jpg", jpg, D)], comment=b"c" * 60000)
open(os.path.join(d, "notzip.bin"), "wb").write(bytes(rnd.randrange(256) for _ in range(5000)))
PY
# shellcheck disable=SC2086
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror ${SAN} -I"${ROOT}/src/ui" -c \
	"${ROOT}/src/ui/ui_vg_zipshot.c" -o "${WORK}/zip_core.o"
# shellcheck disable=SC2086
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror ${SAN} -I"${ROOT}/src/ui" -c \
	"${ROOT}/src/ui/ui_vg_hub_core.c" -o "${WORK}/zip_hubcore.o"
# shellcheck disable=SC2086
"${CC}" -std=gnu99 -w ${SAN} -I"${ROOT}/src/qcommon" -c "${ROOT}/src/qcommon/puff.c" -o "${WORK}/puff.o"
# shellcheck disable=SC2086
"${CC}" -std=gnu99 -Wall -Wextra -Wno-unused-parameter ${SAN} -I"${ROOT}/src/ui" -I"${ROOT}/src/qcommon" -c \
	"${ROOT}/tests/hub/test_vg_zipshot.c" -o "${WORK}/zip_test.o"
# shellcheck disable=SC2086
"${CC}" ${SAN} "${WORK}/zip_test.o" "${WORK}/zip_core.o" "${WORK}/zip_hubcore.o" "${WORK}/puff.o" -o "${WORK}/test_vg_zipshot"
if "${WORK}/test_vg_zipshot" "${WORK}/zip" > "${WORK}/zipout.txt" 2>&1; then
	tail -n 1 "${WORK}/zipout.txt"
else
	grep -v '^ok' "${WORK}/zipout.txt"
	exit 1
fi

python3 "${ROOT}/assets-source/hub/gen_hub_textures.py" --check
echo "hub textures: up to date"

# The shipped official server list: every block has the keys the ui
# reads, at most three blocks, and every address passes the same
# character rule as vg_HubAddressOk (or is "" = coming soon).
python3 - "${ROOT}/etmain/ui/vg_official_servers.txt" <<'PY'
import re, sys
text = open(sys.argv[1], encoding="utf-8").read()
text = re.sub(r"//[^\n]*", "", text)
blocks = re.findall(r"server\s*\{(.*?)\}", text, re.S)
assert 1 <= len(blocks) <= 3, "1..3 server blocks expected, got %d" % len(blocks)
for b in blocks:
    for key in ("tag", "color", "address", "title", "desc", "soon"):
        assert re.search(r"\b%s\b" % key, b), "key %s missing in %r" % (key, b)
    addr = re.search(r'address\s+"([^"]*)"', b).group(1)
    assert addr == "" or re.fullmatch(r"[A-Za-z0-9.:\-_\[\]]{1,127}", addr), "bad address %r" % addr
    assert re.search(r'desc\s+_\("', b), "desc must be marked _() for the i18n extractor"
print("official server list: %d entries ok" % len(blocks))
PY
