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
 * cg_vg_chat.c - the redesigned in-game chat: history with metadata,
 * the three selectable looks A / B / C and the typing view. Why it
 * exists and how it hooks in: cg_vg_chat.h. User guide: docs/CHAT.md.
 *
 * Coordinates: the cgame's virtual 640x480 screen widened to the aspect
 * (Ccg_WideX(SCREEN_WIDTH) wide), like every 2D draw. All sizes below
 * are those units at the HUD editor's chat scale 100 % and the text
 * size cg_vgChatFontScale 1.0 (k = 1); they come from the 1920x1080
 * mockups divided by 2.25. Because the units are virtual, every size
 * follows the screen height by itself (720p, 1080p, 1440p look alike).
 */

#include "cg_vg_chat.h"
#include "cg_vg_look.h"

/* ---- history ------------------------------------------------------- */

/* Why 32: the longest view is 16 lines (cg_vgChatLines max), and the
 * C window's TEAM / FIRETEAM / ADMIN tabs filter, so a few more are kept
 * to still have lines of a quiet channel after a busy minute. */
#define VG_CHAT_HISTORY 32
#define VG_CHAT_TEXT    (MAX_SAY_TEXT + 64)
#define VG_CHAT_WRAP    4   /* at most 4 lines per message (150 chars) */

typedef struct
{
	int time;                           /* cg.time of arrival (fade) */
	char clock[8];                      /* local "HH:MM" of arrival */
	int channel;                        /* vg_chatChannel_t */
	int clientNum;                      /* sender, -1 = none (server line) */
	int team;                           /* sender's team at that moment */
	int cls;                            /* sender's class, -1 = no letter */
	qboolean mention;                   /* "@name" of this player (cg_teamChatMention) */
	char name[MAX_NAME_LENGTH + 8];     /* sender name, ^7 turned into ^* */
	char loc[64];                       /* team chat location, may be "" */
	char text[VG_CHAT_TEXT];            /* the message without "name: " */
} vg_chatMsg_t;

static vg_chatMsg_t vg_chatMsgs[VG_CHAT_HISTORY];
static int          vg_chatCount;   /* messages ever stored; newest = (count - 1) % N */

/* the description of the next CG_AddToTeamChat line (CG_VgChat_Hint) */
static struct
{
	qboolean set;
	int channel;
	int clientNum;
	qboolean mention;
	char loc[64];
	char text[VG_CHAT_TEXT];
} vg_chatHint;

/* ---- colours (mockup chat-common.css) ------------------------------ */

/* badge text / badge border / badge fill / left bar, per channel. The
 * ALL bar is replaced by the sender's team colour (mockup: an Axis
 * player's ALL line has a red bar). */
static vec4_t vg_chatBadgeText[VG_CHAT_CHANNELS] =
{
	{ .79f, .76f, .72f, 1.f }, { .56f, .76f, 1.f, 1.f }, { .91f, .765f, .353f, 1.f },
	{ .85f, .71f, 1.f, 1.f },  { .95f, .55f, .51f, 1.f }
};
static vec4_t vg_chatBadgeLine[VG_CHAT_CHANNELS] =
{
	{ .29f, .27f, .24f, 1.f }, { .17f, .35f, .56f, 1.f }, { .43f, .35f, .145f, 1.f },
	{ .42f, .25f, .63f, 1.f }, { .90f, .28f, .30f, 1.f }
};
static vec4_t vg_chatBadgeFill[VG_CHAT_CHANNELS] =
{
	{ 0.f, 0.f, 0.f, .45f },   { .17f, .35f, .56f, .30f }, { .43f, .35f, .145f, .30f },
	{ .42f, .25f, .63f, .30f }, { .60f, .11f, .11f, .30f }
};
static vec4_t vg_chatBar[VG_CHAT_CHANNELS] =
{
	{ .36f, .33f, .30f, 1.f }, { .36f, .64f, 1.f, 1.f }, { .91f, .765f, .353f, 1.f },
	{ .75f, .52f, .99f, 1.f }, { .90f, .28f, .30f, 1.f }
};
static vec4_t vg_chatNameAxis   = { 1.f, .48f, .43f, 1.f };
static vec4_t vg_chatNameAllies = { .50f, .71f, 1.f, 1.f };
static vec4_t vg_chatNameSpec   = { .79f, .76f, .72f, 1.f };
static vec4_t vg_chatRowBg      = { .039f, .035f, .031f, .78f };   /* rgba(10,9,8,.78) */

/* the badge words; _() marks them for the extractor, __() translates
 * where they are drawn (German: ALLE, TEAM, FIRETEAM, ADMIN, SERVER) */
static const char *vg_chatBadgeWord[VG_CHAT_CHANNELS] =
{
	_("ALL"), _("TEAM"), _("FIRETEAM"), _("ADMIN"), _("SERVER")
};

/* ---- storing ------------------------------------------------------- */

/**
 * @brief Copy a player name for the chat: "^7" becomes "^*" (back to the
 * base colour), so a name without own colours shows in its team colour
 * (mockup) while a coloured name keeps its colours.
 */
static void CG_VgChat_CopyName(char *dst, size_t size, const char *src)
{
	size_t n = 0;

	while (*src && n + 1 < size)
	{
		if (src[0] == Q_COLOR_ESCAPE && src[1] == COLOR_WHITE)
		{
			if (n + 2 >= size)
			{
				break;
			}
			dst[n++] = Q_COLOR_ESCAPE;
			dst[n++] = COLOR_NULL;
			src     += 2;
			continue;
		}
		dst[n++] = *src++;
	}
	dst[n] = '\0';
}

void CG_VgChat_Hint(int channel, int clientNum, const char *loc, const char *text, qboolean mention)
{
	vg_chatHint.set       = qtrue;
	vg_chatHint.channel   = (channel >= 0 && channel < VG_CHAT_CHANNELS) ? channel : VG_CHAT_ALL;
	vg_chatHint.clientNum = (clientNum >= 0 && clientNum < MAX_CLIENTS) ? clientNum : -1;
	vg_chatHint.mention   = mention;
	Q_strncpyz(vg_chatHint.loc, loc ? loc : "", sizeof(vg_chatHint.loc));
	Q_strncpyz(vg_chatHint.text, text ? text : "", sizeof(vg_chatHint.text));
}

const char *CG_VgChat_AfterName(const char *line, int clientNum)
{
	const char *name, *p;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return line;
	}
	/* the sender's name as the server wrote it, then "^7: " (G_Say
	 * builds "%c%c%s%c%c: %c%c" = ^7 name ^7 ": " ^colour). Search for the
	 * name first: a name may itself contain ": ". */
	name = cgs.clientinfo[clientNum].name;
	p    = name[0] ? strstr(line, name) : NULL;
	if (p)
	{
		p += strlen(name);
		if (Q_IsColorString(p))
		{
			p += 2;
		}
		if (p[0] == ':' && p[1] == ' ')
		{
			return p + 2;
		}
	}
	/* fallback: the first ": " */
	p = strstr(line, ": ");
	return p ? p + 2 : line;
}

void CG_VgChat_Capture(const char *str, int clientNum)
{
	vg_chatMsg_t *m = &vg_chatMsgs[vg_chatCount % VG_CHAT_HISTORY];
	qtime_t      qt;
	const char   *text;

	Com_Memset(m, 0, sizeof(*m));
	m->time = cg.time;
	trap_RealTime(&qt);
	Com_sprintf(m->clock, sizeof(m->clock), "%02i:%02i", qt.tm_hour, qt.tm_min);

	if (vg_chatHint.set)
	{
		m->channel   = vg_chatHint.channel;
		m->clientNum = vg_chatHint.clientNum;
		m->mention   = vg_chatHint.mention;
		Q_strncpyz(m->loc, vg_chatHint.loc, sizeof(m->loc));
		text = vg_chatHint.text;
	}
	else
	{
		/* no description: a line of an unknown path (HUD editor samples,
		 * Lua or future server texts). Keep it whole, as a player line
		 * without name or as a server line. */
		m->channel   = (clientNum >= 0 && clientNum < MAX_CLIENTS) ? VG_CHAT_ALL : VG_CHAT_SERVER;
		m->clientNum = -1;
		text         = str;
	}
	vg_chatHint.set = qfalse;

	/* skip leading blanks and, for player lines, one leading colour code:
	 * the server colours a message by channel (^2 all, ^5 team, ^3
	 * fireteam), the badge and the bar carry that now; the text itself
	 * stays the neutral colour. Server / admin lines keep their colours
	 * (their first code is part of the text, e.g. "^3mute:^7 ..."). */
	while (*text == ' ')
	{
		text++;
	}
	if (m->clientNum >= 0 && Q_IsColorString(text))
	{
		char chCol = text[1];

		text += 2;
		/* the same code twice (seen for console "say": "^2^2text") */
		while (Q_IsColorString(text) && text[1] == chCol)
		{
			text += 2;
		}
	}
	Q_strncpyz(m->text, text, sizeof(m->text));
	/* the location comes coloured (CG_BuildLocationString); the new
	 * looks show it muted, so its colours go */
	Q_CleanStr(m->loc);

	m->cls  = -1;
	m->team = TEAM_FREE;
	if (m->clientNum >= 0)
	{
		clientInfo_t *ci = &cgs.clientinfo[m->clientNum];

		CG_VgChat_CopyName(m->name, sizeof(m->name), ci->name);
		m->team = ci->team;
		/* a class letter only for players in a team: spectators have
		 * none, and the class field keeps the last team's value */
		if (ci->team == TEAM_AXIS || ci->team == TEAM_ALLIES)
		{
			m->cls = ci->cls;
		}
	}
	vg_chatCount++;
}

/* ---- typing state (published by the ui, src/ui/ui_vg_chat.c) ------- */

qboolean CG_VgChat_Typing(void)
{
	char buf[8];

	/* both: the cvar alone could stay "1" after an unusual close (vid
	 * restart, disconnect); the key catcher alone is set by every ui menu */
	if (!(trap_Key_GetCatcher() & KEYCATCH_UI))
	{
		return qfalse;
	}
	trap_Cvar_VariableStringBuffer("ui_vgchat_open", buf, sizeof(buf));
	return buf[0] == '1';
}

/**
 * @brief The channel being typed in: cg_messageType 1 all, 2 team,
 * 3 fireteam (set by CG_MessageMode_f and /vg_chatchannel).
 */
static int CG_VgChat_TypingChannel(void)
{
	char buf[8];

	trap_Cvar_VariableStringBuffer("cg_messageType", buf, sizeof(buf));
	switch (Q_atoi(buf))
	{
	case 2:
		return VG_CHAT_TEAM;
	case 3:
		return VG_CHAT_FIRETEAM;
	default:
		return VG_CHAT_ALL;
	}
}

void CG_VgChat_Channel_f(void)
{
	char     arg[16];
	int      type;
	qboolean ft = (CG_IsOnFireteam(cg.clientNum) != NULL && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR);
	char     buf[8];

	trap_Argv(1, arg, sizeof(arg));
	trap_Cvar_VariableStringBuffer("cg_messageType", buf, sizeof(buf));
	type = Q_atoi(buf);
	if (type < 1 || type > 3)
	{
		type = 1;
	}

	if (!Q_stricmp(arg, "all"))
	{
		type = 1;
	}
	else if (!Q_stricmp(arg, "team"))
	{
		type = 2;
	}
	else if (!Q_stricmp(arg, "fireteam"))
	{
		/* like CG_MessageMode_f (messagemode3): no fireteam -> team */
		type = ft ? 3 : 2;
	}
	else
	{
		/* "next" (TAB): all -> team -> fireteam -> all; fireteam is
		 * skipped when the player is in none (the server would drop the
		 * message: G_SayTo needs a fireteam for SAY_BUDDY) */
		type = type % 3 + 1;
		if (type == 3 && !ft)
		{
			type = 1;
		}
	}
	trap_Cvar_Set("cg_messageType", va("%i", type));
}

void CG_VgChat_Tab_f(void)
{
	char arg[16];
	int  tab = cg_vgChatTab.integer;

	trap_Argv(1, arg, sizeof(arg));
	if (!Q_stricmp(arg, "all"))
	{
		tab = 0;
	}
	else if (!Q_stricmp(arg, "team"))
	{
		tab = 1;
	}
	else if (!Q_stricmp(arg, "fireteam"))
	{
		tab = 2;
	}
	else if (!Q_stricmp(arg, "admin"))
	{
		tab = 3;
	}
	else if (!Q_stricmp(arg, "prev"))
	{
		tab = (tab + 3) % 4;
	}
	else
	{
		tab = (tab + 1) % 4;
	}
	trap_Cvar_Set("cg_vgChatTab", va("%i", tab));
}

/* ---- text helpers -------------------------------------------------- */

/**
 * @brief Font scale whose capital "A" is capH units high: the mockups
 * give letter heights, the fonts have different glyph sizes.
 */
static float CG_VgChat_Scale(fontHelper_t *font, float capH)
{
	static float h1[2];
	int          i = (font == &cgs.media.limboFont2) ? 1 : 0;

	if (h1[i] <= 0.f)
	{
		h1[i] = CG_Text_Height_Ext_Float("A", 1.f, 0, font);
		if (h1[i] <= 0.f)
		{
			return capH * .05f;
		}
	}
	return capH / h1[i];
}

/**
 * @brief Width of one printed character at s (colour codes are 0).
 */
static float CG_VgChat_CharW(const char *s, float scale, fontHelper_t *font)
{
	return Q_UTF8_GetGlyph(font, s)->xSkip * scale * Q_UTF8_GlyphScale(font);
}

/**
 * @brief Word wrap of a message: the first line has firstW units (the
 * badge / name prefix takes the rest), every further line restW. A line
 * after a break starts with the last colour code, so a coloured word
 * that wraps keeps its colour. Returns the number of lines (>= 1).
 */
static int CG_VgChat_Wrap(const char *text, float scale, fontHelper_t *font, float firstW, float restW,
                          char out[VG_CHAT_WRAP][VG_CHAT_TEXT])
{
	int        n       = 0;
	const char *s      = text;
	char       lastCol = 0;     /* colour in effect at the scan position */

	for (;;)
	{
		const char *p       = s;
		const char *brk     = NULL;     /* last blank of this line */
		char       brkCol   = 0;        /* colour in effect at that blank */
		char       startCol = lastCol;  /* colour this line starts with */
		float      avail    = n ? restW : firstW;
		float      w        = 0.f;
		char       *o       = out[n];
		size_t     len      = 0;

		if (avail < 8.f)
		{
			avail = 8.f;
		}
		while (*p)
		{
			if (Q_IsColorString(p))
			{
				lastCol = p[1];
				p      += 2;
				continue;
			}
			if (*p == ' ')
			{
				brk    = p;
				brkCol = lastCol;
			}
			w += CG_VgChat_CharW(p, scale, font);
			if (w > avail && p > s)
			{
				break;
			}
			p += Q_UTF8_Width(p);
		}

		if (*p)
		{
			if (n + 1 >= VG_CHAT_WRAP)
			{
				/* the last allowed line takes the rest; it is cut to its
				 * width when drawn */
				p = s + strlen(s);
			}
			else if (brk && brk > s)
			{
				/* break at the blank (dropped), not inside the word */
				p       = brk;
				lastCol = brkCol;
			}
		}

		/* a wrapped line starts with the colour the text had there, so a
		 * coloured word that wraps keeps its colour */
		o[0] = '\0';
		if (n && startCol)
		{
			o[0] = Q_COLOR_ESCAPE;
			o[1] = startCol;
			o[2] = '\0';
			len  = 2;
		}
		if ((size_t)(p - s) + len >= VG_CHAT_TEXT)
		{
			p = s + (VG_CHAT_TEXT - len - 1);
		}
		Q_strncpyz(o + len, s, (int)(p - s) + 1);
		n++;

		while (*p == ' ')
		{
			p++;
		}
		if (!*p || n >= VG_CHAT_WRAP)
		{
			break;
		}
		s = p;
	}
	return n;
}

/**
 * @brief Width of a spaced small-caps label (badge, tab, key cap).
 */
static float CG_VgChat_LabelW(const char *text, float cap, float spacing)
{
	return CG_VgLook_Width(text, CG_VgChat_Scale(&cgs.media.limboFont2, cap), spacing, &cgs.media.limboFont2);
}

/**
 * @brief Draw a spaced small-caps label with its baseline at y.
 */
static void CG_VgChat_Label(float x, float y, const char *text, float cap, float spacing, const float *color)
{
	CG_Text_Paint_Ext(x, y, CG_VgChat_Scale(&cgs.media.limboFont2, cap), CG_VgChat_Scale(&cgs.media.limboFont2, cap),
	                  (float *)color, text, spacing, 0, ITEM_TEXTSTYLE_NORMAL, &cgs.media.limboFont2);
}

/**
 * @brief Colour with its alpha multiplied (fading lines).
 */
static float *CG_VgChat_Alpha(const float *in, float a)
{
	static vec4_t ring[8];
	static int    slot;
	float         *c = ring[slot++ & 7];

	Vector4Copy(in, c);
	c[3] *= a;
	return c;
}

/**
 * @brief A small arrow made of stacked rectangles (the fonts are
 * Latin-1 and have no arrow glyph): dir 0 = up, 1 = right.
 */
static void CG_VgChat_Arrow(float x, float y, float size, int dir, const float *color)
{
	int   i;
	float step = size / 4.f;

	for (i = 0; i < 4; i++)
	{
		float len = step * (1 + i * 2) * .5f;

		if (dir == 0)
		{
			/* tip at the top centre */
			CG_FillRect(x + size * .5f - len * .5f, y + i * step * .5f, len, step * .5f, color);
		}
		else
		{
			/* tip at the right centre */
			CG_FillRect(x + i * step * .5f, y + size * .5f - (size - i * step) * .5f, step * .5f, size - i * step, color);
		}
	}
	if (dir == 0)
	{
		CG_FillRect(x + size * .5f - step * .25f, y + size * .5f, step * .5f, size * .5f, color);
	}
}

/* ---- text size (cg_vgChatFontScale) --------------------------------- */

/* Range of the text size. Why these limits: below 0.75 the badges'
 * small caps (2.9 units cap height at 1.0) fall under 2 units and turn
 * into dots even at 1440p; above 2.0 a single B row is 24 units high and
 * the typing view alone takes over a third of a 4:3 screen. */
#define VG_CHAT_FONTSCALE_MIN 0.75f
#define VG_CHAT_FONTSCALE_MAX 2.0f

/* How wide the text size may widen the chat: at most half the screen
 * (but never narrower than the player's own HUD box). Why: a bigger
 * font in the same box would wrap every second word; growing without a
 * limit would put the chat over the crosshair area in the middle. */
#define VG_CHAT_MAXW_FRAC     0.5f

float CG_VgChat_FontScale(void)
{
	/* clamped here and not in the cvar table: a hand-edited config or
	 * "/cg_vgChatFontScale 5" must never blow the chat over the screen */
	return Com_Clamp(VG_CHAT_FONTSCALE_MIN, VG_CHAT_FONTSCALE_MAX, cg_vgChatFontScale.value);
}

/**
 * @brief Chat width for a box of width w at text size fs: the box grows
 * with the text (same words per line as at 1.0), at most to
 * VG_CHAT_MAXW_FRAC of the screen, never narrower than the box itself
 * (a smaller text keeps the player's box).
 */
static float CG_VgChat_GrowW(float w, float fs)
{
	float limit = MAX(w, Ccg_WideX(SCREEN_WIDTH) * VG_CHAT_MAXW_FRAC);

	return MIN(MAX(w, w * fs), limit);
}

void CG_VgChat_ClassicComp(const hudComponent_t *in, hudComponent_t *out)
{
	float fs = CG_VgChat_FontScale();
	float bottom, h;

	*out = *in;
	/* the stock code takes its font size from comp->scale
	 * (CG_ComputeScale = hardScale * scale / 100): the text size is a
	 * factor on it, so the HUD editor's own scale still counts */
	out->scale = in->scale * fs;
	/* the box grows UPWARDS by the same factor (its bottom stays where
	 * the HUD put it, above the bottom-left HUD block): the stock code
	 * fits location.h / lineHeight lines into it, so the player keeps
	 * the same number of lines instead of losing them to the bigger
	 * font. Never above the screen's top (fewer lines then). */
	bottom = in->location.y + in->location.h;
	h      = MIN(in->location.h * fs, bottom - 4.f);
	if (h < in->location.h)
	{
		h = in->location.h;
	}
	out->location.h = h;
	out->location.y = bottom - h;
	/* and wider, so a line holds the same characters (limit: half the
	 * screen) */
	out->location.w = CG_VgChat_GrowW(in->location.w, fs);
}

/* ---- the zone: where the chat may draw ----------------------------- */

typedef struct
{
	float x, w;         /* left edge, width */
	float bottom;       /* lowest y (the chat grows upwards from here) */
	float top;          /* highest y it may reach */
	float k;            /* size factor: HUD editor's chat scale x cg_vgChatFontScale */
} vg_chatZone_t;

/**
 * @brief The chat zone from the HUD editor's chat box: anchored at the
 * box's bottom-left corner, growing upwards. Owner rule: it never covers
 * the bottom-left HUD block (health, stamina, head, skills, XP...): when
 * the box overlaps one of those components the chat moves up above it.
 * The kill / objective popups keep their own zone above: the chat stops
 * below them (fewer lines instead of covering them).
 */
static void CG_VgChat_GetZone(hudComponent_t *comp, vg_chatZone_t *z)
{
	hudStucture_t  *hud = CG_GetActiveHUD();
	hudComponent_t *block[17];
	hudComponent_t *above[5];
	float          W = Ccg_WideX(SCREEN_WIDTH);
	int            i, pass;

	block[0]  = &hud->staminabar;
	block[1]  = &hud->breathbar;
	block[2]  = &hud->healthbar;
	block[3]  = &hud->healthtext;
	block[4]  = &hud->xptext;
	block[5]  = &hud->ranktext;
	block[6]  = &hud->statsdisplay;
	block[7]  = &hud->hudhead;
	block[8]  = &hud->livesleft;
	block[9]  = &hud->sprinttext;
	block[10] = &hud->breathtext;
	block[11] = &hud->objectives;
	block[12] = &hud->weaponicon;
	block[13] = &hud->weaponammo;
	block[14] = &hud->weaponheatbar;
	block[15] = &hud->clipbar;
	block[16] = &hud->powerups;
	above[0]  = &hud->popupmessages;
	above[1]  = &hud->popupmessages2;
	above[2]  = &hud->popupmessages3;
	above[3]  = &hud->popupmessages4;
	above[4]  = &hud->pmitemsbig;

	/* k = the HUD editor's chat scale times the player's text size
	 * (cg_vgChatFontScale). Every size of the looks is "units * k", so
	 * one factor scales text, rows, badges, class letter, time, padding,
	 * window header and the typing view together. */
	z->k = Com_Clamp(.6f, 1.8f, comp->scale / 100.f) * CG_VgChat_FontScale();
	z->x = comp->location.x;
	/* the new looks need some width for badge + name + text: at least
	 * 260 units at scale 1.0 (the default box is 364); a bigger text
	 * widens the chat with it (CG_VgChat_GrowW: at most half the
	 * screen), never past the screen */
	z->w = CG_VgChat_GrowW(MAX(comp->location.w, 260.f * Com_Clamp(.6f, 1.8f, comp->scale / 100.f)),
	                       CG_VgChat_FontScale());
	if (z->x + z->w > W - 4.f)
	{
		z->w = MAX(80.f, W - 4.f - z->x);
	}
	z->bottom = comp->location.y + comp->location.h;
	z->top    = 4.f;

	/* move up above every HUD block component that shares columns with
	 * the chat and reaches into its lowest 40 units (a few passes: one
	 * move can meet the next component) */
	for (pass = 0; pass < 4; pass++)
	{
		qboolean moved = qfalse;

		for (i = 0; i < (int)ARRAY_LEN(block); i++)
		{
			rectDef_t *r = &block[i]->location;

			if (!block[i]->visible || r->w <= 0.f || r->h <= 0.f)
			{
				continue;
			}
			if (r->x >= z->x + z->w || r->x + r->w <= z->x)
			{
				continue;   /* other columns */
			}
			if (r->y >= z->bottom || r->y + r->h <= z->bottom - 40.f * z->k)
			{
				continue;   /* not in the chat's lowest rows */
			}
			z->bottom = r->y - 3.f;
			moved     = qtrue;
		}
		if (!moved)
		{
			break;
		}
	}

	/* the popup zone above: lowest popup box that ends above the chat */
	for (i = 0; i < (int)ARRAY_LEN(above); i++)
	{
		rectDef_t *r = &above[i]->location;

		if (!above[i]->visible || r->w <= 0.f || r->h <= 0.f)
		{
			continue;
		}
		if (r->x >= z->x + z->w || r->x + r->w <= z->x)
		{
			continue;
		}
		if (r->y + r->h <= z->bottom && r->y + r->h + 3.f > z->top)
		{
			z->top = r->y + r->h + 3.f;
		}
	}
	/* never less than two rows of room (a box moved to the very top).
	 * Why this is enough for a big text size: the zone keeps its bottom
	 * (above the HUD block) and the history only takes the rows that
	 * fit below z->top, so a larger font shows FEWER lines instead of
	 * growing into the popups or over the HUD block. */
	if (z->bottom - z->top < 30.f * z->k)
	{
		z->top = z->bottom - 30.f * z->k;
	}
}

/* ---- one message row ----------------------------------------------- */

/* the look of one style: sizes in units at k = 1 */
typedef struct
{
	float padY;         /* space above and below the text */
	float lineH;        /* height of one text line */
	float bodyCap;      /* cap height of name and text */
	float bar;          /* width of the left colour bar */
	float badgeCap;     /* cap height of the channel badge */
	qboolean rowBg;     /* own dark row behind every message (A) */
	qboolean time;      /* HH:MM column */
	qboolean cls;       /* class letter box */
	int textStyle;      /* shadow (B: no background, so a shadow) */
} vg_chatLook_t;

/**
 * @brief The look of a style with the player's switches applied
 * (cg_vgChatTimestamps, cg_vgChatClass, cg_vgChatBackground).
 */
static void CG_VgChat_GetLook(int style, vg_chatLook_t *l)
{
	Com_Memset(l, 0, sizeof(*l));
	if (style == VG_CHATSTYLE_MINIMAL)
	{
		/* B: minimal - no time, no class, no row background (mockup) */
		l->padY      = 1.4f;
		l->lineH     = 9.2f;
		l->bodyCap   = 5.6f;
		l->bar       = .9f;
		l->badgeCap  = 2.9f;
		l->textStyle = ITEM_TEXTSTYLE_SHADOWED;
		return;
	}
	l->padY      = (style == VG_CHATSTYLE_ROWS) ? 3.4f : 1.6f;
	l->lineH     = 9.4f;
	l->bodyCap   = 5.6f;
	l->bar       = 1.3f;
	l->badgeCap  = 3.1f;
	l->rowBg     = (style == VG_CHATSTYLE_ROWS && cg_vgChatBackground.integer);
	l->time      = cg_vgChatTimestamps.integer ? qtrue : qfalse;
	l->cls       = cg_vgChatClass.integer ? qtrue : qfalse;
	l->textStyle = l->rowBg ? ITEM_TEXTSTYLE_NORMAL : ITEM_TEXTSTYLE_SHADOWED;
}

/**
 * @brief Measure (draw = qfalse) or draw one message whose row ends at
 * yBottom. Returns the row height.
 */
static float CG_VgChat_Row(const vg_chatMsg_t *m, const vg_chatLook_t *l, float x, float yBottom, float w,
                           float k, float alpha, qboolean draw)
{
	fontHelper_t *body     = &cgs.media.limboFont1;
	float        bodyScale = CG_VgChat_Scale(body, l->bodyCap * k);
	float        lineH     = l->lineH * k;
	float        padY      = l->padY * k;
	float        bcap      = l->badgeCap * k;
	float        bsp       = .9f * k;            /* badge letter spacing */
	float        cx        = x + l->bar + 4.f * k;
	float        nameX, textX, prefixEnd;
	float        y, h, firstBase;
	char         lines[VG_CHAT_WRAP][VG_CHAT_TEXT];
	char         nameBuf[MAX_NAME_LENGTH + 80];
	const char   *badge    = __(vg_chatBadgeWord[m->channel]);
	float        badgeW    = CG_VgChat_LabelW(badge, bcap, bsp) + 4.f * k;
	float        badgeH    = bcap + 3.4f * k;
	float        clsBox    = 7.2f * k;
	int          n, i;
	const float  *nameCol;

	/* prefix: [time] [badge] [class] name: */
	if (l->time)
	{
		cx += 18.f * k;
	}
	cx   += badgeW + 3.f * k;
	nameX = cx;
	if (l->cls && m->cls >= 0)
	{
		nameX += clsBox + 2.5f * k;
	}

	nameBuf[0] = '\0';
	if (m->clientNum >= 0)
	{
		Com_sprintf(nameBuf, sizeof(nameBuf), "%s^*:", m->name);
	}
	prefixEnd = nameX;
	if (nameBuf[0])
	{
		prefixEnd += CG_Text_Width_Ext_Float(nameBuf, bodyScale, 0, body) + 3.f * k;
		if (m->loc[0])
		{
			prefixEnd += CG_Text_Width_Ext_Float(va("(%s)", m->loc), bodyScale * .8f, 0, body) + 3.f * k;
		}
	}
	textX = prefixEnd;

	/* wrap: continuation lines start under the name (hanging indent) */
	n = CG_VgChat_Wrap(m->text, bodyScale, body, x + w - 4.f * k - textX, x + w - 4.f * k - cx, lines);
	h = padY * 2.f + lineH * n;

	if (!draw)
	{
		return h;
	}

	y         = yBottom - h;
	firstBase = y + padY + lineH * .5f + l->bodyCap * k * .5f;

	/* row background: dark, fading to the right (CSS gradient
	 * rgba(10,9,8,.78) -> .55 at 70 % -> 0), as 12 slices */
	if (l->rowBg)
	{
		for (i = 0; i < 12; i++)
		{
			float f = (i + .5f) / 12.f;
			float a = f < .7f ? 1.f - .3f * (f / .7f) : .7f * (1.f - (f - .7f) / .3f);

			CG_FillRect(x + w * i / 12.f, y, w / 12.f + .05f, h, CG_VgChat_Alpha(vg_chatRowBg, a * alpha));
		}
	}

	/* left bar: channel colour; ALL lines in the sender's team colour,
	 * a line that mentions this player in the warning yellow */
	{
		const float *bar = vg_chatBar[m->channel];

		if (m->channel == VG_CHAT_ALL && m->clientNum >= 0)
		{
			bar = (m->team == TEAM_AXIS) ? vg_chatNameAxis : (m->team == TEAM_ALLIES) ? vg_chatNameAllies : vg_chatBar[VG_CHAT_ALL];
		}
		if (m->mention)
		{
			bar = vg_lookBot;
		}
		CG_FillRect(x, l->rowBg ? y : y + padY * .5f, m->mention ? l->bar * 2.f : l->bar, l->rowBg ? h : h - padY,
		            CG_VgChat_Alpha(bar, alpha));
	}

	cx = x + l->bar + 4.f * k;
	if (l->time)
	{
		CG_VgChat_Label(cx, firstBase - .4f * k, m->clock, 3.0f * k, .3f * k, CG_VgChat_Alpha(vg_lookMuted, alpha * .8f));
		cx += 18.f * k;
	}

	/* channel badge */
	{
		float by = firstBase - l->bodyCap * k * .5f - badgeH * .5f - .4f * k;

		CG_FillRect(cx, by, badgeW, badgeH, CG_VgChat_Alpha(vg_chatBadgeFill[m->channel], alpha));
		CG_DrawRect_FixedBorder(cx, by, badgeW, badgeH, 1, CG_VgChat_Alpha(vg_chatBadgeLine[m->channel], alpha));
		CG_VgChat_Label(cx + 2.f * k + bsp * .5f, by + badgeH * .5f + bcap * .5f, badge, bcap, bsp,
		                CG_VgChat_Alpha(vg_chatBadgeText[m->channel], alpha));
		cx += badgeW + 3.f * k;
	}

	/* class letter box (S M E F C) */
	if (l->cls && m->cls >= 0)
	{
		static const char *letters = "SMEFC";
		float             by       = firstBase - l->bodyCap * k * .5f - clsBox * .5f;
		char              letter[2];

		letter[0] = (m->cls >= 0 && m->cls < 5) ? letters[m->cls] : '?';
		letter[1] = '\0';
		CG_DrawRect_FixedBorder(cx, by, clsBox, clsBox, 1, CG_VgChat_Alpha(vg_lookDim, alpha));
		CG_Text_Paint_Ext(cx + clsBox * .5f - CG_VgChat_LabelW(letter, 3.4f * k, 0.f) * .5f, by + clsBox * .5f + 1.7f * k,
		                  CG_VgChat_Scale(&cgs.media.limboFont2, 3.4f * k), CG_VgChat_Scale(&cgs.media.limboFont2, 3.4f * k),
		                  CG_VgChat_Alpha(vg_lookMuted, alpha), letter, 0, 0, ITEM_TEXTSTYLE_NORMAL, &cgs.media.limboFont2);
	}

	/* name in team colour (own colour codes still win), location dim */
	if (nameBuf[0])
	{
		float nx = nameX;

		nameCol = (m->team == TEAM_AXIS) ? vg_chatNameAxis : (m->team == TEAM_ALLIES) ? vg_chatNameAllies : vg_chatNameSpec;
		CG_Text_Paint_Ext(nx, firstBase, bodyScale, bodyScale, CG_VgChat_Alpha(nameCol, alpha), m->name, 0, 0, l->textStyle, body);
		nx += CG_Text_Width_Ext_Float(m->name, bodyScale, 0, body);
		if (m->loc[0])
		{
			nx += 2.f * k;
			CG_Text_Paint_Ext(nx, firstBase, bodyScale * .8f, bodyScale * .8f, CG_VgChat_Alpha(vg_lookMuted, alpha),
			                  va("(%s^*)", m->loc), 0, 0, l->textStyle, body);
			nx += CG_Text_Width_Ext_Float(va("(%s)", m->loc), bodyScale * .8f, 0, body);
		}
		CG_Text_Paint_Ext(nx, firstBase, bodyScale, bodyScale, CG_VgChat_Alpha(nameCol, alpha), ":", 0, 0, l->textStyle, body);
	}

	/* the text; server lines a little dimmer (mockup) */
	for (i = 0; i < n; i++)
	{
		const float *col = (m->channel == VG_CHAT_SERVER) ? vg_lookLabel : vg_lookText;
		float       lx   = i ? x + l->bar + 4.f * k + (nameX - (x + l->bar + 4.f * k)) : textX;
		float       maxW = x + w - 4.f * k - lx;
		char        *s   = lines[i];

		/* the last line may still be too long: cut it to its width */
		while (*s && CG_Text_Width_Ext_Float(s, bodyScale, 0, body) > maxW)
		{
			size_t len = strlen(s);

			s[len - 1] = '\0';
			if (len >= 2 && s[len - 2] == Q_COLOR_ESCAPE)
			{
				s[len - 2] = '\0';
			}
		}
		CG_Text_Paint_Ext(lx, firstBase + lineH * i, bodyScale, bodyScale, CG_VgChat_Alpha(col, alpha), s, 0, 0, l->textStyle, body);
	}
	return h;
}

/* ---- visibility of a message --------------------------------------- */

/**
 * @brief Opacity of a message: full until cg_teamChatTime minus
 * cg_vgChatFadeTime, then fading to 0 (time); and the owner's "older
 * lines fade out": from the 3rd newest line on a little less each
 * (mockup opacity .92 / .70 / .45). typing: the whole history, no fade.
 */
static float CG_VgChat_MsgAlpha(const vg_chatMsg_t *m, int age, qboolean typing)
{
	float a = 1.f;

	if (!typing)
	{
		int life = cg_teamChatTime.integer;
		int fade = cg_vgChatFadeTime.integer;
		int t    = cg.time - m->time;

		if (life <= 0 || t >= life || t < 0)
		{
			return 0.f;
		}
		if (fade > life)
		{
			fade = life;
		}
		if (fade > 0 && t > life - fade)
		{
			a = (float)(life - t) / (float)fade;
		}
	}
	if (age >= 3)
	{
		a *= MAX(.45f, 1.f - (age - 2) * .2f);
	}
	return a;
}

/**
 * @brief Does a message belong to the C window's tab (0 all, 1 team,
 * 2 fireteam, 3 admin)?
 */
static qboolean CG_VgChat_InTab(const vg_chatMsg_t *m, int tab)
{
	switch (tab)
	{
	case 1:
		return m->channel == VG_CHAT_TEAM;
	case 2:
		return m->channel == VG_CHAT_FIRETEAM;
	case 3:
		return m->channel == VG_CHAT_ADMIN;
	default:
		return qtrue;
	}
}

/* ---- the history block (all styles) -------------------------------- */

/**
 * @brief Key name of the first key bound to a command, upper case
 * ("T"), or "" when unbound.
 */
static void CG_VgChat_KeyFor(const char *cmd, char *out, int size)
{
	int k1 = -1, k2 = -1;

	out[0] = '\0';
	trap_Key_KeysForBinding(cmd, &k1, &k2);
	if (k1 != -1)
	{
		trap_Key_KeynumToStringBuf(k1, out, size);
		Q_strupr(out);
	}
}

/**
 * @brief Draw the history (newest at the bottom, at most
 * cg_vgChatLines, never above z->top). yBottom: lowest y of the block.
 * Returns the top y it used.
 */
static float CG_VgChat_History(const vg_chatZone_t *z, float yBottom, int style, qboolean typing)
{
	vg_chatLook_t look;
	float         k       = z->k;
	int           maxRows = (int)Com_Clamp(1, 16, cg_vgChatLines.integer);
	int           idx[16];
	float         hgt[16];
	float         alp[16];
	int           rows    = 0;
	int           tab     = (style == VG_CHATSTYLE_WINDOW) ? (int)Com_Clamp(0, 3, cg_vgChatTab.integer) : 0;
	float         headH   = (style == VG_CHATSTYLE_WINDOW) ? 15.f * k : 0.f;
	float         padB    = (style == VG_CHATSTYLE_WINDOW) ? 3.f * k : 0.f;
	float         gap     = (style == VG_CHATSTYLE_ROWS) ? 2.f * k : 0.f;
	float         room    = yBottom - z->top - headH - padB * 2.f;
	float         used    = 0.f, winA = 0.f;
	int           i, age = 0;

	CG_VgChat_GetLook(style, &look);

	/* collect the newest visible messages that fit */
	for (i = vg_chatCount - 1; i >= 0 && i >= vg_chatCount - VG_CHAT_HISTORY && rows < maxRows; i--)
	{
		const vg_chatMsg_t *m = &vg_chatMsgs[i % VG_CHAT_HISTORY];
		float              a, h;

		if (!CG_VgChat_InTab(m, tab))
		{
			continue;
		}
		a = CG_VgChat_MsgAlpha(m, age, typing);
		if (a <= 0.f)
		{
			break;      /* older ones are even older */
		}
		h = CG_VgChat_Row(m, &look, z->x + padB, 0.f, z->w - padB * 2.f, k, a, qfalse);
		if (used + h + (rows ? gap : 0.f) > room)
		{
			break;
		}
		used     += h + (rows ? gap : 0.f);
		idx[rows] = i;
		hgt[rows] = h;
		alp[rows] = a;
		winA      = MAX(winA, a);
		rows++;
		age++;
	}

	if (style == VG_CHATSTYLE_WINDOW)
	{
		/* the window: shown while a line is visible, always while typing.
		 * Its body has the room of all cg_vgChatLines (stable size, the
		 * mockup's empty top area) as far as the zone allows. */
		float bodyH = MIN(room, MAX(used, (look.padY * 2.f + look.lineH) * k * maxRows));
		float top   = yBottom - padB * 2.f - bodyH - headH;
		float wa    = typing ? 1.f : winA;
		float tx;
		char  hint[64];
		int   t;

		if (wa <= 0.f)
		{
			return yBottom;
		}
		if (cg_vgChatBackground.integer)
		{
			CG_FillRect(z->x, top, z->w, yBottom - top, CG_VgChat_Alpha(vg_chatRowBg, .92f * wa));
			CG_DrawRect_FixedBorder(z->x, top, z->w, yBottom - top, 1, CG_VgChat_Alpha(vg_lookBorder, wa));
		}
		CG_FillRect(z->x, top, z->w, headH, CG_VgChat_Alpha(vg_lookCard, wa));
		CG_FillRect(z->x, top + headH - .5f, z->w, .5f, CG_VgChat_Alpha(vg_lookBorder, wa));

		/* tabs ALL TEAM FIRETEAM ADMIN; the active one white with the red
		 * underline (mockup .cbar span.on) */
		tx = z->x + 2.f * k;
		for (t = 0; t < 4; t++)
		{
			static const int tabCh[4] = { VG_CHAT_ALL, VG_CHAT_TEAM, VG_CHAT_FIRETEAM, VG_CHAT_ADMIN };
			const char       *word    = __(vg_chatBadgeWord[tabCh[t]]);
			float            tw       = CG_VgChat_LabelW(word, 3.1f * k, 1.3f * k) + 12.f * k;

			CG_VgChat_Label(tx + 6.f * k, top + headH * .5f + 1.55f * k, word, 3.1f * k, 1.3f * k,
			                CG_VgChat_Alpha(t == tab ? colorWhite : vg_lookMuted, wa));
			if (t == tab)
			{
				CG_FillRect(tx, top + headH - 1.f * k, tw, 1.f * k, CG_VgChat_Alpha(vg_lookRed, wa));
			}
			tx += tw;
		}

		/* right: which keys do what (real binds, so a rebound key shows) */
		if (typing)
		{
			Q_strncpyz(hint, __("PGUP / PGDN = FILTER"), sizeof(hint));
		}
		else
		{
			char kAll[16], kTeam[16];

			CG_VgChat_KeyFor("messagemode", kAll, sizeof(kAll));
			CG_VgChat_KeyFor("messagemode2", kTeam, sizeof(kTeam));
			hint[0] = '\0';
			if (kAll[0] && kTeam[0])
			{
				Com_sprintf(hint, sizeof(hint), "%s = %s \xc2\xb7 %s = %s", kAll, __("ALL"), kTeam, __("TEAM"));
			}
		}
		if (hint[0])
		{
			float hw = CG_VgChat_LabelW(hint, 2.8f * k, .9f * k);

			if (tx + hw + 6.f * k < z->x + z->w)
			{
				CG_VgChat_Label(z->x + z->w - 5.f * k - hw, top + headH * .5f + 1.4f * k, hint, 2.8f * k, .9f * k,
				                CG_VgChat_Alpha(vg_lookDim, wa));
			}
		}
	}

	/* rows from the bottom up */
	{
		float y = yBottom - padB;

		for (i = 0; i < rows; i++)
		{
			CG_VgChat_Row(&vg_chatMsgs[idx[i] % VG_CHAT_HISTORY], &look, z->x + padB, y, z->w - padB * 2.f, k, alp[i], qtrue);
			y -= hgt[i] + gap;
		}
		return y;
	}
}

/* ---- HUD entry ------------------------------------------------------ */

qboolean CG_VgChat_DrawHud(hudComponent_t *comp)
{
	vg_chatZone_t z;
	int           style = cg_vgChatStyle.integer;

	if (CG_VgChat_Typing())
	{
		/* the typing view draws the chat (CG_VgChat_DrawTyping) */
		return qtrue;
	}
	if (style < VG_CHATSTYLE_ROWS || style > VG_CHATSTYLE_WINDOW)
	{
		return qfalse;  /* classic: the stock lines */
	}
	CG_VgChat_GetZone(comp, &z);
	CG_VgChat_History(&z, z.bottom, style, qfalse);
	return qtrue;
}

/* ---- typing view ---------------------------------------------------- */

/**
 * @brief Key cap + label of the hint row; returns the width used.
 * draw = qfalse only measures.
 */
static float CG_VgChat_KeyHint(float x, float y, float k, const char *key, int arrow, const char *label, qboolean draw)
{
	float cap = 2.9f * k, sp = .9f * k;
	float kw  = arrow ? 7.4f * k : CG_VgChat_LabelW(key, cap, sp) + 4.5f * k;
	float kh  = 7.f * k;
	float lw  = CG_VgChat_LabelW(label, cap, sp);

	if (draw)
	{
		CG_FillRect(x, y, kw, kh, vg_lookCardDark);
		CG_DrawRect_FixedBorder(x, y, kw, kh, 1, vg_lookDim);
		if (arrow)
		{
			CG_VgChat_Arrow(x + kw * .5f - 2.f * k, y + kh * .5f - 2.f * k, 4.f * k, 0, vg_lookText);
		}
		else
		{
			CG_VgChat_Label(x + 2.25f * k + sp * .5f, y + kh * .5f + cap * .5f, key, cap, sp, vg_lookText);
		}
		CG_VgChat_Label(x + kw + 2.5f * k, y + kh * .5f + cap * .5f, label, cap, sp, vg_lookLabel);
	}
	return kw + 2.5f * k + lw + 8.f * k;
}

void CG_VgChat_DrawTyping(void)
{
	vg_chatZone_t  z;
	hudComponent_t *comp;
	int            style, ch, t;
	float          k, y, x, inH, tabsH, hintsH;
	char           text[1024];
	char           cur[32];
	int            cursorPos = -1, maxChars = 0;
	qboolean       ft;

	if (!CG_VgChat_Typing() || !cg.snap)
	{
		return;
	}
	comp  = &CG_GetActiveHUD()->chat;
	style = cg_vgChatStyleTyping.integer;
	CG_VgChat_GetZone(comp, &z);
	k      = z.k;
	ch     = CG_VgChat_TypingChannel();
	ft     = (CG_IsOnFireteam(cg.clientNum) != NULL && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR);
	inH    = 18.f * k;
	tabsH  = 9.5f * k;
	hintsH = 7.f * k;

	/* the text being typed lives in the ui's edit buffer while the field
	 * has the focus; the ui publishes cursor and limit (ui_vg_chat.c) */
	trap_Cvar_VariableStringBuffer("ui_textfield_temp", text, sizeof(text));
	trap_Cvar_VariableStringBuffer("ui_vgchat_cursor", cur, sizeof(cur));
	if (cur[0])
	{
		const char *sp = strchr(cur, ' ');

		cursorPos = Q_atoi(cur);
		maxChars  = sp ? Q_atoi(sp + 1) : 0;
	}

	/* bottom up: key hints, input bar, channel tabs, history (2 units
	 * off the zone's bottom: the hint row must not touch the screen edge) */
	y = z.bottom - 2.f;

	/* key hints. One row when they fit the chat width, else wrapped into
	 * more rows. Why wrapping and not shrinking: from a text size of
	 * about 1.5 the five hints no longer fit one row, and scaling the
	 * row down to the width (the v0.19 way) would give back exactly the
	 * tiny text the player just enlarged. Only a single hint wider than
	 * the whole chat is still scaled down (f). */
	{
		static const char *keys[5]   = { "TAB", "ENTER", "ESC", "", "@ + TAB" };
		static const int  arrows[5]  = { 0, 0, 0, 1, 0 };
		const char        *labels[5];
		float             wid[5], rowW[5];
		int               row[5];
		int               rows = 1, i, r;
		float             f    = 1.f, rowH, hy;

		labels[0] = __("switch channel");
		labels[1] = __("send");
		labels[2] = __("cancel");
		labels[3] = __("last message");
		labels[4] = __("mention player");
		for (i = 0; i < 5; i++)
		{
			wid[i] = CG_VgChat_KeyHint(0, 0, k, keys[i], arrows[i], labels[i], qfalse);
			if (wid[i] > z.w)
			{
				f = MIN(f, z.w / wid[i]);
			}
		}
		/* greedy rows, in reading order */
		rowW[0] = 0.f;
		for (i = 0; i < 5; i++)
		{
			if (rowW[rows - 1] > 0.f && rowW[rows - 1] + wid[i] * f > z.w)
			{
				rowW[rows++] = 0.f;
			}
			row[i]             = rows - 1;
			rowW[rows - 1] += wid[i] * f;
		}
		rowH = hintsH * f + 2.f * k;
		hy   = y - rows * rowH + 2.f * k;   /* top of the first row */
		for (r = 0; r < rows; r++)
		{
			float ry = hy + r * rowH;
			float hx = z.x;

			/* a dark band behind each row: the labels sit on the bare
			 * game otherwise (sand, sky) and would not read */
			CG_FillRect(z.x, ry - 1.f * k, rowW[r], hintsH * f + 2.f * k, CG_VgChat_Alpha(vg_lookCard, .6f));
			for (i = 0; i < 5; i++)
			{
				if (row[i] == r)
				{
					hx += CG_VgChat_KeyHint(hx, ry, k * f, keys[i], arrows[i], labels[i], qtrue);
				}
			}
		}
		y = hy - 3.f * k;
	}

	/* input bar: channel bar, pill, text with cursor, counter */
	{
		const float *bar  = vg_chatBar[ch];
		const char  *word = __(vg_chatBadgeWord[ch]);
		float       top   = y - inH;
		float       pcap  = 3.1f * k, psp = 1.3f * k;
		float       pw    = CG_VgChat_LabelW(word, pcap, psp) + 13.f * k;
		float       ph    = 10.5f * k;
		float       px    = z.x + 1.3f * k + 6.f * k;
		float       py    = top + (inH - ph) * .5f;
		char        count[32];
		float       cw, tx0, tx1;
		fontHelper_t *body = &cgs.media.limboFont1;
		float       bs    = CG_VgChat_Scale(body, 5.8f * k);
		int         len   = (int)Q_UTF8_Strlen(text);

		if (ch == VG_CHAT_ALL)
		{
			bar = vg_lookLabel;
		}
		CG_FillRect(z.x, top, z.w, inH, CG_VgChat_Alpha(vg_lookCard, 1.07f));
		CG_DrawRect_FixedBorder(z.x, top, z.w, inH, 1, vg_lookBorder);
		CG_FillRect(z.x, top, 1.3f * k, inH, bar);

		CG_FillRect(px, py, pw, ph, vg_chatBadgeFill[ch]);
		CG_DrawRect_FixedBorder(px, py, pw, ph, 1, vg_chatBadgeLine[ch]);
		CG_VgChat_Label(px + 3.5f * k + psp * .5f, py + ph * .5f + pcap * .5f, word, pcap, psp, vg_chatBadgeText[ch]);
		CG_VgChat_Arrow(px + pw - 7.f * k, py + ph * .5f - 1.6f * k, 3.2f * k, 1, vg_chatBadgeText[ch]);

		/* counter: characters / the field's real limit (maxChars of the
		 * edit field; the stock field allows 142) */
		if (maxChars <= 0)
		{
			maxChars = 142;
		}
		Com_sprintf(count, sizeof(count), "%i/%i", len, maxChars);
		cw = CG_VgChat_LabelW(count, 2.8f * k, .4f * k);
		CG_VgChat_Label(z.x + z.w - 6.f * k - cw, top + inH * .5f + 1.4f * k, count, 2.8f * k, .4f * k,
		                len >= maxChars ? vg_lookRed : vg_lookMuted);

		/* the text: when it is wider than the field, the part around the
		 * cursor is shown (characters cut from the left) */
		tx0 = px + pw + 6.f * k;
		tx1 = z.x + z.w - 10.f * k - cw;
		{
			int        cpos   = (cursorPos < 0 || cursorPos > len) ? len : cursorPos;
			int        start  = 0;
			const char *s;
			float      before;

			for (;;)
			{
				int   b0 = Q_UTF8_ByteOffset(text, start);
				int   b1 = Q_UTF8_ByteOffset(text, cpos);
				char  part[1024];

				Q_strncpyz(part, text + b0, MIN((int)sizeof(part), b1 - b0 + 1));
				before = CG_Text_Width_Ext_Float(part, bs, 0, body);
				if (before <= tx1 - tx0 - 3.f * k || start >= cpos)
				{
					break;
				}
				start++;
			}
			s = text + Q_UTF8_ByteOffset(text, start);
			{
				/* how many characters fit from start */
				int   fit = 0;
				float wsum = 0.f;
				const char *p = s;

				while (*p)
				{
					float cwid = Q_IsColorString(p) ? 0.f : CG_VgChat_CharW(p, bs, body);

					if (Q_IsColorString(p))
					{
						p += 2;
						continue;
					}
					if (wsum + cwid > tx1 - tx0)
					{
						break;
					}
					wsum += cwid;
					p    += Q_UTF8_Width(p);
					fit++;
				}
				if (*s)
				{
					CG_Text_Paint_Ext(tx0, top + inH * .5f + 2.9f * k, bs, bs, colorWhite, s, 0, fit, ITEM_TEXTSTYLE_NORMAL, body);
				}
			}
			/* blinking cursor (overstrike: a block) */
			if ((cg.time / 400) & 1)
			{
				float cx = tx0 + before + .5f * k;

				if (trap_Key_GetOverstrikeMode())
				{
					CG_FillRect(cx, top + inH * .5f + 3.2f * k, 3.5f * k, .8f * k, colorWhite);
				}
				else
				{
					CG_FillRect(cx, top + inH * .5f - 3.6f * k, .7f * k, 7.4f * k, colorWhite);
				}
			}
		}
		y = top - 3.f * k;
	}

	/* channel tabs above the input: ALL / TEAM / FIRETEAM */
	{
		float top = y - tabsH;

		x = z.x;
		for (t = 0; t < 3; t++)
		{
			static const int tabCh[3] = { VG_CHAT_ALL, VG_CHAT_TEAM, VG_CHAT_FIRETEAM };
			const char       *word    = __(vg_chatBadgeWord[tabCh[t]]);
			float            tw       = CG_VgChat_LabelW(word, 2.8f * k, 1.3f * k) + 12.f * k;
			qboolean         on       = (tabCh[t] == ch);
			qboolean         off      = (tabCh[t] == VG_CHAT_FIRETEAM && !ft);

			CG_FillRect(x, top, tw, tabsH, on ? vg_chatBadgeFill[ch] : vg_lookCard);
			CG_DrawRect_FixedBorder(x, top, tw, tabsH, 1, on ? vg_chatBadgeLine[ch] : vg_lookBorder);
			CG_VgChat_Label(x + 6.f * k + .65f * k, top + tabsH * .5f + 1.4f * k, word, 2.8f * k, 1.3f * k,
			                on ? colorWhite : off ? vg_lookDim : vg_lookMuted);
			x += tw;
		}
		y = top - 4.f * k;
	}

	/* While typing the chat is what the player looks at, and the popups
	 * are only passing lines: when the popup limit leaves the history no
	 * room (a HUD with the popup box right above the chat, e.g. the stock
	 * "Competitor Hud"), the history may grow over the popup zone - at
	 * least four one-line rows, never above the screen's top. */
	if (style >= VG_CHATSTYLE_ROWS && style <= VG_CHATSTYLE_WINDOW)
	{
		/* The v0.19 floor of 48 units (x k) meant "three rows" but held
		 * only two rows of look C (header and padding included), and
		 * with a bigger text size a player saw just one or two messages
		 * while typing. The room now comes from the typing look itself:
		 * four one-line rows (or
		 * cg_vgChatLines when that is less), plus the C window's header
		 * and padding and the A rows' gaps. The classic look sizes its
		 * own box (CG_VgChat_ClassicComp) and ignores z.top. */
		vg_chatLook_t tl;
		int           minRows = MIN(4, (int)Com_Clamp(1, 16, cg_vgChatLines.integer));
		float         need;

		CG_VgChat_GetLook(style, &tl);
		need = minRows * (tl.padY * 2.f + tl.lineH) * k;
		if (style == VG_CHATSTYLE_WINDOW)
		{
			need += 15.f * k + 6.f * k;     /* header + top / bottom padding (CG_VgChat_History) */
		}
		else if (style == VG_CHATSTYLE_ROWS)
		{
			need += (minRows - 1) * 2.f * k;    /* gaps between A rows */
		}
		need = MAX(need, 48.f * k);
		if (y - z.top < need)
		{
			z.top = MAX(4.f, y - need);
		}
	}

	/* history above, in the typing look; classic: the stock lines,
	 * drawn into a copy of the chat box moved above the tabs */
	if (style < VG_CHATSTYLE_ROWS || style > VG_CHATSTYLE_WINDOW)
	{
		hudComponent_t moved;

		/* the classic lines at the player's text size (same helper as
		 * CG_DrawTeamInfo and CG_AddToTeamChat, so the line count of the
		 * stock ring matches) */
		CG_VgChat_ClassicComp(comp, &moved);
		moved.location.y = y - moved.location.h;
		moved.location.x = z.x;
		CG_DrawTeamInfoClassic(&moved);
	}
	else
	{
		CG_VgChat_History(&z, y, style, qtrue);
	}
}
