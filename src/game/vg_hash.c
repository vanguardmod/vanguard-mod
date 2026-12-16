/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_hash.c — SHA-256 and HMAC-SHA-256, written from FIPS 180-4
 * (Secure Hash Standard, sections 4.1.2, 4.2.2, 5.1.1, 6.2) and
 * RFC 2104 (HMAC). See vg_hash.h for why the mod carries its own.
 *
 * Structure follows the standard directly:
 *   - message padding: a single 0x80 byte, zeros, then the bit length
 *     as a 64-bit big-endian number, so the padded length is a multiple
 *     of 512 bits (FIPS 180-4 §5.1.1);
 *   - message schedule W[0..63] and 64 compression rounds per block
 *     with the round constants K (§4.2.2, §6.2.2).
 * Every 32-bit operation is masked with 0xffffffff so the code stays
 * correct even if vg_u32_t were wider than 32 bits.
 */

#include <string.h>   /* memcpy, memset, strlen */

#include "vg_hash.h"

#define VG_M32(x)      ((x) & 0xffffffffU)
/* Right rotation of a 32-bit word (FIPS 180-4 §3.2, ROTR^n). */
#define VG_ROTR(x, n)  VG_M32(((x) >> (n)) | ((x) << (32 - (n))))

/* The six logical functions of §4.1.2. */
#define VG_CH(x, y, z)  (((x) & (y)) ^ (~(x) & (z)))
#define VG_MAJ(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define VG_BSIG0(x)     (VG_ROTR(x, 2) ^ VG_ROTR(x, 13) ^ VG_ROTR(x, 22))
#define VG_BSIG1(x)     (VG_ROTR(x, 6) ^ VG_ROTR(x, 11) ^ VG_ROTR(x, 25))
#define VG_SSIG0(x)     (VG_ROTR(x, 7) ^ VG_ROTR(x, 18) ^ ((x) >> 3))
#define VG_SSIG1(x)     (VG_ROTR(x, 17) ^ VG_ROTR(x, 19) ^ ((x) >> 10))

/* Round constants (§4.2.2): the first 32 bits of the fractional parts
 * of the cube roots of the first 64 primes. */
static const vg_u32_t s_vg_sha256_k[64] =
{
	0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
	0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
	0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
	0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
	0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
	0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
	0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
	0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

/* Compress one 64-byte block into the chaining value (§6.2.2). */
static void vg_Sha256Block(vg_sha256_t *s, const unsigned char *p)
{
	vg_u32_t w[64];
	vg_u32_t a, b, c, d, e, f, g, h, t1, t2;
	int      i;

	/* Step 1: message schedule. The first 16 words are the block read
	 * big-endian (SHA-2 is defined on big-endian words regardless of
	 * the host's byte order). */
	for (i = 0; i < 16; i++)
	{
		w[i] = ((vg_u32_t)p[i * 4] << 24) | ((vg_u32_t)p[i * 4 + 1] << 16)
		       | ((vg_u32_t)p[i * 4 + 2] << 8) | (vg_u32_t)p[i * 4 + 3];
	}
	for (i = 16; i < 64; i++)
	{
		w[i] = VG_M32(VG_SSIG1(w[i - 2]) + w[i - 7] + VG_SSIG0(w[i - 15]) + w[i - 16]);
	}

	/* Step 2: working variables from the current hash value. */
	a = s->h[0]; b = s->h[1]; c = s->h[2]; d = s->h[3];
	e = s->h[4]; f = s->h[5]; g = s->h[6]; h = s->h[7];

	/* Step 3: 64 rounds. */
	for (i = 0; i < 64; i++)
	{
		t1 = VG_M32(h + VG_BSIG1(e) + VG_CH(e, f, g) + s_vg_sha256_k[i] + w[i]);
		t2 = VG_M32(VG_BSIG0(a) + VG_MAJ(a, b, c));
		h  = g;
		g  = f;
		f  = e;
		e  = VG_M32(d + t1);
		d  = c;
		c  = b;
		b  = a;
		a  = VG_M32(t1 + t2);
	}

	/* Step 4: add into the chaining value. */
	s->h[0] = VG_M32(s->h[0] + a); s->h[1] = VG_M32(s->h[1] + b);
	s->h[2] = VG_M32(s->h[2] + c); s->h[3] = VG_M32(s->h[3] + d);
	s->h[4] = VG_M32(s->h[4] + e); s->h[5] = VG_M32(s->h[5] + f);
	s->h[6] = VG_M32(s->h[6] + g); s->h[7] = VG_M32(s->h[7] + h);

	/* The schedule held message-derived data (for HMAC: key-derived);
	 * clear it so it does not linger on the stack. */
	memset(w, 0, sizeof(w));
}

void VG_Sha256_Init(vg_sha256_t *s)
{
	/* Initial hash value (§5.3.3): first 32 bits of the fractional
	 * parts of the square roots of the first 8 primes. */
	s->h[0] = 0x6a09e667U; s->h[1] = 0xbb67ae85U;
	s->h[2] = 0x3c6ef372U; s->h[3] = 0xa54ff53aU;
	s->h[4] = 0x510e527fU; s->h[5] = 0x9b05688cU;
	s->h[6] = 0x1f83d9abU; s->h[7] = 0x5be0cd19U;
	s->lenLo  = 0;
	s->lenHi  = 0;
	s->bufLen = 0;
}

void VG_Sha256_Update(vg_sha256_t *s, const void *data, size_t len)
{
	const unsigned char *p = (const unsigned char *)data;
	size_t              n;

	if (!p || !len)
	{
		return;
	}

	/* Track the length in bytes as a 64-bit pair; carried into the high
	 * word on overflow of the low word. */
	n        = len;
	s->lenLo = VG_M32(s->lenLo + (vg_u32_t)n);
	if (s->lenLo < (vg_u32_t)VG_M32(n))
	{
		s->lenHi++;
	}

	while (len > 0)
	{
		n = (size_t)(VG_SHA256_BLOCK - s->bufLen);
		if (n > len)
		{
			n = len;
		}
		memcpy(s->buf + s->bufLen, p, n);
		s->bufLen += (int)n;
		p         += n;
		len       -= n;
		if (s->bufLen == VG_SHA256_BLOCK)
		{
			vg_Sha256Block(s, s->buf);
			s->bufLen = 0;
		}
	}
}

void VG_Sha256_Final(vg_sha256_t *s, unsigned char out[VG_SHA256_DIGEST])
{
	vg_u32_t bitsHi, bitsLo;
	int      i;

	/* Length in BITS as a 64-bit big-endian number (§5.1.1). */
	bitsHi = VG_M32((s->lenHi << 3) | (s->lenLo >> 29));
	bitsLo = VG_M32(s->lenLo << 3);

	/* Padding: 0x80, then zeros up to 56 bytes into a block. If fewer
	 * than 8 bytes remain for the length, finish this block first. */
	s->buf[s->bufLen++] = 0x80;
	if (s->bufLen > VG_SHA256_BLOCK - 8)
	{
		memset(s->buf + s->bufLen, 0, (size_t)(VG_SHA256_BLOCK - s->bufLen));
		vg_Sha256Block(s, s->buf);
		s->bufLen = 0;
	}
	memset(s->buf + s->bufLen, 0, (size_t)(VG_SHA256_BLOCK - 8 - s->bufLen));
	for (i = 0; i < 4; i++)
	{
		s->buf[56 + i] = (unsigned char)(bitsHi >> (24 - 8 * i));
		s->buf[60 + i] = (unsigned char)(bitsLo >> (24 - 8 * i));
	}
	vg_Sha256Block(s, s->buf);

	/* Digest = H0..H7 big-endian. */
	for (i = 0; i < 8; i++)
	{
		out[i * 4]     = (unsigned char)(s->h[i] >> 24);
		out[i * 4 + 1] = (unsigned char)(s->h[i] >> 16);
		out[i * 4 + 2] = (unsigned char)(s->h[i] >> 8);
		out[i * 4 + 3] = (unsigned char)(s->h[i]);
	}

	/* Wipe the state: for HMAC it is derived from the secret key. */
	memset(s, 0, sizeof(*s));
}

void VG_Sha256(const void *data, size_t len, unsigned char out[VG_SHA256_DIGEST])
{
	vg_sha256_t s;

	VG_Sha256_Init(&s);
	VG_Sha256_Update(&s, data, len);
	VG_Sha256_Final(&s, out);
}

/* RFC 2104: HMAC(K, m) = H((K' ^ opad) || H((K' ^ ipad) || m)), with
 * K' the key padded with zeros to the block size (or its hash, if it
 * is longer than a block), ipad = 0x36 repeated, opad = 0x5c repeated. */
void VG_HmacSha256(const unsigned char *key, size_t keyLen,
                   const void *m1, size_t l1,
                   const void *m2, size_t l2,
                   const void *m3, size_t l3,
                   unsigned char out[VG_SHA256_DIGEST])
{
	unsigned char k[VG_SHA256_BLOCK];
	unsigned char pad[VG_SHA256_BLOCK];
	unsigned char inner[VG_SHA256_DIGEST];
	vg_sha256_t   s;
	int           i;

	memset(k, 0, sizeof(k));
	if (keyLen > VG_SHA256_BLOCK)
	{
		VG_Sha256(key, keyLen, k);
	}
	else if (keyLen > 0)
	{
		memcpy(k, key, keyLen);
	}

	/* Inner hash. */
	for (i = 0; i < VG_SHA256_BLOCK; i++)
	{
		pad[i] = (unsigned char)(k[i] ^ 0x36);
	}
	VG_Sha256_Init(&s);
	VG_Sha256_Update(&s, pad, sizeof(pad));
	VG_Sha256_Update(&s, m1, l1);
	VG_Sha256_Update(&s, m2, l2);
	VG_Sha256_Update(&s, m3, l3);
	VG_Sha256_Final(&s, inner);

	/* Outer hash. */
	for (i = 0; i < VG_SHA256_BLOCK; i++)
	{
		pad[i] = (unsigned char)(k[i] ^ 0x5c);
	}
	VG_Sha256_Init(&s);
	VG_Sha256_Update(&s, pad, sizeof(pad));
	VG_Sha256_Update(&s, inner, sizeof(inner));
	VG_Sha256_Final(&s, out);

	/* Key material must not stay on the stack. */
	memset(k, 0, sizeof(k));
	memset(pad, 0, sizeof(pad));
	memset(inner, 0, sizeof(inner));
}

int VG_ConstTimeEqual(const unsigned char *a, const unsigned char *b, size_t len)
{
	/* OR all byte differences together; the loop always runs to the
	 * end. volatile keeps the compiler from turning this back into an
	 * early-exit comparison. */
	volatile unsigned char diff = 0;
	size_t                 i;

	for (i = 0; i < len; i++)
	{
		diff = (unsigned char)(diff | (a[i] ^ b[i]));
	}
	return diff == 0 ? 1 : 0;
}

void VG_HexEncode(const unsigned char *in, size_t len, char *out)
{
	static const char digits[] = "0123456789abcdef";
	size_t            i;

	for (i = 0; i < len; i++)
	{
		out[i * 2]     = digits[in[i] >> 4];
		out[i * 2 + 1] = digits[in[i] & 0x0f];
	}
	out[len * 2] = '\0';
}

int VG_GuidSha256Hex(const char *guid, char out[65])
{
	unsigned char d[VG_SHA256_DIGEST];
	size_t        n = guid ? strlen(guid) : 0;

	out[0] = '\0';
	/* "unknown" and "NO_GUID" are what ET 2.60b sends instead of a GUID
	 * (no PunkBuster / no etkey). All such players share the text: hashed,
	 * a ban of one would be a ban of all. They count as "no GUID". */
	if (n == 0 || !strcmp(guid, "unknown") || !strcmp(guid, "NO_GUID"))
	{
		return -1;
	}
	VG_Sha256(guid, n, d);
	VG_HexEncode(d, sizeof(d), out);
	return 0;
}

/* Value of one hex digit, -1 for anything else. */
static int vg_HexNibble(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F')
	{
		return c - 'A' + 10;
	}
	return -1;
}

int VG_HexDecode(const char *in, size_t inLen, unsigned char *out, size_t outLen)
{
	size_t i;
	int    hi, lo;

	if (!in || inLen != outLen * 2)
	{
		return -1;
	}
	for (i = 0; i < outLen; i++)
	{
		hi = vg_HexNibble(in[i * 2]);
		lo = vg_HexNibble(in[i * 2 + 1]);
		if (hi < 0 || lo < 0)
		{
			return -1;
		}
		out[i] = (unsigned char)((hi << 4) | lo);
	}
	return 0;
}

/* ================================================================== */
/* UTC time formatting (relocated from a removed legacy module) */
/* ================================================================== */

/* Largest Unix time formatted: 2100-01-01, a sane upper bound that
 * keeps the civil-date maths well inside range. A time of 0 or above
 * this is treated as "no/invalid time" and printed as "-". */
#define VG_TIME_MAX     4102444800UL

/* Write the low n decimal digits of v into out[0..n-1], zero padded. */
static void vg_FmtDigits(char *out, unsigned long v, int n)
{
	while (n-- > 0)
	{
		out[n] = (char)('0' + (int)(v % 10UL));
		v     /= 10UL;
	}
}

int VG_FormatUtc(unsigned long t, char *out, size_t size)
{
	unsigned long days, secs, z, era, doe, yoe, y, doy, mp, d, m;

	if (!out || size < 17)
	{
		if (out && size)
		{
			out[0] = '\0';
		}
		return -1;
	}
	if (t == 0 || t > VG_TIME_MAX)
	{
		out[0] = '-';
		out[1] = '\0';
		return -1;
	}

	/* Days since 1970-01-01 -> civil date (proleptic Gregorian), the
	 * well-known "days from civil" inversion by eras of 400 years. Done
	 * by hand instead of gmtime(): no time-zone database, no static
	 * buffer, identical on every platform. */
	days = t / 86400UL;
	secs = t % 86400UL;
	z    = days + 719468UL;            /* shift the epoch to 0000-03-01 */
	era  = z / 146097UL;
	doe  = z - era * 146097UL;                                   /* [0, 146096] */
	yoe  = (doe - doe / 1460UL + doe / 36524UL - doe / 146096UL) / 365UL; /* [0, 399] */
	y    = yoe + era * 400UL;
	doy  = doe - (365UL * yoe + yoe / 4UL - yoe / 100UL);        /* [0, 365] */
	mp   = (5UL * doy + 2UL) / 153UL;                            /* [0, 11], March = 0 */
	d    = doy - (153UL * mp + 2UL) / 5UL + 1UL;                 /* [1, 31] */
	m    = mp < 10UL ? mp + 3UL : mp - 9UL;                      /* [1, 12] */
	if (m <= 2UL)
	{
		y++;
	}

	vg_FmtDigits(out, y, 4);
	out[4] = '-';
	vg_FmtDigits(out + 5, m, 2);
	out[7] = '-';
	vg_FmtDigits(out + 8, d, 2);
	out[10] = ' ';
	vg_FmtDigits(out + 11, secs / 3600UL, 2);
	out[13] = ':';
	vg_FmtDigits(out + 14, (secs % 3600UL) / 60UL, 2);
	out[16] = '\0';
	return 0;
}

int VG_FormatUtcCeil(unsigned long t, char *out, size_t size)
{
	/* VG_TIME_MAX is itself a full minute, so rounding never pushes an
	 * accepted end past it. */
	return VG_FormatUtc(t ? t + 59UL : 0UL, out, size);
}
