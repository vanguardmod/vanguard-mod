/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* fuzz_vg_download.c - for libFuzzer, by hand:
 *   clang -g -fsanitize=fuzzer,address,undefined -Isrc/game \
 *     tests/download/fuzz_vg_download.c src/game/g_vg_download_core.c -o fuzz && ./fuzz -max_len=2048 */

#include "g_vg_download_core.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	static vg_dlKeep_t k;
	vg_dlReq_t         q;
	int                from, end, port;
	char               host[64], *s;

	if (size > VG_DL_REQ)
	{
		return 0;
	}
	if (vg_DL_Parse((const char *)data, (int)size, &q) == 200)
	{
		if (!q.root && !vg_DL_NameOk(q.name))
		{
			abort();
		}
		if (vg_DL_Range(&q, 1000, &from, &end) != 416 && (from < 0 || end > 1000 || from >= end))
		{
			abort();
		}
	}
	s = malloc(size + 1);
	memcpy(s, data, size);
	s[size] = 0;
	if (vg_DL_KeepRead(s, &k) && (k.files < 0 || k.files > VG_DL_KEEP_FILES || k.conns < 0 || k.conns > VG_DL_KEEP_CONNS))
	{
		abort();
	}
	vg_DL_Address(s, host, sizeof(host), &port);
	free(s);
	return 0;
}
