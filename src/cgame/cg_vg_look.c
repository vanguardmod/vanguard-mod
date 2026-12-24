/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * cg_vg_look.c - palette and drawing helpers of the redesigned cgame
 * screens (menu/UI redesign stage 3). Why this exists: see
 * cg_vg_look.h. The values match etmain/ui/vg_shell.h, so a cgame
 * screen and a ui menu shown one after the other (limbo -> ESC menu,
 * scoreboard -> debriefing) do not change colour.
 */

#include "cg_vg_look.h"

vec4_t vg_lookText     = { .91f, .89f, .86f, 1.f };
vec4_t vg_lookLabel    = { .79f, .76f, .72f, 1.f };
vec4_t vg_lookMuted    = { .54f, .52f, .48f, 1.f };
vec4_t vg_lookDim      = { .36f, .33f, .30f, 1.f };
vec4_t vg_lookRed      = { .90f, .28f, .30f, 1.f };
vec4_t vg_lookRedSoft  = { .95f, .55f, .51f, 1.f };
vec4_t vg_lookRedFill  = { .45f, .09f, .09f, .78f };
vec4_t vg_lookBorder   = { .17f, .15f, .14f, 1.f };
vec4_t vg_lookLine     = { .10f, .09f, .08f, 1.f };
vec4_t vg_lookCard     = { .055f, .047f, .039f, .88f };
vec4_t vg_lookCardDark = { .027f, .024f, .024f, .90f };
vec4_t vg_lookAxis     = { 1.f, .42f, .42f, 1.f };
vec4_t vg_lookAllies   = { .435f, .70f, 1.f, 1.f };
vec4_t vg_lookBot      = { .91f, .765f, .353f, 1.f };
vec4_t vg_lookOk       = { .396f, .839f, .353f, 1.f };
vec4_t vg_lookShade    = { 0.f, 0.f, 0.f, .45f };

void CG_VgLook_Panel(float x, float y, float w, float h, const float *accent)
{
	CG_FillRect(x, y, w, h, vg_lookCard);
	/* CG_DrawRect_FixedBorder draws in real pixels (NoScale): the
	 * mockups' 1 px borders stay 1 px at every resolution */
	CG_DrawRect_FixedBorder(x, y, w, h, 1, vg_lookBorder);
	if (accent)
	{
		CG_FillRect(x, y, w, 1.2f, accent);
	}
}

float CG_VgLook_Width(const char *text, float scale, float spacing, fontHelper_t *font)
{
	/* the "adjust" of CG_Text_Paint_Ext is added after every printed
	 * character (colour codes do not count), the last one included */
	return CG_Text_Width_Ext_Float(text, scale, 0, font) + spacing * Q_PrintStrlen(text);
}

float CG_VgLook_Text(float x, float y, const char *text, float scale, const float *color, int align,
                     float maxW, float spacing, fontHelper_t *font)
{
	char  buf[256];
	float w;
	int   len;

	if (!text || !text[0])
	{
		return 0.f;
	}
	Q_strncpyz(buf, text, sizeof(buf));
	w = CG_VgLook_Width(buf, scale, spacing, font);
	if (maxW > 0.f && w > maxW)
	{
		/* shrink first (keeps the whole text readable: German and long
		 * player names, and the narrow cards of 4:3 screens), cut only
		 * below 55 %. The letter spacing shrinks with the letters, so
		 * the spaced small-caps heads keep their look and the width
		 * scales linearly (one step fits). */
		float minScale = scale * .55f;
		int   tries;

		/* font widths are not exactly linear in the scale (glyph
		 * metrics are rounded), so a single step can stay a hair too
		 * wide and the cut below would eat a letter: shrink again, a
		 * little more each time, before cutting */
		for (tries = 0; tries < 4 && w > maxW && scale > minScale; tries++)
		{
			float f = maxW / w * (tries ? .97f : 1.f);

			if (scale * f < minScale)
			{
				f = minScale / scale;
			}
			scale   *= f;
			spacing *= f;
			w        = CG_VgLook_Width(buf, scale, spacing, font);
		}
		len   = (int)strlen(buf);
		while (len > 0 && w > maxW)
		{
			buf[--len] = '\0';
			w          = CG_VgLook_Width(buf, scale, spacing, font);
		}
	}
	if (align == ITEM_ALIGN_CENTER)
	{
		x -= w * .5f;
	}
	else if (align == ITEM_ALIGN_RIGHT)
	{
		x -= w;
	}
	CG_Text_Paint_Ext(x, y, scale, scale, (float *)color, buf, spacing, 0, 0, font);
	return w;
}

float CG_VgLook_Label(float x, float y, const char *text, float scale, const float *color, int align)
{
	/* the mockups space their small caps heads by ~0.25 em */
	return CG_VgLook_Text(x, y, text, scale, color, align, 0.f, scale * 4.f, &cgs.media.limboFont2);
}

void CG_VgLook_KeyCap(float x, float y, float size, const char *key)
{
	CG_FillRect(x, y, size, size, vg_lookCardDark);
	CG_DrawRect_FixedBorder(x, y, size, size, 1, vg_lookMuted);
	CG_VgLook_Text(x + size * .5f, y + size * .72f, key, size * .022f, vg_lookText, ITEM_ALIGN_CENTER, 0.f, 0.f,
	               &cgs.media.limboFont2);
}

void CG_VgLook_Line(float x, float y, float w)
{
	CG_FillRect(x, y, w, .5f, vg_lookLine);
}

/* ---- occupied areas (see cg_vg_look.h) ---------------------------- */

#define VG_RES_MAX  12
#define VG_RES_LIFE 250

static struct
{
	float x, y, w, h;
	int time;
} vg_res[VG_RES_MAX];

void CG_VgLook_Reserve(float x, float y, float w, float h)
{
	int i, slot = 0;

	if (w <= 0.f || h <= 0.f)
	{
		return;
	}
	/* reuse the same box (one component, every frame) or the oldest slot */
	for (i = 0; i < VG_RES_MAX; i++)
	{
		if (vg_res[i].x == x && vg_res[i].y == y)
		{
			slot = i;
			break;
		}
		if (vg_res[i].time < vg_res[slot].time)
		{
			slot = i;
		}
	}
	vg_res[slot].x    = x;
	vg_res[slot].y    = y;
	vg_res[slot].w    = w;
	vg_res[slot].h    = h;
	vg_res[slot].time = cg.time;
}

void CG_VgLook_Place(float *x, float *y, float w, float h)
{
	const float W = Ccg_WideX(SCREEN_WIDTH), gap = 6.f;
	int         i, pass;

	/* a few passes: moving off one area can land on another */
	for (pass = 0; pass < 6; pass++)
	{
		qboolean moved = qfalse;

		for (i = 0; i < VG_RES_MAX; i++)
		{
			float nx;

			if (!vg_res[i].time || cg.time - vg_res[i].time > VG_RES_LIFE || vg_res[i].time > cg.time)
			{
				continue;
			}
			if (*x >= vg_res[i].x + vg_res[i].w || *x + w <= vg_res[i].x ||
			    *y >= vg_res[i].y + vg_res[i].h || *y + h <= vg_res[i].y)
			{
				continue;   /* no overlap */
			}
			nx = vg_res[i].x + vg_res[i].w + gap;
			if (nx + w <= W - 4.f)
			{
				*x = nx;
			}
			else if ((nx = vg_res[i].x - gap - w) >= 4.f)
			{
				*x = nx;
			}
			else
			{
				*y = vg_res[i].y + vg_res[i].h + gap;
			}
			moved = qtrue;
		}
		if (!moved)
		{
			break;
		}
	}
}

void CG_VgLook_Gap(float x, float w, float h, float *top, float *bottom)
{
	float from = *top, bestTop = *top, best = -1.f;

	/* From the top down: every step goes to the next area on the way. */
	while (from < *bottom)
	{
		float next = *bottom, after = *bottom;
		int   i;

		for (i = 0; i < VG_RES_MAX; i++)
		{
			if (!vg_res[i].time || cg.time - vg_res[i].time > VG_RES_LIFE || vg_res[i].time > cg.time
			    || vg_res[i].x >= x + w || vg_res[i].x + vg_res[i].w <= x || vg_res[i].y + vg_res[i].h <= from)
			{
				continue;
			}
			if (vg_res[i].y < next)
			{
				next  = vg_res[i].y;
				after = vg_res[i].y + vg_res[i].h;
			}
		}
		next = MAX(next, from);
		/* >= : of several that are high enough the lowest one. */
		if (next - from >= MIN(best, h))
		{
			best    = next - from;
			bestTop = from;
		}
		from = MAX(after, from + 1.f);
	}
	*top    = bestTop;
	*bottom = bestTop + MAX(best, 0.f);
}

/* ---- skill medals (v0.25.0-dev2, see cg_vg_look.h) ----------------- */

/* The level digits: Courier bold (the mono value font of the mockups),
 * scaled with the icon so the number stays in proportion on the
 * scoreboard's shrinking rows and in the +stats window. .012 (rig check
 * at 1920x1080: about 11 px digits next to a 13 unit scoreboard icon;
 * .0095 gave 9 px, readable only up close). */
static float CG_VgLook_MedalDigitScale(float size)
{
	return size * .012f;
}

float CG_VgLook_MedalWidth(float size, int level)
{
	float sc;

	if (level < 1)
	{
		return 0.f;
	}
	/* The digits sit half on the icon's lower right corner (the picture
	 * is transparent there: the round medal hangs in the middle), half
	 * right of it; 1 unit of air before the next medal. */
	sc = CG_VgLook_MedalDigitScale(size);
	return size + CG_VgLook_Width(va("%d", level), sc, 0.f, &cgs.media.limboFont2) * .5f + 1.f;
}

float CG_VgLook_Medal(float x, float y, float size, int skill, int level, float alpha)
{
	vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	vec4_t plate;
	vec4_t digit;
	char   num[16];   /* own buffer: va() has only two, callers use them too */
	float  sc, w, h;

	if (level < 1 || skill < 0 || skill >= SK_NUM_SKILLS)
	{
		return 0.f;
	}
	white[3] = alpha;
	trap_R_SetColor(white);
	CG_DrawPic(x, y, size, size, cgs.media.medals[skill]);
	trap_R_SetColor(NULL);

	/* The number on a dark plate at the lower right corner. The plate
	 * keeps the digit readable on the bright ribbon colours and on any
	 * map behind a translucent scoreboard. */
	Com_sprintf(num, sizeof(num), "%d", level);
	sc = CG_VgLook_MedalDigitScale(size);
	w   = CG_VgLook_Width(num, sc, 0.f, &cgs.media.limboFont2);
	h   = size * .36f;
	Vector4Copy(vg_lookCardDark, plate);
	plate[3] *= alpha;
	CG_FillRect(x + size - w * .5f - .8f, y + size - h, w + 1.6f, h, plate);
	Vector4Copy(vg_lookText, digit);
	digit[3] *= alpha;
	CG_Text_Paint_Ext(x + size - w * .5f, y + size - h * .14f, sc, sc, digit, num, 0, 0, 0, &cgs.media.limboFont2);
	return CG_VgLook_MedalWidth(size, level);
}
