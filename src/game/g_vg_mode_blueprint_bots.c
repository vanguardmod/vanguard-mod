/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * g_vg_mode_blueprint_bots.c - Omni-bot goals of the game mode Blueprint
 * (concept 2.10, MVP).
 *
 * Why no bot script of our own: Omni-bot's stock goal scripts already
 * know how to take a checkpoint, fetch a "flag" and carry it to a
 * CAPPOINT, hold the pliers at a BUILD spot, PLANT a satchel or dynamite
 * and DEFUSE dynamite. They only need goals on entities and the game's
 * answers to five state questions. So the mode gives stock goal types to
 * its own anchor entities and answers those questions (vg_BP_Bot_Query,
 * through the framework hook botQuery); the rule behind each answer is
 * the pure vg_BP_BotAnswer (bg_vg_blueprint.c, unit-tested).
 *
 * The goals (team = who may use it):
 *   CHECKPOINT vgbp_foundry      Foundry anchor  both   (the owner's bots
 *                                                        skip it: CTRLTEAM)
 *   FLAG       vgbp_foundry      Foundry anchor  both   (CANGRAB: the owner
 *                                                        loads, the others
 *                                                        stand in the zone
 *                                                        to capture; no
 *                                                        re-registering on
 *                                                        a capture)
 *   CAPPOINT   vgbp_axis_site    Axis site       Axis   (deliver)
 *   BUILD      vgbp_axis_site    Axis site       Axis
 *   PLANT      vgbp_axis_site    Axis site       Allies (sabotage)
 *   ... the same three for vgbp_allied_site
 *   FLAG       vgbp_pile_<n>_<k> every pile      both
 *   DEFUSE     vgbp_dyn_<n>_<k>  armed enemy dynamite in a site: site team
 *   ATTACK     vgbp_<side>_raid_<k>  a site while its power-up runs: the
 *                                    other team (4 slots, phase 2)
 *   DEFEND     vgbp_<side>_hold_<k>  the same: the site's team (3 slots,
 *                                    together at most half its bots)
 *   PLANT      vgbp_<side>_strike_1  the same: the other team, highest
 *                                    priority (phase 3, the sabotage
 *                                    that aborts the power-up)
 * Omni-bot names a goal "<TYPE>_<tag>"; every tag starts with
 * VG_BP_BOT_TAG_PREFIX, so one pattern per type addresses all of them:
 * once the anchor goals are in, Bot_Vg_FocusGoals lifts their priority
 * (and re-applies it every few seconds against map scripts that set a
 * type by pattern, e.g. railgun's CHECKPOINT_.* in OnMapLoad)
 * above the map's own goals of the same types (a salvage carrier would
 * otherwise also be sent to a map's own drop-off, e.g. on goldrush and
 * radar; why and the values in g_etbot_interface.cpp).
 *
 * Lifetime: goals are given once Omni-bot takes goals (it must have
 * asked for the map's goals first) and the anchors exist, and given
 * again when an anchor is a new entity; removed when the phase has no
 * race any more (OFF, NOSITES, MAPEND), when the mode is deselected and
 * before the glue frees the anchors (layout change). A pile's goal goes
 * before the glue frees the pile (lifetime, picked up, cap); a charge's
 * when the frame sees its entity freed (it exploded or was defused).
 * A pile that merges into a near pile stays the same entity, so its
 * goal stays too. Nothing here changes the race.
 *
 * Rig checks (WP-C, the stock scripts read in the ET:L Omni-bot
 * package): interface goals of type cappoint / flag on non-item
 * entities; whether the map's own objective goals distract the bots;
 * the checkpoint goal stands only ~3 s and then pauses 10 s for that bot
 * (vg_mode_bp_capturetime defaults to 6 s); the flag goal's ~5 s loop
 * against carry x pickupms (3 x 750 ms).
 */

#include "g_local.h"
#include "g_vanguard.h"          /* vg_FunB_DynamiteFuseMs: the fun-mode dynamite fuse */
#include "bg_vg_blueprint.h"
#include "g_vg_mode.h"           /* VG_MODE_BOTQ_*: the framework's question numbers */
#include "g_vg_mode_blueprint_bots.h"
#include "g_etbot_interface.h"   /* VG_BOTQ_*, Bot_Vg_AddGoal / Bot_Vg_DeleteGoal */

/* The question numbers exist three times: VG_MODE_BOTQ_* (framework,
 * C), VG_BOTQ_* (the C++ Omni-bot interface cannot include the C mode
 * header) and VG_BP_BQ_* (the SDK-free core). A mismatch would answer
 * the wrong question without any error, so the build stops instead
 * (C90 has no static_assert: a negative array size does the same). */
typedef char vg_bp_bot_botq_numbers_agree[
	(VG_BOTQ_HASFLAG == VG_MODE_BOTQ_HASFLAG && VG_BOTQ_HASFLAG == VG_BP_BQ_HASFLAG
	 && VG_BOTQ_CANGRAB == VG_MODE_BOTQ_CANGRAB && VG_BOTQ_CANGRAB == VG_BP_BQ_CANGRAB
	 && VG_BOTQ_CONSTRUCT == VG_MODE_BOTQ_CONSTRUCT && VG_BOTQ_CONSTRUCT == VG_BP_BQ_CONSTRUCT
	 && VG_BOTQ_DESTROY == VG_MODE_BOTQ_DESTROY && VG_BOTQ_DESTROY == VG_BP_BQ_DESTROY
	 && VG_BOTQ_CTRLTEAM == VG_MODE_BOTQ_CTRLTEAM && VG_BOTQ_CTRLTEAM == VG_BP_BQ_CTRLTEAM) ? 1 : -1];

/* ------------------------------------------------------------------ */
/* Goal bookkeeping                                                    */
/* ------------------------------------------------------------------ */

#define VG_BP_BOT_TAG_LEN   32
/* Piles and armed dynamite at the same time: a pile per downed carrier
 * plus a few charges; more simply get no goal (bots still fight). */
#define VG_BP_BOT_MAX_EXTRA 48

/* What a goal sits on. */
#define VG_BP_BOT_ON_FOUNDRY 0
#define VG_BP_BOT_ON_SITE_AX 1
#define VG_BP_BOT_ON_SITE_AL 2

#define VG_BP_BOT_AXIS   (1 << TEAM_AXIS)
#define VG_BP_BOT_ALLIES (1 << TEAM_ALLIES)
#define VG_BP_BOT_BOTH   (VG_BP_BOT_AXIS | VG_BP_BOT_ALLIES)

/** The fixed goals on the three anchors. */
typedef struct
{
	const char *type;   /* stock goal type */
	int        on;      /* VG_BP_BOT_ON_*  */
	int        teams;   /* (1 << TEAM_*)   */
	const char *tag;
} vg_bp_botgoal_def_t;

static const vg_bp_botgoal_def_t vg_bpBotGoals[] =
{
	{ "checkpoint", VG_BP_BOT_ON_FOUNDRY, VG_BP_BOT_BOTH,   VG_BP_BOT_TAG_PREFIX "foundry"     },
	{ "flag",       VG_BP_BOT_ON_FOUNDRY, VG_BP_BOT_BOTH,   VG_BP_BOT_TAG_PREFIX "foundry"     },
	{ "cappoint",   VG_BP_BOT_ON_SITE_AX, VG_BP_BOT_AXIS,   VG_BP_BOT_TAG_PREFIX "axis_site"   },
	{ "build",      VG_BP_BOT_ON_SITE_AX, VG_BP_BOT_AXIS,   VG_BP_BOT_TAG_PREFIX "axis_site"   },
	{ "plant",      VG_BP_BOT_ON_SITE_AX, VG_BP_BOT_ALLIES, VG_BP_BOT_TAG_PREFIX "axis_site"   },
	{ "cappoint",   VG_BP_BOT_ON_SITE_AL, VG_BP_BOT_ALLIES, VG_BP_BOT_TAG_PREFIX "allied_site" },
	{ "build",      VG_BP_BOT_ON_SITE_AL, VG_BP_BOT_ALLIES, VG_BP_BOT_TAG_PREFIX "allied_site" },
	{ "plant",      VG_BP_BOT_ON_SITE_AL, VG_BP_BOT_AXIS,   VG_BP_BOT_TAG_PREFIX "allied_site" },
};
#define VG_BP_BOT_NUM_GOALS ((int)(sizeof(vg_bpBotGoals) / sizeof(vg_bpBotGoals[0])))

/** An entity a goal was given for. Entity slots are reused, so the
 * spawn time tells a new entity in the same slot from the old one. */
typedef struct
{
	gentity_t *ent;       /* NULL = not given   */
	int       spawnTime;
} vg_bp_botref_t;

/** A goal on a pile or a charge. */
typedef struct
{
	const char     *type;                    /* NULL = free slot */
	char           tag[VG_BP_BOT_TAG_LEN];
	int            teams;
	int            given;                    /* Omni-bot took it */
	vg_bp_botref_t ref;
} vg_bp_botextra_t;

static vg_bp_botref_t   vg_bpBotFixed[VG_BP_BOT_NUM_GOALS];

/* Phase 2 (concept 2.10, rig batch 1 B1: bots never came within 1000
 * units of a powering site, so the first team to power on always won).
 * While a site's power-up countdown runs, the mode gives camp goals on
 * that site: ATTACK for the other team ("raid": every class rushes it;
 * the stock camp script holds a bot there 20 - 40 s, the length of the
 * countdown) and DEFEND for the site's team ("hold"). A stock camp goal
 * lets one bot camp at a time (MaxUsers_InUse 1), so each role gets
 * several slots on the same anchor. Removed when the countdown ends
 * (powered on, aborted by a sabotage) and with everything else. */
/* Slot counts and roles: vg_BP_BotCampSlot (bg_vg_blueprint.c, tested). */
/* The DEFEND slots also carry the defender cap (vg_BP_BotHoldUsers,
 * coordinator balance call after rig PR #36): together they take half of
 * the site team's bots, so a hold slot may get 0 (not given), 1 or more
 * users; recomputed every frame, bots join and leave during a countdown. */
typedef struct
{
	vg_bp_botref_t ref;     /* the site anchor the goals sit on */
	int            given;   /* bit per slot: Omni-bot took it   */
	int            users[VG_BP_BOT_HOLD_SLOTS];  /* MaxUsers sent per hold slot */
} vg_bp_botcamp_t;

static vg_bp_botcamp_t vg_bpBotCamp[2];   /* [VG_BP_SIDE_*] */
static vg_bp_botextra_t vg_bpBotExtra[VG_BP_BOT_MAX_EXTRA];
static int              vg_bpBotSerial;      /* makes every extra tag unique on the map */
/* The priority snippet (Bot_Vg_FocusGoals) went out for the goals given
 * now. Sent again after every Remove: cheap, and it survives an
 * Omni-bot reload in the middle of a map. */
static qboolean         vg_bpBotFocused;
/* Level time the fixed goals' availability is asserted next (0 = at
 * once). Every few seconds: a map script may switch them off (see
 * Bot_Vg_EnableGoal, rig: all four maps do it in OnMapLoad). */
static int              vg_bpBotAssertAt;
#define VG_BP_BOT_ASSERT_MS 3000
/* The race was running at the last frame (ACTIVE / OVERTIME): when it
 * starts or stops, the availability is asserted at once instead of up
 * to VG_BP_BOT_ASSERT_MS later. */
static qboolean         vg_bpBotRacing;

/* ------------------------------------------------------------------ */
/* Omni-bot calls (no-ops in a build without Omni-bot)                 */
/* ------------------------------------------------------------------ */

static qboolean vg_bp_bot_add(const char *type, gentity_t *ent, int teams, const char *tag)
{
#ifdef FEATURE_OMNIBOT
	return Bot_Vg_AddGoal(type, ent, teams, tag);
#else
	(void)type;
	(void)ent;
	(void)teams;
	(void)tag;
	return qfalse;
#endif
}

static void vg_bp_bot_focus(qboolean persistent)
{
#ifdef FEATURE_OMNIBOT
	Bot_Vg_FocusGoals(persistent);
#else
	(void)persistent;
#endif
}

static void vg_bp_bot_enable(const char *type, int teams, const char *tag)
{
#ifdef FEATURE_OMNIBOT
	Bot_Vg_EnableGoal(type, teams, tag);
#else
	(void)type;
	(void)teams;
	(void)tag;
#endif
}

static void vg_bp_bot_users(const char *type, const char *tag, int users)
{
#ifdef FEATURE_OMNIBOT
	Bot_Vg_SetGoalUsers(type, tag, users);
#else
	(void)type;
	(void)tag;
	(void)users;
#endif
}

static void vg_bp_bot_delete(const char *type, const char *tag)
{
#ifdef FEATURE_OMNIBOT
	Bot_Vg_DeleteGoal(type, tag);
#else
	(void)type;
	(void)tag;
#endif
}

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

/** The ref still names the same live entity. */
static qboolean vg_bp_bot_same(const vg_bp_botref_t *r, const gentity_t *ent)
{
	return r->ent && ent && r->ent == ent && ent->inuse && ent->spawnTime == r->spawnTime ? qtrue : qfalse;
}

static void vg_bp_bot_set(vg_bp_botref_t *r, gentity_t *ent)
{
	r->ent       = ent;
	r->spawnTime = ent ? ent->spawnTime : 0;
}

/** A phase in which the mode's goals exist (the anchors stand). */
static qboolean vg_bp_bot_wanted(int phase)
{
	return phase >= VG_BP_PH_WAIT && phase <= VG_BP_PH_END ? qtrue : qfalse;
}

/** The anchor a fixed goal sits on, NULL while not spawned. */
static gentity_t *vg_bp_bot_anchor(const vg_bp_botview_t *v, int on)
{
	switch (on)
	{
	case VG_BP_BOT_ON_FOUNDRY:
		return v->foundry;
	case VG_BP_BOT_ON_SITE_AX:
		return v->site[VG_BP_SIDE_AXIS];
	case VG_BP_BOT_ON_SITE_AL:
		return v->site[VG_BP_SIDE_ALLIES];
	default:
		return NULL;
	}
}

static void vg_bp_bot_dropExtra(vg_bp_botextra_t *x, qboolean tell)
{
	if (x->type && x->given && tell)
	{
		vg_bp_bot_delete(x->type, x->tag);
	}
	memset(x, 0, sizeof(*x));
}

static void vg_bp_bot_addExtra(const char *type, gentity_t *ent, int teams, const char *kind)
{
	int i;

	if (!ent || !ent->inuse)
	{
		return;
	}
	for (i = 0; i < VG_BP_BOT_MAX_EXTRA; i++)
	{
		if (vg_bpBotExtra[i].type && vg_bp_bot_same(&vg_bpBotExtra[i].ref, ent))
		{
			return;   /* already known (a second call for the same entity) */
		}
	}
	for (i = 0; i < VG_BP_BOT_MAX_EXTRA; i++)
	{
		vg_bp_botextra_t *x = &vg_bpBotExtra[i];

		if (x->type)
		{
			continue;
		}
		x->type  = type;
		x->teams = teams;
		x->given = 0;
		vg_bp_bot_set(&x->ref, ent);
		Com_sprintf(x->tag, sizeof(x->tag), "%s%s_%d_%d", VG_BP_BOT_TAG_PREFIX, kind, (int)(ent - g_entities), ++vg_bpBotSerial);
		/* Handed over in the next vg_BP_Bot_Frame, which also retries
		 * while Omni-bot does not take goals yet. */
		return;
	}
}

/** The VG_BP_TEAM_* of a game team (the values match, kept explicit). */
static int vg_bp_bot_team(int team)
{
	switch (team)
	{
	case TEAM_AXIS:
		return VG_BP_TEAM_AXIS;
	case TEAM_ALLIES:
		return VG_BP_TEAM_ALLIES;
	default:
		return VG_BP_TEAM_NONE;
	}
}

/** The game team of a VG_BP_TEAM_* (TEAM_FREE = nobody). */
static int vg_bp_bot_gameTeam(int bpTeam)
{
	switch (bpTeam)
	{
	case VG_BP_TEAM_AXIS:
		return TEAM_AXIS;
	case VG_BP_TEAM_ALLIES:
		return TEAM_ALLIES;
	default:
		return TEAM_FREE;
	}
}

/** The bots on a game team (connected; the defender cap counts bots only,
 *  humans pick their own spot). */
static int vg_bp_bot_teamBots(int gameTeam)
{
	int i, n = 0;

	for (i = 0; i < level.numConnectedClients; i++)
	{
		const gentity_t *e = &g_entities[level.sortedClients[i]];

		if (e->client && (e->r.svFlags & SVF_BOT) && e->client->sess.sessionTeam == gameTeam)
		{
			n++;
		}
	}
	return n;
}

/** Slot k of a site's camp goals: type, teams and tag; *hold = the
 *  index among the DEFEND slots, -1 for an ATTACK or strike slot (may
 *  be NULL). */
static void vg_bp_bot_campSlot(int side, int k, const char **type, int *teams, char *tag, int size, int *hold)
{
	int raid = 0, team = VG_BP_TEAM_NONE, num = 0;

	vg_BP_BotCampSlot(side, k, &raid, &team, &num);
	if (hold)
	{
		*hold = raid == VG_BP_CAMP_HOLD ? num - 1 : -1;
	}
	/* RAID = ATTACK, HOLD = DEFEND, STRIKE = PLANT (phase 3: the same
	 * goal type as the fixed PLANT goal on this anchor, see
	 * VG_BP_BOT_STRIKE_SLOTS; the tag gets its own, higher priority). */
	*type  = raid == VG_BP_CAMP_RAID ? "attack" : (raid == VG_BP_CAMP_HOLD ? "defend" : "plant");
	*teams = 1 << vg_bp_bot_gameTeam(team);
	Com_sprintf(tag, size, "%s%s_%s_%d", VG_BP_BOT_TAG_PREFIX, side == VG_BP_SIDE_AXIS ? "axis" : "allied",
	            raid == VG_BP_CAMP_RAID ? "raid" : (raid == VG_BP_CAMP_HOLD ? "hold" : "strike"), num);
}

/** Take a site's camp goals away (countdown over, anchor gone, STOP). */
static void vg_bp_bot_campClear(int side)
{
	vg_bp_botcamp_t *c = &vg_bpBotCamp[side];
	const char      *type;
	char            tag[VG_BP_BOT_TAG_LEN];
	int             k, teams;

	for (k = 0; k < VG_BP_BOT_CAMP_SLOTS; k++)
	{
		if (c->given & (1 << k))
		{
			vg_bp_bot_campSlot(side, k, &type, &teams, tag, sizeof(tag), NULL);
			vg_bp_bot_delete(type, tag);
		}
	}
	memset(c, 0, sizeof(*c));
}

static qboolean vg_bp_bot_addCamp(const char *type, gentity_t *ent, int teams, const char *tag, const float *facing)
{
#ifdef FEATURE_OMNIBOT
	return Bot_Vg_AddCampGoal(type, ent, teams, tag, facing);
#else
	(void)type;
	(void)ent;
	(void)teams;
	(void)tag;
	(void)facing;
	return qfalse;
#endif
}

/**
 * One frame of a site's camp goals: given while its power-up runs in a
 * race, retried until Omni-bot takes each slot, cleared when it ends.
 * The campers look from the site towards the Foundry, where attackers
 * come from on the curated layouts (any direction would do: the stock
 * camp loop only needs one that is not zero).
 */
static void vg_bp_bot_campFrame(const vg_bp_botview_t *v, int side)
{
	vg_bp_botcamp_t *c    = &vg_bpBotCamp[side];
	gentity_t       *site = v->site[side];
	const qboolean  want  = vg_BP_BotCampWanted(v->phase, v->powering[side]) && site && site->inuse ? qtrue : qfalse;
	const char      *type;
	char            tag[VG_BP_BOT_TAG_LEN];
	vec3_t          face = { 1.f, 0.f, 0.f };
	int             k, teams, hold, users, ownBots;
	qboolean        gave = qfalse;

	if (c->ref.ent && (!want || !vg_bp_bot_same(&c->ref, site)))
	{
		vg_bp_bot_campClear(side);
	}
	if (!want)
	{
		return;
	}
	if (!c->ref.ent)
	{
		vg_bp_bot_set(&c->ref, site);
	}
	if (v->foundry && v->foundry->inuse)
	{
		VectorSubtract(v->foundry->r.currentOrigin, site->r.currentOrigin, face);
		face[2] = 0.f;
		if (VectorNormalize(face) < 1.f)
		{
			VectorSet(face, 1.f, 0.f, 0.f);
		}
	}
	/* The defender cap counts the site team's bots now (side = the
	 * site's team, vg_BP_SideTeam). */
	ownBots = vg_bp_bot_teamBots(vg_bp_bot_gameTeam(vg_BP_SideTeam(side)));
	for (k = 0; k < VG_BP_BOT_CAMP_SLOTS; k++)
	{
		vg_bp_bot_campSlot(side, k, &type, &teams, tag, sizeof(tag), &hold);
		users = hold >= 0 ? vg_BP_BotHoldUsers(ownBots, hold) : -1;
		if (users == 0)
		{
			/* A DEFEND slot the cap does not need (few bots, or bots
			 * left during the countdown): not given, or taken away. */
			if (c->given & (1 << k))
			{
				vg_bp_bot_delete(type, tag);
				c->given &= ~(1 << k);
			}
			c->users[hold] = 0;
			continue;
		}
		if (!(c->given & (1 << k)))
		{
			/* The strike is a plain PLANT goal (no facing: the plant
			 * script aims at the target itself), the rest camp goals. */
			if (hold < 0 && !Q_stricmp(type, "plant") ? !vg_bp_bot_add(type, site, teams, tag) : !vg_bp_bot_addCamp(type, site, teams, tag, face))
			{
				continue;
			}
			c->given |= 1 << k;
			gave       = qtrue;
			if (hold >= 0)
			{
				c->users[hold] = 0;   /* new goal: send its limit below */
			}
		}
		if (hold >= 0 && c->users[hold] != users)
		{
			/* ATTACK slots keep the stock limits (coordinator: the
			 * raid stays as it is). */
			vg_bp_bot_users(type, tag, users);
			c->users[hold] = users;
		}
	}
	/* New goals get their priorities in the same frame, not only with
	 * the next re-assert up to 3 s later (rig PR #38 run C: a covert op
	 * that picks a goal in that window keeps it; Omni-bot creates a given
	 * goal at once, so the non-persistent form reaches it). */
	if (gave)
	{
		vg_bp_bot_focus(qfalse);
	}
}

/** Re-assert the availability of the camp goals given (see
 *  Bot_Vg_EnableGoal) and the DEFEND limits: the limit sent right after
 *  giving a goal is lost when Omni-bot had not created it yet, and a
 *  map script may set "DEFEND.*" limits by pattern (railgun does in
 *  OnMapLoad: Util.SetMaxUsers(1, "DEFEND.*")). */
static void vg_bp_bot_campEnable(int side)
{
	const char *type;
	char       tag[VG_BP_BOT_TAG_LEN];
	int        k, teams, hold;

	for (k = 0; k < VG_BP_BOT_CAMP_SLOTS; k++)
	{
		if (vg_bpBotCamp[side].given & (1 << k))
		{
			vg_bp_bot_campSlot(side, k, &type, &teams, tag, sizeof(tag), &hold);
			vg_bp_bot_enable(type, teams, tag);
			if (hold >= 0 && vg_bpBotCamp[side].users[hold] > 0)
			{
				vg_bp_bot_users(type, tag, vg_bpBotCamp[side].users[hold]);
			}
		}
	}
}

/* ------------------------------------------------------------------ */
/* Lifetime                                                            */
/* ------------------------------------------------------------------ */

void vg_BP_Bot_Reset(void)
{
	memset(vg_bpBotFixed, 0, sizeof(vg_bpBotFixed));
	memset(vg_bpBotExtra, 0, sizeof(vg_bpBotExtra));
	memset(vg_bpBotCamp, 0, sizeof(vg_bpBotCamp));
	vg_bpBotSerial   = 0;
	vg_bpBotFocused  = qfalse;
	vg_bpBotAssertAt = 0;
	vg_bpBotRacing   = qfalse;
}

void vg_BP_Bot_Remove(void)
{
	int i;

	for (i = 0; i < VG_BP_BOT_NUM_GOALS; i++)
	{
		if (vg_bpBotFixed[i].ent)
		{
			vg_bp_bot_delete(vg_bpBotGoals[i].type, vg_bpBotGoals[i].tag);
		}
	}
	memset(vg_bpBotFixed, 0, sizeof(vg_bpBotFixed));
	for (i = 0; i < VG_BP_BOT_MAX_EXTRA; i++)
	{
		vg_bp_bot_dropExtra(&vg_bpBotExtra[i], qtrue);
	}
	vg_bp_bot_campClear(VG_BP_SIDE_AXIS);
	vg_bp_bot_campClear(VG_BP_SIDE_ALLIES);
	vg_bpBotFocused  = qfalse;
	vg_bpBotAssertAt = 0;
	vg_bpBotRacing   = qfalse;
}

void vg_BP_Bot_Frame(void)
{
	vg_bp_botview_t v;
	int             i, given = 0;
	qboolean        racing;

	if (!vg_BP_BotView(&v) || !vg_bp_bot_wanted(v.phase))
	{
		vg_BP_Bot_Remove();
		return;
	}
	racing = (v.phase == VG_BP_PH_ACTIVE || v.phase == VG_BP_PH_OVERTIME) ? qtrue : qfalse;

	/* The anchors' goals: (re)give a goal whose anchor is new. */
	for (i = 0; i < VG_BP_BOT_NUM_GOALS; i++)
	{
		const vg_bp_botgoal_def_t *d   = &vg_bpBotGoals[i];
		gentity_t                 *ent = vg_bp_bot_anchor(&v, d->on);

		if (vg_bp_bot_same(&vg_bpBotFixed[i], ent))
		{
			given++;
			continue;
		}
		if (vg_bpBotFixed[i].ent)
		{
			/* The anchor was respawned (new race, layout change). */
			vg_bp_bot_delete(d->type, d->tag);
			memset(&vg_bpBotFixed[i], 0, sizeof(vg_bpBotFixed[i]));
		}
		if (ent && ent->inuse && vg_bp_bot_add(d->type, ent, d->teams, d->tag))
		{
			vg_bp_bot_set(&vg_bpBotFixed[i], ent);
			given++;
		}
	}

	/* Once all anchor goals are in: lift the mode's goals above the
	 * map's own goals of the same types (see Bot_Vg_FocusGoals for why;
	 * persistent, so later pile and dynamite goals get it too). */
	if (!vg_bpBotFocused && given == VG_BP_BOT_NUM_GOALS)
	{
		vg_bp_bot_focus(qtrue);
		vg_bpBotFocused = qtrue;
	}
	/* Keep them available for their teams during the race (off outside
	 * it, see below): a map's nav script switches every goal off when it
	 * loads (after we gave ours on a fresh map load) and may do so again
	 * on its own triggers. */
	if (racing != vg_bpBotRacing)
	{
		vg_bpBotRacing   = racing;
		vg_bpBotAssertAt = 0;
	}
	if (given == VG_BP_BOT_NUM_GOALS && level.time >= vg_bpBotAssertAt)
	{
		for (i = 0; i < VG_BP_BOT_NUM_GOALS; i++)
		{
			/* Outside the race the fixed goals are off for both teams
			 * (PREP holds every player in place for its 15 s,
			 * vg_ModeBlueprint_HoldsPlayers). Most of them already
			 * answer "nothing to do" then (bg vg_BP_BotAnswer checks
			 * racing), but the Foundry
			 * CHECKPOINT does not: a neutral Foundry looks takeable,
			 * a frozen bot would pick it, fail the walk and
			 * goal_checkpoint.gm parks the goal for him for 10 s
			 * (BlackboardDelay) - right into the race start. Off,
			 * nobody picks it; at ACTIVE it comes on in the same
			 * frame (vg_bpBotRacing above). */
			vg_bp_bot_enable(vg_bpBotGoals[i].type, racing ? vg_bpBotGoals[i].teams : 0, vg_bpBotGoals[i].tag);
		}
		vg_bp_bot_campEnable(VG_BP_SIDE_AXIS);
		vg_bp_bot_campEnable(VG_BP_SIDE_ALLIES);
		/* Same for the priorities (rig, railgun): its OnMapLoad sets
		 * every CHECKPOINT_.* goal to 0.82 after ours was given, and a
		 * map script may set any type by pattern on a trigger later.
		 * Not persistent here, see Bot_Vg_FocusGoals. */
		vg_bp_bot_focus(qfalse);
		vg_bpBotAssertAt = level.time + VG_BP_BOT_ASSERT_MS;
	}

	/* Phase 2: camp goals at a site while its power-up runs. */
	vg_bp_bot_campFrame(&v, VG_BP_SIDE_AXIS);
	vg_bp_bot_campFrame(&v, VG_BP_SIDE_ALLIES);

	/* Piles and charges: drop the freed, give the new. */
	for (i = 0; i < VG_BP_BOT_MAX_EXTRA; i++)
	{
		vg_bp_botextra_t *x = &vg_bpBotExtra[i];

		if (!x->type)
		{
			continue;
		}
		if (!vg_bp_bot_same(&x->ref, x->ref.ent))
		{
			vg_bp_bot_dropExtra(x, qtrue);
			continue;
		}
		if (!x->given && vg_bp_bot_add(x->type, x->ref.ent, x->teams, x->tag))
		{
			x->given = 1;
		}
	}
}

void vg_BP_Bot_Pile(gentity_t *pile, int add)
{
	int i;

	if (!pile)
	{
		return;
	}
	if (add)
	{
		vg_bp_bot_addExtra("flag", pile, VG_BP_BOT_BOTH, "pile");
		return;
	}
	for (i = 0; i < VG_BP_BOT_MAX_EXTRA; i++)
	{
		if (vg_bpBotExtra[i].type && vg_bp_bot_same(&vg_bpBotExtra[i].ref, pile))
		{
			vg_bp_bot_dropExtra(&vg_bpBotExtra[i], qtrue);
		}
	}
}

void vg_BP_Bot_Dynamite(gentity_t *dynamite, int siteSide)
{
	int team = vg_BP_SideTeam(siteSide);

	/* The site's own team defuses (the stock goal script runs for
	 * engineers only). */
	if (team == VG_BP_TEAM_NONE)
	{
		return;
	}
	vg_bp_bot_addExtra("defuse", dynamite, 1 << vg_bp_bot_gameTeam(team), "dyn");
}

/* ------------------------------------------------------------------ */
/* The five questions                                                  */
/* ------------------------------------------------------------------ */

int vg_BP_Bot_Query(int what, gentity_t *bot, gentity_t *target, int *answer)
{
	vg_bp_botview_t v;
	vg_bp_botq_t    q;
	int             side = -1;
	int             a;

	if (!answer || !vg_BP_BotView(&v))
	{
		return 0;
	}
	memset(&q, 0, sizeof(q));
	q.racing = (v.phase == VG_BP_PH_ACTIVE || v.phase == VG_BP_PH_OVERTIME) ? 1 : 0;
	q.fOwner = v.fOwner;
	q.fStock = v.fStock;
	q.carry  = v.carry;
	q.floor  = v.floor;

	/* What the goal entity is; not ours = the stock answer. */
	if (target)
	{
		if (target == v.foundry)
		{
			q.target = VG_BP_BT_FOUNDRY;
		}
		else if (target == v.site[VG_BP_SIDE_AXIS] || target == v.site[VG_BP_SIDE_ALLIES])
		{
			side         = target == v.site[VG_BP_SIDE_AXIS] ? VG_BP_SIDE_AXIS : VG_BP_SIDE_ALLIES;
			q.target     = VG_BP_BT_SITE;
			q.targetTeam = vg_BP_SideTeam(side);
			q.canBuild   = v.canBuild[side];
			q.level      = v.level[side];
			q.prog       = v.prog[side];
			q.powering   = v.powering[side];
			q.shielded   = v.shielded[side];
			q.powerLeft  = v.powerLeft[side];
		}
		else if (vg_BP_BotIsPile(target))
		{
			q.target = VG_BP_BT_PILE;
		}
		else
		{
			return 0;
		}
	}

	if (bot && bot->client)
	{
		const int cls = bot->client->sess.playerType;

		q.botTeam      = vg_bp_bot_team(bot->client->sess.sessionTeam);
		q.carried      = vg_BP_BotCarried((int)(bot - g_entities));
		q.botInFoundry = vg_BP_BotInFoundry(bot);
		q.chargeOk     = cls == PC_ENGINEER && vg_BP_BotChargeOk(bot) ? 1 : 0;
		q.canSabotage  = (cls == PC_COVERTOPS && v.satchel) || (cls == PC_ENGINEER && v.dynamite) ? 1 : 0;
		/* Phase 3: the charge's fuse (the engineer's dynamite with the
		 * fun-mode fuse setting; the satchel goes off when its covert
		 * op says so) and the straight-line way to the target. */
		q.fuse = cls == PC_ENGINEER ? vg_FunB_DynamiteFuseMs(30000) : 0;
		if (target)
		{
			q.travel = vg_BP_BotTravelMs((int)Distance(bot->r.currentOrigin, target->r.currentOrigin));
		}
	}

	switch (what)
	{
	case VG_BOTQ_HASFLAG:
		/* Only a salvage carrier gets the mode's answer: a bot with a
		 * map objective in its hands keeps the stock one. */
		if (!bot || !bot->client || q.carried <= 0)
		{
			return 0;
		}
		a = vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q);
		break;
	case VG_BOTQ_CANGRAB:
		if (!bot || !bot->client || !target)
		{
			return 0;
		}
		a = vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q);
		break;
	case VG_BOTQ_CONSTRUCT:
		if (!bot || !bot->client || !target)
		{
			return 0;
		}
		a = vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q);
		break;
	case VG_BOTQ_DESTROY:
		if (!bot || !bot->client || !target)
		{
			return 0;
		}
		a = vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q);
		break;
	case VG_BOTQ_CTRLTEAM:
		if (!target)
		{
			return 0;
		}
		a = vg_bp_bot_gameTeam(vg_BP_BotAnswer(VG_BP_BQ_CTRLTEAM, &q));
		break;
	default:
		return 0;
	}
	*answer = a;
	return 1;
}
