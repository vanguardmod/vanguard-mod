/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * cg_vg_freezetag.c — the client half of the game mode Freeze Tag
 * (vg_mode freezetag; server glue g_vg_mode_freezetag.c, rules and the
 * client/server contract in src/game/bg_vg_freezetag.h):
 *
 *   - the team line under the shared mode line:
 *       Axis 4/6 standing   Allies 2/6 standing
 *       SUDDEN DEATH: no more thawing            (red, in sudden death)
 *   - the round banner sub-line ("all Allies frozen", "time is up: ...");
 *   - the thaw bar under the crosshair, for the frozen player
 *     ("Thawing 45%") and for each thawer ("Thawing <name> 45%");
 *   - the frozen overlay: a light-blue frost veil and the text
 *     "You are FROZEN - a team mate must stand next to you" with the
 *     auto-thaw countdown, instead of the stock tap-out text;
 *   - the ice tint of frozen bodies (shader vanguard/frozentint and
 *     vanguard/frozenshimmer in etmain/scripts/vanguard_freezetag.shader,
 *     built from the renderer's own $whiteimage: no new art);
 *   - the revive marker over frozen team mates and on the command map
 *     for every class, not only medics (vg_mode_ft_markers);
 *   - the optional orbit camera around the own frozen body (cg_vgFtCam,
 *     server vg_mode_ft_frozenview).
 * The map result bar of the intermission is the framework's shared one
 * ("Freeze Tag: the Axis win the map  5 : 3", cg_vg_mode.c): the mode
 * plays team rounds, so the shared team line already says it all.
 *
 * Data, all from the server, nothing guessed:
 *   CS_VG_FUN "vgm" (bg_vg_mode.c): phase, round, clock, winner, wins;
 *   CS_VG_FUN "vgf" (bg_vg_freezetag.c): standing / total per team,
 *     sudden death, the server settings the HUD needs (flags), the
 *     reason of the last round end and one state per client slot;
 *   the shown playerState (own, or the followed player's, so a
 *     spectator sees the HUD of the player he follows):
 *     stats[STAT_PS_FLAGS] & STAT_VG_FT_FROZEN  "I am frozen",
 *     stats[STAT_VG_FT]      thaw progress (+ frozen, - thawer),
 *     stats[STAT_VG_FT_AUX]  auto-thaw seconds / thaw target slot + 1.
 * The decisions themselves (HUD bits, bar decode, smoothing, markers,
 * orbit maths) are the SDK-free cg_vg_freezetag_core.c, unit-tested in
 * tests/freezetag_cg/.
 *
 * Both clients: the cgame comes from our pk3 and also runs on the
 * stock 2.60b client. Everything here uses only calls and shader stages
 * the 2.60b engine and renderer have (refEntity customShader +
 * shaderRGBA, trap_R_DrawStretchPic with the stock white shader, the
 * limbo font); no ETLegacy-only trap, so no cg.etLegacyClient branch is
 * needed (unlike the custom fonts in cg_cvars.c). Stock sounds only:
 * the freeze plays the stock death sound and the thaw the stock revive
 * event, both from the server.
 *
 * Texts: __() from the mod catalogue (assets/locale/de.po), EN + DE.
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "cg_vg_freezetag.h"
#include "cg_vg_freezetag_core.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_freezetag.h"

/* The ice tint: a pale blue multiplied onto the lit model. Multiplying
 * keeps the uniform's own colours readable (Axis and Allies stay
 * recognisable, the concept's "team colour cue" is not needed) while
 * skin and cloth turn cold. Not a client cvar: the server's
 * vg_mode_ft_tint switches it, and a client-side colour would let a
 * player make frozen bodies stand out more than for everybody else. */
#define CG_VG_FT_TINT_R     150
#define CG_VG_FT_TINT_G     205
#define CG_VG_FT_TINT_B     255
/* The shimmer: a faint additive ice-blue whose strength breathes in
 * the shader (alphaGen wave); this colour is its peak. Low on purpose:
 * it must look like frost, not like a glowing (wallhack-like) model. */
#define CG_VG_FT_SHIMMER_R  70
#define CG_VG_FT_SHIMMER_G  120
#define CG_VG_FT_SHIMMER_B  170

/* Thaw bar geometry in the 640x480 virtual screen: centred, 32 units
 * under the crosshair (240), so it is where the eyes are while thawing
 * but never covers the crosshair or the target. */
#define CG_VG_FT_BAR_W      160.f
#define CG_VG_FT_BAR_H      8.f
#define CG_VG_FT_BAR_Y      272.f

/* Frozen text lines: under the thaw bar and its label, above the
 * stock centre-print area (y ~ 380). */
#define CG_VG_FT_TEXT_Y     322.f

static struct
{
	/* Per-frame cache of the decoded configstring: the tint is asked
	 * for every model part of every frozen player, the configstring is
	 * decoded once per frame. */
	int          time;          /* cg.time the cache was filled, -1 = never  */
	qboolean     ok;            /* Freeze Tag runs and "vgf" decoded         */
	vg_mode_cs_t mode;
	vg_ft_cs_t   ft;

	/* Shaders, registered on first use: a server without Freeze Tag
	 * never loads them. */
	qhandle_t tintShader;
	qhandle_t shimmerShader;
	qboolean  shadersTried;

	/* The thaw bar as drawn (smoothed, see CG_VGFtCore_BarSmooth). */
	int barShown;
	int barRole;
	int barTime;                /* cg.time of the last bar update, 0 = none  */

	/* The frost veil: when the shown player froze, for the fade-in. */
	int frozenClient;           /* shown client that was frozen, -1 = none   */
	int frozenSince;            /* cg.time he froze (cgame's own record)     */

	/* When each slot was seen to turn FROZEN in "vgf" (the frozen pose:
	 * is a body's fall over? CG_VGFtCore_FallOver). The configstring
	 * reaches every client, also while the body is out of view, so this
	 * is the freeze time even for bodies nobody here saw fall. 0 = not
	 * frozen, or frozen before this client knew (slotsKnown). */
	int      frozenAt[VG_FT_MAX_SLOTS];
	int      wasFrozen[VG_FT_MAX_SLOTS];
	int      slotsKnown;        /* "vgf" was decoded once since CG_Init   */

	/* Waiting for the next round (late join, CG_VGFtCore_WaitNextRound). */
	qboolean waiting;           /* the wait conditions held in the last frame */
	int      waitSince;         /* cg.time they started to hold              */

	/* The orbit camera. */
	qboolean camOn;             /* the orbit drew the last view              */
	int      camBasePitch;      /* usercmd pitch the orbit is measured from  */
	float    camDist;           /* orbit distance, units                     */
} s_cg_ft = { -1, qfalse };

void CG_VG_FT_Reset(void)
{
	Com_Memset(&s_cg_ft, 0, sizeof(s_cg_ft));
	s_cg_ft.time         = -1;
	s_cg_ft.frozenClient = -1;
	s_cg_ft.camDist      = CG_VGFT_CAM_DIST_DEFAULT;
}

/**
 * @brief Keep the per-slot freeze record (frozenAt) in step with "vgf".
 *
 * A slot that turns FROZEN gets the current time; one that was already
 * frozen when this client first decoded "vgf" (it joined mid-round, a
 * demo starts mid-round) gets 0, "long ago". Called with ok = qfalse
 * while Freeze Tag does not run: every record is dropped, so a later
 * round starts clean.
 */
static void CG_VG_FT_TrackSlots(qboolean ok)
{
	int i;

	if (!ok)
	{
		Com_Memset(s_cg_ft.wasFrozen, 0, sizeof(s_cg_ft.wasFrozen));
		Com_Memset(s_cg_ft.frozenAt, 0, sizeof(s_cg_ft.frozenAt));
		return;
	}
	for (i = 0; i < VG_FT_MAX_SLOTS; i++)
	{
		/* The rule (second freeze of a slot, first decode) is in the
		 * core, unit-tested: CG_VGFtCore_TrackFrozen. */
		CG_VGFtCore_TrackFrozen(vg_FT_CSState(&s_cg_ft.ft, i) == VG_FT_ST_FROZEN, &s_cg_ft.wasFrozen[i],
		                        &s_cg_ft.frozenAt[i], s_cg_ft.slotsKnown, cg.time);
	}
	s_cg_ft.slotsKnown = 1;
}

/** Fill the cache: qtrue when the selected mode is Freeze Tag with a valid "vgf". */
static qboolean CG_VG_FT_State(void)
{
	const char *cs;

	if (s_cg_ft.time == cg.time)
	{
		return s_cg_ft.ok;
	}
	s_cg_ft.time = cg.time;
	s_cg_ft.ok   = qfalse;
	cs           = CG_ConfigString(CS_VG_FUN);
	/* Cup lock on the client too: no vg_fun, no Freeze Tag, whatever
	 * the other keys say. */
	if (!cs || !cs[0] || atoi(Info_ValueForKey(cs, "vg_fun")) == 0)
	{
		CG_VG_FT_TrackSlots(qfalse);
		return qfalse;
	}
	if (!vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), &s_cg_ft.mode)
	    || Q_stricmp(s_cg_ft.mode.name, VG_FT_MODE_NAME)
	    || !vg_FT_UnpackCS(Info_ValueForKey(cs, VG_FT_CS_KEY), &s_cg_ft.ft))
	{
		CG_VG_FT_TrackSlots(qfalse);
		return qfalse;
	}
	s_cg_ft.ok = qtrue;
	CG_VG_FT_TrackSlots(qtrue);
	return qtrue;
}

/** The HUD bits the player chose (cg_vgFtHud, decoded by the core). */
static int CG_VG_FT_Hud(void)
{
	return CG_VGFtCore_HudBits(cg_vgFtHud.integer);
}

/** A player's name from the client info, NULL for an unknown slot. */
static const char *CG_VG_FT_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : NULL;
}

/**
 * @brief Is the shown player (own, or followed) frozen right now?
 *
 * The server's STAT_VG_FT_FROZEN bit is the authority (bg_vg_freezetag.h:
 * a fresh body has 0 % progress, so the progress cannot tell). Health
 * <= 0 and "not in limbo" are checked as well, so a bit that is one
 * snapshot late after a thaw can never draw the overlay over a standing
 * player, and a limbo player (round reset) never gets it.
 */
static qboolean CG_VG_FT_ShownFrozen(void)
{
	if (!cg.snap || !CG_VG_FT_State())
	{
		return qfalse;
	}
	if (!(cg.snap->ps.stats[STAT_PS_FLAGS] & STAT_VG_FT_FROZEN))
	{
		return qfalse;
	}
	return (cg.snap->ps.stats[STAT_HEALTH] <= 0 && !(cg.snap->ps.pm_flags & PMF_LIMBO)) ? qtrue : qfalse;
}

/** Keep the record of when the shown player froze (the veil fades in from there). */
static void CG_VG_FT_TrackFrozen(qboolean frozen)
{
	if (!frozen)
	{
		s_cg_ft.frozenClient = -1;
		return;
	}
	/* A new freeze, or another frozen player is shown now (spectator
	 * switched): the veil starts from 0 again. */
	if (s_cg_ft.frozenClient != cg.snap->ps.clientNum || s_cg_ft.frozenSince > cg.time)
	{
		s_cg_ft.frozenClient = cg.snap->ps.clientNum;
		s_cg_ft.frozenSince  = cg.time;
	}
}

/* ================================================================== */
/* Mode HUD: team line, banner                                        */
/* ================================================================== */

/**
 * @brief Does the client wait for the next round (late join)? Keeps
 *        the record of how long, for the grace of the core rule.
 *
 * In limbo the snapshot is the followed team mate's, so the round slot
 * is looked up for the client's OWN number (cg.clientNum), and his own
 * team comes from the client info, as in One in the Chamber's identical
 * line (cg_vg_oitc.c). PMF_LIMBO is set in the follow snapshot too.
 */
static qboolean CG_VG_FT_WaitNextRound(void)
{
	int    st, play, onTeam, inLimbo, inRound;
	team_t team;

	if (!cg.snap || !CG_VG_FT_State())
	{
		s_cg_ft.waiting = qfalse;
		return qfalse;
	}
	st      = vg_FT_CSState(&s_cg_ft.ft, cg.clientNum);
	team    = cgs.clientinfo[cg.clientNum].team;
	play    = s_cg_ft.mode.phase == VG_MODE_PH_PLAY;
	onTeam  = team == TEAM_AXIS || team == TEAM_ALLIES;
	inLimbo = (cg.snap->ps.pm_flags & PMF_LIMBO) ? 1 : 0;
	inRound = st == VG_FT_ST_ALIVE || st == VG_FT_ST_FROZEN;
	/* The four facts start the grace clock (the core rule with a
	 * waited time of "forever" tells whether they hold); any of them
	 * failing stops it. */
	if (!CG_VGFtCore_WaitNextRound(play, onTeam, inLimbo, inRound, CG_VGFT_WAIT_GRACE_MS))
	{
		s_cg_ft.waiting = qfalse;
		return qfalse;
	}
	if (!s_cg_ft.waiting || s_cg_ft.waitSince > cg.time)
	{
		/* Just started, or cg.time went back (demo seek): from now. */
		s_cg_ft.waiting   = qtrue;
		s_cg_ft.waitSince = cg.time;
	}
	return CG_VGFtCore_WaitNextRound(play, onTeam, inLimbo, inRound, cg.time - s_cg_ft.waitSince) ? qtrue : qfalse;
}

void CG_VG_FT_DrawTeamLine(const vg_mode_cs_t *st)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	float         y      = 72;

	if (!st || Q_stricmp(st->name, VG_FT_MODE_NAME) || st->phase != VG_MODE_PH_PLAY)
	{
		return;
	}
	if (!CG_VG_FT_State())
	{
		return;
	}
	if (CG_VG_FT_Hud() & CG_VGFT_HUD_TEAM)
	{
		/* y 72: one line under the shared mode line (56), the layout
		 * every mode uses. Standing / in the round per team: the number
		 * that decides the round (frozen players do not count). */
		CG_VG_Mode_Center(va(__("Axis %d/%d standing   Allies %d/%d standing"),
		                     s_cg_ft.ft.axisStanding, s_cg_ft.ft.axisTotal, s_cg_ft.ft.alliesStanding, s_cg_ft.ft.alliesTotal),
		                  y, .2f, white);
		y += 16;
		/* The server's SUDDEN flag is the authority (it flips in the
		 * frame sudden death starts; sdAt alone would be guessed from
		 * cg.time). */
		if (s_cg_ft.ft.flags & VG_FT_CSF_SUDDEN)
		{
			CG_VG_Mode_Center(__("SUDDEN DEATH: no more thawing"), y, .2f, red);
			y += 16;
		}
	}
	/* Rig QA on 005fc25: a player who joined during the round sat in
	 * limbo under the stock "Deploying in N seconds", which never comes
	 * true (no waves in Freeze Tag; CG_VG_FT_HideStockDeploy hides it).
	 * This says what really happens, under the team lines, with the
	 * same msgid and colour as One in the Chamber's late-join line. Not
	 * a cg_vgFtHud bit: it replaces a stock text the player always had;
	 * like every mode line it goes with cg_vgModeHud 0. */
	if (CG_VG_FT_WaitNextRound())
	{
		CG_VG_Mode_Center(__("You join the next round"), y, .2f, yellow);
	}
}

qboolean CG_VG_FT_DrawBanner(const vg_mode_cs_t *st, int left, qboolean last)
{
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t blue   = { .45f, .65f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	static char   sub[256];
	const char    *why = NULL, *wins;

	if (!st || Q_stricmp(st->name, VG_FT_MODE_NAME) || !CG_VG_FT_State())
	{
		return qfalse;
	}
	/* A cancelled round (too few players, !mode restart): the shared
	 * "ROUND CANCELLED" says it. */
	if (st->winner != VG_MODE_WIN_AXIS && st->winner != VG_MODE_WIN_ALLIES && st->winner != VG_MODE_WIN_DRAW)
	{
		return qfalse;
	}
	/* Why the round ended, from the server's reason (the counts are the
	 * ones of the round end: the glue keeps "vgf" until the next PREP). */
	switch (s_cg_ft.ft.reason)
	{
	case VG_FT_R_FROZEN:
		/* The loser's whole team is frozen. */
		why = st->winner == VG_MODE_WIN_AXIS ? __("all Allies frozen")
		      : (st->winner == VG_MODE_WIN_ALLIES ? __("all Axis frozen") : NULL);
		break;
	case VG_FT_R_WIPED:
		why = __("both teams frozen at once");
		break;
	case VG_FT_R_TIME:
	case VG_FT_R_MAPTIME:
		/* The clock rule (vg_mode_ft_timewin): more standing players win. */
		why = va(__("time is up: Axis %d : %d Allies standing"), s_cg_ft.ft.axisStanding, s_cg_ft.ft.alliesStanding);
		break;
	default:
		break;
	}
	wins = va(__("round wins Axis %d : %d Allies"), st->axisWins, st->alliesWins);
	/* Own buffer: va() rotates a few static buffers, and both parts are
	 * va() results. */
	if (why)
	{
		Com_sprintf(sub, sizeof(sub), "%s   %s", why, wins);
	}
	else
	{
		Q_strncpyz(sub, wins, sizeof(sub));
	}
	if (st->winner == VG_MODE_WIN_AXIS)
	{
		CG_VG_Mode_DrawBannerEx(__("THE AXIS WIN THE ROUND"), .45f, red, sub, left, last);
	}
	else if (st->winner == VG_MODE_WIN_ALLIES)
	{
		CG_VG_Mode_DrawBannerEx(__("THE ALLIES WIN THE ROUND"), .45f, blue, sub, left, last);
	}
	else
	{
		CG_VG_Mode_DrawBannerEx(__("DRAW"), .45f, yellow, sub, left, last);
	}
	return qtrue;
}

/* ================================================================== */
/* Frozen overlay and thaw bar                                        */
/* ================================================================== */

qboolean CG_VG_FT_HideStockWounded(void)
{
	return CG_VG_FT_ShownFrozen();
}

qboolean CG_VG_FT_HideStockDeploy(void)
{
	/* Inside a round (PLAY and its END banner) the server's spawn rule
	 * spawns nobody by reinforcement wave: a limbo player either spawns
	 * at once (round start, _latejoin 1, a lost body) or waits for the
	 * next countdown. The stock wave countdown is wrong for all of them.
	 * Outside a round (WAIT, PREP) the stock rules apply, and so does
	 * the stock text. */
	if (!CG_VG_FT_State())
	{
		return qfalse;
	}
	return (s_cg_ft.mode.phase == VG_MODE_PH_PLAY || s_cg_ft.mode.phase == VG_MODE_PH_END) ? qtrue : qfalse;
}

void CG_VG_FT_DrawVeil(void)
{
	vec4_t   col;
	float    a, w, h, band;
	int      i;
	qboolean frozen = CG_VG_FT_ShownFrozen();

	/* The veil is drawn before the 2D HUD (CG_VG_FT_Draw2D), so it keeps
	 * the freeze record first; tracking twice a frame is harmless. */
	CG_VG_FT_TrackFrozen(frozen);
	if (!frozen || !(CG_VG_FT_Hud() & CG_VGFT_HUD_OVERLAY) || cg.showGameView)
	{
		return;
	}
	a = CG_VGFtCore_VeilAlpha(cg.time - s_cg_ft.frozenSince, cg.time);
	if (a <= 0.f)
	{
		return;
	}
	/* Real screen pixels (like the poison vignette): covers the full
	 * width on any aspect ratio and is not shrunk by the HUD editor's
	 * preview scale. Only the stock white shader with a colour: no new
	 * art, and the same call on ETLegacy and 2.60b. */
	w = (float)cgs.glconfig.vidWidth;
	h = (float)cgs.glconfig.vidHeight;
	Vector4Set(col, .62f, .85f, 1.f, a);
	trap_R_SetColor(col);
	trap_R_DrawStretchPic(0, 0, w, h, 0, 0, 1, 1, cgs.media.whiteShader);
	/* Frost at the edges: four nested frames, each a little thicker, so
	 * the colour builds up towards the border (a soft vignette from
	 * flat rectangles, without a gradient texture). The centre keeps
	 * only the light veil: the frozen player sees who comes for him. */
	Vector4Set(col, .75f, .92f, 1.f, a * .55f);
	trap_R_SetColor(col);
	for (i = 1; i <= 4; i++)
	{
		band = h * .025f * (float)i;
		trap_R_DrawStretchPic(0, 0, w, band, 0, 0, 1, 1, cgs.media.whiteShader);              /* top    */
		trap_R_DrawStretchPic(0, h - band, w, band, 0, 0, 1, 1, cgs.media.whiteShader);       /* bottom */
		trap_R_DrawStretchPic(0, band, band, h - 2.f * band, 0, 0, 1, 1, cgs.media.whiteShader);       /* left  */
		trap_R_DrawStretchPic(w - band, band, band, h - 2.f * band, 0, 0, 1, 1, cgs.media.whiteShader); /* right */
	}
	trap_R_SetColor(NULL);
}

/** The thaw bar with its label, centred under the crosshair. */
static void CG_VG_FT_DrawBar(int permille, const char *label)
{
	static vec4_t back   = { 0.f, 0.f, 0.f, .55f };
	static vec4_t frame  = { .75f, .92f, 1.f, .8f };
	static vec4_t fill   = { .55f, .85f, 1.f, .95f };
	static vec4_t text   = { .8f, .95f, 1.f, 1.f };
	/* Centred like its label (CG_VG_Mode_Center), so both move out from
	 * under the expanded command map together (the bar with its 1-unit
	 * frame is the box tested). */
	float         x      = CG_VG_Mode_CenterX(CG_VG_FT_BAR_W + 2.f, CG_VG_FT_BAR_Y - 1.f, CG_VG_FT_BAR_Y + CG_VG_FT_BAR_H + 1.f)
	                       - CG_VG_FT_BAR_W / 2.f;

	CG_FillRect(x, CG_VG_FT_BAR_Y, CG_VG_FT_BAR_W, CG_VG_FT_BAR_H, back);
	if (permille > 0)
	{
		CG_FillRect(x, CG_VG_FT_BAR_Y, CG_VG_FT_BAR_W * (float)permille / (float)CG_VGFT_BAR_FULL, CG_VG_FT_BAR_H, fill);
	}
	CG_DrawRect_FixedBorder(x - 1.f, CG_VG_FT_BAR_Y - 1.f, CG_VG_FT_BAR_W + 2.f, CG_VG_FT_BAR_H + 2.f, 1, frame);
	/* The label under the bar (18 units: the text's baseline). */
	CG_VG_Mode_Center(label, CG_VG_FT_BAR_Y + CG_VG_FT_BAR_H + 14.f, .2f, text);
}

void CG_VG_FT_Draw2D(void)
{
	static vec4_t ice  = { .7f, .9f, 1.f, 1.f };
	static vec4_t red  = { 1.f, .3f, .25f, 1.f };
	static vec4_t grey = { .75f, .75f, .75f, .9f };
	int           hud, target = 0, role, dt, aux;
	qboolean      frozen, play;
	const char    *who;

	if (!cg.snap || !CG_VG_FT_State() || cg.showGameView)
	{
		s_cg_ft.barTime = 0;
		return;
	}
	hud    = CG_VG_FT_Hud();
	frozen = CG_VG_FT_ShownFrozen();
	aux    = cg.snap->ps.stats[STAT_VG_FT_AUX];
	/* Thawing exists only while a round is played. Rig QA on 005fc25
	 * saw the thaw bar in the END banner: the stats keep the value of
	 * the last PLAY frame there, so the phase decides, not the stats.
	 * The frozen player still lies frozen in END (veil, tint, orbit),
	 * but nobody thaws him any more and nothing counts down. */
	play   = s_cg_ft.mode.phase == VG_MODE_PH_PLAY ? qtrue : qfalse;
	/* Also here, not only in the veil: with the overlay bit off the veil
	 * returns early, and the record must still follow every freeze. */
	CG_VG_FT_TrackFrozen(frozen);

	/* Bit 1: the thaw bar. The core decodes the two stats (frozen: own
	 * progress; thawer: minus the body's progress and its slot + 1). */
	role = play ? CG_VGFtCore_Bar(frozen ? 1 : 0, cg.snap->ps.stats[STAT_VG_FT], aux, &target) : CG_VGFT_BAR_NONE;
	dt   = s_cg_ft.barTime ? cg.time - s_cg_ft.barTime : -1;   /* -1: no last frame, snap */
	if (role != s_cg_ft.barRole)
	{
		dt = -1;   /* a new bar (froze, started thawing): no animation from the old one */
	}
	s_cg_ft.barShown = CG_VGFtCore_BarSmooth(s_cg_ft.barShown, target, dt);
	s_cg_ft.barRole  = role;
	s_cg_ft.barTime  = cg.time;

	if ((hud & CG_VGFT_HUD_BAR) && role == CG_VGFT_BAR_THAWER)
	{
		/* "Thawing <name> 45%": the thawer sees whose body it is (the
		 * server's AUX slot), so two bodies next to each other are not
		 * confused. Without a known name the frozen player's wording. */
		who = CG_VG_FT_Name(vg_FT_AuxTargetSlot(aux));
		CG_VG_FT_DrawBar(s_cg_ft.barShown,
		                 who ? va(__("Thawing %s^7 %d%%"), who, CG_VGFtCore_Percent(s_cg_ft.barShown))
		                 : va(__("Thawing %d%%"), CG_VGFtCore_Percent(s_cg_ft.barShown)));
	}
	else if ((hud & CG_VGFT_HUD_BAR) && role == CG_VGFT_BAR_FROZEN && (target > 0 || s_cg_ft.barShown > 0))
	{
		/* The frozen player's bar only while there is progress: an
		 * empty "Thawing 0%" would promise a thaw nobody is doing (the
		 * text below says what has to happen). */
		CG_VG_FT_DrawBar(s_cg_ft.barShown, va(__("Thawing %d%%"), CG_VGFtCore_Percent(s_cg_ft.barShown)));
	}

	/* Bit 2: the frozen text, instead of the stock tap-out text
	 * (CG_VG_FT_HideStockWounded). Only for our own body: it speaks to
	 * "you", and the stock wounded text is not shown to spectators
	 * either (CG_DrawLimboMessage); a spectator following a frozen
	 * player still sees his veil and his bar. */
	if (!frozen || !(hud & CG_VGFT_HUD_OVERLAY) || cg.snap->ps.clientNum != cg.clientNum)
	{
		return;
	}
	/* In END the round is decided: "a team mate must stand next to
	 * you" and an auto-thaw countdown would promise what no longer
	 * happens (the banner says what comes next). Only the orbit hint
	 * stays, at its usual place, while the orbit runs. */
	if (play)
	{
		CG_VG_Mode_Center(__("You are FROZEN - a team mate must stand next to you"), CG_VG_FT_TEXT_Y, .22f, ice);
		if (s_cg_ft.ft.flags & VG_FT_CSF_SUDDEN)
		{
			/* Sudden death: nothing thaws any more, also not by itself. */
			CG_VG_Mode_Center(__("SUDDEN DEATH: no more thawing"), CG_VG_FT_TEXT_Y + 16.f, .2f, red);
		}
		else if (aux > 0)
		{
			/* AUX = whole seconds until the auto-thaw (0 = none coming:
			 * vg_mode_ft_autothaw 0). The server counts it, so it
			 * matches the real thaw to the second; "0:42" like the stock
			 * timers. */
			CG_VG_Mode_Center(va(__("thaws by itself in %d:%02d"), aux / 60, aux % 60), CG_VG_FT_TEXT_Y + 16.f, .2f, ice);
		}
	}
	if (s_cg_ft.camOn)
	{
		/* Tell how the orbit works while it runs (it starts by itself). */
		CG_VG_Mode_Center(__("mouse: turn the camera, wheel: zoom"), CG_VG_FT_TEXT_Y + 32.f, .16f, grey);
	}
}

/* ================================================================== */
/* Ice tint                                                           */
/* ================================================================== */

/** Is this player entity a frozen body the server lists as frozen? */
static qboolean CG_VG_FT_BodyFrozen(int clientNum)
{
	return vg_FT_CSState(&s_cg_ft.ft, clientNum) == VG_FT_ST_FROZEN ? qtrue : qfalse;
}

/* ================================================================== */
/* Frozen pose                                                        */
/* ================================================================== */

/** Does this animation carry the death priority (CG_VGFT_POSE_DEATH_PRIORITY)? */
static int CG_VG_FT_IsDeathAnim(const animation_t *a)
{
	return (a && a->priority == CG_VGFT_POSE_DEATH_PRIORITY) ? 1 : 0;
}

/** The frame an animation ends on (the first one for a reversed animation, as CG_RunLerpFrameRate plays it). */
static int CG_VG_FT_AnimLast(const animation_t *a)
{
	return (a->flags & ANIMFL_REVERSED) ? a->firstFrame : a->firstFrame + a->numFrames - 1;
}

/**
 * @brief The character's corpse pose: its first death-priority animation
 *        ("dead_corpse" in human_base.anim, one lying frame).
 * @param[out] index its animation number
 * @return NULL when the character has none (then END keeps the stock code)
 */
static animation_t *CG_VG_FT_CorpseAnim(const animModelInfo_t *info, int *index)
{
	int i;

	for (i = 0; i < info->numAnimations; i++)
	{
		if (CG_VG_FT_IsDeathAnim(info->animations[i]))
		{
			*index = i;
			return info->animations[i];
		}
	}
	return NULL;
}

qboolean CG_VG_FT_Rigid(const centity_t *cent)
{
	const entityState_t *es = &cent->currentState;
	qboolean            ok;

	/* EF_DEAD first, the cheapest test: living players (nearly every
	 * call) leave at once. Only real player entities: a corpse
	 * (ET_CORPSE) is no frozen body. */
	if (es->eType != ET_PLAYER || !(es->eFlags & EF_DEAD) || es->clientNum < 0 || es->clientNum >= MAX_CLIENTS)
	{
		return qfalse;
	}
	/* The rule (slot state AND EF_DEAD, only in PLAY / END) is in the
	 * core, unit-tested: CG_VGFtCore_Rigid. Not tied to the tint flag:
	 * a frozen body is rigid with or without the colour. */
	ok = CG_VG_FT_State();
	return CG_VGFtCore_Rigid(ok, ok && (s_cg_ft.mode.phase == VG_MODE_PH_PLAY || s_cg_ft.mode.phase == VG_MODE_PH_END),
	                         ok && CG_VG_FT_BodyFrozen(es->clientNum), 1) ? qtrue : qfalse;
}

qboolean CG_VG_FT_Pose(centity_t *cent, lerpFrame_t *lf, int *anim)
{
	const entityState_t *es = &cent->currentState;
	bg_character_t      *character;
	animation_t         *want, *a, *target;
	int                 idx, frozen, onDeath, wantDeath, atLast, fallOver, number = 0;

	/* Living players, other modes, unfrozen bodies: the stock code. */
	if (!CG_VG_FT_Rigid(cent))
	{
		return qfalse;
	}
	frozen = 1;
	character = CG_CharacterForClientinfo(&cgs.clientinfo[es->clientNum], cent);
	idx       = *anim & ~ANIM_TOGGLEBIT;
	if (!character || !character->animModelInfo || idx < 0 || idx >= character->animModelInfo->numAnimations)
	{
		return qfalse;   /* the stock code reports a bad animation itself */
	}
	want      = character->animModelInfo->animations[idx];
	a         = lf->animation;
	wantDeath = CG_VG_FT_IsDeathAnim(want);
	onDeath   = CG_VG_FT_IsDeathAnim(a);
	/* Also the frame actually shown: a pending blend from another
	 * frame (backlerp) is not "lying" yet. */
	atLast = (a && lf->frame == CG_VG_FT_AnimLast(a) && (lf->oldFrame == lf->frame || lf->backlerp <= 0.f)) ? 1 : 0;
	/* es->clientNum < MAX_CLIENTS == VG_FT_MAX_SLOTS (checked above). */
	fallOver = CG_VGFtCore_FallOver(s_cg_ft.frozenAt[es->clientNum], cg.time, want->duration);

	switch (CG_VGFtCore_Pose(frozen, wantDeath, onDeath, atLast, fallOver, CG_VGFtCore_LerpStale(lf->frameTime, cg.time)))
	{
	case CG_VGFT_POSE_END:
		/* Lie down at once on the last frame of a death animation: the
		 * fall is over or was not seen, the lerp frame is stale or on
		 * another animation. No blend: whatever pose the old lerp frame
		 * holds was not on screen just now (the body came into view),
		 * and a blend from it would show the body moving into place. */
		switch (CG_VGFtCore_EndTarget(wantDeath, onDeath))
		{
		case CG_VGFT_END_WANTED:
			target = want;
			number = *anim;   /* with the toggle bit: the server's animation as it is */
			break;
		case CG_VGFT_END_OWN:
			target = a;
			number = lf->animationNumber;
			break;
		default:
			target = CG_VG_FT_CorpseAnim(character->animModelInfo, &number);
			break;
		}
		if (!target)
		{
			return qfalse;   /* a character without a death animation: stock */
		}
		lf->animationNumber    = number;
		lf->oldAnimationNumber = number;
		lf->animation          = target;
		lf->frame              = CG_VG_FT_AnimLast(target);
		lf->oldFrame           = lf->frame;
		lf->frameModel         = target->mdxFile;
		lf->oldFrameModel      = target->mdxFile;
		lf->animationTime      = cg.time;
		lf->oldFrameTime       = cg.time;
		lf->frameTime          = cg.time;
		lf->backlerp           = 0.f;
		/* From the next frame on: on a death animation's last frame,
		 * HOLD. */
		return qtrue;
	case CG_VGFT_POSE_KEEP:
		/* Stay on the death animation: run it as it is (no switch), it
		 * stops on its last frame (CG_RunLerpFrameRate: "the animation
		 * is stuck at the end"), and HOLD takes over. */
		*anim = lf->animationNumber;
		return qfalse;
	case CG_VGFT_POSE_HOLD:
		/* Pin the frame. The clock is kept at "now", like a finished
		 * animation's: when the thaw switches to the revive animation,
		 * the stock blend starts from this frame at once (an old clock
		 * would make the stock code skip the first revive frames, a
		 * visible jump). */
		lf->oldFrame           = lf->frame;
		lf->oldFrameModel      = lf->frameModel;
		lf->oldFrameTime       = cg.time;
		lf->frameTime          = cg.time;
		lf->backlerp           = 0.f;
		lf->oldAnimationNumber = lf->animationNumber;
		return qtrue;
	default:
		return qfalse;
	}
}

void CG_VG_FT_Tint(const refEntity_t *ent, const entityState_t *es)
{
	refEntity_t pass;

	/* Only player models (body, head, accessories); EF_DEAD first, the
	 * cheapest test: living players (nearly every call) leave at once. */
	if (!ent || !es || es->eType != ET_PLAYER || es->number < 0 || es->number >= MAX_CLIENTS || !(es->eFlags & EF_DEAD))
	{
		return;
	}
	/* Both the server's slot state AND EF_DEAD: the slot string may be a
	 * snapshot late after a thaw, EF_DEAD clears in the thaw frame, so a
	 * thawed player never walks around tinted. */
	if (!CG_VG_FT_State() || !(s_cg_ft.ft.flags & VG_FT_CSF_TINT) || !CG_VG_FT_BodyFrozen(es->number))
	{
		return;
	}
	if (!s_cg_ft.shadersTried)
	{
		/* Registered on first use: a server without Freeze Tag never
		 * loads them. A missing shader gives 0 (nothing drawn). */
		s_cg_ft.shadersTried  = qtrue;
		s_cg_ft.tintShader    = trap_R_RegisterShader("vanguard/frozentint");
		s_cg_ft.shimmerShader = trap_R_RegisterShader("vanguard/frozenshimmer");
	}
	/* Copies: the caller's refEntity goes on to its own effect passes. */
	if (s_cg_ft.tintShader)
	{
		pass               = *ent;
		pass.customShader  = s_cg_ft.tintShader;
		pass.shaderRGBA[0] = CG_VG_FT_TINT_R;
		pass.shaderRGBA[1] = CG_VG_FT_TINT_G;
		pass.shaderRGBA[2] = CG_VG_FT_TINT_B;
		pass.shaderRGBA[3] = 255;
		trap_R_AddRefEntityToScene(&pass);
	}
	if (s_cg_ft.shimmerShader)
	{
		pass               = *ent;
		pass.customShader  = s_cg_ft.shimmerShader;
		pass.shaderRGBA[0] = CG_VG_FT_SHIMMER_R;
		pass.shaderRGBA[1] = CG_VG_FT_SHIMMER_G;
		pass.shaderRGBA[2] = CG_VG_FT_SHIMMER_B;
		pass.shaderRGBA[3] = 255;
		trap_R_AddRefEntityToScene(&pass);
	}
}

/* ================================================================== */
/* Markers                                                            */
/* ================================================================== */

/** The marker rule for one client slot (shared by the sprite and the map). */
static qboolean CG_VG_FT_MarkerFor(int clientNum)
{
	int viewer;

	if (!cg.snap || clientNum < 0 || clientNum >= MAX_CLIENTS || !CG_VG_FT_State())
	{
		return qfalse;
	}
	/* The shown player: yourself, or whom you follow (his team, his
	 * health), the same as the stock medic rule uses. */
	viewer = cg.snap->ps.clientNum;
	return CG_VGFtCore_Marker(1, (s_cg_ft.ft.flags & VG_FT_CSF_MARKERS) ? 1 : 0,
	                          CG_VG_FT_BodyFrozen(clientNum) ? 1 : 0,
	                          (cgs.clientinfo[clientNum].team == cgs.clientinfo[viewer].team) ? 1 : 0,
	                          cg.snap->ps.stats[STAT_HEALTH] > 0 ? 1 : 0) ? qtrue : qfalse;
}

qboolean CG_VG_FT_Marker(const centity_t *cent)
{
	if (!cent || !(cent->currentState.eFlags & EF_DEAD))
	{
		return qfalse;
	}
	return CG_VG_FT_MarkerFor(cent->currentState.clientNum);
}

qboolean CG_VG_FT_MapMarker(int clientNum)
{
	return CG_VG_FT_MarkerFor(clientNum);
}

/* ================================================================== */
/* Orbit camera                                                       */
/* ================================================================== */

/** The newest usercmd (what the player presses right now). */
static qboolean CG_VG_FT_Cmd(usercmd_t *cmd)
{
	Com_Memset(cmd, 0, sizeof(*cmd));
	return trap_GetUserCmd(trap_GetCurrentCmdNumber(), cmd);
}

/** May the orbit run this frame? */
static qboolean CG_VG_FT_CamWanted(void)
{
	if (cg_vgFtCam.integer <= 0 || !CG_VG_FT_ShownFrozen())
	{
		return qfalse;
	}
	/* The server allows it (vg_mode_ft_frozenview 1 or 2; 2 is the
	 * phase-2 follow cam and includes the orbit). */
	if (VG_FT_CSF_VIEW(s_cg_ft.ft.flags) < 1)
	{
		return qfalse;
	}
	/* Our own body only: in a demo the usercmds are not the viewer's
	 * mouse, a followed player's mouse is not ours either, and the
	 * limbo menu draws its own small view. */
	if (cg.demoPlayback || cg.showGameView || cg.snap->ps.clientNum != cg.clientNum
	    || (cg.snap->ps.pm_flags & PMF_FOLLOW))
	{
		return qfalse;
	}
	return qtrue;
}

void CG_VG_FT_CamView(void)
{
	static vec3_t mins = { -6.f, -6.f, -6.f };
	static vec3_t maxs = { 6.f, 6.f, 6.f };
	usercmd_t     uc;
	vec3_t        focus, pos, dir, ang;
	trace_t       tr;
	float         pitch, yaw;

	/* Called every frame (cg_view.c CG_CalcViewValues): decode "vgf"
	 * here even when no HUD or body asks for it this frame, so the
	 * per-slot freeze record (CG_VG_FT_TrackSlots) sees every freeze
	 * at its own frame, also with the scoreboard up. Cached per
	 * cg.time, so the later callers cost nothing. */
	(void)CG_VG_FT_State();

	if (!CG_VG_FT_CamWanted() || !CG_VG_FT_Cmd(&uc))
	{
		s_cg_ft.camOn = qfalse;
		return;
	}
	if (!s_cg_ft.camOn)
	{
		/* The orbit starts: the pitch is measured from where the mouse is
		 * now; the distance survives between freezes (the player's
		 * last zoom), repaired if it was never set. */
		s_cg_ft.camOn        = qtrue;
		s_cg_ft.camBasePitch = uc.angles[PITCH];
		s_cg_ft.camDist      = CG_VGFtCore_OrbitZoom(s_cg_ft.camDist, 0);
	}
	/* Yaw: exactly what the stock wounded view uses (Pmove stores
	 * usercmd + delta yaw in STAT_DEAD_YAW for a wounded player), taken
	 * from the newest usercmd so it does not wait for the prediction;
	 * switching between the stock view and the orbit keeps the
	 * direction. Pitch: from the mouse, clamped (core). */
	yaw   = SHORT2ANGLE((short)(uc.angles[YAW] + cg.predictedPlayerState.delta_angles[YAW]));
	pitch = CG_VGFtCore_OrbitPitch(uc.angles[PITCH], &s_cg_ft.camBasePitch);

	VectorCopy(cg.predictedPlayerState.origin, focus);
	focus[2] += CG_VGFT_CAM_FOCUS_Z;
	CG_VGFtCore_OrbitPos(focus, pitch, yaw, s_cg_ft.camDist, pos);

	/* Clip like the stock third-person camera: a small box traced from
	 * the body to the wanted position, MASK_SOLID, ignoring ourselves;
	 * the camera stops in front of the first wall, so it never shows
	 * what lies behind one. A focus inside solid (a body squeezed into
	 * a corner) falls back to the origin, which the server keeps free. */
	CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	if (tr.startsolid || tr.allsolid)
	{
		VectorCopy(cg.predictedPlayerState.origin, focus);
		CG_VGFtCore_OrbitPos(focus, pitch, yaw, s_cg_ft.camDist, pos);
		CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	}
	if (tr.fraction < 1.f)
	{
		/* Blocked: lift the wanted point (core) and trace again; the
		 * second trace still stops at the ceiling. */
		pos[2] += CG_VGFtCore_OrbitLift(tr.fraction);
		CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	}
	VectorCopy(tr.endpos, cg.refdef_current->vieworg);
	/* Look at the body from wherever the camera ended up (after a lift
	 * a little steeper than the orbit line), so it stays in the middle. */
	VectorSubtract(focus, tr.endpos, dir);
	if (VectorLength(dir) > 1.f)
	{
		vectoangles(dir, ang);
	}
	else
	{
		VectorSet(ang, pitch, yaw, 0.f);
	}
	VectorCopy(ang, cg.refdefViewAngles);
}

qboolean CG_VG_FT_CamZoom(int dir)
{
	if (!s_cg_ft.camOn || !CG_VG_FT_CamWanted())
	{
		return qfalse;
	}
	s_cg_ft.camDist = CG_VGFtCore_OrbitZoom(s_cg_ft.camDist, dir);
	return qtrue;
}
