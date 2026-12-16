/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_wg_banlist.c — unit test of the signed global VanguardMod ban
 * list core (src/game/vg_banlist.c) against the
 * "VGBANLIST 1" contract in vg_banlist.h.
 *
 * Keys: a TEST root and a TEST banlist key derived from fixed seeds
 * below. They exist only in this file — the production root key in
 * vg_banlist_keys.h is never used or needed here, and these test keys are
 * never trusted by the game (VG_Bl_Parse gets the root list from its
 * caller). Ed25519 is deterministic, so every list built here is
 * byte-for-byte reproducible.
 *
 * Covered: RFC 8032 test vector 1 (proves Monocypher's Ed25519 is the
 * standard algorithm the website's libsodium also implements); base64,
 * keyid and certificate message; a valid list with lookups (G, T,
 * ended entry, miss, expired list); bad keycert; bad signature; key
 * past keynotafter; keyid mismatch; issued in the future; expired list;
 * serial ordering (the rollback rule); oversized input and count;
 * a long series of malformed files; and the committed fixture
 * tests/vg_banlist/fixture/ (rebuilt here and compared byte for byte,
 * so the fixture and the parser can never drift apart).
 *
 * Also covered (the live re-check, vg_banlist_game.c): the adoption
 * rule VG_Bl_Adopt for every outcome, the on-disk change stamp
 * (VG_BlIo_Stamp / VG_BlIo_StampSame from vg_banlist_io.c), and a
 * file-based scenario that replays what an outside fetcher does to
 * banlist.txt while a server runs (new list, unchanged file, garbage,
 * replayed older serial, expired file, deleted file, lifted ban, a
 * restart with the persisted serial) and the last-good copy
 * banlist.good across map changes (bad signature, expired newer file,
 * missing file, replayed list -> the copy keeps the bans; an expired or
 * tampered copy is never used; the copy is not rewritten needlessly),
 * all through VG_BlIo_Load, the function the game glue calls.
 *
 * C90 with -pedantic -Werror like qagame (run_tests.sh); Monocypher is
 * linked as C99 objects through the C89 declarations of vg_ed25519.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vg_banlist.h"
#include "vg_banlist_io.h"
#include "vg_ed25519.h"
#include "vg_hash.h"

static int s_fail, s_pass;

#define CHECK(cond, what) \
	do { if (cond) { s_pass++; } else { s_fail++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

/* Fixed clock for every test: 2026-12-05 00:00:00 UTC. */
#define NOW 1796428800UL

/* ---- test keys ---------------------------------------------------- */

static unsigned char s_rootSk[64], s_rootPk[32];
static unsigned char s_otherSk[64], s_otherPk[32];
static unsigned char s_blSk[64], s_blPk[32];
static vg_bl_rootkey_t s_root;

static void keyFromSeed(unsigned char fill, unsigned char sk[64], unsigned char pk[32])
{
	unsigned char seed[32];

	memset(seed, fill, sizeof(seed));
	crypto_ed25519_key_pair(sk, pk, seed);
}

static void setupKeys(void)
{
	keyFromSeed(0x11, s_rootSk, s_rootPk);    /* TEST root            */
	keyFromSeed(0x22, s_otherSk, s_otherPk);  /* an untrusted "root"  */
	keyFromSeed(0x33, s_blSk, s_blPk);        /* TEST banlist key     */
	s_root.name = "TEST";
	memcpy(s_root.pub, s_rootPk, 32);
}

/* ---- list builder ------------------------------------------------- */

typedef struct
{
	const char    *serial;
	unsigned long issued, expires, notAfter;
	const unsigned char *certSk;   /* signs the keycert                 */
	const unsigned char *pk;       /* banlist public key in the header  */
	const unsigned char *sigSk;    /* signs the list                    */
	const char    *keyIdOverride;  /* NULL = correct keyid              */
	const char    *countOverride;  /* NULL = number of entry lines      */
	const char    *entries;        /* entry lines, each ending in \n    */
} spec_t;

static char s_buf[1 << 16];

/* Build a list into s_buf; returns its length. */
static size_t build(const spec_t *sp)
{
	char          keyId[17], pkB64[45], certB64[89], sigB64[89], msg[160], cnt[16];
	unsigned char cert[64], sig[64];
	size_t        n, ml;
	int           lines = 0;
	const char    *p;

	VG_Bl_KeyId(sp->pk, keyId);
	if (sp->keyIdOverride)
	{
		strcpy(keyId, sp->keyIdOverride);
	}
	VG_Bl_B64Encode(sp->pk, 32, pkB64);
	ml = VG_Bl_CertMessage(keyId, pkB64, sp->notAfter, msg, sizeof(msg));
	crypto_ed25519_sign(cert, sp->certSk, (const unsigned char *)msg, ml);
	VG_Bl_B64Encode(cert, 64, certB64);
	for (p = sp->entries; *p; p++)
	{
		lines += (*p == '\n');
	}
	sprintf(cnt, "%d", lines);
	sprintf(s_buf, "VGBANLIST 1\nserial %s\nissued %lu\nexpires %lu\nkeyid %s\nkeypub %s\n"
	        "keynotafter %lu\nkeycert %s\ncount %s\n%s", sp->serial, sp->issued, sp->expires, keyId,
	        pkB64, sp->notAfter, certB64, sp->countOverride ? sp->countOverride : cnt, sp->entries);
	n = strlen(s_buf);
	crypto_ed25519_sign(sig, sp->sigSk, (const unsigned char *)s_buf, n);
	VG_Bl_B64Encode(sig, 64, sigB64);
	sprintf(s_buf + n, "sig %s\n", sigB64);
	return strlen(s_buf);
}

/* SHA-256 of a test GUID as hex (what the website lists). */
static void guidHex(const char *guid, char out[65])
{
	VG_GuidSha256Hex(guid, out);
}

/* Compare a digest to its expected lowercase-hex string. */
static int hexeq(const unsigned char *d, int n, const char *hex)
{
	char buf[2 * VG_SHA256_DIGEST + 1];
	int  i;

	for (i = 0; i < n; ++i)
	{
		sprintf(buf + 2 * i, "%02x", d[i]);
	}
	return strcmp(buf, hex) == 0;
}

/* Ported from a removed crypto test so coverage of the
 * retained SHA-256 (vg_hash.c) is not lost: the FIPS 180-4 / NIST CSRC
 * example messages, including the chunked one-million-'a' case that
 * exercises multi-block streaming and length padding. VG_Sha256 backs
 * VG_GuidSha256Hex, the player key used by the ban list and /vg_link. */
static void testSha256Vectors(void)
{
	unsigned char d[VG_SHA256_DIGEST];
	vg_sha256_t   s;
	char          mil[1000];
	int           i, left;

	VG_Sha256("", 0, d);
	CHECK(hexeq(d, 32, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
	      "sha256 empty");
	VG_Sha256("abc", 3, d);
	CHECK(hexeq(d, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
	      "sha256 abc");
	VG_Sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, d);
	CHECK(hexeq(d, 32, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"),
	      "sha256 448-bit message (padding spills into a second block)");

	/* One million 'a', fed in 1000-byte chunks through the streaming API. */
	memset(mil, 'a', sizeof(mil));
	VG_Sha256_Init(&s);
	for (left = 1000000; left > 0; left -= i)
	{
		i = left < (int)sizeof(mil) ? left : (int)sizeof(mil);
		VG_Sha256_Update(&s, mil, (size_t)i);
	}
	VG_Sha256_Final(&s, d);
	CHECK(hexeq(d, 32, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"),
	      "sha256 one million 'a' (chunked)");
}

/* Ported from a removed crypto test: RFC 4231 HMAC-SHA-256
 * vectors. VG_HmacSha256 is a retained general crypto primitive in
 * vg_hash.c; keep it exercised so the shared module stays correct. */
static void testHmacVectors(void)
{
	unsigned char d[VG_SHA256_DIGEST];
	unsigned char key[20];
	unsigned char data[50];

	/* RFC 4231 test case 1. */
	memset(key, 0x0b, 20);
	VG_HmacSha256(key, 20, "Hi There", 8, NULL, 0, NULL, 0, d);
	CHECK(hexeq(d, 32, "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"),
	      "hmac rfc4231 tc1");

	/* RFC 4231 test case 2, fed as three parts to exercise the split API. */
	VG_HmacSha256((const unsigned char *)"Jefe", 4,
	              "what do ya", 10, " want for ", 10, "nothing?", 8, d);
	CHECK(hexeq(d, 32, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"),
	      "hmac rfc4231 tc2 (three parts)");

	/* RFC 4231 test case 3. */
	memset(key, 0xaa, 20);
	memset(data, 0xdd, 50);
	VG_HmacSha256(key, 20, data, 50, NULL, 0, NULL, 0, d);
	CHECK(hexeq(d, 32, "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe"),
	      "hmac rfc4231 tc3");
}

/* Three sorted entries: a permanent G, a T until NOW+1 day, and a G
 * that ended an hour ago. Sorted by hash at run time. */
static char s_entries[1024];
static char s_hA[65], s_hB[65], s_hC[65];

static void setupEntries(void)
{
	char        lines[3][160];
	int         i, j;
	const char  *hs[3];

	guidHex("TESTGUID-ALPHA", s_hA);
	guidHex("TESTGUID-BRAVO", s_hB);
	guidHex("TESTGUID-CHARLIE", s_hC);
	sprintf(lines[0], "%s WG-7K3M-9Q2D G 0\n", s_hA);
	sprintf(lines[1], "%s WG-ABCD-EF12 T %lu\n", s_hB, NOW + 86400UL);
	sprintf(lines[2], "%s WG-0000-0001 G %lu\n", s_hC, NOW - 3600UL);
	hs[0] = lines[0];
	hs[1] = lines[1];
	hs[2] = lines[2];
	/* Tiny sort of three lines by their hash prefix. */
	for (i = 0; i < 3; i++)
	{
		for (j = i + 1; j < 3; j++)
		{
			if (memcmp(hs[i], hs[j], 64) > 0)
			{
				const char *t = hs[i];

				hs[i] = hs[j];
				hs[j] = t;
			}
		}
	}
	sprintf(s_entries, "%s%s%s", hs[0], hs[1], hs[2]);
}

static spec_t validSpec(void)
{
	spec_t sp;

	sp.serial        = "42";
	sp.issued        = NOW - 60;
	sp.expires       = NOW + 7UL * 86400UL;
	sp.notAfter      = NOW + 365UL * 86400UL;
	sp.certSk        = s_rootSk;
	sp.pk            = s_blPk;
	sp.sigSk         = s_blSk;
	sp.keyIdOverride = NULL;
	sp.countOverride = NULL;
	sp.entries       = s_entries;
	return sp;
}

static int parse(const char *buf, size_t len, unsigned long now, vg_bl_list_t *l, char *err)
{
	return VG_Bl_Parse(buf, len, &s_root, 1, now, l, err, 160);
}

/* Parse a modified copy of the valid list: replace the first occurrence
 * of from by to (no re-signing unless resign). */
static int parseEdited(const char *from, const char *to, int resign)
{
	spec_t       sp = validSpec();
	size_t       n  = build(&sp);
	char         *copy, *hit, err[160];
	vg_bl_list_t l;
	int          rc;

	(void)n;
	copy = (char *)malloc(sizeof(s_buf) + 64);
	hit  = strstr(s_buf, from);
	if (!copy || !hit)
	{
		printf("test bug: '%s' not found\n", from);
		exit(2);
	}
	memcpy(copy, s_buf, (size_t)(hit - s_buf));
	strcpy(copy + (hit - s_buf), to);
	strcat(copy, hit + strlen(from));
	if (resign)
	{
		/* Re-sign the edited body so only the FORMAT check can fail. */
		char          *sigLine = strstr(copy, "sig ");
		unsigned char sig[64];
		char          b64[89];

		*sigLine = '\0';
		crypto_ed25519_sign(sig, s_blSk, (const unsigned char *)copy, strlen(copy));
		VG_Bl_B64Encode(sig, 64, b64);
		sprintf(sigLine, "sig %s\n", b64);
	}
	VG_Bl_Init(&l);
	rc = parse(copy, strlen(copy), NOW, &l, err);
	VG_Bl_Free(&l);
	free(copy);
	return rc;
}

/* ---- tests -------------------------------------------------------- */

static void testRfc8032(void)
{
	/* RFC 8032, 7.1, TEST 1 (empty message). */
	static const char *pkHex  = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
	static const char *sigHex = "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555"
	                            "fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b";
	static const char *seedHex = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
	unsigned char     pk[32], sig[64], seed[32], sk[64], pk2[32], sig2[64];

	VG_HexDecode(pkHex, 64, pk, 32);
	VG_HexDecode(sigHex, 128, sig, 64);
	VG_HexDecode(seedHex, 64, seed, 32);
	CHECK(crypto_ed25519_check(sig, pk, (const unsigned char *)"", 0) == 0, "RFC 8032 vector verifies");
	sig[0] ^= 1;
	CHECK(crypto_ed25519_check(sig, pk, (const unsigned char *)"", 0) != 0, "RFC 8032 flipped sig fails");
	crypto_ed25519_key_pair(sk, pk2, seed);
	CHECK(memcmp(pk, pk2, 32) == 0, "RFC 8032 seed -> public key");
	crypto_ed25519_sign(sig2, sk, (const unsigned char *)"", 0);
	sig[0] ^= 1;
	CHECK(memcmp(sig, sig2, 64) == 0, "RFC 8032 deterministic signature");
}

static void testHelpers(void)
{
	unsigned char b[64], pk[32];
	char          out[100], msg[160];
	size_t        n;

	VG_Bl_B64Encode((const unsigned char *)"foob", 4, out);
	CHECK(strcmp(out, "Zm9vYg==") == 0, "base64 encode");
	CHECK(VG_Bl_B64Decode("Zm9vYg==", 8, b, 4) == 0 && memcmp(b, "foob", 4) == 0, "base64 decode");
	CHECK(VG_Bl_B64Decode("Zm9vYh==", 8, b, 4) != 0, "base64 non-canonical bits refused");
	CHECK(VG_Bl_B64Decode("Zm9vYg=", 7, b, 4) != 0, "base64 wrong length refused");
	CHECK(VG_Bl_B64Decode("Zm9v Yg=", 8, b, 4) != 0, "base64 blank refused");
	CHECK(VG_Bl_B64Decode("Zm9vYgA=", 8, b, 4) != 0, "base64 padding count enforced");

	/* keyid = first 8 bytes of SHA-256(pub). SHA-256 of 32 zero bytes
	 * is 66687aadf862bd776c8fc18b8e9f8e20... */
	memset(pk, 0, sizeof(pk));
	VG_Bl_KeyId(pk, out);
	CHECK(strcmp(out, "66687aadf862bd77") == 0, "keyid of zero key");

	n = VG_Bl_CertMessage("0123456789abcdef", "KEY=", 1700000000UL, msg, sizeof(msg));
	CHECK(n > 0 && strcmp(msg, "VGBLKEY1|0123456789abcdef|KEY=|1700000000") == 0, "cert message");

	CHECK(VG_Bl_ValidSerial("0") && VG_Bl_ValidSerial("18446744073709551615"), "serial valid");
	CHECK(!VG_Bl_ValidSerial("18446744073709551616") && !VG_Bl_ValidSerial("01")
	      && !VG_Bl_ValidSerial("") && !VG_Bl_ValidSerial("1a"), "serial invalid");
	/* The rollback rule of the caller: new > last accepted. */
	CHECK(VG_Bl_SerialCmp("10", "9") > 0, "serial 10 > 9 (numeric, not text)");
	CHECK(VG_Bl_SerialCmp("41", "42") < 0, "serial 41 < 42 (rollback)");
	CHECK(VG_Bl_SerialCmp("42", "42") == 0, "serial equal (no change)");
	CHECK(VG_Bl_SerialCmp("1", "") > 0, "any serial > no list");
}

static void testValid(void)
{
	spec_t              sp = validSpec();
	size_t              n  = build(&sp);
	vg_bl_list_t        l;
	char                err[160];
	unsigned char       h[32];
	const vg_bl_entry_t *e;

	VG_Bl_Init(&l);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_OK, "valid list accepted");
	CHECK(strcmp(l.serial, "42") == 0 && l.n == 3, "serial and count");
	CHECK(VG_Bl_Active(&l, NOW), "list active");

	VG_HexDecode(s_hA, 64, h, 32);
	e = VG_Bl_Find(&l, h, NOW);
	CHECK(e && e->tier == 'G' && e->until == 0 && !strcmp(e->banId, "WG-7K3M-9Q2D"), "G hit");
	VG_HexDecode(s_hB, 64, h, 32);
	e = VG_Bl_Find(&l, h, NOW);
	CHECK(e && e->tier == 'T' && !strcmp(e->banId, "WG-ABCD-EF12"), "T hit");
	CHECK(VG_Bl_Find(&l, h, NOW + 86400UL) == NULL, "T entry ends at until");
	VG_HexDecode(s_hC, 64, h, 32);
	CHECK(VG_Bl_Find(&l, h, NOW) == NULL, "ended G entry does not match");
	memset(h, 0x5a, sizeof(h));
	CHECK(VG_Bl_Find(&l, h, NOW) == NULL, "miss");
	VG_HexDecode(s_hA, 64, h, 32);
	CHECK(VG_Bl_Find(&l, h, sp.expires) == NULL, "expired list is not enforced");
	VG_Bl_Free(&l);

	/* An empty list is valid (count 0). */
	sp.entries = "";
	n          = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_OK && l.n == 0, "empty list accepted");
	VG_Bl_Free(&l);
}

static void testCrypto(void)
{
	spec_t       sp;
	size_t       n;
	vg_bl_list_t l;
	char         err[160];

	VG_Bl_Init(&l);

	sp        = validSpec();
	sp.certSk = s_otherSk;   /* keycert by an untrusted root */
	n         = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_KEYCERT, "bad keycert refused");

	sp       = validSpec();
	sp.sigSk = s_otherSk;    /* list signed by a key other than keypub */
	n        = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_SIG, "bad sig refused");

	sp = validSpec();
	n  = build(&sp);
	s_buf[n - 10] = (char)(s_buf[n - 10] == 'A' ? 'B' : 'A');   /* inside the sig */
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_SIG, "tampered sig refused");

	CHECK(parseEdited("WG-7K3M-9Q2D", "WG-7K3M-9Q2E", 0) == VG_BL_E_SIG,
	      "edited entry without re-signing refused");

	sp          = validSpec();
	sp.notAfter = NOW;       /* key no longer valid */
	n           = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_KEYEXPIRED, "key past keynotafter refused");

	sp               = validSpec();
	sp.keyIdOverride = "0000000000000000";   /* certified, but wrong */
	n                = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_KEYID, "keyid mismatch refused");

	sp        = validSpec();
	sp.issued = NOW + 301;
	n         = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_FUTURE, "issued > now + 300 refused");
	sp.issued = NOW + 300;
	n         = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_OK, "issued == now + 300 accepted (skew)");
	VG_Bl_Free(&l);

	sp         = validSpec();
	sp.expires = NOW;
	n          = build(&sp);
	CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_EXPIRED, "expired list refused");
	CHECK(strcmp(l.serial, "42") == 0 && l.n == 0 && l.e == NULL,
	      "expired list keeps its header only");
	CHECK(!VG_Bl_Active(&l, NOW), "expired list inactive");
	VG_Bl_Free(&l);
}

static void testSize(void)
{
	char         *big;
	vg_bl_list_t l;
	char         err[160];

	VG_Bl_Init(&l);
	big = (char *)malloc(VG_BL_MAX_BYTES + 1);
	memset(big, 'A', VG_BL_MAX_BYTES + 1);
	CHECK(parse(big, VG_BL_MAX_BYTES + 1, NOW, &l, err) == VG_BL_E_SIZE, "oversized refused");
	free(big);
	CHECK(parse("", 0, NOW, &l, err) == VG_BL_E_SIZE, "empty refused");
	CHECK(parseEdited("count 3\n", "count 200001\n", 1) == VG_BL_E_FORMAT, "count > 200000 refused");
	CHECK(parseEdited("count 3\n", "count 199999\n", 1) == VG_BL_E_FORMAT,
	      "count larger than the file refused");
}

static void testMalformed(void)
{
	char hdr[80];

	CHECK(parseEdited("VGBANLIST 1\n", "VGBANLIST 2\n", 1) == VG_BL_E_FORMAT, "version 2 refused");
	CHECK(parseEdited("VGBANLIST 1\n", "VGBANLIST 1\r\n", 1) == VG_BL_E_FORMAT, "CR refused");
	CHECK(parseEdited("serial 42\n", "serial 042\n", 1) == VG_BL_E_FORMAT, "leading zero serial");
	CHECK(parseEdited("serial 42\n", "serial  42\n", 1) == VG_BL_E_FORMAT, "double blank");
	CHECK(parseEdited("serial 42\n", "serial 42 \n", 1) == VG_BL_E_FORMAT, "trailing blank");
	CHECK(parseEdited("serial 42\n", "serial 99999999999999999999\n", 1) == VG_BL_E_FORMAT,
	      "serial above uint64");
	CHECK(parseEdited("serial 42\n", "serial 42\nextra 1\n", 1) == VG_BL_E_FORMAT, "unknown key");
	CHECK(parseEdited("serial 42\n", "Serial 42\n", 1) == VG_BL_E_FORMAT, "key case");
	sprintf(hdr, "issued %lu\nexpires %lu\n", NOW - 60, NOW + 7UL * 86400UL);
	{
		char swapped[80];

		sprintf(swapped, "expires %lu\nissued %lu\n", NOW + 7UL * 86400UL, NOW - 60);
		CHECK(parseEdited(hdr, swapped, 1) == VG_BL_E_FORMAT, "field order enforced");
	}
	CHECK(parseEdited("count 3\n", "count 2\n", 1) == VG_BL_E_FORMAT, "count too small");
	CHECK(parseEdited("count 3\n", "count 4\n", 1) == VG_BL_E_FORMAT, "count too large");
	CHECK(parseEdited("WG-7K3M-9Q2D", "WG-7K3M-9Q2O", 1) == VG_BL_E_FORMAT, "ban id with O");
	CHECK(parseEdited("WG-7K3M-9Q2D", "wg-7k3m-9q2d", 1) == VG_BL_E_FORMAT, "ban id case");
	CHECK(parseEdited("WG-7K3M-9Q2D G 0", "WG-7K3M-9Q2D X 0", 1) == VG_BL_E_FORMAT, "unknown tier");
	CHECK(parseEdited("WG-7K3M-9Q2D G 0", "WG-7K3M-9Q2D T 0", 1) == VG_BL_E_FORMAT,
	      "T without end refused");
	CHECK(parseEdited("WG-7K3M-9Q2D G 0", "WG-7K3M-9Q2D G 00", 1) == VG_BL_E_FORMAT,
	      "leading zero until");
	CHECK(parseEdited("WG-7K3M-9Q2D G 0", "WG-7K3M-9Q2D G 0 x", 1) == VG_BL_E_FORMAT,
	      "trailing field");
	{
		/* Upper-case hash. */
		char from[70], to[70];
		int  i;

		sprintf(from, "%.64s ", s_hA);
		strcpy(to, from);
		for (i = 0; i < 64; i++)
		{
			if (to[i] >= 'a' && to[i] <= 'f')
			{
				to[i] = (char)(to[i] - 'a' + 'A');
				break;
			}
		}
		CHECK(parseEdited(from, to, 1) == VG_BL_E_FORMAT, "upper-case hash refused");
	}
	{
		/* Duplicate and unsorted entries: replace the last entry line
		 * by a copy of the first / swap first and last. */
		char        first[200], last[200];
		const char  *p = s_entries, *nl;
		const char  *lastStart;
		char        twoFirst[400];

		nl = strchr(p, '\n');
		memcpy(first, p, (size_t)(nl - p + 1));
		first[nl - p + 1] = '\0';
		lastStart = strrchr(s_entries, '\n');
		while (lastStart > s_entries && lastStart[-1] != '\n')
		{
			lastStart--;
		}
		strcpy(last, lastStart);
		CHECK(parseEdited(last, first, 1) == VG_BL_E_FORMAT, "duplicate entry refused");
		sprintf(twoFirst, "%s%s", last, first);
		CHECK(parseEdited(first, twoFirst, 1) == VG_BL_E_FORMAT, "unsorted entries refused");
	}
	CHECK(parseEdited("keypub ", "keypub  ", 1) == VG_BL_E_FORMAT, "keypub blank");
	CHECK(parseEdited("keycert ", "keycert A", 1) == VG_BL_E_FORMAT, "keycert length");
	{
		/* Missing final LF, and data after the sig line. */
		spec_t       sp = validSpec();
		size_t       n  = build(&sp);
		vg_bl_list_t l;
		char         err[160];

		VG_Bl_Init(&l);
		CHECK(parse(s_buf, n - 1, NOW, &l, err) == VG_BL_E_FORMAT, "missing final LF refused");
		strcpy(s_buf + n, "\n");
		CHECK(parse(s_buf, n + 1, NOW, &l, err) == VG_BL_E_FORMAT, "data after sig refused");
		s_buf[n - 1] = '\0';
		CHECK(parse(s_buf, n, NOW, &l, err) == VG_BL_E_FORMAT, "NUL byte refused");
	}
}


/* ---- live re-check: adoption rule, change stamp, fetcher scenario -- */

/* VG_Bl_Adopt on hand-made list headers (the rule only looks at
 * parseRc, the serials and cur's expiry, never at entries). */
static void testAdopt(void)
{
	vg_bl_list_t cand, cur;

	VG_Bl_Init(&cand);
	VG_Bl_Init(&cur);

	/* Nothing enforced yet (map start / first file). */
	strcpy(cand.serial, "42");
	cand.expires = NOW + 600;
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "", NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: first valid list installed");
	CHECK(VG_Bl_Adopt(VG_BL_E_SIG, &cand, &cur, "", NOW) == VG_BL_ADOPT_INVALID,
	      "adopt: bad signature is invalid");
	CHECK(VG_Bl_Adopt(VG_BL_E_FORMAT, &cand, &cur, "", NOW) == VG_BL_ADOPT_INVALID,
	      "adopt: malformed file is invalid");
	CHECK(VG_Bl_Adopt(VG_BL_E_KEYEXPIRED, &cand, &cur, "", NOW) == VG_BL_ADOPT_INVALID,
	      "adopt: expired banlist key is invalid");
	CHECK(VG_Bl_Adopt(VG_BL_E_EXPIRED, &cand, &cur, "", NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: expired list with nothing active is installed (header only)");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "43", NOW) == VG_BL_ADOPT_ROLLBACK,
	      "adopt: below the persisted serial is a rollback");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "42", NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: equal to the persisted serial is fine");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, NULL, NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: NULL accepted serial = none");

	/* A list is enforced (serial 50, active). */
	strcpy(cur.serial, "50");
	cur.expires = NOW + 3600;
	strcpy(cand.serial, "49");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "", NOW) == VG_BL_ADOPT_ROLLBACK,
	      "adopt: below the serial in memory is a rollback (serial file lost)");
	strcpy(cand.serial, "50");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "50", NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: same list again is installed");
	strcpy(cand.serial, "51");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "50", NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: newer valid list installed");
	CHECK(VG_Bl_Adopt(VG_BL_E_EXPIRED, &cand, &cur, "50", NOW) == VG_BL_ADOPT_STALE,
	      "adopt: expired newer file keeps the active list");
	CHECK(VG_Bl_Adopt(VG_BL_E_EXPIRED, &cand, &cur, "50", NOW + 3600) == VG_BL_ADOPT_INSTALL,
	      "adopt: expired file once the enforced list itself expired");
	strcpy(cand.serial, "100");
	CHECK(VG_Bl_Adopt(VG_BL_OK, &cand, &cur, "99", NOW) == VG_BL_ADOPT_INSTALL,
	      "adopt: serials compare as numbers (100 > 99, 100 > 50)");
}

/* Write bytes to path through the production atomic writer (temp file +
 * rename in the same directory) - exactly what the fetchers do with
 * "write temp + mv". */
static int putFile(const char *dir, const char *path, const char *data, size_t len)
{
	char err[VG_BLIO_ERR_MAX];

	return VG_BlIo_WriteAtomic(dir, path, data, len, err, sizeof(err));
}

/* VG_BlIo_Stamp / VG_BlIo_StampSame on real files in dir. */
static void testStamp(const char *dir)
{
	char            path[600];
	vg_blio_stamp_t a, b;
	FILE            *f;

	sprintf(path, "%s/stamp.txt", dir);
	remove(path);
	VG_BlIo_Stamp(path, &a);
	CHECK(!a.exists && a.size == 0, "stamp: absent file");
	VG_BlIo_Stamp(path, &b);
	CHECK(VG_BlIo_StampSame(&a, &b), "stamp: absent twice is unchanged");

	CHECK(putFile(dir, path, "one\n", 4) == 0, "stamp: write file");
	VG_BlIo_Stamp(path, &b);
	CHECK(b.exists && b.size == 4, "stamp: present file with its size");
	CHECK(!VG_BlIo_StampSame(&a, &b), "stamp: appearing file is a change");
	VG_BlIo_Stamp(path, &a);
	CHECK(VG_BlIo_StampSame(&a, &b), "stamp: untouched file is unchanged");

	/* Same bytes, same size, same second, replaced atomically: the new
	 * file id still tells the replacement apart (re-verify is harmless,
	 * a missed update would not be). */
	CHECK(putFile(dir, path, "one\n", 4) == 0, "stamp: atomic same-content replace");
	VG_BlIo_Stamp(path, &b);
	CHECK(!VG_BlIo_StampSame(&a, &b), "stamp: atomic replace is a change (new file id)");

	/* In-place rewrite with another size (an operator's editor). */
	f = fopen(path, "wb");
	if (f)
	{
		fputs("longer\n", f);
		fclose(f);
	}
	VG_BlIo_Stamp(path, &a);
	CHECK(a.exists && a.size == 7 && !VG_BlIo_StampSame(&a, &b), "stamp: in-place rewrite");

	remove(path);
	VG_BlIo_Stamp(path, &b);
	CHECK(!b.exists && !VG_BlIo_StampSame(&a, &b), "stamp: removed file is a change");
	VG_BlIo_Stamp("", &b);
	CHECK(!b.exists, "stamp: empty path is absent");
}

/* One simulated server for the scenario below: the enforced list,
 * the paths and the last stamp. simCheck is vg_BlgRecheck +
 * vg_BlgLoadDisk of vg_banlist_game.c without the logging (that file
 * needs the game and is covered by the rig test): every decision -
 * stamp, read, verify, VG_Bl_Adopt, last-good copy - is the production
 * code in VG_BlIo_Load; only "persist the serial and install" is
 * repeated here, as in the glue. */
typedef struct
{
	vg_bl_list_t    list;
	vg_blio_stamp_t stamp;
	vg_blio_load_t  res;      /* the last VG_BlIo_Load result */
	char            dir[512], listPath[600], serialPath[600], copyPath[600];
} sim_t;

#define SIM_UNCHANGED  -10  /* stamp did not move: nothing was read  */
#define SIM_GONE       -11  /* file vanished: enforced list kept      */

static int simCheck(sim_t *sv, unsigned long now)
{
	vg_blio_stamp_t st;
	char            stored[VG_BL_SERIAL_SIZE], line[VG_BL_SERIAL_SIZE + 2];
	vg_bl_list_t    l;

	VG_BlIo_Stamp(sv->listPath, &st);
	if (VG_BlIo_StampSame(&st, &sv->stamp))
	{
		return SIM_UNCHANGED;
	}
	sv->stamp = st;
	if (!st.exists && sv->list.serial[0])
	{
		return SIM_GONE;
	}
	VG_BlIo_ReadSerial(sv->serialPath, stored);
	VG_Bl_Init(&l);
	VG_BlIo_Load(sv->dir, sv->listPath, sv->copyPath, &s_root, 1, now, stored, &sv->list, &l,
	             &sv->res);
	if (sv->res.install)
	{
		if (sv->res.installRc == VG_BL_OK)
		{
			sprintf(line, "%s\n", l.serial);
			putFile(sv->dir, sv->serialPath, line, strlen(line));
		}
		VG_Bl_Move(&sv->list, &l);
	}
	VG_Bl_Free(&l);
	return sv->res.mainAdopt;
}

/* A map change or restart: memory is empty, the files stay. */
static int simMapStart(sim_t *sv, unsigned long now)
{
	VG_Bl_Free(&sv->list);
	memset(&sv->stamp, 0xff, sizeof(sv->stamp));   /* force a read */
	return simCheck(sv, now);
}

/* Is the test GUID banned on the simulated server right now? */
static int simBanned(const sim_t *sv, const char *guid, unsigned long now)
{
	char          hex[65];
	unsigned char h[32];

	guidHex(guid, hex);
	VG_HexDecode(hex, 64, h, 32);
	return VG_Bl_Find(&sv->list, h, now) != NULL;
}

/* Sorted entry lines for up to four GUIDs, all permanent global bans
 * (ban ids WG-0000-0001.. in input order). Returns a static buffer. */
static const char *entriesFor(const char **guids, int n)
{
	static char out[1024];
	char        lines[4][160];
	const char  *ord[4];
	int         i, j;

	for (i = 0; i < n; i++)
	{
		char hex[65];

		guidHex(guids[i], hex);
		sprintf(lines[i], "%s WG-0000-000%d G 0\n", hex, i + 1);
		ord[i] = lines[i];
	}
	for (i = 0; i < n; i++)
	{
		for (j = i + 1; j < n; j++)
		{
			if (memcmp(ord[i], ord[j], 64) > 0)
			{
				const char *t = ord[i];

				ord[i] = ord[j];
				ord[j] = t;
			}
		}
	}
	out[0] = '\0';
	for (i = 0; i < n; i++)
	{
		strcat(out, ord[i]);
	}
	return out;
}

/* Write a signed list with the given serial / expiry / banned GUIDs to
 * the simulated server's banlist.txt, atomically. */
static void simWriteList(const sim_t *sv, const char *serial, unsigned long expires,
                         const char **guids, int n)
{
	spec_t sp = validSpec();
	size_t len;

	sp.serial  = serial;
	sp.issued  = NOW - 120;
	sp.expires = expires;
	sp.entries = entriesFor(guids, n);
	len        = build(&sp);
	CHECK(putFile(sv->dir, sv->listPath, s_buf, len) == 0, "scenario: list written");
}

/* Same as simWriteList, but the list is signed with a key the server
 * does not trust: correctly shaped (a fetcher's shape check passes),
 * yet it fails verification. */
static void simWriteBadSig(const sim_t *sv, const char *serial, const char **guids, int n)
{
	spec_t sp = validSpec();
	size_t len;

	sp.serial  = serial;
	sp.issued  = NOW - 120;
	sp.entries = entriesFor(guids, n);
	sp.sigSk   = s_otherSk;
	len        = build(&sp);
	CHECK(putFile(sv->dir, sv->listPath, s_buf, len) == 0, "scenario: bad-sig list written");
}

/* Bytes of a file, for "copy unchanged" checks. */
static size_t fileBytes(const char *path, char *out, size_t max)
{
	FILE   *f = fopen(path, "rb");
	size_t n;

	if (!f)
	{
		return 0;
	}
	n = fread(out, 1, max, f);
	fclose(f);
	return n;
}

static void testRecheckScenario(const char *work)
{
	sim_t        sv;
	const char   *g42[1]  = { "TESTGUID-ALPHA" };
	const char   *g43[2]  = { "TESTGUID-ALPHA", "TESTGUID-DELTA" };
	unsigned long week    = NOW + 7UL * 86400UL;
	const char   *garbage = "<html>502 Bad Gateway</html>\n";

	memset(&sv, 0, sizeof(sv));
	VG_Bl_Init(&sv.list);
	sprintf(sv.dir, "%s/vanguardmod", work);
	sprintf(sv.listPath, "%s/banlist.txt", sv.dir);
	sprintf(sv.serialPath, "%s/banlist.serial", sv.dir);
	sprintf(sv.copyPath, "%s/banlist.good", sv.dir);

	/* 1. Server up, no file yet (fetcher not done): nothing to do. */
	CHECK(simCheck(&sv, NOW) == SIM_UNCHANGED, "scenario: no file, nothing read");
	CHECK(!simBanned(&sv, "TESTGUID-ALPHA", NOW), "scenario: empty list bans no one");

	/* 2. Fetcher installs serial 42 (ALPHA). */
	simWriteList(&sv, "42", week, g42, 1);
	CHECK(simCheck(&sv, NOW) == VG_BL_ADOPT_INSTALL, "scenario: first list installed");
	CHECK(simBanned(&sv, "TESTGUID-ALPHA", NOW), "scenario: ALPHA banned");
	CHECK(!simBanned(&sv, "TESTGUID-DELTA", NOW), "scenario: DELTA not yet banned");

	/* 3. A minute later nothing changed: no read, no verify. */
	CHECK(simCheck(&sv, NOW + 60) == SIM_UNCHANGED, "scenario: unchanged file not re-read");

	/* 4. New ban on the website: serial 43 adds DELTA. */
	simWriteList(&sv, "43", week, g43, 2);
	CHECK(simCheck(&sv, NOW + 120) == VG_BL_ADOPT_INSTALL, "scenario: new list installed");
	CHECK(simBanned(&sv, "TESTGUID-DELTA", NOW + 120), "scenario: new ban applies (DELTA)");

	/* 5. A broken download lands on disk: keep enforcing 43. */
	CHECK(putFile(sv.dir, sv.listPath, garbage, strlen(garbage)) == 0, "scenario: garbage written");
	CHECK(simCheck(&sv, NOW + 180) == VG_BL_ADOPT_INVALID, "scenario: garbage is invalid");
	CHECK(simBanned(&sv, "TESTGUID-DELTA", NOW + 180), "scenario: garbage unbans no one");
	CHECK(simCheck(&sv, NOW + 240) == SIM_UNCHANGED, "scenario: garbage read only once");

	/* 6. A replayed older list (serial 42, without DELTA). */
	simWriteList(&sv, "42", week, g42, 1);
	CHECK(simCheck(&sv, NOW + 300) == VG_BL_ADOPT_ROLLBACK, "scenario: older serial refused");
	CHECK(simBanned(&sv, "TESTGUID-DELTA", NOW + 300), "scenario: rollback unbans no one");

	/* 7. A newer but already expired list without DELTA. */
	simWriteList(&sv, "44", NOW + 200, g42, 1);
	CHECK(simCheck(&sv, NOW + 360) == VG_BL_ADOPT_STALE, "scenario: expired file is stale");
	CHECK(simBanned(&sv, "TESTGUID-DELTA", NOW + 360), "scenario: stale file unbans no one");

	/* 8. The file is deleted. */
	remove(sv.listPath);
	CHECK(simCheck(&sv, NOW + 420) == SIM_GONE, "scenario: deleted file noticed");
	CHECK(simBanned(&sv, "TESTGUID-DELTA", NOW + 420), "scenario: deleted file unbans no one");
	CHECK(simCheck(&sv, NOW + 480) == SIM_UNCHANGED, "scenario: deleted file noticed once");

	/* 9. The website lifts DELTA's ban: a valid newer list without it. */
	simWriteList(&sv, "45", week, g42, 1);
	CHECK(simCheck(&sv, NOW + 540) == VG_BL_ADOPT_INSTALL, "scenario: lifted-ban list installed");
	CHECK(!simBanned(&sv, "TESTGUID-DELTA", NOW + 540), "scenario: lifted ban no longer applies");
	CHECK(simBanned(&sv, "TESTGUID-ALPHA", NOW + 540), "scenario: other bans stay");

	/* 10. The same bytes rewritten by the fetcher: re-verified, kept. */
	simWriteList(&sv, "45", week, g42, 1);
	CHECK(simCheck(&sv, NOW + 600) == VG_BL_ADOPT_INSTALL, "scenario: same list re-verified");
	CHECK(simBanned(&sv, "TESTGUID-ALPHA", NOW + 600), "scenario: same list still enforced");

	/* 11. Restart (empty memory) with a replayed serial 43 on disk: the
	 * persisted serial 45 refuses it, and the last-good copy (45) is
	 * enforced instead - DELTA, lifted in 45, stays unbanned. */
	simWriteList(&sv, "43", week, g43, 2);
	CHECK(simMapStart(&sv, NOW + 660) == VG_BL_ADOPT_ROLLBACK,
	      "scenario: persisted serial refuses rollback after a restart");
	CHECK(sv.res.install && sv.res.fromCopy && !strcmp(sv.list.serial, "45"),
	      "scenario: restart with a replayed list uses the last-good copy");
	CHECK(simBanned(&sv, "TESTGUID-ALPHA", NOW + 660) && !simBanned(&sv, "TESTGUID-DELTA", NOW + 660),
	      "scenario: last-good copy enforces exactly serial 45");

	/* 12. While the server runs, a bad file never touches the copy and
	 * the copy is never consulted (memory holds the list). */
	{
		char before[8192], after[8192];
		size_t nb = fileBytes(sv.copyPath, before, sizeof(before)), na;

		simWriteBadSig(&sv, "46", g43, 2);
		CHECK(simCheck(&sv, NOW + 720) == VG_BL_ADOPT_INVALID, "scenario: bad signature is invalid");
		CHECK(!sv.res.install && !sv.res.fromCopy, "scenario: running server ignores the copy");
		na = fileBytes(sv.copyPath, after, sizeof(after));
		CHECK(nb > 0 && na == nb && !memcmp(before, after, nb), "scenario: bad file leaves the copy");

		/* 13. Map change with that correctly shaped, badly signed file on
		 * disk (what a shape-checking fetcher can let through): the
		 * server still enforces 45 from the copy. */
		CHECK(simMapStart(&sv, NOW + 780) == VG_BL_ADOPT_INVALID,
		      "scenario: map start reads the bad-sig file");
		CHECK(sv.res.fromCopy && simBanned(&sv, "TESTGUID-ALPHA", NOW + 780),
		      "scenario: map change after a bad-sig file keeps the bans (copy)");
	}

	/* 13b. Map change with a NEWER but already expired banlist.txt (a
	 * stale download): the still-valid copy wins, the bans stay. */
	simWriteList(&sv, "46", NOW + 790, g43, 2);
	CHECK(simMapStart(&sv, NOW + 800) == VG_BL_ADOPT_INSTALL && sv.res.mainParseRc == VG_BL_E_EXPIRED,
	      "scenario: map start reads the expired newer file");
	CHECK(sv.res.fromCopy && !strcmp(sv.list.serial, "45") && simBanned(&sv, "TESTGUID-ALPHA", NOW + 800),
	      "scenario: expired file after a map change keeps the bans (copy)");

	/* 14. Map change with banlist.txt gone: the copy again. */
	remove(sv.listPath);
	CHECK(simMapStart(&sv, NOW + 840) == VG_BLIO_NOFILE, "scenario: map start without banlist.txt");
	CHECK(sv.res.fromCopy && simBanned(&sv, "TESTGUID-ALPHA", NOW + 840),
	      "scenario: missing file after a map change keeps the bans (copy)");

	/* 15. A newer valid list replaces the copy; installing the same list
	 * again does not rewrite it. */
	{
		const char *g47[2] = { "TESTGUID-ALPHA", "TESTGUID-ECHO" };
		vg_blio_stamp_t c1, c2;

		simWriteList(&sv, "47", NOW + 1000, g47, 2);
		CHECK(simCheck(&sv, NOW + 900) == VG_BL_ADOPT_INSTALL && !sv.res.fromCopy,
		      "scenario: newer list installed");
		CHECK(simBanned(&sv, "TESTGUID-ECHO", NOW + 900), "scenario: ECHO banned by 47");
		VG_BlIo_Stamp(sv.copyPath, &c1);
		CHECK(simMapStart(&sv, NOW + 905) == VG_BL_ADOPT_INSTALL && !sv.res.fromCopy,
		      "scenario: map start with a good banlist.txt uses it");
		VG_BlIo_Stamp(sv.copyPath, &c2);
		CHECK(c1.exists && VG_BlIo_StampSame(&c1, &c2), "scenario: same list does not rewrite the copy");

		/* 16. The copy is verified like any list: once 47 has expired,
		 * a map change with a bad banlist.txt enforces nothing (expiry
		 * still ends stale bans) instead of resurrecting 47. */
		simWriteBadSig(&sv, "48", g47, 2);
		CHECK(simMapStart(&sv, NOW + 1000) == VG_BL_ADOPT_INVALID && !sv.res.install,
		      "scenario: expired copy is not used");
		/* ... and an expired banlist.txt with an expired copy installs the
		 * header only (nothing enforced), as before the copy existed. */
		simWriteList(&sv, "48", NOW + 1001, g47, 2);
		CHECK(simMapStart(&sv, NOW + 1002) == VG_BL_ADOPT_INSTALL && sv.res.install
		      && sv.res.installRc == VG_BL_E_EXPIRED && !sv.res.fromCopy,
		      "scenario: expired file and expired copy: header only");
		CHECK(!VG_Bl_Active(&sv.list, NOW + 1002), "scenario: nothing enforced from expired lists");
		CHECK(!simBanned(&sv, "TESTGUID-ECHO", NOW + 1000), "scenario: nothing enforced from an expired copy");

		/* 17. A tampered copy is refused too (edited bytes, sig no longer
		 * matches) - the copy cannot be used to inject bans. */
		simWriteList(&sv, "49", week, g47, 2);
		CHECK(simCheck(&sv, NOW + 1010) == VG_BL_ADOPT_INSTALL, "scenario: 49 installed");
		{
			char   buf[8192], *hit;
			size_t n = fileBytes(sv.copyPath, buf, sizeof(buf) - 1);

			buf[n] = '\0';
			hit    = strstr(buf, "WG-0000-0002");
			if (hit)
			{
				hit[11] = '9';
			}
			CHECK(hit && putFile(sv.dir, sv.copyPath, buf, n) == 0, "scenario: copy tampered");
		}
		simWriteBadSig(&sv, "50", g47, 2);
		CHECK(simMapStart(&sv, NOW + 1020) == VG_BL_ADOPT_INVALID && !sv.res.install,
		      "scenario: tampered copy is not used");
	}

	VG_Bl_Free(&sv.list);
	remove(sv.listPath);
	remove(sv.serialPath);
	remove(sv.copyPath);
}

/* The committed fixture: built here from the fixed test keys at a fixed
 * time and compared with tests/vg_banlist/fixture/banlist.txt, then
 * parsed from the file. root.pub holds the TEST root public key. */
static void testFixture(const char *dir)
{
	spec_t       sp = validSpec();
	size_t       n;
	char         path[1024], *file, pkB64[45], rootLine[64], err[160];
	FILE         *f;
	size_t       flen;
	vg_bl_list_t l;

	sp.serial   = "1000";
	sp.issued   = NOW;
	sp.expires  = NOW + 7UL * 86400UL;
	sp.notAfter = NOW + 365UL * 86400UL;
	n           = build(&sp);

	if (getenv("VG_BL_WRITE_FIXTURE"))
	{
		/* Regenerate: VG_BL_WRITE_FIXTURE=1 run_tests.sh */
		sprintf(path, "%s/banlist.txt", dir);
		f = fopen(path, "wb");
		fwrite(s_buf, 1, n, f);
		fclose(f);
		sprintf(path, "%s/root.pub", dir);
		f = fopen(path, "wb");
		VG_Bl_B64Encode(s_rootPk, 32, pkB64);
		fprintf(f, "%s\n", pkB64);
		fclose(f);
		printf("fixture written to %s\n", dir);
	}

	sprintf(path, "%s/banlist.txt", dir);
	f = fopen(path, "rb");
	CHECK(f != NULL, "fixture banlist.txt present");
	if (!f)
	{
		return;
	}
	file = (char *)malloc(sizeof(s_buf));
	flen = fread(file, 1, sizeof(s_buf), f);
	fclose(f);
	CHECK(flen == n && memcmp(file, s_buf, n) == 0, "fixture matches the reproducible build");
	VG_Bl_Init(&l);
	CHECK(parse(file, flen, NOW, &l, err) == VG_BL_OK && strcmp(l.serial, "1000") == 0,
	      "fixture verifies");
	VG_Bl_Free(&l);
	free(file);

	sprintf(path, "%s/root.pub", dir);
	f = fopen(path, "rb");
	CHECK(f != NULL, "fixture root.pub present");
	if (f)
	{
		size_t r = fread(rootLine, 1, sizeof(rootLine) - 1, f);

		rootLine[r] = '\0';
		fclose(f);
		VG_Bl_B64Encode(s_rootPk, 32, pkB64);
		CHECK(strncmp(rootLine, pkB64, 44) == 0 && rootLine[44] == '\n', "fixture root.pub");
	}
}

/* ET 2.60b sends "unknown" / "NO_GUID" instead of a GUID. Every such player
 * has the same text, so it must never become a key: banning one of them
 * would ban all of them. */
static void testPlaceholderGuid(void)
{
	char h[65];

	CHECK(VG_GuidSha256Hex("unknown", h) == -1 && !h[0], "2.60b placeholder unknown is no GUID");
	CHECK(VG_GuidSha256Hex("NO_GUID", h) == -1 && !h[0], "2.60b placeholder NO_GUID is no GUID");
	CHECK(VG_GuidSha256Hex("", h) == -1 && !h[0], "empty is no GUID");
	CHECK(VG_GuidSha256Hex("0123456789ABCDEF0123456789ABCDEF", h) == 0 && strlen(h) == 64, "a real GUID still hashes");
}

int main(int argc, char **argv)
{
	setupKeys();
	testPlaceholderGuid();
	setupEntries();
	testSha256Vectors();
	testHmacVectors();
	testRfc8032();
	testHelpers();
	testValid();
	testCrypto();
	testSize();
	testMalformed();
	testFixture(argc > 1 ? argv[1] : "tests/vg_banlist/fixture");
	testAdopt();
	/* argv[2]: a scratch directory for the file-based tests (run_tests.sh
	 * passes its mktemp dir). */
	if (argc > 2)
	{
		testStamp(argv[2]);
		testRecheckScenario(argv[2]);
	}
	else
	{
		printf("note: no scratch directory given - file-based re-check tests skipped\n");
	}
	printf("vg_banlist: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
