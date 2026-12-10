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
 * cg_vg_trickjump.c — the client half of the game mode Trickjump
 * (vg_mode trickjump; qagame side g_vg_mode_trickjump.c):
 *
 *   - the HUD under the crosshair: the run timer of the shown player
 *     (yourself, or whom you follow as a spectator), a speed meter in
 *     units per second, the split of the last checkpoint with its
 *     difference to the personal best and the server record, the
 *     result of a finished run, and the server record / your best;
 *   - the zone outlines: twelve rail-core edges per zone (the stock
 *     "railCore" shader of pak0, the one the stock debug traces use: no
 *     new asset), green start, red finish, yellow checkpoints.
 *
 * Data: the "vgt" key of CS_VG_FUN (zone version, course ready,
 * checkpoint count, markers, stamina; bg_vg_trickjump.c) and three
 * server commands (vgtjz zones, vgtjr runs, vgtjb records; protocol in
 * g_vg_mode_trickjump.c). When the zone version in "vgt" differs from
 * the zones we hold, we ask with "vg_tj_sync" (again every few seconds
 * until the answer is there: a dropped request never leaves the
 * markers missing for good).
 *
 * cg_vgTjHud (bit mask, default 15): 1 timer, 2 speed meter, 4 splits
 * and results, 8 zone outlines. A player's own choice; the server's
 * vg_mode_trickjump_markers 0 hides the outlines for everybody.
 *
 * All texts through __() (de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_trickjump.h"

/* How long a split / a finish result stays on the HUD (ms). */
#define CG_TJ_SPLIT_MS    3000
#define CG_TJ_RESULT_MS   5000
/* Ask for the zones again after this long without an answer (ms). */
#define CG_TJ_RESYNC_MS   3000
/* Outlines farther away than this are not drawn (units): a course on
 * the other side of the map is no help and costs twelve entities. */
#define CG_TJ_MARKER_DIST 6000.f

/* Run state of one player as the server reported it ("vgtjr"). */
typedef struct
{
	int state;        /* VG_TJ_RUN_* (idle, armed, running)            */
	int start;        /* command time the run started                 */
	int cp;           /* last checkpoint number, 0 = none yet          */
	int cpSplit;      /* its split (ms)                                */
	int cpPb;         /* diff to the personal best, VG_TJ_NODIFF       */
	int cpSr;         /* diff to the server record, VG_TJ_NODIFF       */
	int cpAt;         /* cg.time the checkpoint came in                */
	int finMs;        /* last finished time, -1 none                   */
	int finPb;
	int finSr;
	int finFlags;     /* VG_TJ_REC_*                                   */
	int finAt;        /* cg.time the finish came in, 0 = none          */
} cg_tj_run_t;

static struct
{
	vg_tj_course_t course;
	int            zver;        /* version of the zones we hold, -1 none */
	int            lastReq;     /* cg.time of the last vg_tj_sync        */
	cg_tj_run_t    run[MAX_CLIENTS];
	int            srMs;        /* server record, -1 none                */
	int            pbMs;        /* our own best, -1 none                 */
	char           srName[64];
	qboolean       inited;
} s_cg_tj;

static void CG_VG_TJ_InitState(void)
{
	int i;

	if (s_cg_tj.inited)
	{
		return;
	}
	/* cgame is loaded fresh per map and per vid_restart: one init. */
	Com_Memset(&s_cg_tj, 0, sizeof(s_cg_tj));
	s_cg_tj.zver = -1;
	s_cg_tj.srMs = -1;
	s_cg_tj.pbMs = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_cg_tj.run[i].finMs = -1;
	}
	s_cg_tj.inited = qtrue;
}

/**
 * @brief The Trickjump state of CS_VG_FUN; qfalse when the selected mode
 *        is not Trickjump (or vg_fun is 0).
 */
static qboolean CG_VG_TJ_State(vg_tj_cs_t *tj)
{
	const char   *cs = CG_ConfigString(CS_VG_FUN);
	vg_mode_cs_t st;

	if (!cs || !cs[0] || atoi(Info_ValueForKey(cs, "vg_fun")) == 0)
	{
		return qfalse;
	}
	if (!vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), &st) || Q_stricmp(st.name, VG_TJ_MODE_NAME))
	{
		return qfalse;
	}
	return vg_TJ_UnpackCS(Info_ValueForKey(cs, VG_TJ_CS_KEY), tj) ? qtrue : qfalse;
}

/** Read argument i as an int (CG_Argv). */
static int CG_VG_TJ_ArgInt(int i)
{
	return atoi(CG_Argv(i));
}

qboolean CG_VG_Trickjump_ServerCommand(const char *cmd)
{
	int i, n, slot, base;

	if (Q_stricmpn(cmd, "vgtj", 4))
	{
		return qfalse;
	}
	CG_VG_TJ_InitState();
	if (!Q_stricmp(cmd, "vgtjz"))
	{
		/* vgtjz <zver> <n> { type num x1 y1 z1 x2 y2 z2 }*n */
		vg_TJ_CourseClear(&s_cg_tj.course);
		n = CG_VG_TJ_ArgInt(2);
		for (i = 0; i < n && i < VG_TJ_MAX_ZONES; i++)
		{
			int a[3], b[3];

			base = 3 + i * 8;
			a[0] = CG_VG_TJ_ArgInt(base + 2);
			a[1] = CG_VG_TJ_ArgInt(base + 3);
			a[2] = CG_VG_TJ_ArgInt(base + 4);
			b[0] = CG_VG_TJ_ArgInt(base + 5);
			b[1] = CG_VG_TJ_ArgInt(base + 6);
			b[2] = CG_VG_TJ_ArgInt(base + 7);
			/* The same checks as the server's: a broken line is dropped. */
			(void)vg_TJ_CourseSet(&s_cg_tj.course, CG_VG_TJ_ArgInt(base), CG_VG_TJ_ArgInt(base + 1), a, b);
		}
		s_cg_tj.zver = CG_VG_TJ_ArgInt(1);
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgtjr"))
	{
		cg_tj_run_t *r;
		int         state;

		slot = CG_VG_TJ_ArgInt(1);
		if (slot < 0 || slot >= MAX_CLIENTS)
		{
			return qtrue;
		}
		r     = &s_cg_tj.run[slot];
		state = CG_VG_TJ_ArgInt(2);
		switch (state)
		{
		case 0: /* idle */
		case 1: /* armed */
			r->state = state;
			r->cp    = 0;
			break;
		case 2: /* running */
			r->state = VG_TJ_RUN_RUNNING;
			r->start = CG_VG_TJ_ArgInt(3);
			r->cp    = 0;
			r->finAt = 0;   /* a new run hides the last result */
			break;
		case 3: /* checkpoint */
			r->state   = VG_TJ_RUN_RUNNING;
			r->start   = CG_VG_TJ_ArgInt(3);
			r->cp      = CG_VG_TJ_ArgInt(4);
			r->cpSplit = CG_VG_TJ_ArgInt(5);
			r->cpPb    = CG_VG_TJ_ArgInt(6);
			r->cpSr    = CG_VG_TJ_ArgInt(7);
			r->cpAt    = cg.time;
			break;
		case 4: /* finished */
			r->state    = VG_TJ_RUN_IDLE;
			r->finMs    = CG_VG_TJ_ArgInt(3);
			r->finPb    = CG_VG_TJ_ArgInt(4);
			r->finSr    = CG_VG_TJ_ArgInt(5);
			r->finFlags = CG_VG_TJ_ArgInt(6);
			r->finAt    = cg.time;
			r->cp       = 0;
			break;
		default:
			break;
		}
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgtjb"))
	{
		/* vgtjb <recordMs> <pbMs> "<record holder>" */
		s_cg_tj.srMs = CG_VG_TJ_ArgInt(1);
		s_cg_tj.pbMs = CG_VG_TJ_ArgInt(2);
		Q_strncpyz(s_cg_tj.srName, CG_Argv(3), sizeof(s_cg_tj.srName));
		return qtrue;
	}
	return qfalse;
}

/** Ask for the zones when ours are not the server's version. */
static void CG_VG_TJ_Sync(const vg_tj_cs_t *tj)
{
	if (tj->zver == s_cg_tj.zver)
	{
		return;
	}
	if (s_cg_tj.lastReq && cg.time >= s_cg_tj.lastReq && cg.time - s_cg_tj.lastReq < CG_TJ_RESYNC_MS)
	{
		return;
	}
	s_cg_tj.lastReq = cg.time ? cg.time : 1;
	trap_SendClientCommand("vg_tj_sync");
}

/** "+0.123" in green for a gain, red for a loss, "" without a diff. */
static const char *CG_VG_TJ_DiffText(int ms)
{
	static char buf[4][32];
	static int  idx;
	char        *b = buf[idx++ & 3];
	char        d[24];

	b[0] = '\0';
	if (vg_TJ_FormatDiff(ms, d, sizeof(d)) > 0)
	{
		Com_sprintf(b, 32, "%s%s^7", ms < 0 ? "^2" : (ms > 0 ? "^1" : "^7"), d);
	}
	return b;
}

static const char *CG_VG_TJ_TimeText(int ms)
{
	static char buf[4][24];
	static int  idx;
	char        *b = buf[idx++ & 3];

	if (!vg_TJ_FormatTime(ms, b, 24))
	{
		Q_strncpyz(b, "-", 24);
	}
	return b;
}

void CG_VG_Trickjump_Draw2D(void)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t grey   = { .7f, .7f, .7f, .9f };
	static vec4_t green  = { .45f, 1.f, .45f, 1.f };
	static vec4_t gold   = { 1.f, .85f, .2f, 1.f };
	static vec4_t cyan   = { .4f, .85f, 1.f, 1.f };
	vg_tj_cs_t    tj;
	cg_tj_run_t   *r;
	playerState_t *ps;
	int           me, now, hud = cg_vgTjHud.integer;
	float         speed;

	if (!cg.snap || !CG_VG_TJ_State(&tj))
	{
		return;
	}
	CG_VG_TJ_InitState();
	CG_VG_TJ_Sync(&tj);
	if (hud <= 0)
	{
		return;
	}
	if (!tj.ready)
	{
		/* y 56: the line every mode uses for its state (cg_vg_mode.c). */
		CG_VG_Mode_Center(va("^5%s^7  %s", __("Trickjump"), __("no course on this map yet (admins: /vg_tj_zone)")), 56, .2f, white);
	}

	/* The shown player: ourselves (predicted, smooth) or whom we follow
	 * (his snapshot state, moved on by the time since the snapshot). */
	if (cg.snap->ps.pm_flags & PMF_FOLLOW || cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR)
	{
		ps  = &cg.snap->ps;
		now = ps->commandTime + (cg.time - cg.snap->serverTime);
	}
	else
	{
		ps  = &cg.predictedPlayerState;
		now = ps->commandTime;
	}
	if (ps->persistant[PERS_TEAM] == TEAM_SPECTATOR && !(ps->pm_flags & PMF_FOLLOW))
	{
		return;   /* free-flying spectator: nobody's run to show */
	}
	me = ps->clientNum;
	if (me < 0 || me >= MAX_CLIENTS)
	{
		return;
	}
	r = &s_cg_tj.run[me];

	/* The timer (y 352, under the crosshair, above the bottom HUD). */
	if ((hud & 1) && tj.ready)
	{
		if (r->state == VG_TJ_RUN_RUNNING)
		{
			int el = now - r->start;

			CG_VG_Mode_Center(CG_VG_TJ_TimeText(el < 0 ? 0 : el), 352, .4f, white);
		}
		else if (r->finAt && cg.time - r->finAt < CG_TJ_RESULT_MS && r->finMs >= 0)
		{
			vec_t *col = (r->finFlags & VG_TJ_REC_SERVER) ? gold : ((r->finFlags & VG_TJ_REC_PB) ? green : white);

			CG_VG_Mode_Center(CG_VG_TJ_TimeText(r->finMs), 352, .4f, col);
		}
		else if (r->state == VG_TJ_RUN_ARMED)
		{
			CG_VG_Mode_Center(CG_VG_TJ_TimeText(0), 352, .4f, grey);
			CG_VG_Mode_Center(__("leave the start zone to start the timer"), 330, .18f, grey);
		}
	}

	/* The speed meter: horizontal units per second (what a jump gains). */
	if (hud & 2)
	{
		speed = sqrt(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]);
		CG_VG_Mode_Center(va("%d %s", (int)(speed + .5f), __("UPS")), 372, .22f, cyan);
	}

	/* Splits and results (y 330 above the timer). */
	if ((hud & 4) && tj.ready)
	{
		if (r->state == VG_TJ_RUN_RUNNING && r->cp > 0 && cg.time - r->cpAt < CG_TJ_SPLIT_MS)
		{
			CG_VG_Mode_Center(va("%s  %s  %s  %s", va(__("CP %d/%d"), r->cp, tj.ncps), CG_VG_TJ_TimeText(r->cpSplit),
			                     r->cpPb != VG_TJ_NODIFF ? va("%s %s", CG_VG_TJ_DiffText(r->cpPb), __("PB")) : "",
			                     r->cpSr != VG_TJ_NODIFF ? va("%s %s", CG_VG_TJ_DiffText(r->cpSr), __("record")) : ""),
			                  330, .2f, white);
		}
		else if (r->state != VG_TJ_RUN_RUNNING && r->finAt && cg.time - r->finAt < CG_TJ_RESULT_MS)
		{
			const char *title = (r->finFlags & VG_TJ_REC_SERVER) ? __("NEW SERVER RECORD")
			                    : ((r->finFlags & VG_TJ_REC_PB) ? __("NEW PERSONAL BEST") : __("FINISH"));

			CG_VG_Mode_Center(va("%s  %s  %s", title,
			                     r->finPb != VG_TJ_NODIFF ? va("%s %s", CG_VG_TJ_DiffText(r->finPb), __("PB")) : "",
			                     r->finSr != VG_TJ_NODIFF ? va("%s %s", CG_VG_TJ_DiffText(r->finSr), __("record")) : ""),
			                  330, .22f, (r->finFlags & VG_TJ_REC_SERVER) ? gold : green);
		}
		/* The record line (our own best: only on our own view). */
		if (s_cg_tj.srMs >= 0)
		{
			CG_VG_Mode_Center(va("%s %s  %s^7%s", __("Record"), CG_VG_TJ_TimeText(s_cg_tj.srMs), s_cg_tj.srName,
			                     (me == cg.clientNum && s_cg_tj.pbMs >= 0) ? va("   %s %s", __("PB"), CG_VG_TJ_TimeText(s_cg_tj.pbMs)) : ""),
			                  390, .16f, grey);
		}
	}
}

/** One outline edge: a rail-core beam from a to b. */
static void CG_VG_TJ_Edge(const vec3_t a, const vec3_t b, const byte *rgb)
{
	refEntity_t re;

	Com_Memset(&re, 0, sizeof(re));
	re.reType        = RT_RAIL_CORE;
	re.customShader  = cgs.media.railCoreShader;
	re.shaderTime    = cg.time / 1000.0f;
	re.frame         = 2;   /* beam width (RB_SurfaceRailCore) */
	re.shaderRGBA[0] = rgb[0];
	re.shaderRGBA[1] = rgb[1];
	re.shaderRGBA[2] = rgb[2];
	re.shaderRGBA[3] = 255;
	VectorCopy(a, re.oldorigin);
	VectorCopy(b, re.origin);
	AxisClear(re.axis);
	trap_R_AddRefEntityToScene(&re);
}

void CG_VG_Trickjump_AddScene(void)
{
	static const byte cols[3][3] = { { 60, 255, 60 }, { 255, 60, 50 }, { 255, 210, 40 } };   /* start, finish, cp */
	vg_tj_cs_t        tj;
	int               i, k;

	if (!(cg_vgTjHud.integer & 8) || !CG_VG_TJ_State(&tj) || !tj.markers || !cgs.media.railCoreShader)
	{
		return;
	}
	CG_VG_TJ_InitState();
	for (i = 0; i < s_cg_tj.course.n; i++)
	{
		const vg_tj_zone_t *z = &s_cg_tj.course.z[i];
		vec3_t             c[8], mid;
		const byte         *rgb = cols[(z->type >= 0 && z->type <= 2) ? z->type : 2];

		for (k = 0; k < 3; k++)
		{
			mid[k] = (z->mins[k] + z->maxs[k]) * .5f;
		}
		if (Distance(mid, cg.refdef_current->vieworg) > CG_TJ_MARKER_DIST)
		{
			continue;
		}
		/* The eight corners: bit 0 x, bit 1 y, bit 2 z (max when set). */
		for (k = 0; k < 8; k++)
		{
			c[k][0] = (float)((k & 1) ? z->maxs[0] : z->mins[0]);
			c[k][1] = (float)((k & 2) ? z->maxs[1] : z->mins[1]);
			c[k][2] = (float)((k & 4) ? z->maxs[2] : z->mins[2]);
		}
		/* Twelve edges: the bottom and top squares, the four uprights. */
		CG_VG_TJ_Edge(c[0], c[1], rgb);
		CG_VG_TJ_Edge(c[1], c[3], rgb);
		CG_VG_TJ_Edge(c[3], c[2], rgb);
		CG_VG_TJ_Edge(c[2], c[0], rgb);
		CG_VG_TJ_Edge(c[4], c[5], rgb);
		CG_VG_TJ_Edge(c[5], c[7], rgb);
		CG_VG_TJ_Edge(c[7], c[6], rgb);
		CG_VG_TJ_Edge(c[6], c[4], rgb);
		CG_VG_TJ_Edge(c[0], c[4], rgb);
		CG_VG_TJ_Edge(c[1], c[5], rgb);
		CG_VG_TJ_Edge(c[2], c[6], rgb);
		CG_VG_TJ_Edge(c[3], c[7], rgb);
	}
}

const char *CG_VG_Trickjump_MapLine(void)
{
	const char   *cs = CG_ConfigString(CS_VG_FUN);
	vg_mode_cs_t st;

	/* The intermission bar: the course record (the mode plays no rounds,
	 * so the shared result bar has nothing to say). Only "vgm" is asked:
	 * the server stops the mode (and drops "vgt") when the intermission
	 * begins, but the selection stays published. */
	if (!cs || !cs[0] || !vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), &st) || Q_stricmp(st.name, VG_TJ_MODE_NAME)
	    || !s_cg_tj.inited || s_cg_tj.srMs < 0)
	{
		return NULL;
	}
	return va("^5%s:^7 %s %s  %s", __("Trickjump"), __("Record"), CG_VG_TJ_TimeText(s_cg_tj.srMs), s_cg_tj.srName);
}
