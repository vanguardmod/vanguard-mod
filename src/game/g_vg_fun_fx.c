/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version. See <https://www.gnu.org/licenses/>.
 *
 * g_vg_fun_fx.c - more admin fun commands (v0.25.8): !freeze,
 * !disorient, !gib, !glow, !poison, !shake, !rocket, !moon, !party,
 * !switch, !revive, !give (!medpack, !ammopack) and !dw. Later:
 * !crybaby, !chicken and !disguise.
 *
 * Gates: exactly those of the older fun commands (vg_FA_Ready and
 * vg_FA_Targets in g_vg_fun_admin.c): permission, vg_fun 1 AND
 * vg_fun_tyranny 1 (so never on a cup server), cooldown, "all" only
 * with vg_fun_tyranny_all 1, and the protection rule.
 *
 * Effects with a duration live in s_fx, one entry per slot. An entry
 * belongs to ONE life of ONE player: it remembers the spawn counter and
 * the connect time, and is dropped as soon as either changes. So no
 * effect survives a death, a respawn or a new player in the slot, and
 * no hook in the spawn code is needed. The rest is server side only:
 * no new network field and no client change, ET 2.60b sees it too.
 *
 *   freeze     PM_FREEZE plus an empty usercmd (what the match pause and
 *              Hide 'n Seek do). The player is invulnerable meanwhile: a
 *              frozen player must not be a free kill.
 *   disorient  180 degrees of roll in ps.delta_angles; pmove computes the
 *              view from it on the server and in the client's prediction.
 *   glow       a tiny invisible entity with constantLight follows the
 *              player (the player entity's own constantLight field
 *              already carries the lean bits).
 *   moon       ps.gravity is scaled; it is networked and predicted.
 *   crybaby,   a sound of our own at his place every few seconds; the
 *   chicken    sound becomes known to the clients on the first use.
 *   disguise   the stock uniform state of a covert op, for any class;
 *              the stock rules end it (shooting, death, flag).
 *
 * Commands that would break the rules of a running game mode (revive,
 * give, dw, switch) are refused while a mode runs (vg_FX_NoMode).
 *
 * Clean-room note: freeze, disorient, gib, glow, poison, shake, revive,
 * give and dw are known from NoQuarter, N!tmod, Jaymod and silEnT; only
 * their public command descriptions were used. rocket, moon, party and
 * switch are our own.
 */

#include "g_vg_admin_local.h"
#include "g_vg_mode.h"

#define VG_FX_GLOW_CLASS     "vg_fx_glow"
#define VG_FX_RESERVE        128     /* entity slots never used by effects   */
#define VG_FX_ROCKET_MS      1300    /* flight time of !rocket               */
#define VG_FX_ROCKET_SPEED   800
#define VG_FX_POISON_MS      1000    /* one poison tick per second ...       */
#define VG_FX_POISON_DMG     5       /* ... of this many health points       */
#define VG_FX_MOON           0.25f
#define VG_FX_PARTY_GRAV     0.5f
#define VG_FX_PARTY_MAX      120     /* seconds                              */

/* All times are level.time values, 0 = off. */
typedef struct
{
	int spawnCount;      /* the life and ...                             */
	int connectTime;     /* ... the player this entry belongs to         */
	int freezeEnd;
	int rollEnd;
	int glowEnd;
	int poisonEnd;
	int poisonNext;
	int shakeEnd;
	int shakeNext;
	int moonEnd;
	int rocketStart;
	int rocketNext;      /* next puff of sparks                          */
	int voice;           /* 0 none, 1 crybaby, 2 chicken                 */
	int voiceEnd;
	int voiceNext;
	int glowEnt;         /* entity number, 0 = none                      */
} vg_fx_t;

static vg_fx_t s_fx[MAX_CLIENTS];
static int     s_partyEnd;
static int     s_partyNext;     /* next firework                          */

void vg_FunFx_RegisterCvars(void)
{
	/* Default duration of !freeze, !disorient, !glow and !moon when the
	 * admin gives no seconds. */
	vg_Fun_RegisterCvar("vg_fun_tyranny_time", "30", CVAR_ARCHIVE);
	/* New map: level.time goes on, but every entity is gone. */
	memset(s_fx, 0, sizeof(s_fx));
	s_partyEnd = s_partyNext = 0;
}

/* ------------------------------------------------------------------ */
/* Helpers                                                            */
/* ------------------------------------------------------------------ */

static int vg_FX_Clamp(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

/* Room for n more entities? Counts the free slots, because
 * level.num_entities is a high-water mark that never goes down. */
static qboolean vg_FX_Room(int n)
{
	int i, used = 0;

	for (i = 0; i < level.num_entities; i++)
	{
		if (g_entities[i].inuse)
		{
			used++;
		}
	}
	return used + n <= MAX_GENTITIES - VG_FX_RESERVE ? qtrue : qfalse;
}

static void vg_FX_GlowOff(vg_fx_t *fx)
{
	gentity_t *g = &g_entities[fx->glowEnt];

	/* The class name check: never free an entity that is not ours. */
	if (fx->glowEnt && g->inuse && g->classname && !strcmp(g->classname, VG_FX_GLOW_CLASS))
	{
		G_FreeEntity(g);
	}
	fx->glowEnt = 0;
}

/* End everything on a slot; e may already be another player. */
static void vg_FX_Clear(int slot)
{
	vg_fx_t   *fx = &s_fx[slot];
	gclient_t *cl = &level.clients[slot];

	vg_FX_GlowOff(fx);
	if (cl->pers.connected == CON_CONNECTED && fx->spawnCount == cl->ps.persistant[PERS_SPAWN_COUNT]
	    && fx->connectTime == cl->pers.connectTime)
	{
		/* Same life: undo what sits in the player state. After a
		 * respawn ClientSpawn has already reset it. */
		if (fx->rollEnd)
		{
			cl->ps.delta_angles[ROLL] = 0;
		}
		if (fx->freezeEnd)
		{
			cl->freezed                      = qfalse;
			cl->ps.powerups[PW_INVULNERABLE] = 0;
		}
	}
	memset(fx, 0, sizeof(*fx));
}

/* The entry of a slot for the current life (a stale one is dropped). */
static vg_fx_t *vg_FX_Get(int slot)
{
	vg_fx_t   *fx = &s_fx[slot];
	gclient_t *cl = &level.clients[slot];

	if (fx->spawnCount != cl->ps.persistant[PERS_SPAWN_COUNT] || fx->connectTime != cl->pers.connectTime)
	{
		vg_FX_Clear(slot);
		fx->spawnCount  = cl->ps.persistant[PERS_SPAWN_COUNT];
		fx->connectTime = cl->pers.connectTime;
	}
	return fx;
}

/* Optional [seconds] argument, else def; clamped. -1 = not a number. */
static int vg_FX_Seconds(vg_admin_ctx_t *ctx, int arg, int def, int max)
{
	int v;

	if (ctx->args.argc <= arg)
	{
		return vg_FX_Clamp(def, 1, max);
	}
	if (vg_Admin_ParseInt(ctx->args.argv[arg], &v) != 0 || v < 1)
	{
		vg_Admin_Reply(ctx, "^3!%s:^7 the seconds must be a number from 1 to %d", ctx->args.argv[0], max);
		return -1;
	}
	return vg_FX_Clamp(v, 1, max);
}

static int vg_FX_DefTime(void)
{
	return vg_Fun_GetInt("vg_fun_tyranny_time", 30);
}

/* Game modes with their own idea of weapons, lives and places. */
static qboolean vg_FX_NoMode(vg_admin_ctx_t *ctx)
{
	if (!vg_Mode_Selected())
	{
		return qtrue;
	}
	vg_Admin_Reply(ctx, "^3!%s:^7 not while a game mode is running", ctx->args.argv[0]);
	return qfalse;
}

/* A visible explosion that hurts nobody: a grenade without damage that
 * blows up in the next frame. */
static void vg_FX_Boom(gentity_t *owner, const vec3_t at)
{
	vec3_t    start, vel;
	gentity_t *g;

	if (!vg_FX_Room(1))
	{
		return;
	}
	VectorCopy(at, start);
	VectorSet(vel, 0, 0, 1);
	g = fire_missile(owner, start, vel, WP_GRENADE_PINEAPPLE);
	if (g)
	{
		g->damage       = 0;
		g->splashDamage = 0;
		g->nextthink    = level.time + 1;
	}
}

/* The stock spark event, as !pip uses it. */
static void vg_FX_Sparks(vec3_t at)
{
	gentity_t *te;

	if (!vg_FX_Room(1))
	{
		return;
	}
	te = G_TempEntity(at, EV_SPARKS);
	VectorCopy(at, te->s.origin);
	te->s.density    = 5000;
	te->s.frame      = 6000;
	te->s.angles2[0] = 18;
	te->s.angles2[1] = 18;
	te->s.angles2[2] = .5f;
}

/* One line for a command with a single target or "all". The two
 * sentences come translated-marked from the caller. */
static void vg_FX_Done(vg_admin_ctx_t *ctx, const int *t, int n, const char *text, const char *what)
{
	vg_Admin_Announce("%s", text);
	vg_FA_LogTargets(ctx, t, n, what);
}

/* ------------------------------------------------------------------ */
/* Per player and per frame work                                      */
/* ------------------------------------------------------------------ */

void vg_FunFx_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int       slot = (int)(ent - g_entities);
	gclient_t *cl  = ent->client;
	vg_fx_t   *fx;

	if (!cl || slot < 0 || slot >= MAX_CLIENTS || ent->health <= 0
	    || cl->ps.pm_type == PM_NOCLIP || cl->ps.pm_type == PM_INTERMISSION
	    || (cl->sess.sessionTeam != TEAM_AXIS && cl->sess.sessionTeam != TEAM_ALLIES))
	{
		return;
	}
	if (s_partyEnd)
	{
		cl->ps.gravity = (int)(cl->ps.gravity * VG_FX_PARTY_GRAV);
	}
	fx = vg_FX_Get(slot);
	if (fx->moonEnd)
	{
		cl->ps.gravity = (int)(cl->ps.gravity * VG_FX_MOON);
	}
	if (fx->rollEnd)
	{
		/* Every frame: anything that sets the view (a revive, a
		 * teleport) computes delta_angles anew. */
		cl->ps.delta_angles[ROLL] = ANGLE2SHORT(180) - ucmd->angles[ROLL];
	}
	if (fx->freezeEnd)
	{
		int i;

		cl->ps.pm_type                   = PM_FREEZE;
		cl->ps.powerups[PW_INVULNERABLE] = level.time + 500;
		VectorClear(cl->ps.velocity);
		ucmd->forwardmove = 0;
		ucmd->rightmove   = 0;
		ucmd->upmove      = 0;
		ucmd->buttons     = 0;
		ucmd->wbuttons    = 0;
		ucmd->doubleTap   = 0;
		/* PM_FREEZE does not compute the view, but the mouse goes on
		 * counting in ucmd->angles: re-base, or the view would jump
		 * when he is let go. */
		for (i = 0; i < 3; i++)
		{
			cl->ps.delta_angles[i] = ANGLE2SHORT(cl->ps.viewangles[i]) - ucmd->angles[i];
		}
	}
}

/* Light of a slot this frame: r, g, b (0..255), or qfalse = none. */
static qboolean vg_FX_GlowColour(int slot, const vg_fx_t *fx, int rgb[3])
{
	if (s_partyEnd)
	{
		/* Six colours in turn, every player at another step. */
		static const int c[6][3] = { { 255, 0, 0 }, { 255, 200, 0 }, { 0, 255, 0 }, { 0, 220, 255 }, { 40, 40, 255 }, { 255, 0, 255 } };
		int              i       = (level.time / 350 + slot) % 6;

		rgb[0] = c[i][0];
		rgb[1] = c[i][1];
		rgb[2] = c[i][2];
		return qtrue;
	}
	if (!fx->glowEnd)
	{
		return qfalse;
	}
	rgb[0] = level.clients[slot].sess.sessionTeam == TEAM_AXIS ? 255 : 30;
	rgb[1] = 30;
	rgb[2] = level.clients[slot].sess.sessionTeam == TEAM_AXIS ? 30 : 255;
	return qtrue;
}

static void vg_FX_GlowFrame(int slot, vg_fx_t *fx)
{
	gentity_t *g;
	int       rgb[3];
	vec3_t    org;

	if (!vg_FX_GlowColour(slot, fx, rgb))
	{
		vg_FX_GlowOff(fx);
		return;
	}
	if (!fx->glowEnt)
	{
		if (!vg_FX_Room(1))
		{
			return;
		}
		g              = G_Spawn();
		g->classname   = VG_FX_GLOW_CLASS;
		g->s.eType     = ET_GENERAL;     /* no model: only the light shows */
		g->r.contents  = 0;
		g->clipmask    = 0;
		fx->glowEnt    = (int)(g - g_entities);
	}
	g = &g_entities[fx->glowEnt];
	VectorCopy(level.clients[slot].ps.origin, org);
	org[2] += 10;
	G_SetOrigin(g, org);
	g->s.pos.trType    = TR_INTERPOLATE;  /* smooth between two snapshots */
	/* r | g | b | radius / 4 (cgame CG_EntityEffects) */
	g->s.constantLight = rgb[0] | (rgb[1] << 8) | (rgb[2] << 16) | ((320 / 4) << 24);
	trap_LinkEntity(g);
}

static void vg_FX_RocketFrame(int slot, vg_fx_t *fx)
{
	gentity_t *e   = &g_entities[slot];
	int       age  = level.time - fx->rocketStart;
	/* Hit a ceiling: pmove has taken the upward speed away. */
	qboolean  stop = (age > 200 && e->client->ps.velocity[2] < VG_FX_ROCKET_SPEED / 4) ? qtrue : qfalse;

	if (age < VG_FX_ROCKET_MS && !stop)
	{
		e->client->ps.velocity[2] = VG_FX_ROCKET_SPEED;
		e->client->ps.pm_time     = 200;
		e->client->ps.pm_flags   |= PMF_TIME_KNOCKBACK;
		if (level.time >= fx->rocketNext)
		{
			fx->rocketNext = level.time + 100;
			vg_FX_Sparks(e->r.currentOrigin);
		}
		return;
	}
	fx->rocketStart = 0;
	vg_FX_Boom(e, e->r.currentOrigin);
	e->client->ps.powerups[PW_INVULNERABLE] = 0;
	G_Damage(e, NULL, NULL, NULL, NULL, GIB_DAMAGE(e->health), DAMAGE_NO_PROTECTION, MOD_UNKNOWN);
}

static void vg_FX_PartyFrame(void)
{
	int     i, n = 0, pick[MAX_CLIENTS];
	vec3_t  up;
	trace_t tr;

	if (level.time < s_partyNext)
	{
		return;
	}
	s_partyNext = level.time + 500 + rand() % 500;
	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_FA_Usable(i, qfalse))
		{
			pick[n++] = i;
		}
	}
	if (!n)
	{
		return;
	}
	i = pick[rand() % n];
	/* A firework over somebody's head, below the ceiling if there is
	 * one. */
	VectorCopy(g_entities[i].r.currentOrigin, up);
	up[0] += crandom() * 150;
	up[1] += crandom() * 150;
	up[2] += 260;
	trap_Trace(&tr, g_entities[i].r.currentOrigin, NULL, NULL, up, i, MASK_SOLID);
	VectorCopy(tr.endpos, up);
	up[2] -= 16;
	vg_FX_Boom(&g_entities[i], up);
	vg_FX_Sparks(up);
}

/* The two sounds are made by us (assets-source/funsounds/make.py). */
static const char *const s_voiceFile[] =
{
	"", "sound/vanguard/fun/crybaby.wav", "sound/vanguard/fun/chicken.wav"
};

static void vg_FX_VoiceFrame(gentity_t *e, vg_fx_t *fx)
{
	if (!fx->voice)
	{
		return;
	}
	if (level.time >= fx->voiceEnd)
	{
		fx->voice = 0;
		return;
	}
	if (level.time >= fx->voiceNext && vg_FX_Room(1))
	{
		G_Sound(e, G_SoundIndex(s_voiceFile[fx->voice]));
		/* Both files are about two seconds long. */
		fx->voiceNext = level.time + 2600 + rand() % 1200;
	}
}

#define VG_FX_SHIFT(t) do { if (t) { (t) += level.frameTime; } } while (0)

void vg_FunFx_Frame(void)
{
	int      i;
	/* The switch went off (or the server became a cup server), or the
	 * map is over: everything ends at once. */
	qboolean off = (!vg_FunAdmin_On() || level.intermissiontime) ? qtrue : qfalse;

	if (off || (s_partyEnd && level.time >= s_partyEnd))
	{
		s_partyEnd = 0;
	}
	for (i = 0; i < level.maxclients && i < MAX_CLIENTS; i++)
	{
		gentity_t *e = &g_entities[i];
		vg_fx_t   *fx;

		if (off || !vg_FA_Usable(i, qfalse))
		{
			if (s_fx[i].connectTime || s_fx[i].spawnCount || s_fx[i].glowEnt)
			{
				vg_FX_Clear(i);
			}
			continue;
		}
		fx = vg_FX_Get(i);
		if (level.match_pause != PAUSE_NONE)
		{
			/* level.time goes on during a pause: move the ends along. */
			VG_FX_SHIFT(fx->freezeEnd);
			VG_FX_SHIFT(fx->rollEnd);
			VG_FX_SHIFT(fx->glowEnd);
			VG_FX_SHIFT(fx->poisonEnd);
			VG_FX_SHIFT(fx->poisonNext);
			VG_FX_SHIFT(fx->shakeEnd);
			VG_FX_SHIFT(fx->moonEnd);
			VG_FX_SHIFT(fx->voiceEnd);
			VG_FX_SHIFT(fx->rocketStart);
			continue;
		}
		if (fx->freezeEnd && level.time >= fx->freezeEnd)
		{
			fx->freezeEnd                           = 0;
			e->client->freezed                      = qfalse;
			e->client->ps.powerups[PW_INVULNERABLE] = 0;
		}
		if (fx->rollEnd && level.time >= fx->rollEnd)
		{
			fx->rollEnd                       = 0;
			e->client->ps.delta_angles[ROLL] = 0;
		}
		if (fx->glowEnd && level.time >= fx->glowEnd)
		{
			fx->glowEnd = 0;
		}
		if (fx->moonEnd && level.time >= fx->moonEnd)
		{
			fx->moonEnd = 0;
		}
		vg_FX_GlowFrame(i, fx);
		vg_FX_VoiceFrame(e, fx);
		if (fx->shakeEnd && level.time >= fx->shakeNext)
		{
			/* Only for him: the stock explosion shake at his own spot. */
			gentity_t *te = vg_FX_Room(1) ? G_TempEntity(e->r.currentOrigin, EV_SHAKE) : NULL;

			if (te)
			{
				te->s.onFireStart  = 1024;   /* radius: full strength here */
				te->r.svFlags     |= SVF_SINGLECLIENT;
				te->r.singleClient = i;
			}
			fx->shakeNext = level.time + 250;
			if (level.time >= fx->shakeEnd)
			{
				fx->shakeEnd = 0;
			}
		}
		/* The two that can kill come last: the entry is stale then. */
		if (fx->poisonEnd && level.time >= fx->poisonNext && !fx->freezeEnd)
		{
			fx->poisonNext = level.time + VG_FX_POISON_MS;
			if (level.time >= fx->poisonEnd)
			{
				fx->poisonEnd = 0;
			}
			G_Damage(e, NULL, NULL, NULL, NULL, VG_FX_POISON_DMG, DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_UNKNOWN);
			if (e->health <= 0)
			{
				continue;
			}
		}
		if (fx->rocketStart)
		{
			vg_FX_RocketFrame(i, fx);
		}
	}
	if (level.match_pause != PAUSE_NONE)
	{
		VG_FX_SHIFT(s_partyEnd);
	}
	else if (s_partyEnd)
	{
		vg_FX_PartyFrame();
	}
}

/* A health pack or cabinet ends the admin's poison too. */
void vg_FunFx_Cure(gentity_t *ent)
{
	int slot = (int)(ent - g_entities);

	if (slot >= 0 && slot < MAX_CLIENTS && s_fx[slot].poisonEnd)
	{
		s_fx[slot].poisonEnd = 0;
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^2You have been cured of the poison.")));
	}
}

qboolean vg_FunFx_Poisoned(gentity_t *ent)
{
	int slot = (int)(ent - g_entities);

	return (slot >= 0 && slot < MAX_CLIENTS && s_fx[slot].poisonEnd) ? qtrue : qfalse;
}

/* ------------------------------------------------------------------ */
/* Commands                                                           */
/* ------------------------------------------------------------------ */

/* The command again on ONE player ends the effect: handy in the menu,
 * where there is no second button. With "all" it always switches on. */

void vg_admin_cmdFreeze(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, vg_FX_DefTime(), 600)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	if (!all && vg_FX_Get(t[0])->freezeEnd)
	{
		vg_FX_Get(t[0])->freezeEnd = level.time;
		vg_FX_Done(ctx, t, n, vg_Tr("^3freeze:^7 %s^7 was thawed by %s", nm, ctx->name), "unfreeze");
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_FX_Get(t[i])->freezeEnd    = level.time + secs * 1000;
		/* Also the stock flag: /kill and team changes check it. */
		level.clients[t[i]].freezed = qtrue;
	}
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3freeze:^7 %s^7 froze everybody", ctx->name)
	           : vg_Tr("^3freeze:^7 %s^7 was frozen by %s", nm, ctx->name), "freeze");
}

void vg_admin_cmdUnfreeze(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, done = 0;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		if (vg_FX_Get(t[i])->freezeEnd)
		{
			vg_FX_Get(t[i])->freezeEnd = level.time;
			t[done++]                  = t[i];
		}
	}
	if (!done)
	{
		vg_Admin_Reply(ctx, "^3!%s:^7 nobody there is frozen", ctx->args.argv[0]);
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, done, all ? vg_Tr("^3freeze:^7 %s^7 thawed everybody", ctx->name)
	           : vg_Tr("^3freeze:^7 %s^7 was thawed by %s", nm, ctx->name), "unfreeze");
}

void vg_admin_cmdDisorient(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, vg_FX_DefTime(), 600)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	if (!all && vg_FX_Get(t[0])->rollEnd)
	{
		vg_FX_Get(t[0])->rollEnd = level.time;
		vg_FX_Done(ctx, t, n, vg_Tr("^3orient:^7 %s^7 sees the world the right way up again", nm), "orient");
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_FX_Get(t[i])->rollEnd = level.time + secs * 1000;
	}
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3disorient:^7 %s^7 turned the world upside down", ctx->name)
	           : vg_Tr("^3disorient:^7 %s^7 sees the world upside down, thanks to %s", nm, ctx->name), "disorient");
}

void vg_admin_cmdOrient(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, done = 0;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		if (vg_FX_Get(t[i])->rollEnd)
		{
			vg_FX_Get(t[i])->rollEnd = level.time;
			t[done++]                = t[i];
		}
	}
	if (!done)
	{
		vg_Admin_Reply(ctx, "^3!%s:^7 nobody there is disoriented", ctx->args.argv[0]);
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, done, all ? vg_Tr("^3orient:^7 %s^7 turned the world the right way up again", ctx->name)
	           : vg_Tr("^3orient:^7 %s^7 sees the world the right way up again", nm), "orient");
}

void vg_admin_cmdGib(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		gentity_t *e = &g_entities[t[i]];

		/* G_Damage always spares an invulnerable player (spawn shield,
		 * !freeze), whatever the flags. */
		e->client->ps.powerups[PW_INVULNERABLE] = 0;
		G_Damage(e, NULL, NULL, NULL, NULL, GIB_DAMAGE(e->health), DAMAGE_NO_PROTECTION, MOD_UNKNOWN);
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3gib:^7 %s^7 blew everybody to pieces", ctx->name)
	           : vg_Tr("^3gib:^7 %s^7 was blown to pieces by %s", nm, ctx->name), "gib");
}

void vg_admin_cmdGlow(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, vg_FX_DefTime(), 600)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	if (!all && vg_FX_Get(t[0])->glowEnd)
	{
		vg_FX_Get(t[0])->glowEnd = level.time;
		vg_FX_Done(ctx, t, n, vg_Tr("^3glow:^7 %s^7 stopped glowing", nm), "glow off");
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_FX_Get(t[i])->glowEnd = level.time + secs * 1000;
	}
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3glow:^7 %s^7 made everybody glow", ctx->name)
	           : vg_Tr("^3glow:^7 %s^7 glows in the dark, thanks to %s", nm, ctx->name), "glow");
}

void vg_admin_cmdPoison(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, 10, 60)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_FX_Get(t[i])->poisonEnd  = level.time + secs * 1000;
		vg_FX_Get(t[i])->poisonNext = level.time + VG_FX_POISON_MS;
		trap_SendServerCommand(t[i], va("cp \"%s\"", vg_Tr("^1You have been poisoned by %s^1! ^7Find a health pack.", ctx->name)));
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3poison:^7 %s^7 poisoned everybody", ctx->name)
	           : vg_Tr("^3poison:^7 %s^7 was poisoned by %s", nm, ctx->name), "poison");
}

void vg_admin_cmdShake(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, 5, 60)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_FX_Get(t[i])->shakeEnd  = level.time + secs * 1000;
		vg_FX_Get(t[i])->shakeNext = level.time;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3shake:^7 %s^7 started an earthquake", ctx->name)
	           : vg_Tr("^3shake:^7 %s^7 was shaken by %s", nm, ctx->name), "shake");
}

void vg_admin_cmdRocket(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_fx_t *fx = vg_FX_Get(t[i]);

		if (fx->freezeEnd)
		{
			fx->freezeEnd               = 0;   /* a frozen player cannot fly */
			level.clients[t[i]].freezed = qfalse;
		}
		fx->rocketStart = level.time;
		fx->rocketNext  = level.time;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3rocket:^7 %s^7 sent everybody into space", ctx->name)
	           : vg_Tr("^3rocket:^7 3, 2, 1 ... %s^7 was sent into space by %s", nm, ctx->name), "rocket");
}

void vg_admin_cmdMoon(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, vg_FX_DefTime(), 600)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	if (!all && vg_FX_Get(t[0])->moonEnd)
	{
		vg_FX_Get(t[0])->moonEnd = level.time;
		vg_FX_Done(ctx, t, n, vg_Tr("^3moon:^7 %s^7 is back on earth", nm), "moon off");
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_FX_Get(t[i])->moonEnd = level.time + secs * 1000;
	}
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3moon:^7 %s^7 took everybody to the moon", ctx->name)
	           : vg_Tr("^3moon:^7 %s^7 walks on the moon, thanks to %s", nm, ctx->name), "moon");
}

void vg_admin_cmdParty(vg_admin_ctx_t *ctx)
{
	int secs;

	if (ctx->args.argc > 1 && !Q_stricmp(ctx->args.argv[1], "off"))
	{
		if (!s_partyEnd)
		{
			vg_Admin_Reply(ctx, "^3!party:^7 there is no party");
			return;
		}
		s_partyEnd = 0;
		vg_Admin_Announce("^3party:^7 the party is over");
		vg_Admin_Log(ctx, "ok", -1, "party off");
		return;
	}
	if ((secs = vg_FX_Seconds(ctx, 1, 30, VG_FX_PARTY_MAX)) < 0 || !vg_FA_Ready(ctx, qfalse))
	{
		return;
	}
	s_partyEnd  = level.time + secs * 1000;
	s_partyNext = level.time;
	trap_SendServerCommand(-1, va("cp \"%s\"", vg_Tr("^1P^3A^2R^5T^6Y^7! %s^7 started a party!", ctx->name)));
	vg_Admin_Announce("^3party:^7 %s^7 started a party for %d seconds", ctx->name, secs);
	vg_Admin_Log(ctx, "ok", -1, "party");
}

static void vg_FX_Voice(vg_admin_ctx_t *ctx, int voice)
{
	int      t[MAX_CLIENTS], n, i, secs;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if ((secs = vg_FX_Seconds(ctx, 2, vg_FX_DefTime(), 600)) < 0
	    || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	if (!all && vg_FX_Get(t[0])->voice == voice)
	{
		vg_FX_Get(t[0])->voice = 0;
		vg_FX_Done(ctx, t, n, voice == 1 ? vg_Tr("^3crybaby:^7 %s^7 stopped crying", nm)
		           : vg_Tr("^3chicken:^7 %s^7 is human again", nm), voice == 1 ? "crybaby off" : "chicken off");
		return;
	}
	for (i = 0; i < n; i++)
	{
		vg_fx_t *fx = vg_FX_Get(t[i]);

		fx->voice     = voice;
		fx->voiceEnd  = level.time + secs * 1000;
		/* "all": not everybody in the same frame. */
		fx->voiceNext = level.time + (all ? rand() % 2500 : 0);
	}
	if (voice == 1)
	{
		vg_FX_Done(ctx, t, n, all ? vg_Tr("^3crybaby:^7 %s^7 made everybody cry", ctx->name)
		           : vg_Tr("^3crybaby:^7 %s^7 cries like a baby, thanks to %s", nm, ctx->name), "crybaby");
	}
	else
	{
		vg_FX_Done(ctx, t, n, all ? vg_Tr("^3chicken:^7 %s^7 turned everybody into chickens", ctx->name)
		           : vg_Tr("^3chicken:^7 %s^7 was turned into a chicken by %s", nm, ctx->name), "chicken");
	}
}

void vg_admin_cmdCrybaby(vg_admin_ctx_t *ctx)
{
	vg_FX_Voice(ctx, 1);
}

void vg_admin_cmdChicken(vg_admin_ctx_t *ctx)
{
	vg_FX_Voice(ctx, 2);
}

static void vg_FX_Undisguise(int slot)
{
	gclient_t *cl = &level.clients[slot];

	cl->ps.powerups[PW_OPS_DISGUISED] = 0;
	cl->disguiseClientNum             = -1;
	ClientUserinfoChanged(slot);
}

/* The uniform needs a face: the name the enemies read is that of one of
 * their own players. -1 = the other team is empty. */
static int vg_FX_EnemyOf(int slot)
{
	int i, n = 0, pick[MAX_CLIENTS];

	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED
		    && level.clients[i].sess.sessionTeam == (level.clients[slot].sess.sessionTeam == TEAM_AXIS ? TEAM_ALLIES : TEAM_AXIS))
		{
			pick[n++] = i;
		}
	}
	return n ? pick[rand() % n] : -1;
}

void vg_admin_cmdDisguise(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, done = 0;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FX_NoMode(ctx) || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	if (!all && level.clients[t[0]].ps.powerups[PW_OPS_DISGUISED])
	{
		vg_FX_Undisguise(t[0]);
		vg_FX_Done(ctx, t, n, vg_Tr("^3disguise:^7 %s^7 wears the own uniform again", nm), "disguise off");
		return;
	}
	for (i = 0; i < n; i++)
	{
		gclient_t *cl   = &level.clients[t[i]];
		int       enemy = vg_FX_EnemyOf(t[i]);
		int       cls;

		/* No uniform for a carrier, as in the stock game. */
		if (enemy < 0 || cl->ps.powerups[PW_REDFLAG] || cl->ps.powerups[PW_BLUEFLAG])
		{
			continue;
		}
		cls                               = level.clients[enemy].sess.playerType;
		cl->ps.powerups[PW_OPS_DISGUISED] = 1;
		cl->ps.powerups[PW_OPS_CLASS_1]   = cls & 1;
		cl->ps.powerups[PW_OPS_CLASS_2]   = cls & 2;
		cl->ps.powerups[PW_OPS_CLASS_3]   = cls & 4;
		cl->disguiseClientNum             = enemy;
		G_AddEvent(&g_entities[t[i]], EV_DISGUISE_SOUND, 0);
		ClientUserinfoChanged(t[i]);
		t[done++] = t[i];
	}
	if (!done)
	{
		vg_Admin_Reply(ctx, "^3!disguise:^7 not possible: no enemies here, or the player carries the objective");
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, done, all ? vg_Tr("^3disguise:^7 %s^7 mixed up all uniforms", ctx->name)
	           : vg_Tr("^3disguise:^7 %s^7 wears the enemy's uniform, thanks to %s", nm, ctx->name), "disguise");
}

/* Standing free: only then both places surely fit both players. */
static qboolean vg_FX_CanSwap(int slot)
{
	gclient_t *cl = &level.clients[slot];

	return (vg_FA_Usable(slot, qfalse) && !(cl->ps.pm_flags & PMF_DUCKED)
	        && !(cl->ps.eFlags & (EF_PRONE | EF_MG42_ACTIVE | EF_AAGUN_ACTIVE | EF_MOUNTEDTANK | EF_VG_PLAYDEAD))) ? qtrue : qfalse;
}

void vg_admin_cmdSwitch(vg_admin_ctx_t *ctx)
{
	int    a, b, t[2];
	vec3_t oa, ob, va_, vb;
	char   na[VG_ADMIN_NAME_MAX], nb[VG_ADMIN_NAME_MAX];

	if (ctx->args.argc < 3)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !switch <player> <player>");
		return;
	}
	if (!vg_FX_NoMode(ctx) || !vg_FA_Ready(ctx, qtrue)
	    || (a = vg_Admin_Target(ctx, 1, qtrue)) < 0 || (b = vg_Admin_Target(ctx, 2, qtrue)) < 0)
	{
		return;
	}
	if (a == b || !vg_FX_CanSwap(a) || !vg_FX_CanSwap(b))
	{
		vg_Admin_Reply(ctx, "^3!switch:^7 needs two different players who are alive and standing");
		return;
	}
	VectorCopy(level.clients[a].ps.origin, oa);
	VectorCopy(level.clients[b].ps.origin, ob);
	VectorCopy(level.clients[a].ps.viewangles, va_);
	VectorCopy(level.clients[b].ps.viewangles, vb);
	TeleportPlayer(&g_entities[a], ob, vb);
	TeleportPlayer(&g_entities[b], oa, va_);
	VectorClear(level.clients[a].ps.velocity);
	VectorClear(level.clients[b].ps.velocity);
	vg_Admin_SlotName(a, na, sizeof(na));
	vg_Admin_SlotName(b, nb, sizeof(nb));
	t[0] = a;
	t[1] = b;
	vg_FX_Done(ctx, t, 2, vg_Tr("^3switch:^7 %s^7 and %s^7 swapped places, thanks to %s", na, nb, ctx->name), "switch");
}

void vg_admin_cmdRevive(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, done = 0;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FX_NoMode(ctx) || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qtrue, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		gentity_t *e = &g_entities[t[i]];

		/* Only a wounded body on the ground, exactly the state a medic
		 * can revive: not alive, not blown up, not in limbo. */
		if (e->client->ps.pm_type != PM_DEAD || e->health > 0 || e->health <= GIB_HEALTH || !e->r.contents)
		{
			continue;
		}
		G_ReviveEntityEx(e, e, qtrue);
		t[done++] = t[i];
	}
	if (!done)
	{
		vg_Admin_Reply(ctx, "^3!revive:^7 nobody there is waiting for a medic");
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, done, all ? vg_Tr("^3revive:^7 %s^7 revived everybody", ctx->name)
	           : vg_Tr("^3revive:^7 %s^7 was revived by %s", nm, ctx->name), "revive");
}

#define VG_GIVE_HEALTH 1
#define VG_GIVE_AMMO   2
#define VG_GIVE_CHARGE 4
#define VG_GIVE_HELMET 8

static void vg_FX_Give(vg_admin_ctx_t *ctx, int what, const char *label)
{
	int      t[MAX_CLIENTS], n, i;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FX_NoMode(ctx) || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		gentity_t *e = &g_entities[t[i]];

		if (what & VG_GIVE_HEALTH)
		{
			if (e->health < e->client->ps.stats[STAT_MAX_HEALTH])
			{
				e->health = e->client->ps.stats[STAT_MAX_HEALTH];
			}
			e->client->ps.stats[STAT_HEALTH] = e->health;
			vg_FunFx_Cure(e);
		}
		if (what & VG_GIVE_AMMO)
		{
			AddMagicAmmo(e, 5);
		}
		if (what & VG_GIVE_CHARGE)
		{
			e->client->ps.classWeaponTime = -999999;   /* bar full, as after a spawn */
		}
		if (what & VG_GIVE_HELMET)
		{
			e->client->ps.eFlags &= ~EF_HEADSHOT;
		}
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, n, all ? vg_Tr("^3give:^7 %s^7 gave everybody a present: %s", ctx->name, vg_TrStr(label))
	           : vg_Tr("^3give:^7 %s^7 got a present from %s^7: %s", nm, ctx->name, vg_TrStr(label)), "give");
}

void vg_admin_cmdGive(vg_admin_ctx_t *ctx)
{
	static const struct
	{
		const char *word;
		int        what;
		const char *label;
	} items[] =
	{
		{ "health", VG_GIVE_HEALTH, VG_N_("full health") },
		{ "ammo",   VG_GIVE_AMMO,   VG_N_("ammo") },
		{ "charge", VG_GIVE_CHARGE, VG_N_("a full charge bar") },
		{ "helmet", VG_GIVE_HELMET, VG_N_("a helmet") },
		{ "all",    VG_GIVE_HEALTH | VG_GIVE_AMMO | VG_GIVE_CHARGE | VG_GIVE_HELMET, VG_N_("the full equipment") }
	};
	int i;

	for (i = 0; ctx->args.argc > 2 && i < (int)ARRAY_LEN(items); i++)
	{
		if (!Q_stricmp(ctx->args.argv[2], items[i].word))
		{
			vg_FX_Give(ctx, items[i].what, items[i].label);
			return;
		}
	}
	vg_Admin_Reply(ctx, "^3usage:^7 !give <player|all> <health|ammo|charge|helmet|all>");
}

void vg_admin_cmdMedpack(vg_admin_ctx_t *ctx)
{
	vg_FX_Give(ctx, VG_GIVE_HEALTH, VG_N_("full health"));
}

void vg_admin_cmdAmmopack(vg_admin_ctx_t *ctx)
{
	vg_FX_Give(ctx, VG_GIVE_AMMO, VG_N_("ammo"));
}

void vg_admin_cmdDw(vg_admin_ctx_t *ctx)
{
	int      t[MAX_CLIENTS], n, i, done = 0;
	qboolean all;
	char     nm[VG_ADMIN_NAME_MAX];

	if (!vg_FX_NoMode(ctx) || !vg_FA_Ready(ctx, qtrue) || !(n = vg_FA_Targets(ctx, qfalse, t, &all)))
	{
		return;
	}
	for (i = 0; i < n; i++)
	{
		gentity_t *e  = &g_entities[t[i]];
		gclient_t *cl = e->client;
		weapon_t  cur = (weapon_t)cl->ps.weapon;
		weapon_t  w   = G_GetPrimaryWeaponForClient(cl);   /* what a dying player drops */

		if (!IS_CARRY_WEAPON(w) || !vg_FX_Room(1)
		    || (cl->ps.eFlags & (EF_MG42_ACTIVE | EF_AAGUN_ACTIVE | EF_MOUNTEDTANK))
		    || (IS_VALID_WEAPON(cur) && (GetWeaponTableData(cur)->type & WEAPON_TYPE_SET)))
		{
			continue;
		}
		G_DropWeapon(e, w);
		/* Scope or rifle grenade in hand: it went with the weapon. */
		if (IS_VALID_WEAPON(cur) && !COM_BitCheck(cl->ps.weapons, cur))
		{
			cl->ps.weapon = 0;
		}
		cl->dropWeaponTime = level.time;
		t[done++]          = t[i];
	}
	if (!done)
	{
		vg_Admin_Reply(ctx, "^3!dw:^7 no weapon there that can be dropped");
		return;
	}
	vg_Admin_SlotName(t[0], nm, sizeof(nm));
	vg_FX_Done(ctx, t, done, all ? vg_Tr("^3dw:^7 %s^7 made everybody drop the weapon", ctx->name)
	           : vg_Tr("^3dw:^7 %s^7 lost the weapon to %s", nm, ctx->name), "dw");
}
