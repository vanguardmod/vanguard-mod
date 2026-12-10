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
 * cg_vg_hns.c — client half of fun-mode Hide 'n Seek (v0.16.0).
 *
 * What it draws (all from the round state the server packs into
 * CS_VG_FUN, key "vgh", see bg_vg_hns.h):
 *   - the blindfold: a black screen for a seeker during the hide phase
 *     (the server does not send him the hiders anyway, so the black is
 *     the polite half of the rule, not the only one);
 *   - one status line at the top: the countdown of the phase, the
 *     player's role, the hiders left;
 *   - the round banner (who won, how) during the pause between rounds;
 *   - radar pings: short-lived markers at the hiders' positions, sent
 *     to seekers by "vghp" when vg_fun_hns_taunt has bit 2;
 *   - two stock announcer sounds (ETLegacy's osp/prepare and osp/fight)
 *     at the start of the hide and the seek phase, and the stock tick in
 *     the last five seconds of hiding.
 * Spectators see the status line and the banner, never the blindfold.
 * Texts: __() from the mod catalogue (assets/locale/de.po).
 *
 * v0.17.1 adds the hiders' tools (rules in bg_vg_hns.h):
 *   - the hider cam: a third-person orbit camera around the own body,
 *     on the server's "vghc 1" only (the server decides every use and
 *     freezes the body), mouse turns it, wheel zooms it, a trace keeps
 *     it out of walls like the stock third-person camera;
 *   - the visibility meter: low / medium / high, an estimate from the
 *     map's baked light grid at the player, the posture and the speed.
 *     Client-side only, it knows nothing about the seekers.
 */

#include "cg_local.h"
#include "cg_vg_hns.h"
#include "cg_vg_mode.h"   /* v0.18.0: shared centred text + round banner of the game-mode framework */
#include "cg_vg_look.h"   /* menu/UI redesign stage 3: status bar and round panel look */
#include "../game/bg_vg_hns.h"

static void CG_VG_HideCam_DrawHud(const vg_hns_cs_t *st);
static void CG_VG_Lg_Load(void);

#define CG_HNS_MAX_PINGS 32

static struct
{
	int    lastPhase;     /* phase seen last frame (sound cues)           */
	int    lastRound;
	int    lastTick;      /* last countdown second a tick was played      */
	int    pingUntil;     /* cg.time the pings disappear                   */
	int    phaseStart;    /* stage 3: cg.time this phase was first seen    */
	int    phaseLen;      /* stage 3: its length from there (progress bar) */
	int    numPings;
	vec3_t ping[CG_HNS_MAX_PINGS];
} s_cgh;

/**
 * @brief The round state, or qfalse when no Hide 'n Seek runs (cup
 *        server, mode off, key missing or malformed).
 */
static qboolean CG_VG_Hns_State(vg_hns_cs_t *st)
{
	const char *cs = CG_ConfigString(CS_VG_FUN);

	if (!cs || !cs[0] || atoi(Info_ValueForKey(cs, "vg_fun")) == 0)
	{
		return qfalse;
	}
	if (!vg_HNS_UnpackCS(Info_ValueForKey(cs, VG_HNS_CS_KEY), st))
	{
		return qfalse;
	}
	return st->phase != VG_HNS_PH_OFF ? qtrue : qfalse;
}

/** 1 Axis, 2 Allies, 0 spectator (the player's own team, not the followed one). */
static int CG_VG_Hns_MyTeam(void)
{
	team_t t = cgs.clientinfo[cg.clientNum].team;

	return t == TEAM_AXIS ? 1 : (t == TEAM_ALLIES ? 2 : 0);
}

static int CG_VG_Hns_SecsLeft(const vg_hns_cs_t *st)
{
	int ms = st->phaseEnd - cg.time;

	return ms > 0 ? (ms + 999) / 1000 : 0;
}

/* v0.18.0: the drawing moved to the game-mode framework
 * (CG_VG_Mode_Center, identical code), so every mode's HUD text looks
 * the same; the old name stays for the many calls below. */
#define CG_VG_Hns_Center CG_VG_Mode_Center

void CG_VG_Hns_DrawBlind(void)
{
	static const float black[4] = { 0.f, 0.f, 0.f, 1.f };
	vg_hns_cs_t        st;
	int                me;

	if (cg.demoPlayback || !CG_VG_Hns_State(&st))
	{
		return;
	}
	me = CG_VG_Hns_MyTeam();
	if (!me || me != st.seekTeam || !vg_HNS_SeekersBlind(st.phase, st.blind))
	{
		return;
	}
	CG_FillRect(0, 0, Ccg_WideX(SCREEN_WIDTH), SCREEN_HEIGHT, black);
}

/** Phase change cues: stock ETLegacy announcer sounds. */
static void CG_VG_Hns_Sounds(const vg_hns_cs_t *st)
{
	if (st->phase != s_cgh.lastPhase || st->round != s_cgh.lastRound)
	{
		if (st->phase == VG_HNS_PH_HIDE)
		{
			trap_S_StartLocalSound(trap_S_RegisterSound("sound/osp/prepare.wav", qtrue), CHAN_ANNOUNCER);
		}
		else if (st->phase == VG_HNS_PH_SEEK)
		{
			trap_S_StartLocalSound(trap_S_RegisterSound("sound/osp/fight.wav", qtrue), CHAN_ANNOUNCER);
		}
		s_cgh.lastPhase = st->phase;
		s_cgh.lastRound = st->round;
		s_cgh.lastTick  = 0;
		/* menu/UI redesign stage 3: the status bar's progress line runs
		 * from here to phaseEnd. The configstring has no phase start, so
		 * a player who connects in the middle of a phase sees the line
		 * start full at that moment - it still ends on time. */
		s_cgh.phaseStart = cg.time;
		s_cgh.phaseLen   = st->phaseEnd - cg.time;
	}
	if (st->phase == VG_HNS_PH_HIDE)
	{
		int left = CG_VG_Hns_SecsLeft(st);

		if (left >= 1 && left <= 5 && left != s_cgh.lastTick)
		{
			s_cgh.lastTick = left;
			trap_S_StartLocalSound(trap_S_RegisterSound("sound/multiplayer/tick.wav", qtrue), CHAN_LOCAL_SOUND);
		}
	}
}

static void CG_VG_Hns_DrawPings(void)
{
	static vec4_t red = { 1.f, .15f, .1f, .9f };
	int                i;
	float              x, y, pulse;

	if (s_cgh.numPings <= 0 || cg.time >= s_cgh.pingUntil)
	{
		s_cgh.numPings = 0;
		return;
	}
	pulse = 4.f + 2.f * (float)sin(cg.time * 0.012);
	for (i = 0; i < s_cgh.numPings; i++)
	{
		if (!CG_WorldCoordToScreenCoordFloat(s_cgh.ping[i], &x, &y))
		{
			continue;
		}
		/* A small pulsing square and the distance in metres (40 units
		 * per metre, the same scale the killer info uses). */
		CG_FillRect(x - pulse, y - pulse, pulse * 2.f, pulse * 2.f, red);
		CG_Text_Paint_Ext(x + 8.f, y + 4.f, .16f, .16f, red,
		                  va("%dm", (int)(Distance(cg.refdef_current->vieworg, s_cgh.ping[i]) / 40.f)),
		                  0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
	}
}

/* ------------------------------------------------------------------ */
/* Menu/UI redesign stage 3: status bar and round panel                */
/* ------------------------------------------------------------------ */

/*
 * Mockups hns-hide.png and hns-roundend.png (1920x1080, 2.25 px per
 * virtual unit). The status line became a dark bar at the top centre:
 * a coloured tag box (HIDE! green, SEEK! red, HIDE 'N SEEK yellow), the
 * countdown text, the hider count on the right and a progress line
 * along the bottom that runs out with the phase. The round result is a
 * panel in the middle with a red top line over a dimmed screen. Both
 * are Hide 'n Seek's own (the server sets VG_MODE_CSF_OWNHUD, so the
 * shared mode HUD of cg_vg_mode.c stays out of the way).
 */
#define VG_HNS_BAR_W   302.f   /* mockup 680 px */
#define VG_HNS_BAR_Y   40.f    /* under the stock top HUD line            */
#define VG_HNS_BAR_H   28.f

/**
 * @brief The status bar.
 * @param[in] tag       text of the tag box ("HIDE!")
 * @param[in] tagColour its fill colour
 * @param[in] text      the countdown sentence
 * @param[in] right     small text on the right (NULL = none)
 * @param[in] frac      progress line, 0..1 of the phase left (< 0 = none)
 */
static void CG_VG_Hns_Bar(const char *tag, const float *tagColour, const char *text, const char *right, float frac)
{
	static vec4_t back    = { .03f, .027f, .024f, .96f };
	static vec4_t track   = { .17f, .15f, .14f, 1.f };
	static vec4_t tagText = { 1.f, 1.f, 1.f, 1.f };
	float         x       = (Ccg_WideX(SCREEN_WIDTH) - VG_HNS_BAR_W) * .5f;
	float         y       = VG_HNS_BAR_Y, mid = VG_HNS_BAR_Y + VG_HNS_BAR_H * .5f;
	float         tw, rw = 0;

	CG_FillRect(x, y, VG_HNS_BAR_W, VG_HNS_BAR_H, back);

	/* tag box: padding around the letter-spaced Courier label */
	tw = CG_VgLook_Width(tag, .145f, 1.6f, &cgs.media.limboFont2) + 12.f;
	CG_FillRect(x + 9.f, mid - 7.f, tw, 14.f, tagColour);
	/* white on green / red, dark on the yellow of the neutral tag */
	CG_VgLook_Text(x + 9.f + tw * .5f, mid + 3.5f, tag, .145f, tagColour == vg_lookBot ? (float *)vg_lookCardDark : tagText, ITEM_ALIGN_CENTER,
	               0, 1.6f, &cgs.media.limboFont2);

	if (right && right[0])
	{
		rw = CG_VgLook_Text(x + VG_HNS_BAR_W - 9.f, mid + 2.5f, right, .12f, vg_lookLabel, ITEM_ALIGN_RIGHT, 80.f, .4f,
		                    &cgs.media.limboFont2) + 8.f;
	}
	CG_VgLook_Text(x + 9.f + tw + 8.f, mid + 4.f, text, .19f, vg_lookText, ITEM_ALIGN_LEFT,
	               VG_HNS_BAR_W - 9.f - tw - 8.f - 9.f - rw, 0, &cgs.media.limboFont1);

	if (frac >= 0.f)
	{
		if (frac > 1.f)
		{
			frac = 1.f;
		}
		CG_FillRect(x, y + VG_HNS_BAR_H - 1.2f, VG_HNS_BAR_W, 1.2f, track);
		CG_FillRect(x, y + VG_HNS_BAR_H - 1.2f, VG_HNS_BAR_W * frac, 1.2f, tagColour);
	}
}

/** Part of the current phase still to run, 0..1 (-1 = unknown). */
static float CG_VG_Hns_PhaseFrac(const vg_hns_cs_t *st)
{
	if (s_cgh.phaseLen <= 0 || st->phaseEnd <= cg.time)
	{
		return s_cgh.phaseLen > 0 ? 0.f : -1.f;
	}
	return (float)(st->phaseEnd - cg.time) / (float)s_cgh.phaseLen;
}

/**
 * @brief The round result panel (END phase): "HIDE 'N SEEK // ROUND n",
 * the winner in big letters, how, and the countdown to the next round,
 * over a dimmed screen.
 */
static void CG_VG_Hns_RoundPanel(const vg_hns_cs_t *st, const char *title, const float *titleColour, const char *sub, int nextSecs)
{
	static vec4_t back = { .055f, .047f, .043f, .95f };
	float         W    = Ccg_WideX(SCREEN_WIDTH);
	float         w    = 355.f, x = (W - w) * .5f, y = 133.f, h = 118.f, cx = W * .5f;

	CG_FillRect(0, 0, W, SCREEN_HEIGHT, vg_lookShade);
	CG_FillRect(x, y, w, h, back);
	CG_DrawRect_FixedBorder(x, y, w, h, 1, vg_lookBorder);
	CG_FillRect(x, y, w, 1.4f, vg_lookRed);

	CG_VgLook_Label(cx, y + 24.f, va("%s ^1//^9 %s", __("HIDE 'N SEEK"), va(__("ROUND %d"), st->round)), .11f, vg_lookMuted, ITEM_ALIGN_CENTER);
	/* the mockup's wide letter spacing, unless the title (longer in
	 * German: "DIE VERSTECKTEN GEWINNEN") would not fit with it - then
	 * tighter spacing first, CG_VgLook_Text shrinks only after that */
	{
		qboolean tooWide = CG_VgLook_Width(title, .48f, 3.f, &cgs.media.limboFont1) > w - 24.f ? qtrue : qfalse;

		/* .4 / .8: measured on the rig, "DIE VERSTECKTEN GEWINNEN" fits whole */
		CG_VgLook_Text(cx, y + 59.f, title, tooWide ? .4f : .48f, titleColour, ITEM_ALIGN_CENTER, w - 24.f, tooWide ? .8f : 3.f,
		               &cgs.media.limboFont1);
	}
	if (sub && sub[0])
	{
		CG_VgLook_Text(cx, y + 79.f, sub, .2f, vg_lookText, ITEM_ALIGN_CENTER, w - 24.f, 0, &cgs.media.limboFont1);
	}
	if (nextSecs > 0 && nextSecs < 3600)
	{
		CG_VgLook_Text(cx, y + 100.f, va(__("next round in %d"), nextSecs), .14f, vg_lookMuted, ITEM_ALIGN_CENTER, 0, .4f,
		               &cgs.media.limboFont2);
	}
}

void CG_VG_Hns_Draw2D(void)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t green  = { .2f, .58f, .22f, 1.f };   /* stage 3: tag box fill of the mockup */
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vg_hns_cs_t        st;
	int                me, left;
	const char         *line;

	if (!CG_VG_Hns_State(&st))
	{
		s_cgh.lastPhase = VG_HNS_PH_OFF;
		return;
	}
	CG_VG_Hns_Sounds(&st);
	/* v0.17.1: read the map's light grid for the visibility meter now,
	 * at the first Hide 'n Seek frame (usually the waiting / countdown
	 * phase), not when a hider first presses the key: the one pass over
	 * the .bsp is a short hitch better taken before anybody hides. */
	if (cg_vgHideMeter.integer > 0)
	{
		CG_VG_Lg_Load();
	}
	me   = CG_VG_Hns_MyTeam();
	left = CG_VG_Hns_SecsLeft(&st);

	/* menu/UI redesign stage 3: the same texts as before (and their
	 * translations), drawn as the status bar / round panel of the
	 * mockups; the seeker's blindfold texts stay big in the middle. */
	switch (st.phase)
	{
	case VG_HNS_PH_WAIT:
		CG_VG_Hns_Bar(__("HIDE 'N SEEK"), vg_lookBot, __("waiting for players"), NULL, -1.f);
		break;
	case VG_HNS_PH_PREP:
		CG_VG_Hns_Bar(__("HIDE 'N SEEK"), vg_lookBot, va(__("round %d starts in %d"), st.round + 1, left), NULL, CG_VG_Hns_PhaseFrac(&st));
		break;
	case VG_HNS_PH_HIDE:
		if (me && me == st.seekTeam)
		{
			/* On the blindfold (or, with vg_fun_hns_blind 0, over the
			 * frozen view): big and in the middle. */
			CG_VG_Hns_Center(__("YOU SEEK"), 200, .45f, red);
			CG_VG_Hns_Center(va(__("You are released in %d:%02d"), left / 60, left % 60), 240, .3f, white);
			CG_VG_Hns_Center(va(__("%d hiders are hiding"), st.hiders), 268, .22f, yellow);
		}
		else if (me)
		{
			CG_VG_Hns_Bar(__("HIDE!"), green, va(__("The seekers come in %d:%02d"), left / 60, left % 60),
			              va(__("%d hiders"), st.hiders), CG_VG_Hns_PhaseFrac(&st));
		}
		else
		{
			CG_VG_Hns_Bar(__("HIDE 'N SEEK"), vg_lookBot, va(__("hide phase %d:%02d"), left / 60, left % 60),
			              va(__("%d hiders"), st.hiders), CG_VG_Hns_PhaseFrac(&st));
		}
		break;
	case VG_HNS_PH_SEEK:
		line = va(__("%d:%02d left, %d of %d hiders left"), left / 60, left % 60, st.hiders, st.hidersTotal);
		if (me && me == st.seekTeam)
		{
			CG_VG_Hns_Bar(__("SEEK!"), vg_lookRedFill, line, NULL, CG_VG_Hns_PhaseFrac(&st));
		}
		else if (me)
		{
			CG_VG_Hns_Bar(__("HIDE!"), green, line, NULL, CG_VG_Hns_PhaseFrac(&st));
		}
		else
		{
			CG_VG_Hns_Bar(__("HIDE 'N SEEK"), vg_lookBot, line, NULL, CG_VG_Hns_PhaseFrac(&st));
		}
		CG_VG_Hns_DrawPings();
		break;
	case VG_HNS_PH_END:
		/* stage 3: Hide 'n Seek's own round panel (it used the shared
		 * banner of the game-mode framework, CG_VG_Mode_DrawBanner) */
		if (st.winner == VG_HNS_WIN_HIDERS)
		{
			CG_VG_Hns_RoundPanel(&st, __("THE HIDERS WIN"), vg_lookOk, va(__("%d of %d hiders survived"), st.hiders, st.hidersTotal), left);
		}
		else if (st.winner == VG_HNS_WIN_SEEKERS)
		{
			CG_VG_Hns_RoundPanel(&st, __("THE SEEKERS WIN"), vg_lookRed, va(__("all %d hiders found"), st.hidersTotal), left);
		}
		else
		{
			CG_VG_Hns_RoundPanel(&st, __("ROUND CANCELLED"), vg_lookBot, NULL, left);
		}
		break;
	default:
		break;
	}
	/* v0.17.1: hider cam label / key hint and the visibility meter. */
	CG_VG_HideCam_DrawHud(&st);
}

static qboolean CG_VG_HideCam_ServerCommand(const char *cmd);

qboolean CG_VG_Hns_ServerCommand(const char *cmd)
{
	int i, n, ms;

	if (CG_VG_HideCam_ServerCommand(cmd))
	{
		return qtrue;
	}
	if (Q_stricmp(cmd, "vghp"))
	{
		return qfalse;
	}
	/* vghp <ms> <x y z>... : integers only, at most CG_HNS_MAX_PINGS
	 * points, the time clamped to the server's own range. */
	ms = atoi(CG_Argv(1));
	if (ms < 500)
	{
		ms = 500;
	}
	if (ms > 10000)
	{
		ms = 10000;
	}
	n = (trap_Argc() - 2) / 3;
	if (n > CG_HNS_MAX_PINGS)
	{
		n = CG_HNS_MAX_PINGS;
	}
	for (i = 0; i < n; i++)
	{
		VectorSet(s_cgh.ping[i], (float)atoi(CG_Argv(2 + i * 3)), (float)atoi(CG_Argv(3 + i * 3)), (float)atoi(CG_Argv(4 + i * 3)));
	}
	s_cgh.numPings  = n;
	s_cgh.pingUntil = cg.time + ms;
	if (n > 0)
	{
		trap_S_StartLocalSound(trap_S_RegisterSound("sound/world/beeper.wav", qtrue), CHAN_LOCAL_SOUND);
	}
	return qtrue;
}

static void CG_VG_HideCam_Reset(void);

void CG_VG_Hns_Reset(void)
{
	Com_Memset(&s_cgh, 0, sizeof(s_cgh));
	CG_VG_HideCam_Reset();
}

/* ================================================================== */
/* Hider cam (v0.17.1)                                                */
/* ================================================================== */

/* Orbit distance (units from the body centre): 120 shows the whole
 * body and some surroundings at the default fov; 64 still shows the
 * whole upper body (closer, the model fills the screen and says
 * nothing about the hiding spot), 240 is a look at the whole corner.
 * One wheel notch = 16 units. */
#define CG_HC_DIST_DEFAULT 120.f
#define CG_HC_DIST_MIN     64.f
#define CG_HC_DIST_MAX     240.f
#define CG_HC_DIST_STEP    16.f
/* Start a little from above (20 deg) so the floor around the hider is
 * in the picture; pitch limits keep the camera out of the floor and
 * from flipping over the head. */
#define CG_HC_PITCH_START  20.f
#define CG_HC_PITCH_MIN    (-60.f)
#define CG_HC_PITCH_MAX    80.f

static struct
{
	qboolean active;      /* between "vghc 1" and "vghc 0" (or a local end)   */
	int      until;       /* server time the cam ends (0 = with the phase)    */
	int      readyAt;     /* server time the next use is allowed              */
	short    baseCmd[3];  /* usercmd angles when the cam started              */
	float    baseYaw;     /* view yaw when the cam started                    */
	float    dist;        /* current orbit distance                           */
} s_hc;

static void CG_VG_HideCam_Reset(void)
{
	Com_Memset(&s_hc, 0, sizeof(s_hc));
	s_hc.dist = CG_HC_DIST_DEFAULT;
}

/** The newest usercmd (what the player presses right now). */
static qboolean CG_VG_HideCam_Cmd(usercmd_t *cmd)
{
	Com_Memset(cmd, 0, sizeof(*cmd));
	return trap_GetUserCmd(trap_GetCurrentCmdNumber(), cmd);
}

qboolean CG_VG_HideCam_Active(void)
{
	usercmd_t uc;

	if (!s_hc.active)
	{
		return qfalse;
	}
	/* Walking, strafing, jumping or firing: back to first person at
	 * once. The server ends the cam on the same usercmd (and swallows
	 * its movement), this only saves the round trip. Checked here, not
	 * in CG_VG_HideCam_View: cg_view.c asks this function first to
	 * decide on third person, and the decision must not differ from the
	 * camera within one frame (that frame would show the stock
	 * third-person view). */
	if (CG_VG_HideCam_Cmd(&uc)
	    && vg_HNS_CamInputEnds(uc.forwardmove, uc.rightmove, uc.upmove,
	                           (uc.buttons & BUTTON_ATTACK) || (uc.wbuttons & WBUTTON_ATTACK2)))
	{
		s_hc.active = qfalse;
		return qfalse;
	}
	/* A demo replays the server's "vghc" commands, but its usercmds are
	 * not the viewer's mouse: no orbit there (the demo shows the normal
	 * view). Following somebody else never shows our own cam either. */
	if (cg.demoPlayback || !cg.snap || cg.snap->ps.clientNum != cg.clientNum
	    || (cg.snap->ps.pm_flags & PMF_FOLLOW) || cg.snap->ps.stats[STAT_HEALTH] <= 0)
	{
		return qfalse;
	}
	return qtrue;
}

static qboolean CG_VG_HideCam_ServerCommand(const char *cmd)
{
	usercmd_t uc;

	if (Q_stricmp(cmd, "vghc"))
	{
		return qfalse;
	}
	/* vghc 1 <until> : the server granted the cam (until 0 = open)
	 * vghc 0 <readyAt> : the cam ended, next use from readyAt */
	if (atoi(CG_Argv(1)))
	{
		s_hc.active  = qtrue;
		s_hc.until   = atoi(CG_Argv(2));
		s_hc.baseYaw = cg.predictedPlayerState.viewangles[YAW];
		CG_VG_HideCam_Cmd(&uc);
		s_hc.baseCmd[0] = (short)uc.angles[0];
		s_hc.baseCmd[1] = (short)uc.angles[1];
		s_hc.baseCmd[2] = (short)uc.angles[2];
		if (s_hc.dist < CG_HC_DIST_MIN || s_hc.dist > CG_HC_DIST_MAX)
		{
			s_hc.dist = CG_HC_DIST_DEFAULT;
		}
	}
	else
	{
		s_hc.active  = qfalse;
		s_hc.readyAt = atoi(CG_Argv(2));
	}
	return qtrue;
}

void CG_VG_HideCam_f(void)
{
	const char *arg = CG_Argv(1);

	/* "vg_hidecam in" / "vg_hidecam out": zoom keys for players whose
	 * wheel does something else (the wheel zooms by itself, see
	 * CG_VG_HideCam_Zoom). Local only, nothing goes to the server. */
	if (!Q_stricmp(arg, "in"))
	{
		CG_VG_HideCam_Zoom(-1);
		return;
	}
	if (!Q_stricmp(arg, "out"))
	{
		CG_VG_HideCam_Zoom(1);
		return;
	}
	/* The toggle itself is the server's decision: forward it. */
	trap_SendClientCommand("vg_hidecam");
}

qboolean CG_VG_HideCam_Zoom(int dir)
{
	if (!CG_VG_HideCam_Active())
	{
		return qfalse;
	}
	s_hc.dist += dir > 0 ? CG_HC_DIST_STEP : -CG_HC_DIST_STEP;
	if (s_hc.dist < CG_HC_DIST_MIN)
	{
		s_hc.dist = CG_HC_DIST_MIN;
	}
	if (s_hc.dist > CG_HC_DIST_MAX)
	{
		s_hc.dist = CG_HC_DIST_MAX;
	}
	return qtrue;
}

/** Height of the body centre above the origin for the posture. */
static float CG_VG_HideCam_FocusZ(const playerState_t *ps)
{
	if (ps->eFlags & EF_PRONE)
	{
		return -16.f;
	}
	if (ps->pm_flags & PMF_DUCKED)
	{
		return 0.f;
	}
	return 12.f;
}

void CG_VG_HideCam_View(void)
{
	static vec3_t mins = { -6.f, -6.f, -6.f };
	static vec3_t maxs = { 6.f, 6.f, 6.f };
	usercmd_t     uc;
	vec3_t        focus, fwd, pos, ang;
	trace_t       tr;
	float         pitch, yaw;

	if (!CG_VG_HideCam_Active())
	{
		return;
	}
	if (!CG_VG_HideCam_Cmd(&uc))
	{
		return;
	}
	/* The mouse turns the camera: the angle the usercmd moved since the
	 * cam started (the server keeps the body's view still, see
	 * vg_HNS_CamThink). The short difference wraps correctly. */
	yaw   = s_hc.baseYaw + SHORT2ANGLE((short)(uc.angles[YAW] - s_hc.baseCmd[YAW]));
	pitch = CG_HC_PITCH_START + SHORT2ANGLE((short)(uc.angles[PITCH] - s_hc.baseCmd[PITCH]));
	if (pitch < CG_HC_PITCH_MIN)
	{
		pitch = CG_HC_PITCH_MIN;
	}
	if (pitch > CG_HC_PITCH_MAX)
	{
		pitch = CG_HC_PITCH_MAX;
	}

	VectorCopy(cg.predictedPlayerState.origin, focus);
	focus[2] += CG_VG_HideCam_FocusZ(&cg.predictedPlayerState);
	VectorSet(ang, pitch, yaw, 0.f);
	AngleVectors(ang, fwd, NULL, NULL);
	VectorMA(focus, -s_hc.dist, fwd, pos);

	/* Clip like the stock third-person camera: a small box traced from
	 * the body to the wanted position, MASK_SOLID, ignoring ourselves;
	 * the camera stops in front of the first wall, so it never shows
	 * what lies behind one. A focus inside solid (prone under a low
	 * ceiling) falls back to the origin, which the server keeps in
	 * free space. */
	CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	if (tr.startsolid || tr.allsolid)
	{
		VectorCopy(cg.predictedPlayerState.origin, focus);
		VectorMA(focus, -s_hc.dist, fwd, pos);
		CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	}
	if (tr.fraction < 1.f)
	{
		/* Blocked: like the stock camera, lift the wanted point by how
		 * much of the way was lost (up to 64 units) and trace again. A
		 * hider with his back to a wall then gets a look from above his
		 * head instead of a camera stuck inside his own model; the
		 * second trace still stops at the ceiling. */
		pos[2] += (1.f - tr.fraction) * 64.f;
		CG_Trace(&tr, focus, mins, maxs, pos, cg.snap->ps.clientNum, MASK_SOLID);
	}
	VectorCopy(tr.endpos, cg.refdef_current->vieworg);
	/* Look at the body centre from wherever the camera ended up (on the
	 * orbit line that is exactly ang; after the lift a little steeper),
	 * so the body is always in the middle of the picture. */
	VectorSubtract(focus, tr.endpos, fwd);
	if (VectorLength(fwd) > 1.f)
	{
		vectoangles(fwd, ang);
	}
	VectorCopy(ang, cg.refdefViewAngles);
}

/** Bind F5 to vg_hidecam once, only when both are free (see header). */
void CG_VG_HideCam_DefaultBind(void)
{
	char buf[MAX_STRING_CHARS];
	int  k1 = -1, k2 = -1;

	if (cg_vgHideCamBind.integer || cg.demoPlayback)
	{
		return;
	}
	/* Mark it first: whatever happens below, it is tried exactly once
	 * per player config, so a player who unbinds F5 keeps it unbound. */
	trap_Cvar_Set("cg_vgHideCamBind", "1");
	trap_Key_KeysForBinding("vg_hidecam", &k1, &k2);
	if (k1 != -1 || k2 != -1)
	{
		return;   /* already on a key of the player's choice */
	}
	buf[0] = '\0';
	trap_Key_GetBindingBuf(K_F5, buf, sizeof(buf));
	if (buf[0])
	{
		return;   /* F5 does something else for this player: keep it */
	}
	trap_Key_SetBinding(K_F5, "vg_hidecam");
}

/* ------------------------------------------------------------------ */
/* Visibility meter: light grid                                       */
/* ------------------------------------------------------------------ */

/* The .bsp lumps we need (Q3/ET BSP version 47 layout). */
#define CG_HC_LUMP_ENTITIES  0
#define CG_HC_LUMP_MODELS    7
#define CG_HC_LUMP_LIGHTGRID 15
#define CG_HC_NUM_LUMPS      17
/* The stock maps' grids are 0.2-2 MB; 4 MB leaves room for big custom
 * maps. A bigger grid shows "unknown" instead of using more memory. */
#define CG_HC_GRID_MAX       (4 * 1024 * 1024)
#define CG_HC_ENT_MAX        16384

static struct
{
	int           state;        /* 0 not tried, 1 loaded, -1 failed       */
	char          map[MAX_QPATH];
	int           points;
	float         origin[3], size[3];
	int           bounds[3];
	int           dark, bright; /* the map's luminance range (5 / 95 %)   */
	int           nextSample;   /* cg.time of the next meter update       */
	int           level;        /* last VG_HNS_VIS_* shown                */
} s_lg;

static unsigned char s_lgGrid[CG_HC_GRID_MAX];
static char          s_lgEnt[CG_HC_ENT_MAX + 1];
static char          s_lgSkip[65536];

/** Read len bytes from f into dst (NULL = skip them). */
static void CG_VG_Lg_Read(fileHandle_t f, void *dst, int len)
{
	while (len > 0)
	{
		int n = len > (int)sizeof(s_lgSkip) ? (int)sizeof(s_lgSkip) : len;

		trap_FS_Read(dst ? dst : s_lgSkip, n, f);
		if (dst)
		{
			dst = (char *)dst + n;
		}
		len -= n;
	}
}

/** Worldspawn's "gridsize" (the first entity of the entity lump). */
static void CG_VG_Lg_GridSize(const char *ents, float size[3])
{
	const char *end = strchr(ents, '}');
	const char *p   = Q_stristr(ents, "\"gridsize\"");

	VectorSet(size, 64.f, 64.f, 128.f);   /* the q3map2 / renderer default */
	if (p && (!end || p < end))
	{
		float x = 0.f, y = 0.f, z = 0.f;

		p += 10;
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		if (*p == '"' && sscanf(p + 1, "%f %f %f", &x, &y, &z) == 3 && x > 0.f && y > 0.f && z > 0.f)
		{
			VectorSet(size, x, y, z);
		}
	}
}

/**
 * @brief Load the light grid of the current map once. The engine's
 *        R_LightForPoint is not reachable from cgame (its syscall
 *        returns 0 in ETLegacy), so we read the same baked grid the
 *        renderer lights models with straight from the .bsp. The file
 *        system has no seek: the three lumps are read in file order and
 *        everything between them is skipped (one pass, at the first
 *        Hide 'n Seek frame of a map, ~15 MB of a pk3 for a stock map).
 */
static void CG_VG_Lg_Load(void)
{
	fileHandle_t f;
	int          len, i, pos, order[3], ofs[CG_HC_NUM_LUMPS], lens[CG_HC_NUM_LUMPS];
	int          header[2 + CG_HC_NUM_LUMPS * 2];
	float        model[6];
	int          hist[511];
	int          lit, acc;

	if (s_lg.state != 0 && !Q_stricmp(s_lg.map, cgs.mapname))
	{
		return;
	}
	Com_Memset(&s_lg, 0, sizeof(s_lg));
	Q_strncpyz(s_lg.map, cgs.mapname, sizeof(s_lg.map));
	s_lg.state = -1;
	s_lg.level = VG_HNS_VIS_UNKNOWN;

	len = trap_FS_FOpenFile(cgs.mapname, &f, FS_READ);
	if (len <= (int)sizeof(header) || !f)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		return;
	}
	trap_FS_Read(header, sizeof(header), f);
	pos = (int)sizeof(header);
	if (LittleLong(header[1]) != 47)
	{
		trap_FS_FCloseFile(f);
		return;
	}
	for (i = 0; i < CG_HC_NUM_LUMPS; i++)
	{
		ofs[i]  = LittleLong(header[2 + i * 2]);
		lens[i] = LittleLong(header[3 + i * 2]);
	}
	if (lens[CG_HC_LUMP_MODELS] < 24 || lens[CG_HC_LUMP_LIGHTGRID] < 8 || lens[CG_HC_LUMP_LIGHTGRID] > CG_HC_GRID_MAX
	    || lens[CG_HC_LUMP_ENTITIES] < 2)
	{
		trap_FS_FCloseFile(f);
		return;
	}
	/* The three lumps sorted by their offset in the file. */
	order[0] = CG_HC_LUMP_ENTITIES;
	order[1] = CG_HC_LUMP_MODELS;
	order[2] = CG_HC_LUMP_LIGHTGRID;
	for (i = 0; i < 3; i++)
	{
		int j;

		for (j = i + 1; j < 3; j++)
		{
			if (ofs[order[j]] < ofs[order[i]])
			{
				int t = order[i];

				order[i] = order[j];
				order[j] = t;
			}
		}
	}
	for (i = 0; i < 3; i++)
	{
		int l = order[i], want;

		if (ofs[l] < pos || ofs[l] + lens[l] > len)
		{
			trap_FS_FCloseFile(f);   /* overlapping or cut lumps: not a map we trust */
			return;
		}
		CG_VG_Lg_Read(f, NULL, ofs[l] - pos);
		pos = ofs[l];
		switch (l)
		{
		case CG_HC_LUMP_ENTITIES:
			want = lens[l] > CG_HC_ENT_MAX ? CG_HC_ENT_MAX : lens[l];
			CG_VG_Lg_Read(f, s_lgEnt, want);
			s_lgEnt[want] = '\0';
			pos += want;
			break;
		case CG_HC_LUMP_MODELS:
			/* Model 0 is the world: its mins / maxs give the grid box. */
			CG_VG_Lg_Read(f, model, sizeof(model));
			pos += (int)sizeof(model);
			break;
		default:
			CG_VG_Lg_Read(f, s_lgGrid, lens[l]);
			pos += lens[l];
			break;
		}
	}
	trap_FS_FCloseFile(f);

	for (i = 0; i < 6; i++)
	{
		model[i] = LittleFloat(model[i]);
	}
	CG_VG_Lg_GridSize(s_lgEnt, s_lg.size);
	s_lg.points = vg_HNS_GridSetup(model, model + 3, s_lg.size, s_lg.origin, s_lg.bounds);
	if (s_lg.points <= 0 || s_lg.points * 8 > lens[CG_HC_LUMP_LIGHTGRID])
	{
		return;
	}

	/* The map's own brightness range: 5th and 95th percentile of the
	 * lit grid points (luminance histogram), so "bright" means bright
	 * for THIS map and a few lamps do not stretch the scale. */
	Com_Memset(hist, 0, sizeof(hist));
	lit = 0;
	for (i = 0; i < s_lg.points; i++)
	{
		const unsigned char *d = s_lgGrid + i * 8;
		int                 l;

		if (!(d[0] | d[1] | d[2] | d[3] | d[4] | d[5]))
		{
			continue;
		}
		l = (299 * d[0] + 587 * d[1] + 114 * d[2]) / 1000 + (299 * d[3] + 587 * d[4] + 114 * d[5]) / 1000;
		hist[l > 510 ? 510 : l]++;
		lit++;
	}
	if (lit == 0)
	{
		return;
	}
	acc         = 0;
	s_lg.dark   = -1;
	s_lg.bright = 510;
	for (i = 0; i <= 510; i++)
	{
		acc += hist[i];
		if (s_lg.dark < 0 && acc * 20 >= lit)
		{
			s_lg.dark = i;
		}
		if (acc * 20 >= lit * 19)
		{
			s_lg.bright = i;
			break;
		}
	}
	s_lg.state = 1;
	CG_Printf("Hide 'n Seek: light grid %dx%dx%d, luminance %d..%d\n", s_lg.bounds[0], s_lg.bounds[1], s_lg.bounds[2], s_lg.dark, s_lg.bright);
}

/** VG_HNS_VIS_* for the own player right now (sampled 10x a second). */
static int CG_VG_Lg_Level(void)
{
	const playerState_t *ps = &cg.predictedPlayerState;
	vec3_t              pt;
	int                 lum, pose, speed;

	if (cg.time < s_lg.nextSample && cg.time >= s_lg.nextSample - 1000)
	{
		return s_lg.level;
	}
	s_lg.nextSample = cg.time + 100;
	CG_VG_Lg_Load();
	if (s_lg.state != 1)
	{
		s_lg.level = VG_HNS_VIS_UNKNOWN;
		return s_lg.level;
	}
	/* The body centre, where a seeker's eye would see most of us. */
	VectorCopy(ps->origin, pt);
	pt[2] += CG_VG_HideCam_FocusZ(ps);
	lum   = vg_HNS_GridLum(s_lgGrid, s_lg.points, s_lg.origin, s_lg.size, s_lg.bounds, pt);
	pose  = (ps->eFlags & EF_PRONE) ? VG_HNS_POSE_PRONE : ((ps->pm_flags & PMF_DUCKED) ? VG_HNS_POSE_CROUCH : VG_HNS_POSE_STAND);
	speed = (int)sqrt(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]);
	s_lg.level = vg_HNS_VisLevel(vg_HNS_VisScore(lum < 0 ? -1 : vg_HNS_VisLightPct(lum, s_lg.dark, s_lg.bright), pose, speed));
	if (developer.integer)
	{
		CG_Printf("VG_HnS meter: lum=%d range=%d..%d pose=%d speed=%d level=%d\n", lum, s_lg.dark, s_lg.bright, pose, speed, s_lg.level);
	}
	return s_lg.level;
}

/** Name of the key bound to vg_hidecam, or the command when unbound. */
static const char *CG_VG_HideCam_KeyName(void)
{
	static char name[32];
	int         k1 = -1, k2 = -1;

	trap_Key_KeysForBinding("vg_hidecam", &k1, &k2);
	if (k1 == -1)
	{
		k1 = k2;
	}
	if (k1 == -1)
	{
		return "/vg_hidecam";
	}
	trap_Key_KeynumToStringBuf(k1, name, sizeof(name));
	Q_strupr(name);
	return name;
}

static void CG_VG_HideCam_DrawHud(const vg_hns_cs_t *st)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t grey   = { .8f, .8f, .8f, .9f };
	static vec4_t back   = { 0.f, 0.f, 0.f, .45f };
	static vec4_t lvlCol[3] =
	{
		{ .35f, 1.f, .35f, 1.f },   /* low: green, good for a hider */
		{ 1.f, .85f, .2f, 1.f },    /* medium: yellow               */
		{ 1.f, .3f, .25f, 1.f }     /* high: red                    */
	};
	int        me = CG_VG_Hns_MyTeam();
	qboolean   cam, hider;
	const char *text;
	float      w, x;
	int        lvl, i;

	cam   = CG_VG_HideCam_Active();
	hider = me && me != st->seekTeam && (st->phase == VG_HNS_PH_HIDE || st->phase == VG_HNS_PH_SEEK)
	        && cg.snap && cg.snap->ps.stats[STAT_HEALTH] > 0 && !(cg.snap->ps.pm_flags & (PMF_LIMBO | PMF_FOLLOW));
	if (!hider || cg.demoPlayback)
	{
		return;
	}

	if (cam)
	{
		/* Top: what this is and how to leave it. */
		text = va("^3%s^7  %s", __("HIDER CAM"), va(__("mouse: turn, wheel: zoom, %s or move: back"), CG_VG_HideCam_KeyName()));
		CG_VG_Hns_Center(text, 86, .18f, white);   /* stage 3: below the status bar (40..68) */
		if (s_hc.until > 0 && s_hc.until > cg.time)
		{
			CG_VG_Hns_Center(va(__("%d s left"), (s_hc.until - cg.time + 999) / 1000), 102, .18f, grey);
		}
	}
	else if (vg_HNS_CamRule(st->hidecam, st->phase, VG_HNS_ROLE_HIDER, cg.time, 0) == VG_HNS_CAMR_OK)
	{
		/* The key hint, only where the server allows the cam now. */
		if (st->hidecam == VG_HNS_CAM_ROUND && s_hc.readyAt > cg.time)
		{
			text = va(__("Hider cam ready in %d s"), (s_hc.readyAt - cg.time + 999) / 1000);
		}
		else
		{
			text = va(__("%s: look at your hiding spot"), CG_VG_HideCam_KeyName());
		}
		CG_VG_Hns_Center(text, 84, .16f, grey);   /* stage 3: below the status bar (40..68) */
	}

	/* The meter: cg_vgHideMeter 1 = with the cam, 2 = always. */
	if (cg_vgHideMeter.integer <= 0 || (cg_vgHideMeter.integer == 1 && !cam))
	{
		return;
	}
	lvl = CG_VG_Lg_Level();
	switch (lvl)
	{
	case VG_HNS_VIS_LOW:
		text = __("Visibility: low");
		break;
	case VG_HNS_VIS_MEDIUM:
		text = __("Visibility: medium");
		break;
	case VG_HNS_VIS_HIGH:
		text = __("Visibility: high");
		break;
	default:
		text = __("Visibility: unknown (no light data)");
		break;
	}
	/* Low on the screen, between the stock HUD's bottom corners and
	 * below the centre-print line (y ~390): a small box with the text
	 * and three bars (one per level, lit up to ours). */
	w = CG_Text_Width_Ext(text, .2f, 0, &cgs.media.limboFont1);
	x = Ccg_WideX(SCREEN_WIDTH) / 2.f - (w + 40.f) / 2.f;
	CG_FillRect(x - 6.f, 436.f, w + 52.f, 20.f, back);
	CG_Text_Paint_Ext(x, 451.f, .2f, .2f, lvl >= 0 ? lvlCol[lvl] : white, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
	for (i = 0; i < 3; i++)
	{
		vec4_t c;

		Vector4Copy(lvl >= 0 && i <= lvl ? lvlCol[lvl] : grey, c);
		if (!(lvl >= 0 && i <= lvl))
		{
			c[3] = .25f;
		}
		CG_FillRect(x + w + 8.f + i * 10.f, 450.f - 4.f * (i + 1), 7.f, 4.f * (i + 1), c);
	}
}
