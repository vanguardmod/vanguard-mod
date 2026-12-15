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
 * cg_vg_blueprint.c — the client side of the game mode Blueprint
 * (vg_mode blueprint; rules: src/game/bg_vg_blueprint.h, design and
 * player view: docs/GAME_MODES.md "Blueprint").
 *
 * What the player sees here (CONCEPT 2.8 / 2.9):
 *   - top bars (cg_vgBpHud bit 1): both structures as boxes, the bank and
 *     the next stage, shield / supply / power-up, the Foundry owner, its
 *     capture meter and stock, the race clock;
 *   - the own line (bit 2): what the player does or should do where he
 *     stands (carrying, capturing, building, why building does not go);
 *   - world markers (bit 4): FOUNDRY / YOUR SITE / ENEMY SITE with the
 *     distance, an edge arrow to the current goal;
 *   - zone outlines (bit 8): the three cylinders in team colours, with
 *     the outline helper Trickjump uses too (cg_vg_outline.c);
 *   - the event feed (bit 16): the "vgbe" events as chat-area lines in
 *     the player's language, with the stock HQ voice lines;
 *   - the victory camera (bit 32): during the END banner the view
 *     circles the winning build site;
 *   - the carrier's crate on his back and a sprite for team mates,
 *     command-map icons and alerts, the limbo "Deploying in N", the round
 *     banner with why the race ended, the intermission bar, the
 *     scoreboard columns, the stats-window line and the end awards.
 *
 * Why the HUD is drawn here and not by the shared mode HUD: Blueprint
 * sets the framework's OWNHUD flag (its state is far more than round
 * wins), so cg_vg_mode.c draws nothing for it, like for Hide 'n Seek.
 * cg_vgModeHud 0 still hides the top bars, the round banner and the
 * intermission bar, like every mode's shared lines; the gameplay hints
 * (own line, markers, outlines, feed, camera) follow cg_vgBpHud only.
 *
 * Where the data comes from: ONLY the server's contract. The "vgb" info
 * in CS_VG_MODE is decoded with vg_BP_UnpackCS (never by hand, so a
 * format change lands in one place); "vgbe" carries events, "vgbps" the
 * scoreboard numbers. The zone test, carrier counts, stage names and the
 * round score are bg_vg_blueprint.c's, which qagame compiles too, so the
 * HUD can never disagree with the server's numbers. The small decisions
 * of the HUD itself are in cg_vg_blueprint_core.c (SDK-free, unit-tested
 * by tests/blueprint_cg/).
 *
 * Assets: stock pak0 only (every client, ET:L and 2.60b, has them):
 * cmarker crates and team skins, the command-map icons the stock
 * constructibles use, the HQ voice lines, the railCore beam. Our cgame
 * comes from the mod pk3, so a 2.60b client runs this very code.
 *
 * Every entry point returns at once (or answers "stock") while Blueprint
 * is not the selected mode.
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "cg_vg_blueprint.h"
#include "cg_vg_blueprint_core.h"
#include "cg_vg_outline.h"
#include "cg_vg_look.h"
#include "cg_vg_chat.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_blueprint.h"

/* ------------------------------------------------------------------ */
/* Layout of the top bars (640 x 480 virtual screen)                   */
/* ------------------------------------------------------------------ */

/* The panel sits where Hide 'n Seek's status bar sits (y 40, under the
 * stock top HUD line), wide enough for two structure blocks and the
 * Foundry block between them at 4:3. */
#define CG_VGBP_BAR_W        420.f
#define CG_VGBP_BAR_Y        40.f
#define CG_VGBP_BAR_H        36.f
#define CG_VGBP_SITE_W       152.f    /* one structure block                 */
#define CG_VGBP_BOX_W        10.f     /* one stage box                       */
#define CG_VGBP_BOX_H        8.f
#define CG_VGBP_BOX_GAP      2.f
#define CG_VGBP_METER_W      90.f     /* the Foundry capture meter           */
/* Lines under the panel: the race line (multi-race maps) and the own
 * line. */
#define CG_VGBP_RACE_Y       87.f
#define CG_VGBP_OWN_Y        102.f
/* The waiting / countdown line before a race: the shared mode line's
 * place (cg_vg_mode.c draws it at 56 for every other mode). */
#define CG_VGBP_LINE_Y       56.f

/* World markers: the label floats this far above the zone floor (a
 * standing player's eye height plus a little), and an edge arrow keeps
 * this margin from the screen border. */
#define CG_VGBP_MARK_Z       72.f
#define CG_VGBP_MARK_MARGIN  28.f

/* Zone outlines: the floor ring floats this far above the floor so the
 * beam is not half inside a slightly uneven ground. */
#define CG_VGBP_RING_LIFT    4.f

/* The victory camera looks at this height above the site floor (the
 * middle of the stock pieces). */
#define CG_VGBP_CAM_FOCUS_Z  40.f

/* Command-map alerts after a sabotage, a refused one or an abort (ms). */
#define CG_VGBP_ALERT_MS     5000

/* The carrier's crate (stock cmarker_crates.md3 on tag_back). One place
 * for the rig to tune: the scale (the model is a stack of crates, about
 * 48 units wide, so a third is a backpack) and the offset along the
 * tag's axes (forward = away from the back, left, up). */
#define CG_VGBP_CRATE_SCALE  .3f
static const float cg_vgbp_crateOfs[3] = { -6.f, 0.f, -4.f };

/* Sounds: the stock HQ voice lines of the listener's own team (pak0
 * sound/vo/general/<axis|allies>/), the same lines stock objectives
 * use. Names checked in pak0 for both teams; which line fits which
 * event best is listened to on the rig (CONCEPT 2.8 "Sounds"). */
#define CG_VGBP_SFX_CAPTURED  0   /* our team took the Foundry           */
#define CG_VGBP_SFX_LOST      1   /* the enemy took the Foundry          */
#define CG_VGBP_SFX_STAGE     2   /* our structure grew                  */
#define CG_VGBP_SFX_SABOTAGED 3   /* our structure lost a stage          */
#define CG_VGBP_SFX_DYNAMITE  4   /* enemy dynamite in our site          */
#define CG_VGBP_SFX_DEFUSED   5   /* dynamite in our site defused        */
#define CG_VGBP_SFX_COUNT     6

static const char *cg_vgbp_sfxName[CG_VGBP_SFX_COUNT] =
{
	"hq_objcap", "hq_objlost", "hq_conconst_a", "hq_condest_a", "hq_dynplanted_a", "hq_dyndefused_a"
};

/** The power-up start: everybody hears it (both teams must react). */
#define CG_VGBP_SFX_POWERUP  "sound/vehicles/misc/radar_start.wav"

static struct
{
	/* Per-frame cache of the decoded state: the HUD, the scene, the
	 * players and the command map all ask in the same frame. */
	int          time;          /* cg.time the cache was filled, -1 = never */
	qboolean     ok;            /* Blueprint selected, "vgb" decoded        */
	vg_mode_cs_t mode;
	vg_bp_cs_t   bp;

	/* The own player's last fall (the limbo countdown). */
	int      downAt;            /* cg.time he was seen going down, 0 = none  */
	qboolean wasDown;

	/* The victory camera. */
	qboolean camOn;
	int      camStart;          /* cg.time the orbit started                 */
	float    camYaw0;           /* the circle's start angle                  */

	/* Command-map alerts per site side ([VG_BP_SIDE_*]). */
	int alertUntil[2];
	int alertTool[2];           /* VG_BP_TOOL_*                              */

	/* "vgbps": the map totals of every slot. */
	vg_bp_score_t score[MAX_CLIENTS];

	/* Media, registered on first use: a server without Blueprint never
	 * loads them. The sound handles per team folder [VG_BP_SIDE_*]. */
	qboolean    mediaTried;
	qhandle_t   crateModel;
	qhandle_t   crateSkin[2];
	qboolean    sfxTried[2][CG_VGBP_SFX_COUNT];
	sfxHandle_t sfx[2][CG_VGBP_SFX_COUNT];
	qboolean    sfxPowerupTried;
	sfxHandle_t sfxPowerup;
} s_cg_bp = { -1, qfalse };

void CG_VG_BP_Reset(void)
{
	Com_Memset(&s_cg_bp, 0, sizeof(s_cg_bp));
	s_cg_bp.time = -1;
}

/* ================================================================== */
/* State                                                              */
/* ================================================================== */

/** Fill the cache: qtrue when the selected mode is Blueprint with a valid "vgb". */
static qboolean CG_VG_BP_State(void)
{
	const char *cs;

	if (s_cg_bp.time == cg.time)
	{
		return s_cg_bp.ok;
	}
	s_cg_bp.time = cg.time;
	s_cg_bp.ok   = qfalse;
	/* Cup lock on the client too: no vg_fun, no Blueprint, whatever the
	 * other configstrings say (the Freeze Tag rule). */
	cs = CG_ConfigString(CS_VG_FUN);
	if (!cs || !cs[0] || atoi(Info_ValueForKey(cs, "vg_fun")) == 0)
	{
		return qfalse;
	}
	if (!vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), &s_cg_bp.mode)
	    || Q_stricmp(s_cg_bp.mode.name, VG_BP_MODE_NAME))
	{
		return qfalse;
	}
	/* The mode's own slot (CS_VG_MODE, the "vgb" key). A garbled or
	 * unknown-version value unpacks as 0: then nothing is drawn rather
	 * than something wrong. */
	cs = CG_ConfigString(CS_VG_MODE);
	if (!cs || !cs[0] || !vg_BP_UnpackCS(Info_ValueForKey(cs, VG_BP_CS_KEY), &s_cg_bp.bp))
	{
		return qfalse;
	}
	s_cg_bp.ok = qtrue;
	return qtrue;
}

qboolean CG_VG_BP_Active(void)
{
	return CG_VG_BP_State();
}

/** The HUD bits the player chose (cg_vgBpHud, decoded by the core). */
static int CG_VG_BP_Hud(void)
{
	return CG_VGBpCore_HudBits(cg_vgBpHud.integer);
}

/** A race runs (the phases in which salvage moves and sites grow). */
static qboolean CG_VG_BP_Racing(void)
{
	return (s_cg_bp.bp.phase == VG_BP_PH_ACTIVE || s_cg_bp.bp.phase == VG_BP_PH_OVERTIME) ? qtrue : qfalse;
}

/** The phases in which the zones exist on the map (layout loaded). */
static qboolean CG_VG_BP_ZonesLive(void)
{
	return (s_cg_bp.bp.phase >= VG_BP_PH_PREP && s_cg_bp.bp.phase <= VG_BP_PH_MAPEND) ? qtrue : qfalse;
}

/** The own team as VG_BP_TEAM_* (the real team, also while following). */
static int CG_VG_BP_MyTeam(void)
{
	team_t t = cgs.clientinfo[cg.clientNum].team;

	return t == TEAM_AXIS ? VG_BP_TEAM_AXIS : (t == TEAM_ALLIES ? VG_BP_TEAM_ALLIES : VG_BP_TEAM_NONE);
}

/** The team of a client slot as VG_BP_TEAM_*. */
static int CG_VG_BP_TeamOf(int clientNum)
{
	team_t t;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS || !cgs.clientinfo[clientNum].infoValid)
	{
		return VG_BP_TEAM_NONE;
	}
	t = cgs.clientinfo[clientNum].team;
	return t == TEAM_AXIS ? VG_BP_TEAM_AXIS : (t == TEAM_ALLIES ? VG_BP_TEAM_ALLIES : VG_BP_TEAM_NONE);
}

/** A player's name for a feed line, "?" for an unknown slot. */
static const char *CG_VG_BP_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : "?";
}

/** The HUD colour of a team (the scoreboard's palette); grey for none. */
static const float *CG_VG_BP_TeamColor(int team)
{
	return team == VG_BP_TEAM_AXIS ? vg_lookAxis : (team == VG_BP_TEAM_ALLIES ? vg_lookAllies : vg_lookMuted);
}

/** The beam colour of a team (outlines). */
static void CG_VG_BP_TeamRGB(int team, byte rgb[3])
{
	const float *c = CG_VG_BP_TeamColor(team);

	rgb[0] = (byte)(c[0] * 255.f);
	rgb[1] = (byte)(c[1] * 255.f);
	rgb[2] = (byte)(c[2] * 255.f);
}

/** Has the layout a site for this side (and the Foundry)? */
static qboolean CG_VG_BP_HasSite(int side)
{
	return (side >= 0 && side < 2 && s_cg_bp.bp.siteGeo[side][4] > 0) ? qtrue : qfalse;
}

static qboolean CG_VG_BP_HasFoundry(void)
{
	return s_cg_bp.bp.foundry[3] > 0 ? qtrue : qfalse;
}

/** "m:ss" in a rotating buffer (two at a time in one va()). */
static const char *CG_VG_BP_Clock(int secs)
{
	static char buf[4][16];
	static int  n;

	n = (n + 1) & 3;
	CG_VGBpCore_Clock(secs, buf[n], sizeof(buf[n]));
	return buf[n];
}

/** The translated name of stage k (1..S) of the current structure size. */
static const char *CG_VG_BP_StageName(int k)
{
	const char *msgid = vg_BP_StageName(k, s_cg_bp.bp.stages);

	return msgid[0] ? __(msgid) : "";
}

/* ================================================================== */
/* Top bars (bit 1)                                                   */
/* ================================================================== */

/** The status line under one structure: power-up, shield, supply, bank. */
static const char *CG_VG_BP_SiteStatus(int side, const float **color)
{
	static char             buf[192];
	const vg_bp_cs_site_t   *s = &s_cg_bp.bp.site[side];
	int                     S  = s_cg_bp.bp.stages;
	char                    extra[96];
	const char              *base;

	*color = vg_lookLabel;
	if (s->powerEnd > cg.time)
	{
		/* The one thing that matters now: the race ends when this
		 * reaches 0. Flashing, in the team's colour. */
		*color = CG_VG_BP_TeamColor(vg_BP_SideTeam(side));
		if (!CG_VGBpCore_Blink(cg.time, CG_VGBP_BLINK_MS))
		{
			return "";
		}
		Com_sprintf(buf, sizeof(buf), __("POWERING UP %s"), CG_VG_BP_Clock(CG_VGBpCore_SecsLeft(s->powerEnd, cg.time)));
		return buf;
	}
	if (s->level >= S - 1)
	{
		/* All build stages done: the power-on is next (free by default,
		 * vg_mode_bp_powercost may ask for salvage). */
		base = s->nextCost > s->bank ? va(__("salvage %d/%d - next: %s"), s->bank, s->nextCost, CG_VG_BP_StageName(S))
		       : __("ready to power on");
	}
	else
	{
		base = va(__("salvage %d/%d - next: %s"), s->bank, s->nextCost, CG_VG_BP_StageName(s->level + 1));
	}
	extra[0] = '\0';
	if (s->shieldEnd > cg.time)
	{
		Q_strcat(extra, sizeof(extra), va(__("SHIELD %s"), CG_VG_BP_Clock(CG_VGBpCore_SecsLeft(s->shieldEnd, cg.time))));
		Q_strcat(extra, sizeof(extra), "  ");
	}
	if (s->supplyEnd > cg.time)
	{
		Q_strcat(extra, sizeof(extra), va(__("SUPPLIED %s"), CG_VG_BP_Clock(CG_VGBpCore_SecsLeft(s->supplyEnd, cg.time))));
		Q_strcat(extra, sizeof(extra), "  ");
	}
	Com_sprintf(buf, sizeof(buf), "%s%s", extra, base);
	return buf;
}

/** One structure block: "AXIS [boxes] 3/5" and its status line. */
static void CG_VG_BP_DrawSite(float x, float y, int side)
{
	static vec4_t         track = { .17f, .15f, .14f, 1.f };
	const vg_bp_cs_site_t *s    = &s_cg_bp.bp.site[side];
	int                   team  = vg_BP_SideTeam(side);
	int                   S     = s_cg_bp.bp.stages;
	const float           *tc   = CG_VG_BP_TeamColor(team);
	const float           *sc;
	const char            *status;
	int                   b, fill, powering, powerMille;
	float                 bx, lw;

	powering   = s->powerEnd > cg.time ? 1 : 0;
	powerMille = CG_VGBpCore_Permille(s->powerStart, s->powerEnd, cg.time);

	/* Label in the scoreboard's team words (stock msgids "AXIS" /
	 * "ALLIES", already translated). */
	lw = CG_VgLook_Text(x, y + 14.f, team == VG_BP_TEAM_AXIS ? CG_TranslateString("AXIS") : CG_TranslateString("ALLIES"),
	                    .13f, tc, ITEM_ALIGN_LEFT, 56.f, 1.f, &cgs.media.limboFont2);
	bx = x + (lw > 44.f ? lw : 44.f) + 4.f;
	for (b = 0; b < S; b++)
	{
		float l = bx + b * (CG_VGBP_BOX_W + CG_VGBP_BOX_GAP);

		fill = CG_VGBpCore_BoxFill(b, s->level, s->prog20, S, powering, powerMille);
		CG_FillRect(l, y + 6.f, CG_VGBP_BOX_W, CG_VGBP_BOX_H, track);
		if (fill > 0)
		{
			CG_FillRect(l, y + 6.f, CG_VGBP_BOX_W * fill / 1000.f, CG_VGBP_BOX_H, tc);
		}
		/* The last box is the power-on: framed in the warning yellow,
		 * so "four of five" reads as "four built, the switch left". */
		if (b == S - 1)
		{
			CG_DrawRect_FixedBorder(l - .5f, y + 5.5f, CG_VGBP_BOX_W + 1.f, CG_VGBP_BOX_H + 1.f, 1, vg_lookBot);
		}
	}
	CG_VgLook_Text(bx + S * (CG_VGBP_BOX_W + CG_VGBP_BOX_GAP) + 2.f, y + 14.f, va("%d/%d", s->level, S), .13f, vg_lookText,
	               ITEM_ALIGN_LEFT, 0.f, 0.f, &cgs.media.limboFont2);

	status = CG_VG_BP_SiteStatus(side, &sc);
	if (status[0])
	{
		CG_VgLook_Text(x, y + 29.f, status, .105f, sc, ITEM_ALIGN_LEFT, CG_VGBP_SITE_W - 4.f, 0.f, &cgs.media.limboFont2);
	}
}

/** The Foundry block: race clock, capture meter, owner and stock. */
static void CG_VG_BP_DrawFoundry(float cx, float y)
{
	static vec4_t    track  = { .17f, .15f, .14f, 1.f };
	const vg_bp_cs_t *bp    = &s_cg_bp.bp;
	const float      *oc    = CG_VG_BP_TeamColor(bp->fOwner);
	const char       *clock, *owner, *tail;
	float            mx     = cx - CG_VGBP_METER_W * .5f, half = CG_VGBP_METER_W * .5f;
	int              m      = bp->fMeter;
	int              side;

	/* The race clock; after it ran out a power-up may still finish
	 * (vg_mode_bp_overtime 1): then the word, in the warning colour. */
	if (bp->phase == VG_BP_PH_OVERTIME)
	{
		CG_VgLook_Text(cx, y + 15.f, __("OVERTIME"), .17f, vg_lookBot, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont1);
	}
	else
	{
		clock = CG_VG_BP_Clock(CG_VGBpCore_SecsLeft(bp->clockEnd, cg.time));
		CG_VgLook_Text(cx, y + 15.f, clock, .2f, vg_lookText, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont1);
	}

	/* The capture meter: -10 (Axis owns) .. +10 (Allies own), filled
	 * from the middle towards the side that pulls. */
	if (m < -10)
	{
		m = -10;
	}
	else if (m > 10)
	{
		m = 10;
	}
	CG_FillRect(mx, y + 19.f, CG_VGBP_METER_W, 3.f, track);
	if (m < 0)
	{
		CG_FillRect(cx - half * -m / 10.f, y + 19.f, half * -m / 10.f, 3.f, vg_lookAxis);
	}
	else if (m > 0)
	{
		CG_FillRect(cx, y + 19.f, half * m / 10.f, 3.f, vg_lookAllies);
	}
	CG_FillRect(cx - .5f, y + 18.f, 1.f, 5.f, vg_lookMuted);

	owner = bp->fOwner == VG_BP_TEAM_AXIS ? __("FOUNDRY: AXIS")
	        : (bp->fOwner == VG_BP_TEAM_ALLIES ? __("FOUNDRY: ALLIES") : __("FOUNDRY: NEUTRAL"));
	if (bp->fContested)
	{
		/* Both teams inside: the meter does not move, and with
		 * vg_mode_bp_contestpause 1 the owner's production stops too
		 * (the server's flag says which). Flashing. */
		if (!CG_VGBpCore_Blink(cg.time, CG_VGBP_BLINK_MS))
		{
			tail = "";
		}
		else
		{
			tail = (bp->flags & VG_BP_CSF_CONTESTPAUSE) ? __("CONTESTED - production paused") : __("CONTESTED");
		}
	}
	else
	{
		tail = va(__("stock %d"), bp->fStock);
		side = vg_BP_TeamSide(bp->fOwner);
		if (side >= 0 && bp->catchup[side] > 0)
		{
			/* The catch-up valve runs for the owner (it is behind). */
			tail = va("%s  +%d%%", tail, bp->catchup[side]);
		}
	}
	CG_VgLook_Text(cx, y + 31.f, va("%s  %s", owner, tail), .105f, oc, ITEM_ALIGN_CENTER, CG_VGBP_BAR_W - 2.f * CG_VGBP_SITE_W - 8.f,
	               0.f, &cgs.media.limboFont2);
}

static void CG_VG_BP_DrawBars(void)
{
	static vec4_t back = { .03f, .027f, .024f, .9f };
	float          W    = Ccg_WideX(SCREEN_WIDTH);
	float          x, y = CG_VGBP_BAR_Y;
	float          left, top, bottom;
	cg_vgbp_rect_t panel, obstacle;
	hudStucture_t  *hud = CG_GetActiveHUD();

	panel.x = (W - CG_VGBP_BAR_W) * .5f;
	panel.y = y;
	panel.w = CG_VGBP_BAR_W;
	panel.h = CG_VGBP_BAR_H;

	/* The panel is wider than the shared mode line, so at 4:3 its right
	 * end runs into what the HUD keeps at the top right (rig batch 1,
	 * C1 / C2). First the compass ring: moved left until it keeps 4
	 * units from it (the panel still fits at 4:3). */
	if (hud && hud->compass.visible)
	{
		obstacle.x = hud->compass.location.x;
		obstacle.y = hud->compass.location.y;
		obstacle.w = hud->compass.location.w;
		obstacle.h = hud->compass.location.h;
		x          = CG_VGBpCore_DodgeLeft(&panel, &obstacle, 4.f, 2.f);
		if (x >= 0.f)
		{
			panel.x = x;
		}
	}
	/* Then the expanded command map (+mapexpand): at 16:9 the panel fits
	 * to its left; at 4:3 the 352-unit map leaves no room for it, and
	 * covering the map the player just opened is worse than not showing
	 * the bars while it is open (the map itself shows the Foundry and
	 * both sites). */
	if (CG_ExpandedAutoMapRect(&left, &top, &bottom))
	{
		obstacle.x = left;
		obstacle.y = top;
		obstacle.w = W - left;
		obstacle.h = bottom - top;
		x          = CG_VGBpCore_DodgeLeft(&panel, &obstacle, 4.f, 2.f);
		if (x < 0.f)
		{
			return;
		}
		panel.x = x;
	}
	x = panel.x;
	CG_FillRect(x, y, CG_VGBP_BAR_W, CG_VGBP_BAR_H, back);
	CG_DrawRect_FixedBorder(x, y, CG_VGBP_BAR_W, CG_VGBP_BAR_H, 1, vg_lookBorder);
	/* The +stats window and other pop-ups keep clear of it. */
	CG_VgLook_Reserve(x, y, CG_VGBP_BAR_W, CG_VGBP_BAR_H);

	CG_VG_BP_DrawSite(x + 7.f, y, VG_BP_SIDE_AXIS);
	CG_VG_BP_DrawFoundry(x + CG_VGBP_BAR_W * .5f, y);
	CG_VG_BP_DrawSite(x + CG_VGBP_BAR_W - CG_VGBP_SITE_W - 3.f, y, VG_BP_SIDE_ALLIES);
}

/* ================================================================== */
/* Own line (bit 2)                                                   */
/* ================================================================== */

static void CG_VG_BP_DrawOwnLine(void)
{
	const playerState_t *ps = &cg.snap->ps;
	const vg_bp_cs_t    *bp = &s_cg_bp.bp;
	cg_vgbp_own_t       in;
	int                 team = CG_VG_BP_MyTeam(), side, eside, kind;
	const char          *text = NULL;
	const float         *color = vg_lookText;
	vec3_t              org;

	/* Only for the own body: a followed player's situation is not the
	 * viewer's (and a spectator has no site of his own). */
	if (ps->clientNum != cg.clientNum || (ps->pm_flags & (PMF_LIMBO | PMF_FOLLOW)) || cg.demoPlayback)
	{
		return;
	}
	side  = vg_BP_TeamSide(team);
	eside = vg_BP_TeamSide(vg_BP_OtherTeam(team));
	if (side < 0 || eside < 0)
	{
		return;
	}
	VectorCopy(cg.predictedPlayerState.origin, org);

	Com_Memset(&in, 0, sizeof(in));
	in.play          = CG_VG_BP_Racing();
	in.team          = team;
	in.alive         = ps->stats[STAT_HEALTH] > 0;
	in.engineer      = ps->stats[STAT_PLAYER_CLASS] == PC_ENGINEER;
	in.covert        = ps->stats[STAT_PLAYER_CLASS] == PC_COVERTOPS;
	in.disguised     = ps->powerups[PW_OPS_DISGUISED] ? 1 : 0;
	in.carried       = vg_BP_CSCarry(bp, cg.clientNum);
	in.inFoundry     = CG_VG_BP_HasFoundry() && vg_BP_InZone(bp->foundry, bp->foundry[3], bp->zoneHeight, 0, org);
	in.inOwnSite     = CG_VG_BP_HasSite(side) && vg_BP_InZone(bp->siteGeo[side], bp->siteGeo[side][4], bp->zoneHeight, 0, org);
	in.inEnemySite   = CG_VG_BP_HasSite(eside) && vg_BP_InZone(bp->siteGeo[eside], bp->siteGeo[eside][4], bp->zoneHeight, 0, org);
	in.foundryOwner  = bp->fOwner;
	in.level         = bp->site[side].level;
	in.stages        = bp->stages;
	in.bank          = bp->site[side].bank;
	in.nextCost      = bp->site[side].nextCost;
	in.powering      = bp->site[side].powerEnd > cg.time;
	/* The server marks a builder with the stock construction cursor
	 * hint (bg_vg_blueprint.h "Cursor hint and HUD contract"); a map's
	 * own constructible nearby would set it too, hence the zone test
	 * above (the rule only asks while he stands in his own site). */
	in.building      = ps->serverCursorHint == HINT_CONSTRUCTIBLE;
	/* The stock charge bar: empty when the class weapon time has caught
	 * up with the clock (cg_draw_hud.c: (time - classWeaponTime) /
	 * chargeTime). */
	in.chargeOk      = cg.time - ps->classWeaponTime > 0;
	in.satchel       = (bp->flags & VG_BP_CSF_SATCHEL) ? 1 : 0;
	in.dynamite      = (bp->flags & VG_BP_CSF_DYNAMITE) ? 1 : 0;
	in.enemyShielded = bp->site[eside].shieldEnd > cg.time;
	if (in.carried < 0)
	{
		in.carried = 0;
	}

	kind = CG_VGBpCore_OwnLine(&in);
	switch (kind)
	{
	case CG_VGBP_OWN_CARRYING:
		text  = va(__("Carrying %d/%d salvage - bring it to your build site"), in.carried, bp->carryMax);
		color = CG_VG_BP_TeamColor(team);
		break;
	case CG_VGBP_OWN_CAPTURING:
		text  = bp->fContested ? __("The Foundry is contested - clear out the enemy")
		        : va(__("Capturing the Foundry %d%%"), CG_VGBpCore_CapturePct(bp->fMeter, team));
		color = vg_lookBot;
		break;
	case CG_VGBP_OWN_BUILDING:
		text  = va(__("Building: %s %d%%"), CG_VG_BP_StageName(in.level + 1), CG_VGBpCore_HintPct(ps->serverCursorHintVal));
		color = vg_lookOk;
		break;
	case CG_VGBP_OWN_NOSALVAGE:
		text  = va(__("Not enough salvage: %d/%d"), in.bank, in.nextCost);
		color = vg_lookRedSoft;
		break;
	case CG_VGBP_OWN_NOCHARGE:
		text  = __("Charge empty");
		color = vg_lookRedSoft;
		break;
	case CG_VGBP_OWN_BUILDHINT:
		text = va(__("Use your pliers to build: %s"), CG_VG_BP_StageName(in.level + 1));
		break;
	case CG_VGBP_OWN_ENEMYSITE:
		text  = __("Enemy build site: plant a satchel or dynamite");
		color = vg_lookBot;
		break;
	case CG_VGBP_OWN_SHIELDED:
		text  = __("Shielded - this build site was just sabotaged");
		color = vg_lookMuted;
		break;
	default:
		break;
	}
	if (text && text[0])
	{
		CG_VG_Mode_Center(text, CG_VGBP_OWN_Y, .19f, (float *)color);
	}
}

/* ================================================================== */
/* World markers (bit 4)                                              */
/* ================================================================== */

/** A small solid triangle made of bars, pointing dir (0 right, 1 down,
 *  2 left, 3 up); no arrow shader of unknown orientation needed. */
static void CG_VG_BP_Arrow(float x, float y, int dir, const float *color)
{
	int i;

	for (i = 0; i < 5; i++)
	{
		float len = 10.f - 2.f * i;   /* from the wide base to the tip */
		float off = -5.f + 2.f * i;

		switch (dir)
		{
		case 0:
			CG_FillRect(x + off, y - len * .5f, 2.f, len, color);
			break;
		case 1:
			CG_FillRect(x - len * .5f, y + off, len, 2.f, color);
			break;
		case 2:
			CG_FillRect(x - off - 2.f, y - len * .5f, 2.f, len, color);
			break;
		default:
			CG_FillRect(x - len * .5f, y - off - 2.f, len, 2.f, color);
			break;
		}
	}
}

/** The distance in the player's unit (cg_drawUnit 2 = feet, else metres:
 *  raw units say nothing as a distance to walk). */
static const char *CG_VG_BP_Dist(float units)
{
	return cg_drawUnit.integer == 2 ? va("%.0fft", (double)(units * UNIT_TO_FEET)) : va("%.0fm", (double)(units * UNIT_TO_METER));
}

/* The labels drawn so far this frame (at most the Foundry and two
 * sites), so a later one moves up instead of covering an earlier one
 * when they line up in view (rig batch 1, C3). Reset by
 * CG_VG_BP_DrawMarkers. */
static cg_vgbp_rect_t s_cg_bpLabels[4];
static int            s_cg_bpNumLabels;

/**
 * One marker: the label over the zone where it is on screen; when it is
 * not and this is the current goal (arrow), an arrow at the screen edge
 * in its direction with the label next to it.
 */
static void CG_VG_BP_Marker(const int c[3], const char *label, const float *color, qboolean arrow)
{
	refdef_t *rd = cg.refdef_current;
	vec3_t   p, d;
	float    sx, sy, ang, cx, cy, tanX, tanY, dist;
	int      dir;
	char     text[96];

	VectorSet(p, (float)c[0], (float)c[1], (float)c[2] + CG_VGBP_MARK_Z);
	VectorSubtract(p, rd->vieworg, d);
	dist = VectorLength(d);
	if (rd->fov_x <= 0.f || rd->fov_y <= 0.f)
	{
		return;
	}
	tanX = (float)tan(DEG2RAD(rd->fov_x * .5f));
	tanY = (float)tan(DEG2RAD(rd->fov_y * .5f));
	cx   = Ccg_WideX(SCREEN_WIDTH) * .5f;
	cy   = SCREEN_HEIGHT * .5f;
	Com_sprintf(text, sizeof(text), "%s %s", label, CG_VG_BP_Dist(dist));

	if (CG_VGBpCore_Project(DotProduct(d, rd->viewaxis[0]), DotProduct(d, rd->viewaxis[1]), DotProduct(d, rd->viewaxis[2]),
	                        tanX, tanY, cx, cy, CG_VGBP_MARK_MARGIN, &sx, &sy, &ang))
	{
		cg_vgbp_rect_t r;

		/* The text's box: centred on sx, baseline at sy. One line up per
		 * step, at most 3 (then it stays: three labels in a column). */
		r.w = (float)CG_Text_Width_Ext(text, .16f, 0, &cgs.media.limboFont2);
		r.h = (float)CG_Text_Height_Ext(text, .16f, 0, &cgs.media.limboFont2) + 2.f;
		r.x = sx - r.w * .5f;
		r.y = sy - r.h;
		CG_VGBpCore_Declutter(s_cg_bpLabels, s_cg_bpNumLabels, &r, r.h + 1.f, 3);
		CG_Text_Paint_Centred_Ext(sx, r.y + r.h, .16f, .16f, (float *)color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
		if (s_cg_bpNumLabels < (int)ARRAY_LEN(s_cg_bpLabels))
		{
			s_cg_bpLabels[s_cg_bpNumLabels++] = r;
		}
		return;
	}
	if (!arrow)
	{
		return;
	}
	/* The edge arrow: 0 = right, 90 = down (screen degrees). */
	if (ang > -45.f && ang <= 45.f)
	{
		dir = 0;
	}
	else if (ang > 45.f && ang <= 135.f)
	{
		dir = 1;
	}
	else if (ang > -135.f && ang <= -45.f)
	{
		dir = 3;
	}
	else
	{
		dir = 2;
	}
	CG_VG_BP_Arrow(sx, sy, dir, color);
	/* The label on the inner side of the arrow, so it never leaves the
	 * screen. */
	switch (dir)
	{
	case 0:
		CG_Text_Paint_Ext(sx - 10.f - CG_Text_Width_Ext(text, .14f, 0, &cgs.media.limboFont2), sy + 3.f, .14f, .14f, (float *)color, text,
		                  0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
		break;
	case 2:
		CG_Text_Paint_Ext(sx + 10.f, sy + 3.f, .14f, .14f, (float *)color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
		break;
	case 1:
		CG_Text_Paint_Centred_Ext(sx, sy - 9.f, .14f, .14f, (float *)color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
		break;
	default:
		CG_Text_Paint_Centred_Ext(sx, sy + 16.f, .14f, .14f, (float *)color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
		break;
	}
}

static void CG_VG_BP_DrawMarkers(void)
{
	const vg_bp_cs_t *bp   = &s_cg_bp.bp;
	int              team  = CG_VG_BP_MyTeam(), side, eside;
	qboolean         carry = vg_BP_CSCarry(bp, cg.clientNum) > 0 ? qtrue : qfalse;
	qboolean         own   = (cg.snap->ps.clientNum == cg.clientNum && !(cg.snap->ps.pm_flags & (PMF_LIMBO | PMF_FOLLOW))) ? qtrue : qfalse;
	vec3_t           org;
	int              fc[3];

	VectorCopy(cg.refdef_current->vieworg, org);
	side             = vg_BP_TeamSide(team);
	eside            = vg_BP_TeamSide(vg_BP_OtherTeam(team));
	s_cg_bpNumLabels = 0;

	/* No label over the zone one stands in: it would hang overhead. */
	if (CG_VG_BP_HasFoundry() && !vg_BP_InZone(bp->foundry, bp->foundry[3], bp->zoneHeight, 0, org))
	{
		fc[0] = bp->foundry[0];
		fc[1] = bp->foundry[1];
		fc[2] = bp->foundry[2];
		/* The arrow points where the player should go: the Foundry
		 * while his hands are empty and his team does not own it yet. */
		CG_VG_BP_Marker(fc, __("FOUNDRY"), CG_VG_BP_TeamColor(bp->fOwner),
		                own && !carry && side >= 0 && bp->fOwner != team && CG_VG_BP_Racing());
	}
	if (side < 0)
	{
		/* Spectators: both sites by their team names, no arrows. */
		if (CG_VG_BP_HasSite(VG_BP_SIDE_AXIS))
		{
			CG_VG_BP_Marker(bp->siteGeo[VG_BP_SIDE_AXIS], __("AXIS SITE"), vg_lookAxis, qfalse);
		}
		if (CG_VG_BP_HasSite(VG_BP_SIDE_ALLIES))
		{
			CG_VG_BP_Marker(bp->siteGeo[VG_BP_SIDE_ALLIES], __("ALLIED SITE"), vg_lookAllies, qfalse);
		}
		return;
	}
	if (CG_VG_BP_HasSite(side) && !vg_BP_InZone(bp->siteGeo[side], bp->siteGeo[side][4], bp->zoneHeight, 0, org))
	{
		/* While carrying, home is the goal: the arrow leads there. */
		CG_VG_BP_Marker(bp->siteGeo[side], __("YOUR SITE"), CG_VG_BP_TeamColor(team), own && carry && CG_VG_BP_Racing());
	}
	if (eside >= 0 && CG_VG_BP_HasSite(eside) && !vg_BP_InZone(bp->siteGeo[eside], bp->siteGeo[eside][4], bp->zoneHeight, 0, org))
	{
		CG_VG_BP_Marker(bp->siteGeo[eside], __("ENEMY SITE"), CG_VG_BP_TeamColor(vg_BP_OtherTeam(team)), qfalse);
	}
}

/* ================================================================== */
/* Round lines and banner                                             */
/* ================================================================== */

/** Why the last race ended, as the banner's sub-line (NULL = no reason to name). */
static const char *CG_VG_BP_ReasonText(void)
{
	const vg_bp_cs_t *bp = &s_cg_bp.bp;

	switch (bp->lastReason)
	{
	case VG_BP_R_POWERON:
		return __("structure powered on");
	case VG_BP_R_STAGES:
		return va(__("%d : %d stages at the time limit"), bp->site[VG_BP_SIDE_AXIS].level, bp->site[VG_BP_SIDE_ALLIES].level);
	case VG_BP_R_SALVAGE:
		return __("equal stages - more salvage");
	case VG_BP_R_HOLD:
		return __("equal stages and salvage - longer Foundry hold");
	default:
		return NULL;
	}
}

static void CG_VG_BP_DrawBanner(void)
{
	static vec4_t      red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t      blue   = { .45f, .65f, 1.f, 1.f };
	static vec4_t      yellow = { 1.f, .85f, .2f, 1.f };
	static char        sub[256];
	const vg_mode_cs_t *st    = &s_cg_bp.mode;
	const char         *why   = CG_VG_BP_ReasonText(), *wins;
	int                left   = CG_VGBpCore_SecsLeft(st->phaseEnd, cg.time);
	qboolean           last   = (st->maxRounds > 0 && st->round >= st->maxRounds) ? qtrue : qfalse;
	int                winner = s_cg_bp.bp.lastWinner;

	/* The shared round banner (title 120, sub-line 152, countdown 176);
	 * the sub-line says why the race ended, then the race wins.
	 * Blueprint says "race" everywhere (rig finding: the HUD said
	 * "round" while the chat, the log and the docs say "race"), so it
	 * has its own titles and draws its own countdown below. */
	wins = va(__("race wins Axis %d : %d Allies"), st->axisWins, st->alliesWins);
	if (why)
	{
		Com_sprintf(sub, sizeof(sub), "%s   %s", why, wins);
	}
	else
	{
		Q_strncpyz(sub, wins, sizeof(sub));
	}
	if (s_cg_bp.bp.phase == VG_BP_PH_MAPEND)
	{
		last = qtrue;   /* the races are over: the countdown runs to the map end */
	}
	/* nextSecs 0: the shared banner draws no "next round in" line;
	 * Blueprint's own countdown follows at the same place (176). */
	if (winner == VG_BP_WIN_AXIS)
	{
		CG_VG_Mode_DrawBannerEx(__("THE AXIS WIN THE RACE"), .45f, red, sub, 0, last);
	}
	else if (winner == VG_BP_WIN_ALLIES)
	{
		CG_VG_Mode_DrawBannerEx(__("THE ALLIES WIN THE RACE"), .45f, blue, sub, 0, last);
	}
	else if (winner == VG_BP_WIN_DRAW)
	{
		CG_VG_Mode_DrawBannerEx(__("DRAW"), .45f, yellow, sub, 0, last);
	}
	else
	{
		/* Aborted (too few players, !mode restart, a placement change). */
		CG_VG_Mode_DrawBannerEx(__("RACE CANCELLED"), .4f, yellow, NULL, 0, last);
	}
	if (left > 0 && left < 3600)
	{
		static vec4_t white = { 1.f, 1.f, 1.f, 1.f };

		/* The shared banner's countdown rule (CG_VG_Mode_DrawBannerEx):
		 * after the last race the map ends instead. */
		CG_VG_Mode_Center(last ? va(__("map ends in %d"), left) : va(__("next race in %d"), left), 176, .2f, white);
	}
}

void CG_VG_BP_Draw2D(void)
{
	static vec4_t    white = { 1.f, 1.f, 1.f, 1.f };
	const vg_bp_cs_t *bp;
	int              hud, left;
	qboolean         modeHud = cg_vgModeHud.integer > 0 ? qtrue : qfalse;
	const char       *name;

	if (!cg.snap || !CG_VG_BP_State())
	{
		return;
	}
	bp   = &s_cg_bp.bp;
	hud  = CG_VG_BP_Hud();
	name = __(VG_BP_DISPLAY_NAME);
	left = CG_VGBpCore_SecsLeft(s_cg_bp.mode.phaseEnd, cg.time);

	switch (bp->phase)
	{
	case VG_BP_PH_NOSITES:
		if (modeHud)
		{
			CG_VG_Mode_Center(va("^3%s^7  %s", name, __("no build sites on this map")), CG_VGBP_LINE_Y, .2f, white);
		}
		return;
	case VG_BP_PH_WAIT:
		if (modeHud)
		{
			CG_VG_Mode_Center(va("^3%s^7  %s", name, __("waiting for players")), CG_VGBP_LINE_Y, .2f, white);
		}
		break;
	case VG_BP_PH_PREP:
		if (modeHud)
		{
			CG_VG_Mode_Center(va("^3%s^7  %s", name, va(__("race %d starts in %d"), s_cg_bp.mode.round + 1, left)),
			                  CG_VGBP_LINE_Y, .2f, white);
		}
		break;
	case VG_BP_PH_ACTIVE:
	case VG_BP_PH_OVERTIME:
	case VG_BP_PH_END:
	case VG_BP_PH_MAPEND:
		if (modeHud && (hud & CG_VGBP_HUD_BARS))
		{
			CG_VG_BP_DrawBars();
			/* Maps with several races: which race, and the race wins. */
			if (s_cg_bp.mode.maxRounds != 1 && s_cg_bp.mode.round > 0)
			{
				const char *round = s_cg_bp.mode.maxRounds > 0 ? va(__("race %d of %d"), s_cg_bp.mode.round, s_cg_bp.mode.maxRounds)
				                    : va(__("race %d"), s_cg_bp.mode.round);

				CG_VG_Mode_Center(va("%s  %s", round, va(__("Axis %d : %d Allies"), s_cg_bp.mode.axisWins, s_cg_bp.mode.alliesWins)),
				                  CG_VGBP_RACE_Y, .14f, vg_lookLabel);
			}
		}
		if (modeHud && (bp->phase == VG_BP_PH_END || bp->phase == VG_BP_PH_MAPEND))
		{
			CG_VG_BP_DrawBanner();
		}
		break;
	default:
		return;
	}

	/* The gameplay hints: cg_vgBpHud alone decides (not cg_vgModeHud). */
	if ((hud & CG_VGBP_HUD_OWN) && CG_VG_BP_Racing())
	{
		CG_VG_BP_DrawOwnLine();
	}
	if ((hud & CG_VGBP_HUD_MARKERS) && (bp->flags & VG_BP_CSF_MARKERS)
	    && (CG_VG_BP_Racing() || bp->phase == VG_BP_PH_PREP))
	{
		CG_VG_BP_DrawMarkers();
	}
}

/* ================================================================== */
/* Zone outlines (bit 8)                                              */
/* ================================================================== */

void CG_VG_BP_AddScene(void)
{
	const vg_bp_cs_t *bp;
	byte             rgb[3];
	vec3_t           base;
	int              side;
	float            h;

	if (!cg.snap || !CG_VG_BP_State() || !CG_VG_BP_ZonesLive())
	{
		return;
	}
	bp = &s_cg_bp.bp;
	/* The server's vg_mode_bp_markers 0 switches markers AND outlines
	 * off for everybody (a "pure" server); the player's bit only for
	 * himself. */
	if (!(CG_VG_BP_Hud() & CG_VGBP_HUD_OUTLINES) || !(bp->flags & VG_BP_CSF_MARKERS))
	{
		return;
	}
	h = (float)bp->zoneHeight - CG_VGBP_RING_LIFT;
	if (CG_VG_BP_HasFoundry())
	{
		VectorSet(base, (float)bp->foundry[0], (float)bp->foundry[1], (float)bp->foundry[2] + CG_VGBP_RING_LIFT);
		CG_VG_BP_TeamRGB(bp->fOwner, rgb);
		CG_VG_Outline_Cylinder(base, (float)bp->foundry[3], h, rgb);
	}
	for (side = 0; side < 2; side++)
	{
		if (!CG_VG_BP_HasSite(side))
		{
			continue;
		}
		VectorSet(base, (float)bp->siteGeo[side][0], (float)bp->siteGeo[side][1], (float)bp->siteGeo[side][2] + CG_VGBP_RING_LIFT);
		CG_VG_BP_TeamRGB(vg_BP_SideTeam(side), rgb);
		CG_VG_Outline_Cylinder(base, (float)bp->siteGeo[side][4], h, rgb);
	}
}

/* ================================================================== */
/* Per-frame bookkeeping and the victory camera (bit 32)              */
/* ================================================================== */

/** Record when the own player went down (CG_VG_BP_DeploySecs). */
static void CG_VG_BP_TrackDown(void)
{
	const playerState_t *ps = &cg.snap->ps;

	if (ps->clientNum == cg.clientNum && !(ps->pm_flags & PMF_LIMBO))
	{
		if (ps->stats[STAT_HEALTH] <= 0)
		{
			if (!s_cg_bp.wasDown)
			{
				/* The server's rule counts from this moment
				 * (vg_mode_bp_respawn after going down). */
				s_cg_bp.wasDown = qtrue;
				s_cg_bp.downAt  = cg.time;
			}
		}
		else
		{
			s_cg_bp.wasDown = qfalse;
			s_cg_bp.downAt  = 0;
		}
	}
	else if ((ps->pm_flags & PMF_LIMBO) && !s_cg_bp.downAt)
	{
		/* Straight to limbo without a frame of the own body on the
		 * ground (a gib, a team change): the same moment for the
		 * server. */
		s_cg_bp.wasDown = qtrue;
		s_cg_bp.downAt  = cg.time;
	}
}

/** The winning site's side when the camera may circle it this frame, -1 otherwise. */
static int CG_VG_BP_CamSide(void)
{
	const vg_bp_cs_t *bp;
	int              side;

	if (!cg.snap || !CG_VG_BP_State())
	{
		return -1;
	}
	bp = &s_cg_bp.bp;
	if (!(CG_VG_BP_Hud() & CG_VGBP_HUD_CAM) || !(bp->flags & VG_BP_CSF_VICTORYCAM))
	{
		return -1;
	}
	if (bp->phase != VG_BP_PH_END && bp->phase != VG_BP_PH_MAPEND)
	{
		return -1;
	}
	/* The limbo menu draws its own small view, the intermission has the
	 * server's camera (the winner's camera line). */
	if (cg.showGameView || cg.snap->ps.pm_type == PM_INTERMISSION)
	{
		return -1;
	}
	side = vg_BP_TeamSide(bp->lastWinner);
	return CG_VG_BP_HasSite(side) ? side : -1;
}

qboolean CG_VG_BP_CamActive(void)
{
	return CG_VG_BP_CamSide() >= 0 ? qtrue : qfalse;
}

void CG_VG_BP_CamView(void)
{
	static vec3_t mins = { -8.f, -8.f, -8.f };
	static vec3_t maxs = { 8.f, 8.f, 8.f };
	vec3_t        focus, pos, dir, ang;
	trace_t       tr;
	float         yaw;
	int           side;

	if (!cg.snap)
	{
		return;
	}
	CG_VG_BP_TrackDown();

	side = CG_VG_BP_CamSide();
	if (side < 0)
	{
		s_cg_bp.camOn = qfalse;
		return;
	}
	if (!s_cg_bp.camOn)
	{
		/* Start in front of the site (its facing from the layout), a
		 * little to the side, so the first picture shows the structure
		 * and not its back. */
		s_cg_bp.camOn    = qtrue;
		s_cg_bp.camStart = cg.time;
		s_cg_bp.camYaw0  = (float)s_cg_bp.bp.siteGeo[side][3] + 30.f;
	}
	VectorSet(focus, (float)s_cg_bp.bp.siteGeo[side][0], (float)s_cg_bp.bp.siteGeo[side][1],
	          (float)s_cg_bp.bp.siteGeo[side][2] + CG_VGBP_CAM_FOCUS_Z);
	CG_VGBpCore_OrbitPos(focus, cg.time - s_cg_bp.camStart, CG_VGBP_CAM_RADIUS, CG_VGBP_CAM_HEIGHT, CG_VGBP_CAM_DEG_S,
	                     s_cg_bp.camYaw0, pos, &yaw);

	/* Clip like Freeze Tag's orbit: a small box traced from the site to
	 * the wanted point; the camera stops in front of the first wall, so
	 * it never shows what lies behind one. Blocked: lift it (the core's
	 * rule) and trace again, looking down over the obstacle. */
	CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	if (!tr.startsolid && !tr.allsolid && tr.fraction < 1.f)
	{
		pos[2] += CG_VGBpCore_CamLift(tr.fraction, CG_VGBP_CAM_HEIGHT);
		CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	}
	if (tr.startsolid || tr.allsolid)
	{
		/* A site focus inside solid (a placement in a low room): no
		 * camera rather than one in the wall. */
		s_cg_bp.camOn = qfalse;
		return;
	}
	VectorCopy(tr.endpos, cg.refdef_current->vieworg);
	VectorSubtract(focus, tr.endpos, dir);
	if (VectorLength(dir) > 1.f)
	{
		vectoangles(dir, ang);
	}
	else
	{
		VectorSet(ang, 30.f, yaw, 0.f);
	}
	VectorCopy(ang, cg.refdefViewAngles);
}

/* ================================================================== */
/* Limbo                                                              */
/* ================================================================== */

int CG_VG_BP_DeploySecs(void)
{
	if (!cg.snap || !CG_VG_BP_State() || s_cg_bp.bp.respawn < 0)
	{
		return -1;
	}
	/* Only inside a race: the countdown and the END banner use the
	 * mode's own delay, the phases around it the server's normal rule. */
	if (!CG_VG_BP_Racing())
	{
		return -1;
	}
	return CG_VGBpCore_DeploySecs(s_cg_bp.bp.respawn, s_cg_bp.downAt, cg.time);
}

/* ================================================================== */
/* Carriers                                                           */
/* ================================================================== */

static void CG_VG_BP_Media(void)
{
	if (s_cg_bp.mediaTried)
	{
		return;
	}
	s_cg_bp.mediaTried   = qtrue;
	s_cg_bp.crateModel   = trap_R_RegisterModel(VG_BP_MDL_CRATES);
	s_cg_bp.crateSkin[0] = trap_R_RegisterSkin("models/mapobjects/cmarker/axis_crates.skin");
	s_cg_bp.crateSkin[1] = trap_R_RegisterSkin("models/mapobjects/cmarker/allied_crates.skin");
}

/** Does the viewer see this client's crate (_carriervisible)? */
static qboolean CG_VG_BP_SeesCarrier(int clientNum)
{
	int me   = CG_VG_BP_MyTeam();
	int team = CG_VG_BP_TeamOf(clientNum);

	return CG_VGBpCore_CarrierVisible(VG_BP_CSF_CARRY(s_cg_bp.bp.flags), me != VG_BP_TEAM_NONE && me == team,
	                                  me == VG_BP_TEAM_NONE) ? qtrue : qfalse;
}

void CG_VG_BP_CarrierCrate(centity_t *cent, const refEntity_t *body, const refEntity_t *style)
{
	refEntity_t re;
	int         cl = cent->currentState.clientNum, side, i;

	if (!CG_VG_BP_State() || cent->currentState.eType != ET_PLAYER)
	{
		return;
	}
	/* A downed carrier keeps his salvage on the body (CONCEPT 2.2), so
	 * the crate stays on it until he is saved or goes to limbo. */
	if (vg_BP_CSCarry(&s_cg_bp.bp, cl) <= 0 || !CG_VG_BP_SeesCarrier(cl))
	{
		return;
	}
	CG_VG_BP_Media();
	if (!s_cg_bp.crateModel)
	{
		return;
	}
	side = vg_BP_TeamSide(CG_VG_BP_TeamOf(cl));

	Com_Memset(&re, 0, sizeof(re));
	re.hModel     = s_cg_bp.crateModel;
	re.customSkin = side >= 0 ? s_cg_bp.crateSkin[side] : 0;
	/* The accessories' light and shadow, and their "own body in first
	 * person: mirrors only" flag. */
	re.renderfx    = style->renderfx;
	re.shadowPlane = style->shadowPlane;
	VectorCopy(style->lightingOrigin, re.lightingOrigin);
	CG_PositionEntityOnTag(&re, body, "tag_back", 0, NULL);
	for (i = 0; i < 3; i++)
	{
		VectorMA(re.origin, cg_vgbp_crateOfs[i], re.axis[i], re.origin);
	}
	for (i = 0; i < 3; i++)
	{
		VectorScale(re.axis[i], CG_VGBP_CRATE_SCALE, re.axis[i]);
	}
	re.nonNormalizedAxes = qtrue;
	trap_R_AddRefEntityToScene(&re);
}

qboolean CG_VG_BP_CarrierSprite(const centity_t *cent)
{
	int cl, me;

	if (!CG_VG_BP_State() || cent->currentState.eType != ET_PLAYER)
	{
		return qfalse;
	}
	cl = cent->currentState.clientNum;
	if (vg_BP_CSCarry(&s_cg_bp.bp, cl) <= 0 || VG_BP_CSF_CARRY(s_cg_bp.bp.flags) < 1)
	{
		return qfalse;
	}
	/* The sprite helps the own team escort its haulers; it never shows
	 * an enemy where he is (the crate on the back, setting 2, is enough
	 * for the hunt). Spectators see both. */
	me = CG_VG_BP_MyTeam();
	return (me == VG_BP_TEAM_NONE || me == CG_VG_BP_TeamOf(cl)) ? qtrue : qfalse;
}

/* ================================================================== */
/* Command map                                                        */
/* ================================================================== */

/** Append one icon; returns the new count. */
static int CG_VG_BP_AddIcon(cg_vgbp_mapicon_t *icons, int n, int max, float x, float y, float z, qhandle_t shader, float size,
                            const float *color)
{
	if (n >= max || !shader)
	{
		return n;
	}
	VectorSet(icons[n].origin, x, y, z);
	icons[n].shader = shader;
	icons[n].size   = size;
	Vector4Copy(color, icons[n].color);
	return n + 1;
}

int CG_VG_BP_MapIcons(cg_vgbp_mapicon_t *icons, int max)
{
	static vec4_t    white = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t    dim   = { 1.f, 1.f, 1.f, .55f };
	const vg_bp_cs_t *bp;
	int              n     = 0, side, i, me;
	qhandle_t        flag;

	if (!icons || max <= 0 || !cg.snap || !CG_VG_BP_State() || !CG_VG_BP_ZonesLive())
	{
		return 0;
	}
	bp = &s_cg_bp.bp;
	if (CG_VG_BP_HasFoundry())
	{
		/* The stock spawn flags in the owner's colour; neutral = the
		 * flag's grey shadow (no neutral command-map flag in pak0). */
		flag = bp->fOwner == VG_BP_TEAM_AXIS ? cgs.media.commandCentreSpawnShader[0]
		       : (bp->fOwner == VG_BP_TEAM_ALLIES ? cgs.media.commandCentreSpawnShader[1] : cgs.media.commandCentreSpawnShadow);
		n = CG_VG_BP_AddIcon(icons, n, max, (float)bp->foundry[0], (float)bp->foundry[1], (float)bp->foundry[2], flag, 18.f,
		                     bp->fContested && !CG_VGBpCore_Blink(cg.time, CG_VGBP_BLINK_MS) ? dim : white);
	}
	for (side = 0; side < 2; side++)
	{
		const int *g = bp->siteGeo[side];

		if (!CG_VG_BP_HasSite(side))
		{
			continue;
		}
		/* The stock constructible icons in the team's colour. */
		n = CG_VG_BP_AddIcon(icons, n, max, (float)g[0], (float)g[1], (float)g[2], cgs.media.ccConstructIcon[side], 18.f, white);
		/* The alert on a site under attack: armed dynamite in it (the
		 * live count from the configstring) or the 5 s after a
		 * sabotage / refused attempt / abort. Blinking, a little up and
		 * right of the site icon so both stay readable. */
		if (CG_VGBpCore_Blink(cg.time, CG_VGBP_BLINK_MS))
		{
			if (bp->site[side].dynamite > 0)
			{
				n = CG_VG_BP_AddIcon(icons, n, max, (float)g[0], (float)g[1], (float)g[2], cgs.media.ccDestructIcon[2][0], 14.f, white);
			}
			else if (s_cg_bp.alertUntil[side] > cg.time)
			{
				n = CG_VG_BP_AddIcon(icons, n, max, (float)g[0], (float)g[1], (float)g[2],
				                     s_cg_bp.alertTool[side] == VG_BP_TOOL_DYNAMITE ? cgs.media.ccDestructIcon[2][0]
				                     : cgs.media.ccDestructIcon[1][0], 14.f, white);
			}
		}
	}
	/* Team-mate carriers (spectators: everybody's): the construction
	 * sprite where they are. In the PVS the entity's own position, else
	 * the team info's (own team only, a second old at most). */
	me = CG_VG_BP_MyTeam();
	for (i = 0; i < MAX_CLIENTS && i < bp->n; i++)
	{
		int team;

		if (i == cg.clientNum || vg_BP_CSCarry(bp, i) <= 0)
		{
			continue;
		}
		team = CG_VG_BP_TeamOf(i);
		if (team == VG_BP_TEAM_NONE || (me != VG_BP_TEAM_NONE && team != me))
		{
			continue;
		}
		if (cg_entities[i].currentValid)
		{
			n = CG_VG_BP_AddIcon(icons, n, max, cg_entities[i].lerpOrigin[0], cg_entities[i].lerpOrigin[1], cg_entities[i].lerpOrigin[2],
			                     cgs.media.compassConstructShader, 9.f, CG_VG_BP_TeamColor(team));
		}
		else if (me != VG_BP_TEAM_NONE)
		{
			n = CG_VG_BP_AddIcon(icons, n, max, cgs.clientinfo[i].location[0], cgs.clientinfo[i].location[1], cgs.clientinfo[i].location[2],
			                     cgs.media.compassConstructShader, 9.f, CG_VG_BP_TeamColor(team));
		}
	}
	return n;
}

/* ================================================================== */
/* Events ("vgbe") and scores ("vgbps")                               */
/* ================================================================== */

/** One feed line in the chat area, in the team's colour (and the console). */
static void CG_VG_BP_Feed(int team, const char *text)
{
	char line[MAX_SAY_TEXT];

	if (!text || !text[0] || !(CG_VG_BP_Hud() & CG_VGBP_HUD_FEED))
	{
		return;
	}
	Com_sprintf(line, sizeof(line), "%s%s", team == VG_BP_TEAM_AXIS ? "^1" : (team == VG_BP_TEAM_ALLIES ? "^4" : "^3"), text);
	/* The path of a server game message (cg_servercmds.c "gamechat"):
	 * the new chat's history first, then the stock chat lines. */
	CG_VgChat_Hint(VG_CHAT_SERVER, -1, NULL, line, qfalse);
	CG_AddToTeamChat(line, cg.snap ? cg.snap->ps.clientNum : -1);
	CG_Printf("%s\n", line);
}

/** One HQ voice line of the listener's team folder; registered on first use. */
static void CG_VG_BP_Voice(int which)
{
	int side = vg_BP_TeamSide(CG_VG_BP_MyTeam());

	if (side < 0 || which < 0 || which >= CG_VGBP_SFX_COUNT || !(CG_VG_BP_Hud() & CG_VGBP_HUD_FEED))
	{
		return;   /* spectators get no team's HQ */
	}
	if (!s_cg_bp.sfxTried[side][which])
	{
		s_cg_bp.sfxTried[side][which] = qtrue;
		s_cg_bp.sfx[side][which]      = trap_S_RegisterSound(va("sound/vo/general/%s/%s.wav", side == VG_BP_SIDE_AXIS ? "axis" : "allies",
		                                                       cg_vgbp_sfxName[which]), qfalse);
	}
	if (s_cg_bp.sfx[side][which])
	{
		trap_S_StartLocalSound(s_cg_bp.sfx[side][which], CHAN_ANNOUNCER);
	}
}

/** Raise the command-map alert of a site (5 s). */
static void CG_VG_BP_Alert(int team, int tool)
{
	int side = vg_BP_TeamSide(team);

	if (side < 0)
	{
		return;
	}
	s_cg_bp.alertUntil[side] = cg.time + CG_VGBP_ALERT_MS;
	s_cg_bp.alertTool[side]  = tool;
}

/** The next stage's text after a completed one: "next: Antenna" or "ready to power on". */
static const char *CG_VG_BP_NextText(int level, int S)
{
	if (S >= VG_BP_MIN_STAGES && level + 1 < S)
	{
		return va(__("next: %s"), __(vg_BP_StageName(level + 1, S)));
	}
	return __("ready to power on");
}

static void CG_VG_BP_Event(int ev, int team, int slot, int a, int b, int c)
{
	int        me    = CG_VG_BP_MyTeam();
	qboolean   axis  = team == VG_BP_TEAM_AXIS ? qtrue : qfalse;
	qboolean   mine  = (me != VG_BP_TEAM_NONE && me == team) ? qtrue : qfalse;
	qboolean   spec  = me == VG_BP_TEAM_NONE ? qtrue : qfalse;
	const char *stage;

	if (team != VG_BP_TEAM_AXIS && team != VG_BP_TEAM_ALLIES)
	{
		return;   /* every event names a team (bg_vg_blueprint.h) */
	}
	switch (ev)
	{
	case VG_BP_EV_CAPTURE:
		CG_VG_BP_Feed(team, axis ? __("The Axis captured the Foundry") : __("The Allies captured the Foundry"));
		if (!spec)
		{
			CG_VG_BP_Voice(mine ? CG_VGBP_SFX_CAPTURED : CG_VGBP_SFX_LOST);
		}
		break;
	case VG_BP_EV_NEUTRAL:
		CG_VG_BP_Feed(VG_BP_TEAM_NONE, __("The Foundry is neutral"));
		break;
	case VG_BP_EV_DELIVER:
		/* Deliveries are many: the own team (and spectators) only. */
		if (mine || spec)
		{
			CG_VG_BP_Feed(team, va(__("%s^7 delivered %d salvage"), CG_VG_BP_Name(slot), a > 0 ? a : 1));
		}
		break;
	case VG_BP_EV_STAGE:
		stage = a >= 0 ? __(vg_BP_NameMsgid(a)) : "";
		CG_VG_BP_Feed(team, va(axis ? __("Axis: %s complete (%d/%d) - %s") : __("Allies: %s complete (%d/%d) - %s"),
		                       stage, b, c, CG_VG_BP_NextText(b, c)));
		if (mine)
		{
			CG_VG_BP_Voice(CG_VGBP_SFX_STAGE);
		}
		break;
	case VG_BP_EV_SABOTAGE:
		/* team = the victim site's team. a < 0: no stage was lost, only
		 * the work on the next one. */
		if (a >= 0)
		{
			CG_VG_BP_Feed(team, va(axis ? __("Axis: %s sabotaged! (%d/%d)") : __("Allies: %s sabotaged! (%d/%d)"),
			                       __(vg_BP_NameMsgid(a)), b, s_cg_bp.bp.stages));
		}
		else
		{
			CG_VG_BP_Feed(team, axis ? __("Axis: build work sabotaged!") : __("Allies: build work sabotaged!"));
		}
		CG_VG_BP_Alert(team, c);
		if (mine)
		{
			CG_VG_BP_Voice(CG_VGBP_SFX_SABOTAGED);
		}
		break;
	case VG_BP_EV_REFUSED:
		/* Only the saboteur hears why nothing happened. */
		if (slot == cg.clientNum)
		{
			CG_VG_BP_Feed(VG_BP_TEAM_NONE, __("Shielded - this build site was just sabotaged"));
		}
		CG_VG_BP_Alert(team, c);
		break;
	case VG_BP_EV_DYNAMITE:
		CG_VG_BP_Feed(team, axis ? __("Dynamite planted at the Axis build site!") : __("Dynamite planted at the Allied build site!"));
		CG_VG_BP_Alert(team, VG_BP_TOOL_DYNAMITE);
		if (mine)
		{
			CG_VG_BP_Voice(CG_VGBP_SFX_DYNAMITE);
		}
		break;
	case VG_BP_EV_DEFUSED:
		CG_VG_BP_Feed(team, axis ? __("Dynamite defused at the Axis build site") : __("Dynamite defused at the Allied build site"));
		s_cg_bp.alertUntil[vg_BP_TeamSide(team)] = 0;
		if (mine)
		{
			CG_VG_BP_Voice(CG_VGBP_SFX_DEFUSED);
		}
		break;
	case VG_BP_EV_POWERUP:
		if (mine)
		{
			CG_VG_BP_Feed(team, va(__("Powering up - defend your build site for %d seconds!"), a));
		}
		else if (spec)
		{
			CG_VG_BP_Feed(team, va(axis ? __("The Axis are powering up: %d seconds") : __("The Allies are powering up: %d seconds"), a));
		}
		else
		{
			CG_VG_BP_Feed(team, va(axis ? __("^1The Axis are powering up!^7 %d seconds to stop them")
			                       : __("^1The Allies are powering up!^7 %d seconds to stop them"), a));
		}
		/* Both teams must react: everybody hears the radar starting. */
		if (CG_VG_BP_Hud() & CG_VGBP_HUD_FEED)
		{
			if (!s_cg_bp.sfxPowerupTried)
			{
				s_cg_bp.sfxPowerupTried = qtrue;
				s_cg_bp.sfxPowerup      = trap_S_RegisterSound(CG_VGBP_SFX_POWERUP, qfalse);
			}
			if (s_cg_bp.sfxPowerup)
			{
				trap_S_StartLocalSound(s_cg_bp.sfxPowerup, CHAN_ANNOUNCER);
			}
		}
		break;
	case VG_BP_EV_ABORT:
		CG_VG_BP_Feed(team, axis ? __("Axis: power-up aborted!") : __("Allies: power-up aborted!"));
		CG_VG_BP_Alert(team, c);
		if (mine)
		{
			CG_VG_BP_Voice(CG_VGBP_SFX_SABOTAGED);
		}
		break;
	case VG_BP_EV_SUPPLIED:
		if (mine || spec)
		{
			CG_VG_BP_Feed(team, va(__("%s^7 supplied the build site: +%d%% build speed"), CG_VG_BP_Name(slot), a));
		}
		break;
	case VG_BP_EV_CATCHUP:
		if (mine)
		{
			CG_VG_BP_Feed(team, va(__("Catch-up: your Foundry produces +%d%%"), a));
		}
		break;
	case VG_BP_EV_STEAL:
		CG_VG_BP_Feed(team, va(__("%s^7 took %d salvage from an enemy pile"), CG_VG_BP_Name(slot), b > 0 ? b : 1));
		break;
	case VG_BP_EV_CATCHDROP:
		/* _killdropmode 2: only the two players involved get a line, so
		 * they learn why THIS kill dropped salvage (most kills do not);
		 * one line per kill for everybody would flood the feed. slot =
		 * killer (the trailing team), b = victim (the leading team). */
		if (slot == cg.clientNum)
		{
			CG_VG_BP_Feed(team, va(__("Catch-up salvage: your kill dropped %d salvage - the enemy leads in stages"), a > 0 ? a : 1));
		}
		else if (b == cg.clientNum)
		{
			CG_VG_BP_Feed(team, __("Your team leads in stages - your body dropped catch-up salvage"));
		}
		break;
	default:
		break;   /* an event of a newer server: nothing to say */
	}
}

qboolean CG_VG_BP_ServerCommand(const char *cmd)
{
	if (!Q_stricmp(cmd, VG_BP_EVENT_CMD))
	{
		/* Only while the mode runs here: a late event after a mode
		 * change must not print a line for a mode that is gone. */
		if (cg.snap && CG_VG_BP_State() && trap_Argc() >= 7)
		{
			CG_VG_BP_Event(atoi(CG_Argv(1)), atoi(CG_Argv(2)), atoi(CG_Argv(3)), atoi(CG_Argv(4)), atoi(CG_Argv(5)),
			               atoi(CG_Argv(6)));
		}
		return qtrue;
	}
	if (!Q_stricmp(cmd, VG_BP_SCORE_CMD))
	{
		/* CG_Argv matches vg_bp_argfn (int -> const char *). Malformed:
		 * every count 0 (parser contract); only reported with
		 * developer 1, it can only come from a broken server. */
		if (vg_BP_ParseScoreCmd(CG_Argv, trap_Argc(), s_cg_bp.score, MAX_CLIENTS) < 0)
		{
			CG_DPrintf("^3VG_BP: malformed %s command ignored\n", VG_BP_SCORE_CMD);
		}
		return qtrue;
	}
	return qfalse;
}

/* ================================================================== */
/* Intermission, scoreboard, stats                                    */
/* ================================================================== */

const char *CG_VG_BP_MapLine(const vg_mode_cs_t *st, float *bg)
{
	static char line[256];
	const char  *head, *why = NULL;

	if (!st || Q_stricmp(st->name, VG_BP_MODE_NAME) || !CG_VG_BP_State())
	{
		return NULL;
	}
	switch (vg_Mode_MapWinner(st->axisWins, st->alliesWins))
	{
	case VG_MODE_WIN_AXIS:
		head  = __("the Axis win the map");
		bg[0] = .25f;
		break;
	case VG_MODE_WIN_ALLIES:
		head  = __("the Allies win the map");
		bg[2] = .25f;
		break;
	default:
		head  = __("race wins tied");
		bg[0] = .15f;
		bg[1] = .13f;
		break;
	}
	/* How the last race was decided: the time of the power-up, or the
	 * tiebreak that settled it at the time limit. */
	switch (s_cg_bp.bp.lastReason)
	{
	case VG_BP_R_POWERON:
		why = va(__("powered on at %s"), CG_VG_BP_Clock(s_cg_bp.bp.lastDuration));
		break;
	case VG_BP_R_STAGES:
	case VG_BP_R_SALVAGE:
	case VG_BP_R_HOLD:
		why = CG_VG_BP_ReasonText();
		break;
	default:
		break;
	}
	Com_sprintf(line, sizeof(line), "^3%s:^7 %s  ^1%d^7 : ^4%d%s%s", __(VG_BP_DISPLAY_NAME), head, st->axisWins, st->alliesWins,
	            why ? "^7 - " : "", why ? why : "");
	return line;
}

qboolean CG_VG_BP_ScoreOn(void)
{
	return CG_VG_BP_State();
}

void CG_VG_BP_ScoreOf(int clientNum, int *builtMille, int *hauled, int *sabotages, int *roundScore)
{
	const vg_bp_score_t *s;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		*builtMille = *hauled = *sabotages = *roundScore = 0;
		return;
	}
	s           = &s_cg_bp.score[clientNum];
	*builtMille = s->builtMille;
	*hauled     = s->hauled;
	*sabotages  = s->sabotages;
	*roundScore = vg_BP_RoundScore(s->builtMille, s->hauled, s->sabotages, s->captures, s->saves, s->defuses);
}

/** Read " vgbp <builtMille> <hauled> <sabotages>" at idx; qtrue when it is there. */
static qboolean CG_VG_BP_ReadTail(int idx, int v[3])
{
	int        i;
	const char *s;

	if (Q_stricmp(CG_Argv(idx), VG_BP_WS_TAIL))
	{
		return qfalse;   /* a stock command (mode off or a stock server) */
	}
	for (i = 0; i < 3; i++)
	{
		s = CG_Argv(idx + 1 + i);
		if (!s[0] || s[0] < '0' || s[0] > '9')
		{
			return qfalse;
		}
		v[i] = atoi(s);
		if (v[i] > VG_BP_SCORE_MAX_BUILT)
		{
			v[i] = VG_BP_SCORE_MAX_BUILT;
		}
	}
	return qtrue;
}

void CG_VG_BP_WeaponStatsTail(unsigned int *iArg, void (*txt_dump)(const char *))
{
	int  v[3];
	char built[16];

	if (!CG_VG_BP_ReadTail((int)*iArg, v))
	{
		return;
	}
	*iArg += 4;
	CG_VGBpCore_BuiltText(v[0], built, sizeof(built));
	/* Same layout as the dog tag line above it (cg_vg_dogtags.c). */
	txt_dump(va(__("^3Built: ^7%s   ^3Hauled: ^7%3d   ^3Sabotages: ^7%3d\n"), built, v[1], v[2]));
}

qboolean CG_VG_BP_GameStatsTail(int *iArg, int *builtMille, int *hauled, int *sabotages)
{
	int v[3];

	*builtMille = *hauled = *sabotages = 0;
	if (!CG_VG_BP_ReadTail(*iArg, v))
	{
		return qfalse;
	}
	*iArg      += 4;
	*builtMille = v[0];
	*hauled     = v[1];
	*sabotages  = v[2];
	return qtrue;
}
