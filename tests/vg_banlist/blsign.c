/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * blsign.c - TEST-ONLY "VGBANLIST 1" signer for the live ban-list check
 * (scripts/testserver/banlist-live-check.sh). It signs with the same
 * throw-away TEST keys as test_vg_banlist.c (root seed 0x11, banlist
 * key seed 0x33), which only a qagame built with
 * -DVG_BANLIST_TEST_ROOT=ON trusts, and only when the server is started
 * with +set vg_banlist_testroot <hex> (the hex "blsign rootpub" prints).
 * It is never built into the mod and holds no production key.
 *
 *   blsign rootpub                              print the TEST root key
 *   blsign <serial> <expiresIn> <out> [guid...] write a signed list
 *
 * <expiresIn> is seconds from now (0 = already expired). The cl_guid
 * strings are hashed like the website does (VG_GuidSha256Hex). The list
 * is written to <out>.tmp and renamed over <out>, like the fetchers do.
 * BLSIGN_BADSIG=1 signs the list body with an UNTRUSTED key (seed 0x22):
 * correctly shaped, so a fetcher's shape check passes, but the mod must
 * refuse it (VG_BL_E_SIG) - the case the last-good copy exists for.
 *
 * C99 (Monocypher is C99); build: see banlist-live-check.sh.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "vg_banlist.h"
#include "vg_ed25519.h"
#include "vg_hash.h"

static void kp(unsigned char fill, unsigned char sk[64], unsigned char pk[32])
{
	unsigned char seed[32];
	memset(seed, fill, 32);
	crypto_ed25519_key_pair(sk, pk, seed);
}

/* Entry lines are sorted by their hash prefix (the contract). */
static int cmp(const void *a, const void *b)
{
	return memcmp(*(char *const *)a, *(char *const *)b, 64);
}

int main(int argc, char **argv)
{
	unsigned char rsk[64], rpk[32], bsk[64], bpk[32], cert[64], sig[64];
	char keyId[17], pkB64[45], certB64[89], sigB64[89], msg[160], tmp[1024];
	static char buf[1 << 16];
	char *lines[64];
	unsigned long now = (unsigned long)time(NULL), notAfter, expires;
	size_t ml, n;
	int i, cnt;
	FILE *f;

	kp(0x11, rsk, rpk);   /* TEST root (trusted via vg_banlist_testroot) */
	kp(0x33, bsk, bpk);   /* TEST banlist key, certified by the root     */
	if (argc == 2 && !strcmp(argv[1], "rootpub"))
	{
		for (i = 0; i < 32; i++) printf("%02x", rpk[i]);
		printf("\n");
		return 0;
	}
	if (argc < 4 || argc - 4 > 64)
	{
		fprintf(stderr, "usage: blsign rootpub | blsign <serial> <expiresIn> <out> [guid...]\n");
		return 2;
	}
	expires  = now + strtoul(argv[2], NULL, 10);
	notAfter = now + 365UL * 86400UL;
	VG_Bl_KeyId(bpk, keyId);
	VG_Bl_B64Encode(bpk, 32, pkB64);
	ml = VG_Bl_CertMessage(keyId, pkB64, notAfter, msg, sizeof(msg));
	crypto_ed25519_sign(cert, rsk, (const unsigned char *)msg, ml);
	VG_Bl_B64Encode(cert, 64, certB64);
	cnt = argc - 4;
	for (i = 0; i < cnt; i++)
	{
		char hex[65];
		VG_GuidSha256Hex(argv[4 + i], hex);
		lines[i] = malloc(128);
		sprintf(lines[i], "%s WG-0000-000%d G 0\n", hex, i + 1);
	}
	qsort(lines, cnt, sizeof(char *), cmp);
	sprintf(buf, "VGBANLIST 1\nserial %s\nissued %lu\nexpires %lu\nkeyid %s\nkeypub %s\n"
	        "keynotafter %lu\nkeycert %s\ncount %d\n", argv[1], now - 5, expires, keyId, pkB64,
	        notAfter, certB64, cnt);
	for (i = 0; i < cnt; i++) strcat(buf, lines[i]);
	n = strlen(buf);
	if (getenv("BLSIGN_BADSIG"))
	{
		/* Sign with a key that is NOT the certified banlist key. */
		unsigned char xsk[64], xpk[32];

		kp(0x22, xsk, xpk);
		crypto_ed25519_sign(sig, xsk, (const unsigned char *)buf, n);
	}
	else
	{
		crypto_ed25519_sign(sig, bsk, (const unsigned char *)buf, n);
	}
	VG_Bl_B64Encode(sig, 64, sigB64);
	sprintf(buf + n, "sig %s\n", sigB64);
	sprintf(tmp, "%s.tmp", argv[3]);
	f = fopen(tmp, "wb");
	if (!f) { perror(tmp); return 1; }
	fwrite(buf, 1, strlen(buf), f);
	fclose(f);
	if (rename(tmp, argv[3]) != 0) { perror("rename"); return 1; }
	printf("wrote %s serial %s with %d entries\n", argv[3], argv[1], cnt);
	return 0;
}
