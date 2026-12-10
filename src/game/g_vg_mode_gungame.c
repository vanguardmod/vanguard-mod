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
 * g_vg_mode_gungame.c — the game mode Gun Game (vg_mode gungame),
 * qagame side. Owner decision 2026-12-07: "Fun-modes as plugins — Gun
 * Game, LMS, Zombie, Trickjump, ...". The second mode of the framework
 * (g_vg_mode.c) after Hide 'n Seek.
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Gun Game")
 * ------------------------------------------------------------------
 * Every player walks a weapon ladder (vg_mode_gungame_ladder). He holds
 * only the weapon of his step plus the knife; each enemy kill with that
 * weapon counts, after _killsperstep kills he gets the next weapon at
 * once. The first to finish the last step (the knife by default) wins
 * the round; his team gets the round win (_teamwin). A knife kill
 * steals a step, a suicide or teamkill costs one. Teams stay as in
 * normal ET, so Omni-bots and the stock team logic keep working.
 *
 * What lives where
 * ----------------
 * bg_vg_gungame.c   the decisions: weapon words, ladder parsing, what a
 *                   kill does, the leader, the round phases, the "vgg"
 *                   configstring (unit-tested, also used by cgame).
 * this file         the glue: settings cache, loadouts (weapon_t),
 *                   the weapon lock, respawns, spawn protection, the
 *                   framework hooks, messages and games.log lines.
 * cg_vg_gungame.c   the HUD line (step, weapon, leader).
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_gg.r.phase) while the round machine is OFF, so the
 * framework can call it for every registered mode.
 *
 * Clean-room: our own rules and code; no other mod's Gun Game was
 * looked at.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "bg_vg_gungame.h"
#include "bg_vg_i18n.h"   /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#ifdef FEATURE_OMNIBOT
#include "g_etbot_interface.h"   /* Bot_Event_*: bots learn their new step weapon */
#endif

/* g_client.c: not in g_local.h upstream (g_vg_funmods.c declares it the
 * same way). Gives a weapon with ammo and tells Omni-bot. */
void AddWeaponToPlayer(gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent);

/* How often the settings and the ladder are re-read (ms of level time).
 * vg_Fun_GetInt is a registry walk plus a map-settings lookup and the
 * hooks run per client per frame; the same cache the other modes use. */
#define VG_GG_READ_MS 250

/* Per-player state, indexed by client slot, cleared when the slot is
 * freed (vg_GG_ClientDisconnect) and at every map start. */
typedef struct
{
	vg_gg_pl_t p;          /* step and kills on it                                 */
	int        deadSince;  /* level time of the last death, 0 = alive / never      */
	int        givenW;     /* weapon_t handed out for the current step this life   */
	int        protect;    /* 1: spawn protection still to be applied (next think) */
	int        emptySince; /* level time the step weapon ran dry, 0 = has ammo     */
} vg_gg_client_t;

static struct
{
	vg_gg_round_t  r;
	vg_gg_client_t cl[MAX_CLIENTS];
	int            set[VG_GG_NUM_SETTINGS];
	int            lastRead;
	vg_gg_ladder_t ladder;
	char           ladderSrc[MAX_CVAR_VALUE_STRING]; /* raw cvar text the ladder was parsed from */
	int            finisher;     /* slot that finished the ladder this frame, -1 */
	int            roundStart;   /* level time the race began                     */
	int            wins[3];      /* round wins per team (1 Axis, 2 Allies)        */
	int            mapWinner;    /* slot of the last round's winner, -1           */
	int            steals;       /* map totals for the VG_Mode stats line         */
	int            demotions;
	int            leader;       /* slot, -1                                      */
	char           cs[160];      /* packed "vgg"                                  */
} s_gg;

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Re-read the ladder cvar; parse it again only when the text
 *        changed, and warn once per change about unknown words, so a
 *        typo shows up in the server console and games.log without
 *        flooding them every 250 ms.
 */
static void vg_GG_ReadLadder(void)
{
	char           raw[MAX_CVAR_VALUE_STRING], bad[128], words[512];
	vg_gg_ladder_t l;
	int            unknown, overflow, slot;

	vg_Fun_GetString(VG_GG_CVAR_LADDER, VG_GG_DEF_LADDER, raw, sizeof(raw));
	if (s_gg.ladder.n > 0 && !strcmp(raw, s_gg.ladderSrc))
	{
		return;
	}
	Q_strncpyz(s_gg.ladderSrc, raw, sizeof(s_gg.ladderSrc));
	unknown = vg_GG_ParseLadder(raw, &l, bad, sizeof(bad), &overflow);
	if (unknown)
	{
		G_LogPrintf("VG_GunGame: ladder unknown weapon(s) \"%s\" ignored (see docs/GAME_MODES.md for the names)\n", bad);
	}
	if (overflow)
	{
		G_LogPrintf("VG_GunGame: ladder longer than %d steps, the rest is ignored\n", VG_GG_MAX_STEPS);
	}
	if (l.n < 1)
	{
		/* Nothing usable: an empty ladder cannot be played. The default
		 * is better than switching the mode off behind the admin's back. */
		G_LogPrintf("VG_GunGame: ladder \"%s\" has no known weapon, using the default ladder\n", raw);
		vg_GG_ParseLadder(VG_GG_DEF_LADDER, &l, NULL, 0, NULL);
	}
	s_gg.ladder = l;
	vg_GG_LadderWords(&s_gg.ladder, words, sizeof(words));
	G_LogPrintf("VG_GunGame: ladder steps=%d ladder=%s\n", s_gg.ladder.n, words);

	/* A shorter ladder mid-round: nobody may stand beyond its end. The
	 * weapon lock (vg_GG_Upkeep) hands out the new step weapon. */
	for (slot = 0; slot < MAX_CLIENTS; slot++)
	{
		if (s_gg.cl[slot].p.step >= s_gg.ladder.n)
		{
			s_gg.cl[slot].p.step  = s_gg.ladder.n - 1;
			s_gg.cl[slot].p.kills = 0;
		}
	}
}

static int vg_GG_Get(int i)
{
	if (!s_gg.lastRead || level.time - s_gg.lastRead >= VG_GG_READ_MS || level.time < s_gg.lastRead)
	{
		int k;

		for (k = 0; k < VG_GG_NUM_SETTINGS; k++)
		{
			const vg_gg_setting_def_t *d = vg_GG_Setting(k);

			s_gg.set[k] = vg_GG_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		vg_GG_ReadLadder();
		s_gg.lastRead = level.time ? level.time : 1;
	}
	return s_gg.set[i];
}

/** The rule switches for vg_GG_Kill from the cached settings. */
static vg_gg_rules_t vg_GG_Rules(void)
{
	vg_gg_rules_t r;

	r.killsPerStep  = vg_GG_Get(VG_GG_KILLSPERSTEP);
	r.knifeSteal    = vg_GG_Get(VG_GG_KNIFESTEAL);
	r.suicideDemote = vg_GG_Get(VG_GG_SUICIDEDEMOTE);
	return r;
}

static void vg_GG_RegisterCvars(void)
{
	int i;

	/* Every number from the one table in bg_vg_gungame.c (names,
	 * defaults and clamps cannot drift apart). Through the fun registry:
	 * archived, shown by vg_status, cup servers read the cup default and
	 * a map's .vgfun can set them (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_GG_NUM_SETTINGS; i++)
	{
		const vg_gg_setting_def_t *d = vg_GG_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_GG_CVAR_LADDER, VG_GG_DEF_LADDER, CVAR_ARCHIVE);
}

static void vg_GG_Init(void)
{
	int i;

	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts a fresh race, no step or round win survives. */
	Com_Memset(&s_gg, 0, sizeof(s_gg));
	vg_GG_Reset(&s_gg.r);
	s_gg.finisher  = -1;
	s_gg.mapWinner = -1;
	s_gg.leader    = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_gg.cl[i].givenW = WP_NONE;
	}
}

/* ------------------------------------------------------------------ */
/* Small helpers                                                      */
/* ------------------------------------------------------------------ */

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_GG_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return 1;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? 2 : 0;
}

static int vg_GG_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

/** Should Gun Game run rounds now? */
static int vg_GG_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_GG_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* LMS has its own rounds without respawns: refused by the
	        * framework flag too, this is the belt to those braces. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

/**
 * @brief weapon_t of an exact abstract id. The one place that knows the
 *        engine's weapon numbers, like vg_FM_WarWeaponAxis for the
 *        weapon wars.
 */
static weapon_t vg_GG_WeaponT(int exact)
{
	switch (exact)
	{
	case VG_GGW_KNIFE:          return WP_KNIFE;   /* the caller uses the class knife (Ka-Bar for Allies) */
	case VG_GGW_LUGER:          return WP_LUGER;
	case VG_GGW_COLT:           return WP_COLT;
	case VG_GGW_AKIMBO_LUGER:   return WP_AKIMBO_LUGER;
	case VG_GGW_AKIMBO_COLT:    return WP_AKIMBO_COLT;
	case VG_GGW_MP40:           return WP_MP40;
	case VG_GGW_THOMPSON:       return WP_THOMPSON;
	case VG_GGW_STEN:           return WP_STEN;
	case VG_GGW_MP34:           return WP_MP34;
	case VG_GGW_FG42:           return WP_FG42;
	case VG_GGW_KAR98:          return WP_KAR98;
	case VG_GGW_CARBINE:        return WP_CARBINE;
	case VG_GGW_K43:            return WP_K43;
	case VG_GGW_GARAND:         return WP_GARAND;
	case VG_GGW_MG42:           return WP_MOBILE_MG42;
	case VG_GGW_BROWNING:       return WP_MOBILE_BROWNING;
	case VG_GGW_PANZERFAUST:    return WP_PANZERFAUST;
	case VG_GGW_BAZOOKA:        return WP_BAZOOKA;
	case VG_GGW_FLAMER:         return WP_FLAMETHROWER;
	case VG_GGW_GPG40:          return WP_GPG40;
	case VG_GGW_M7:             return WP_M7;
	case VG_GGW_GRENADE_AXIS:   return WP_GRENADE_LAUNCHER;
	case VG_GGW_GRENADE_ALLIES: return WP_GRENADE_PINEAPPLE;
	default:                    return WP_NONE;
	}
}

/** Abstract id of a slot's current step (team words not yet resolved). */
static int vg_GG_StepId(int slot)
{
	int st;

	(void)vg_GG_Get(VG_GG_KILLSPERSTEP);   /* make sure the ladder is read */
	st = s_gg.cl[slot].p.step;
	if (st < 0 || st >= s_gg.ladder.n)
	{
		st = s_gg.ladder.n > 0 ? s_gg.ladder.n - 1 : 0;
	}
	return s_gg.ladder.n > 0 ? s_gg.ladder.w[st] : VG_GGW_KNIFE;
}

/** The weapon_t a player holds on his step (the class knife for the knife step). */
static weapon_t vg_GG_StepWeapon(gentity_t *ent)
{
	int team = vg_GG_Team(ent);
	int id   = vg_GG_Resolve(vg_GG_StepId((int)(ent - g_entities)), team);

	if (id == VG_GGW_KNIFE)
	{
		return team == 2 ? WP_KNIFE_KABAR : WP_KNIFE;
	}
	return vg_GG_WeaponT(id);
}

/** Is w the knife of either team? */
static int vg_GG_IsKnifeW(weapon_t w)
{
	return w == WP_KNIFE || w == WP_KNIFE_KABAR;
}

/**
 * @brief Does a means of death belong to the step weapon? Compares the
 *        weapon shown for the MOD (modTable weaponIcon, the same test
 *        the weapon-war damage scale uses) with the step weapon, its
 *        alternative (scope, set MG) and the weapon whose alternative
 *        it is (rifle grenade on its rifle). Kills with a mounted MG, a
 *        tank, map artillery or a shove show another icon: no count.
 */
static int vg_GG_ModIsStep(int mod, weapon_t w)
{
	weapon_t icon;

	if (!IS_VALID_MOD(mod) || w == WP_NONE)
	{
		return 0;
	}
	if (vg_GG_IsKnifeW(w))
	{
		return mod == MOD_KNIFE || mod == MOD_KNIFE_KABAR || mod == MOD_BACKSTAB;
	}
	icon = GetMODTableData(mod)->weaponIcon;
	return icon == w || icon == GetWeaponTableData(w)->weapAlts
	       || (icon != WP_NONE && GetWeaponTableData(icon)->weapAlts == w);
}

/** Knife kill of any kind (stab, backstab, thrown knife)? */
static int vg_GG_ModIsKnife(int mod)
{
	weapon_t icon;

	if (mod == MOD_BACKSTAB || mod == MOD_KNIFE || mod == MOD_KNIFE_KABAR)
	{
		return 1;
	}
	if (!IS_VALID_MOD(mod))
	{
		return 0;
	}
	icon = GetMODTableData(mod)->weaponIcon;
	return vg_GG_IsKnifeW(icon);
}

/* ------------------------------------------------------------------ */
/* Loadout and weapon lock                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Ammo for a step weapon. _refill 1: a full load (the clip plus
 *        the weapon's full reserve); 0: what the class that normally
 *        carries the weapon starts with (grenades: the soldier's four,
 *        the biggest entry wins, like the weapon wars).
 */
static void vg_GG_Ammo(weapon_t w, team_t team, int *ammo, int *clip)
{
	int pc, i, best = -1;

	*clip = GetWeaponTableData(w)->maxClip;
	*ammo = 2 * GetWeaponTableData(w)->maxClip;
	for (pc = 0; pc < NUM_PLAYER_CLASSES; pc++)
	{
		bg_playerclass_t *ci = GetPlayerClassesData(team, pc);
		bg_weaponclass_t *cand[3 * MAX_WEAPS_PER_CLASS + 1];
		int              n = 0;

		for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
		{
			cand[n++] = &ci->classPrimaryWeapons[i];
			cand[n++] = &ci->classSecondaryWeapons[i];
			cand[n++] = &ci->classMiscWeapons[i];
		}
		cand[n++] = &ci->classGrenadeWeapon;
		for (i = 0; i < n; i++)
		{
			if (cand[i]->weapon == w && cand[i]->startingAmmo + cand[i]->startingClip > best)
			{
				best  = cand[i]->startingAmmo + cand[i]->startingClip;
				*ammo = cand[i]->startingAmmo;
				*clip = cand[i]->startingClip;
			}
		}
	}
	if (vg_GG_Get(VG_GG_REFILL))
	{
		if (GetWeaponTableData(w)->useClip)
		{
			*clip = GetWeaponTableData(w)->maxClip;
			*ammo = GetWeaponTableData(w)->maxAmmo;
		}
		else if (*ammo + *clip < GetWeaponTableData(w)->maxAmmo)
		{
			/* Grenades, panzer, rifle grenades: one counter. Put the
			 * difference where the class entry keeps its ammo. */
			if (*clip > 0)
			{
				*clip = GetWeaponTableData(w)->maxAmmo - *ammo;
			}
			else
			{
				*ammo = GetWeaponTableData(w)->maxAmmo;
			}
		}
	}
}

/** Take one weapon bit away again and tell Omni-bot. */
static void vg_GG_Take(gclient_t *client, weapon_t w)
{
	if (w == WP_NONE || !COM_BitCheck(client->ps.weapons, w))
	{
		return;
	}
	COM_BitClear(client->ps.weapons, w);
#ifdef FEATURE_OMNIBOT
	Bot_Event_RemoveWeapon(client->ps.clientNum, Bot_WeaponGameToBot(w));
#endif
}

/**
 * @brief Give the step weapon (and the class tools with _classtools 1).
 *        The caller has given the class knife already.
 *
 * Special cases, the same as the weapon wars (g_vg_funmods.c):
 *   - rifle grenades only work on their rifle: the rifle comes without
 *     bullets, the launcher is in hand;
 *   - the engineer rifles (Kar98, M1 Garand) come WITHOUT their rifle
 *     grenade alternative, which AddWeaponToPlayer adds on its own:
 *     "kar98" on the ladder means the rifle, "riflenade" is its own step;
 *   - scopes (K43, Garand, FG42) and the set MG stay: same weapon.
 */
static void vg_GG_GiveStep(gentity_t *ent, qboolean setCurrent)
{
	gclient_t        *client = ent->client;
	team_t           team    = client->sess.sessionTeam;
	weapon_t         w       = vg_GG_StepWeapon(ent);
	int              slot    = (int)(ent - g_entities);
	int              ammo, clip, i;
	bg_playerclass_t *classInfo;

	s_gg.cl[slot].givenW     = w;
	s_gg.cl[slot].emptySince = 0;
	if (w == WP_NONE)
	{
		return;
	}
	if (vg_GG_IsKnifeW(w))
	{
		/* The knife step: the class knife is the whole loadout. */
		if (setCurrent && COM_BitCheck(client->ps.weapons, w))
		{
			client->ps.weapon = w;
		}
	}
	else
	{
		vg_GG_Ammo(w, team, &ammo, &clip);
		if (GetWeaponTableData(w)->type & WEAPON_TYPE_RIFLENADE)
		{
			weapon_t base = GetWeaponTableData(w)->weapAlts;

			if (base != WP_NONE)
			{
				AddWeaponToPlayer(client, base, 0, 0, qfalse);
			}
			AddWeaponToPlayer(client, w, ammo, clip, setCurrent);
		}
		else
		{
			AddWeaponToPlayer(client, w, ammo, clip, setCurrent);
			if (GetWeaponTableData(w)->weapAlts
			    && (GetWeaponTableData(GetWeaponTableData(w)->weapAlts)->type & WEAPON_TYPE_RIFLENADE))
			{
				vg_GG_Take(client, GetWeaponTableData(w)->weapAlts);
			}
		}
	}

	if (!vg_GG_Get(VG_GG_CLASSTOOLS))
	{
		return;
	}
	/* _classtools 1: the class items with the stock skill gating, so
	 * medics revive, engineers build, field ops call airstrikes. */
	classInfo = BG_GetPlayerClassInfo(team, client->sess.playerType);
	for (i = 0; i < MAX_WEAPS_PER_CLASS && classInfo->classMiscWeapons[i].weapon; i++)
	{
		bg_weaponclass_t *wc = &classInfo->classMiscWeapons[i];

		if (wc->weapon == w)
		{
			continue;
		}
		if (BG_IsSkillAvailable(client->sess.skill, wc->skill, wc->minSkillLevel)
		    && client->sess.skill[wc->skill] >= wc->minSkillLevel)
		{
			AddWeaponToPlayer(client, wc->weapon, wc->startingAmmo, wc->startingClip, qfalse);
		}
	}
}

/**
 * @brief A living player changed step (kill, steal, demotion, ladder
 *        change): swap his loadout now, without a respawn. Everything
 *        goes (bits, ammo, heat), then the class knife and the new step
 *        weapon. EV_WEAPONSWITCHED makes cgame drop its old selection
 *        (the weapon it would ask for is gone) and pick the new one,
 *        the same event the stock code sends when a weapon is removed.
 */
static void vg_GG_Reequip(gentity_t *ent)
{
	gclient_t        *client = ent->client;
	bg_playerclass_t *classInfo;
	weapon_t         knife;

	if (!vg_GG_Alive(ent) || !vg_GG_Team(ent))
	{
		return;
	}
	Com_Memset(client->ps.weapons, 0, sizeof(client->ps.weapons));
	Com_Memset(client->ps.ammo, 0, sizeof(client->ps.ammo));
	Com_Memset(client->ps.ammoclip, 0, sizeof(client->ps.ammoclip));
	Com_Memset(client->pmext.weapHeat, 0, sizeof(client->pmext.weapHeat));
#ifdef FEATURE_OMNIBOT
	Bot_Event_ResetWeapons(client->ps.clientNum);
#endif
	classInfo = BG_GetPlayerClassInfo(client->sess.sessionTeam, client->sess.playerType);
	knife     = classInfo->classKnifeWeapon.weapon;
	AddWeaponToPlayer(client, knife, classInfo->classKnifeWeapon.startingAmmo, classInfo->classKnifeWeapon.startingClip, qtrue);
	vg_GG_GiveStep(ent, qtrue);
	client->ps.weaponstate = WEAPON_READY;
	client->ps.weaponTime  = 0;
	G_AddEvent(ent, EV_WEAPONSWITCHED, 0);
}

/**
 * @brief Bot usercmd weapon on a Gun Game step: the mode's botWeapon
 *        hook (since v0.22.0 called through the framework,
 *        vg_Mode_BotCmdWeapon, for every bot input frame). See
 *        vg_Mode_BotWeapon in bg_vg_mode.c for why: Omni-bot's idle
 *        fallback is the knife whenever the step weapon has no default
 *        desirability in its scripts (flamethrower, grenades, mortar),
 *        so bots ran around with the knife while the HUD said
 *        "Flamethrower". Outside a running Gun Game, for the dead,
 *        spectators and a step weapon without ammo or fuel the request
 *        stays as it is. The knife-fight memory moved into the
 *        framework with the rule (One in the Chamber shares it).
 * @param[in] ent         the bot
 * @param[in] wanted      weapon number of the request (already mapped
 *                        to the team's variant, e.g. WP_KNIFE_KABAR)
 * @param[in] knifeFight  1 while the bot fights with the knife
 * @return the weapon number to put into the usercmd
 */
static int vg_GG_BotCmdWeapon(gentity_t *ent, int wanted, int knifeFight)
{
	gclient_t *client;
	weapon_t  w;
	int       ready;

	if (s_gg.r.phase == VG_GG_PH_OFF || !ent || !ent->client || !vg_GG_Team(ent) || !vg_GG_Alive(ent))
	{
		return wanted;
	}
	client = ent->client;
	w      = vg_GG_StepWeapon(ent);
	if (w <= WP_NONE || w >= WP_NUM_WEAPONS)
	{
		return wanted;
	}
	/* The flamethrower keeps its fuel in the reserve (ps.ammo) until the
	 * first auto-reload moves it into ammoclip, so count both, like
	 * vg_GG_Regen does. */
	ready = COM_BitCheck(client->ps.weapons, w)
	        && client->ps.ammo[GetWeaponTableData(w)->ammoIndex] + client->ps.ammoclip[GetWeaponTableData(w)->clipIndex] > 0;
	return vg_GG_BotWeapon(wanted, vg_GG_IsKnifeW((weapon_t)wanted), (int)w, vg_GG_IsKnifeW(w), ready, knifeFight);
}

/** Weapons a Gun Game player may hold besides his step weapon. */
static int vg_GG_ToolAllowed(weapon_t w)
{
	switch (w)
	{
	case WP_PLIERS:
	case WP_DYNAMITE:
	case WP_MEDIC_SYRINGE:
	case WP_MEDIC_ADRENALINE:
	case WP_MEDKIT:
	case WP_AMMO:
	case WP_SMOKE_MARKER:
	case WP_BINOCULARS:
	case WP_LANDMINE:
	case WP_SATCHEL:
	case WP_SATCHEL_DET:
	case WP_SMOKE_BOMB:
		return 1;
	default:
		return 0;
	}
}

/**
 * @brief The weapon lock, once per frame per living player: anything
 *        that is neither the knife nor the step weapon (with its
 *        alternative and, for rifle grenades, the rifle) nor, with
 *        _classtools 1, a class tool goes away again. Every other fun
 *        feature that hands out weapons (pick-any, trip mines, dropped
 *        packs, Lua) is covered without hooking each of them; pickups
 *        are blocked earlier by canPickupWeapon.
 */
static void vg_GG_Lock(gentity_t *ent, weapon_t stepW)
{
	gclient_t *client = ent->client;
	int       tools   = vg_GG_Get(VG_GG_CLASSTOOLS);
	int       w, held = 0;
	weapon_t  alt     = stepW != WP_NONE ? GetWeaponTableData(stepW)->weapAlts : WP_NONE;

	/* The alternative of the step weapon is the same gun (scope, set
	 * MG), except an engineer rifle's rifle grenade: "kar98" is the
	 * rifle only, "riflenade" its own step. */
	if (alt != WP_NONE && (GetWeaponTableData(alt)->type & WEAPON_TYPE_RIFLENADE))
	{
		alt = WP_NONE;
	}

	for (w = WP_KNIFE; w < WP_NUM_WEAPONS; w++)
	{
		if (!COM_BitCheck(client->ps.weapons, w))
		{
			continue;
		}
		if (vg_GG_IsKnifeW((weapon_t)w) || w == stepW || (alt != WP_NONE && w == alt)
		    || (stepW != WP_NONE && GetWeaponTableData(w)->weapAlts == stepW)
		    || (tools && vg_GG_ToolAllowed((weapon_t)w)))
		{
			continue;
		}
		vg_GG_Take(client, (weapon_t)w);
		if (client->ps.weapon == w)
		{
			held = 1;
		}
	}
	if (held)
	{
		client->ps.weapon = COM_BitCheck(client->ps.weapons, stepW) ? stepW : WP_NONE;
		G_AddEvent(ent, EV_WEAPONSWITCHED, 0);
	}
}

/**
 * @brief _ammoregen: an empty step weapon (all grenades thrown, the
 *        last rocket fired) is refilled after N seconds, so a player is
 *        never stuck with the knife on a step he can only leave by
 *        dying. Only the step weapon; tools keep the stock rules.
 *
 * "Empty" includes "gone": pmove takes the grenade bit away with the
 * last grenade (bg_pmove.c, "If this was the last one, remove the
 * weapon"), and /vg_drop can throw the step weapon away. The refill
 * goes through AddWeaponToPlayer, which sets the bit again and tells
 * Omni-bot; a player left with only the knife in hand gets the weapon
 * back in hand (EV_WEAPONSWITCHED makes cgame follow).
 */
static void vg_GG_Regen(gentity_t *ent, weapon_t w)
{
	gclient_t *client = ent->client;
	int       slot    = (int)(ent - g_entities);
	int       secs    = vg_GG_Get(VG_GG_AMMOREGEN);
	int       ammo, clip, have;

	if (w == WP_NONE || vg_GG_IsKnifeW(w))
	{
		s_gg.cl[slot].emptySince = 0;
		return;
	}
	have = COM_BitCheck(client->ps.weapons, w)
	       && client->ps.ammo[GetWeaponTableData(w)->ammoIndex] + client->ps.ammoclip[GetWeaponTableData(w)->clipIndex] > 0;
	if (have)
	{
		s_gg.cl[slot].emptySince = 0;
		return;
	}
	if (!s_gg.cl[slot].emptySince)
	{
		s_gg.cl[slot].emptySince = level.time;
#ifdef FEATURE_OMNIBOT
		/* pmove dropped the last grenade's bit without telling Omni-bot
		 * (the stock game never needs to: a soldier has other guns).
		 * A bot that still "has" the grenade keeps trying to throw it;
		 * told it is gone, it fights with the knife until the refill. */
		if (!COM_BitCheck(client->ps.weapons, w))
		{
			Bot_Event_RemoveWeapon(client->ps.clientNum, Bot_WeaponGameToBot(w));
		}
#endif
		return;
	}
	/* _ammoregen 0: never refilled (the bot notice above still ran). */
	if (!secs || level.time - s_gg.cl[slot].emptySince < secs * 1000)
	{
		return;
	}
	vg_GG_Ammo(w, client->sess.sessionTeam, &ammo, &clip);
	/* AddWeaponToPlayer adds to the reserve: start from zero so the
	 * refill is exactly one load. */
	client->ps.ammo[GetWeaponTableData(w)->ammoIndex]     = 0;
	client->ps.ammoclip[GetWeaponTableData(w)->clipIndex] = 0;
	if (GetWeaponTableData(w)->type & WEAPON_TYPE_RIFLENADE)
	{
		/* The launcher needs its rifle (kept, without bullets). */
		if (GetWeaponTableData(w)->weapAlts && !COM_BitCheck(client->ps.weapons, GetWeaponTableData(w)->weapAlts))
		{
			AddWeaponToPlayer(client, GetWeaponTableData(w)->weapAlts, 0, 0, qfalse);
		}
		AddWeaponToPlayer(client, w, ammo, clip, qfalse);
	}
	else
	{
		AddWeaponToPlayer(client, w, ammo, clip, qfalse);
		/* AddWeaponToPlayer adds the rifle grenade of an engineer rifle
		 * again: the lock takes it away next frame, do it now. */
		if (GetWeaponTableData(w)->weapAlts
		    && (GetWeaponTableData(GetWeaponTableData(w)->weapAlts)->type & WEAPON_TYPE_RIFLENADE))
		{
			vg_GG_Take(client, GetWeaponTableData(w)->weapAlts);
		}
	}
	if (vg_GG_IsKnifeW((weapon_t)client->ps.weapon) || client->ps.weapon == WP_NONE)
	{
		client->ps.weapon = w;
		G_AddEvent(ent, EV_WEAPONSWITCHED, 0);
	}
	s_gg.cl[slot].emptySince = 0;
}

/**
 * @brief _freecharge: the panzer and the rifle grenades fire only with
 *        a full class charge bar (a soldier's bar takes ~20 s), which
 *        would turn their steps into a waiting game. Keep the bar full
 *        while such a weapon is the step weapon. Server side: the
 *        client predicts the bar for a moment and is corrected by the
 *        next snapshot.
 */
static void vg_GG_Charge(gentity_t *ent, weapon_t w)
{
	if (!vg_GG_Get(VG_GG_FREECHARGE) || w == WP_NONE || !(GetWeaponTableData(w)->attributes & WEAPON_ATTRIBUT_CHARGE_TIME))
	{
		return;
	}
	if (level.time - ent->client->ps.classWeaponTime < 60000)
	{
		ent->client->ps.classWeaponTime = level.time - 60000;
	}
}

/* ------------------------------------------------------------------ */
/* Messages                                                           */
/* ------------------------------------------------------------------ */

static const char *vg_GG_TeamWord(int team)
{
	return team == 1 ? "axis" : (team == 2 ? "allies" : "none");
}

/** The step weapon's display name for a player, as a translatable segment. */
static const char *vg_GG_StepName(int slot)
{
	int team = vg_GG_Team(&g_entities[slot]);

	return vg_TrStr(vg_GG_WeaponDisplay(vg_GG_Resolve(vg_GG_StepId(slot), team)));
}

/** One "step" log line per step change (the stats shipper can rebuild the race). */
static void vg_GG_LogStep(int slot, int from, const char *why)
{
	G_LogPrintf("VG_GunGame: round=%d step client=%d from=%d to=%d weapon=%s why=%s\n", s_gg.r.round, slot,
	            from + 1, s_gg.cl[slot].p.step + 1, vg_GG_WeaponWord(vg_GG_StepId(slot)), why);
}

/** The player moved up: his message, the last-step call-out, the new weapon. */
static void vg_GG_SteppedUp(int slot, int from, int flags, const char *why)
{
	gentity_t *ent = &g_entities[slot];
	int       n    = s_gg.ladder.n;

	vg_GG_LogStep(slot, from, why);
	trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 step %d of %d: ^2%s", s_gg.cl[slot].p.step + 1, n, vg_GG_StepName(slot))));
	if (flags & VG_GG_F_LAST)
	{
		G_LogPrintf("VG_GunGame: round=%d laststep client=%d\n", s_gg.r.round, slot);
		/* Everybody should know who is about to win: a centre print for
		 * all, the classic "last level" moment of the game. */
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("%s^7 is on the ^1LAST STEP^7: %s!", ent->client->pers.netname, vg_GG_StepName(slot))));
	}
	vg_GG_Reequip(ent);
}

/* ------------------------------------------------------------------ */
/* Round events                                                       */
/* ------------------------------------------------------------------ */

/** Everybody back to step 1 and a fresh spawn (the countdown begins). */
static void vg_GG_OnPrep(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		s_gg.cl[i].p.step     = 0;
		s_gg.cl[i].p.kills    = 0;
		s_gg.cl[i].deadSince  = 0;
		s_gg.cl[i].emptySince = 0;
		if (!vg_GG_Team(e))
		{
			continue;
		}
		if (vg_GG_Alive(e))
		{
			/* The stock respawn path without a death (like Hide 'n Seek's
			 * round start): new spawn point, step-1 loadout. */
			ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
		}
		else if (!(e->client->ps.pm_flags & PMF_LIMBO))
		{
			/* Wounded: to limbo; the spawn rule lets him in next frame. */
			limbo(e, qfalse);
		}
	}
	s_gg.finisher = -1;
	trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 round %d starts in %d seconds, %d steps to the win", s_gg.r.round + 1,
	                                                    vg_GG_Get(VG_GG_PREPTIME), s_gg.ladder.n)));
}

static void vg_GG_OnRoundStart(int players)
{
	s_gg.roundStart = level.time;
	G_LogPrintf("VG_GunGame: round=%d start players=%d steps=%d\n", s_gg.r.round, players, s_gg.ladder.n);
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3GUN GAME^7: go! First through %d weapons wins.", s_gg.ladder.n)));
}

/**
 * @brief The map winner configstring from the round wins (like Hide 'n
 *        Seek): the stock debriefing then names the team. A tie keeps
 *        the map's own winner ("w" -1 would make ETLegacy's
 *        ScoreIsTied() hold the timelimit exit forever).
 */
static void vg_GG_SetMapWinner(void)
{
	char cs[MAX_STRING_CHARS];
	int  w;

	if (s_gg.wins[1] == s_gg.wins[2])
	{
		return;
	}
	w = s_gg.wins[1] > s_gg.wins[2] ? 0 : 1;   /* "w" is 0 Axis, 1 Allies */
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", va("%d", w));
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
}

static void vg_GG_OnRoundEnd(void)
{
	int        w    = s_gg.r.winner;
	int        secs = s_gg.roundStart ? (level.time - s_gg.roundStart) / 1000 : 0;
	int        team = (w >= 0 && w < MAX_CLIENTS) ? vg_GG_Team(&g_entities[w]) : 0;
	const char *reason;

	switch (s_gg.r.reason)
	{
	case VG_GG_R_LADDER: reason = "ladder"; break;
	case VG_GG_R_TIME:   reason = "time";   break;
	case VG_GG_R_ABORT:  reason = "abort";  break;
	default:             reason = "none";   break;
	}
	if (w >= 0 && team)
	{
		/* Always counted per team: with _teamwin 1 these are the round
		 * wins the framework shows and logs; with 0 they only pick the
		 * team the stock debriefing names (ET needs a winning team). */
		s_gg.wins[team]++;
		s_gg.mapWinner = w;
		vg_GG_SetMapWinner();
	}
	else if (w >= 0)
	{
		/* The winner left in the very frame he won: no team to credit. */
		s_gg.mapWinner = w;
	}
	G_LogPrintf("VG_GunGame: round=%d end winner=%d team=%s reason=%s duration=%d axiswins=%d allieswins=%d\n",
	            s_gg.r.round, w, vg_GG_TeamWord(team), reason, secs,
	            vg_GG_Get(VG_GG_TEAMWIN) ? s_gg.wins[1] : 0, vg_GG_Get(VG_GG_TEAMWIN) ? s_gg.wins[2] : 0);

	if (w >= 0)
	{
		const char *name = g_entities[w].client ? g_entities[w].client->pers.netname : "?";

		if (s_gg.r.reason == VG_GG_R_TIME)
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Gun Game:^7 time is up, %s^7 leads on step %d of %d and wins round %d",
			                                                      name, s_gg.cl[w].p.step + 1, s_gg.ladder.n, s_gg.r.round)));
		}
		else
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Gun Game:^7 %s^7 finished all %d steps and wins round %d",
			                                                      name, s_gg.ladder.n, s_gg.r.round)));
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("%s^7 wins ^3Gun Game^7!", name)));
	}
	else if (s_gg.r.reason == VG_GG_R_TIME)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Gun Game:^7 time is up, the leaders are tied: round %d is a draw", s_gg.r.round)));
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Gun Game:^7 round %d was cancelled", s_gg.r.round)));
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** Per-player upkeep while the mode runs: respawn, weapon lock, ammo, charge. */
static void vg_GG_Upkeep(void)
{
	int i, respawn = vg_GG_Get(VG_GG_RESPAWN);

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		weapon_t  w;

		if (!vg_GG_Team(e))
		{
			continue;
		}
		if (!vg_GG_Alive(e))
		{
			/* _respawn N: the body goes to limbo after N seconds (the
			 * spawn rule then brings him back at once). Without class
			 * tools nobody can revive him, so waiting for a tap-out
			 * would only slow the race down. */
			if (respawn >= 0 && e->health <= 0 && !(e->client->ps.pm_flags & PMF_LIMBO)
			    && s_gg.cl[i].deadSince && level.time - s_gg.cl[i].deadSince >= respawn * 1000)
			{
				limbo(e, qtrue);
			}
			continue;
		}
		w = vg_GG_StepWeapon(e);
		if (w != (weapon_t)s_gg.cl[i].givenW)
		{
			/* The step weapon changed without a kill of his own (the
			 * ladder cvar changed, a knife stole his step while he was
			 * alive somehow): hand out the right one. */
			vg_GG_Reequip(e);
		}
		vg_GG_Lock(e, w);
		vg_GG_Regen(e, w);
		vg_GG_Charge(e, w);
	}
}

/** Leader and the packed "vgg" for cgame. */
static void vg_GG_BuildCS(void)
{
	vg_gg_cs_t cs;
	vg_gg_pl_t pl[MAX_CLIENTS];
	int        act[MAX_CLIENTS];
	int        i, n = level.maxclients < VG_GG_MAX_SLOTS ? level.maxclients : VG_GG_MAX_SLOTS;

	if (s_gg.r.phase == VG_GG_PH_OFF || s_gg.ladder.n < 1)
	{
		s_gg.cs[0]  = '\0';
		s_gg.leader = -1;
		return;
	}
	Com_Memset(&cs, 0, sizeof(cs));
	cs.ladder   = s_gg.ladder;
	cs.numSlots = n;
	for (i = 0; i < n; i++)
	{
		act[i]     = vg_GG_Team(&g_entities[i]) ? 1 : 0;
		pl[i]      = s_gg.cl[i].p;
		cs.step[i] = (signed char)(act[i] ? s_gg.cl[i].p.step : -1);
	}
	s_gg.leader = vg_GG_Leader(pl, act, n, NULL);
	cs.leader   = s_gg.leader;
	if (!vg_GG_PackCS(s_gg.cs, sizeof(s_gg.cs), &cs))
	{
		s_gg.cs[0] = '\0';
	}
}

static void vg_GG_Frame(void)
{
	vg_gg_in_t in;
	int        ev, i, players = 0;

	/* Fast path: not selected and nothing running. */
	if (s_gg.r.phase == VG_GG_PH_OFF && (!vg_Fun_IsActive() || !vg_Mode_IsSelected(VG_GG_MODE_NAME)))
	{
		s_gg.cs[0] = '\0';
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_GG_Team(&g_entities[i]))
		{
			players++;
		}
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now        = level.time;
	in.active     = vg_GG_Active();
	in.players    = players;
	in.minPlayers = vg_GG_Get(VG_GG_MINPLAYERS);
	in.prepMs     = vg_GG_Get(VG_GG_PREPTIME) * 1000;
	in.endMs      = vg_GG_Get(VG_GG_ENDTIME) * 1000;
	in.maxRounds  = vg_GG_Get(VG_GG_ROUNDS);
	in.finisher   = s_gg.finisher;
	s_gg.finisher = -1;

	ev = vg_GG_Step(&s_gg.r, &in);

	if (ev & VG_GG_EV_BEGIN)
	{
		G_LogPrintf("VG_GunGame: begin steps=%d\n", s_gg.ladder.n);
	}
	if (ev & VG_GG_EV_WAIT)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 waiting for players (at least %d)", in.minPlayers)));
	}
	if (ev & VG_GG_EV_ROUND_END)
	{
		vg_GG_OnRoundEnd();
	}
	if (ev & VG_GG_EV_PREP)
	{
		vg_GG_OnPrep();
	}
	if (ev & VG_GG_EV_ROUND_START)
	{
		vg_GG_OnRoundStart(players);
	}
	if (ev & VG_GG_EV_MAPEND)
	{
		G_LogPrintf("VG_GunGame: rounds=%d reached, map ends\n", in.maxRounds);
		G_LogExit("Gun Game round limit reached.");
	}
	if (ev & VG_GG_EV_STOP)
	{
		/* Deselected (or warmup / intermission): the stock loadout comes
		 * back with the next spawn; nothing else was changed. */
		G_LogPrintf("VG_GunGame: stop\n");
	}
	if (s_gg.r.phase != VG_GG_PH_OFF)
	{
		vg_GG_Upkeep();
	}
	vg_GG_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static void vg_GG_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int slot;

	if (s_gg.r.phase == VG_GG_PH_OFF || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	if (s_gg.cl[slot].protect)
	{
		/* First think after a spawn: ClientSpawn has just set the stock
		 * 3 s invulnerability; replace it with _spawnprotect seconds
		 * (0 = none). The stock powerup keeps its visual effect and its
		 * damage block, so nothing new is needed in G_Damage. */
		s_gg.cl[slot].protect                 = 0;
		ent->client->ps.powerups[PW_INVULNERABLE] = level.time + vg_GG_Get(VG_GG_SPAWNPROTECT) * 1000;
	}
	if ((ucmd->buttons & BUTTON_ATTACK) && ent->client->ps.powerups[PW_INVULNERABLE] > level.time
	    && ent->client->isSpawnInvulnerability)
	{
		/* Shooting ends the protection: a protected player must not win
		 * duels he cannot lose. */
		ent->client->ps.powerups[PW_INVULNERABLE] = 0;
	}
}

static int vg_GG_SpawnRule(gentity_t *ent)
{
	int slot, respawn;

	if (s_gg.r.phase == VG_GG_PH_OFF || !ent->client || !vg_GG_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	respawn = vg_GG_Get(VG_GG_RESPAWN);
	if (respawn < 0)
	{
		return VG_MODE_SPAWN_STOCK;   /* _respawn -1: the stock waves */
	}
	slot = (int)(ent - g_entities);
	/* deadSince 0: joined a team, or the countdown sent him to limbo. */
	if (!s_gg.cl[slot].deadSince || level.time - s_gg.cl[slot].deadSince >= respawn * 1000)
	{
		return VG_MODE_SPAWN_NOW;
	}
	return VG_MODE_SPAWN_BLOCK;
}

static void vg_GG_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	vg_gg_rules_t r;
	vg_gg_pl_t    *k, *v;
	int           slot, kslot, kind, flags, from, vfrom;
	weapon_t      stepW;

	if (s_gg.r.phase == VG_GG_PH_OFF || !self->client)
	{
		return;
	}
	slot                    = (int)(self - g_entities);
	s_gg.cl[slot].deadSince = level.time ? level.time : 1;
	/* Only the race counts; a team switch is no suicide. */
	if (s_gg.r.phase != VG_GG_PH_PLAY || meansOfDeath == MOD_SWITCHTEAM || !vg_GG_Team(self))
	{
		return;
	}
	r = vg_GG_Rules();

	if (!attacker || !attacker->client || attacker == self)
	{
		/* /kill, own splash, falling, the world. */
		k     = &s_gg.cl[slot].p;
		from  = k->step;
		flags = vg_GG_Kill(&r, s_gg.ladder.n, k, NULL, VG_GG_K_SUICIDE);
		if (flags & VG_GG_F_DOWN)
		{
			s_gg.demotions++;
			vg_GG_LogStep(slot, from, "suicide");
			trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 suicide, back to step %d", k->step + 1)));
		}
		return;
	}

	kslot = (int)(attacker - g_entities);
	if (kslot < 0 || kslot >= MAX_CLIENTS || !vg_GG_Team(attacker))
	{
		return;
	}
	k = &s_gg.cl[kslot].p;
	v = &s_gg.cl[slot].p;

	if (OnSameTeam(self, attacker))
	{
		from  = k->step;
		flags = vg_GG_Kill(&r, s_gg.ladder.n, k, NULL, VG_GG_K_TEAMKILL);
		if (flags & VG_GG_F_DOWN)
		{
			s_gg.demotions++;
			vg_GG_LogStep(kslot, from, "teamkill");
			trap_SendServerCommand(kslot, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 teamkill, back to step %d", k->step + 1)));
			vg_GG_Reequip(attacker);
		}
		return;
	}

	/* An enemy kill: which kind? The step weapon is resolved for the
	 * attacker's team (an Allied "smg" step is the Thompson). */
	stepW = vg_GG_StepWeapon(attacker);
	if (vg_GG_ModIsStep(meansOfDeath, stepW))
	{
		kind = VG_GG_K_STEP;
	}
	else if (vg_GG_ModIsKnife(meansOfDeath))
	{
		kind = VG_GG_K_KNIFE;
	}
	else
	{
		kind = VG_GG_K_OTHER;
	}
	from  = k->step;
	vfrom = v->step;
	flags = vg_GG_Kill(&r, s_gg.ladder.n, k, v, kind);

	if (flags & VG_GG_F_STOLEN)
	{
		s_gg.steals++;
		vg_GG_LogStep(slot, vfrom, "stolen");
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 %s^7 knifed you and took a step, back to step %d",
		                                                      attacker->client->pers.netname, v->step + 1)));
		trap_SendServerCommand(kslot, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 you stole a step from %s", self->client->pers.netname)));
	}
	if (flags & VG_GG_F_KILL)
	{
		trap_SendServerCommand(kslot, va("cpm \"%s\n\"", vg_Tr("^3Gun Game:^7 kill %d of %d for the next step", k->kills,
		                                                       vg_GG_KillsNeeded(&r, s_gg.ladder.n, k->step))));
	}
	if (flags & VG_GG_F_UP)
	{
		vg_GG_SteppedUp(kslot, from, flags, kind == VG_GG_K_KNIFE ? "steal" : "kill");
	}
	if ((flags & VG_GG_F_WIN) && s_gg.finisher < 0)
	{
		/* The round machine ends the race in this frame's mode frame
		 * (G_RunFrame runs the clients before vg_Mode_Frame). */
		G_LogPrintf("VG_GunGame: round=%d step client=%d from=%d to=%d weapon=%s why=finish\n", s_gg.r.round, kslot,
		            from + 1, s_gg.ladder.n, vg_GG_WeaponWord(vg_GG_StepId(kslot)));
		s_gg.finisher = kslot;
	}
}

static void vg_GG_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	/* A reconnect starts over at step 1 (no rejoin exploit, nothing of a
	 * former occupant of the slot survives). */
	Com_Memset(&s_gg.cl[clientNum], 0, sizeof(s_gg.cl[clientNum]));
	s_gg.cl[clientNum].givenW = WP_NONE;
	if (s_gg.finisher == clientNum)
	{
		s_gg.finisher = -1;
	}
}

static int vg_GG_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	/* The countdown is a truce: everybody stands on step 1 with a fresh
	 * spawn, a kill there would decide nothing. Self damage and the
	 * world stay as they are. */
	if (s_gg.r.phase != VG_GG_PH_PREP)
	{
		return 1;
	}
	if (!targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	return 0;
}

static int vg_GG_SpawnWeapons(gclient_t *client)
{
	gentity_t *ent;
	int       slot;

	if (s_gg.r.phase == VG_GG_PH_OFF || !client)
	{
		return 0;
	}
	ent = &g_entities[client - level.clients];
	if (!vg_GG_Team(ent))
	{
		return 0;
	}
	slot                    = (int)(ent - g_entities);
	s_gg.cl[slot].deadSince = 0;
	s_gg.cl[slot].protect   = 1;
	/* SetWolfSpawnWeapons cleared everything and gave the class knife;
	 * the step weapon goes into the hand. Returning 1 skips the stock
	 * grenade / primary / secondary / class items. */
	vg_GG_GiveStep(ent, qtrue);
	return 1;
}

static int vg_GG_CanPickupWeapon(gentity_t *ent)
{
	/* Weapons on the ground (dropped by the dead, placed by the map)
	 * would skip the ladder. Ammo and health packs are no weapons and
	 * stay allowed. */
	if (s_gg.r.phase == VG_GG_PH_OFF || !ent || !ent->client)
	{
		return 1;
	}
	return vg_GG_Team(ent) ? 0 : 1;
}

static int vg_GG_BlocksObjectiveEnd(void)
{
	/* The race decides the map, not a blown objective (with _classtools
	 * 1 engineers still carry dynamite). */
	return s_gg.r.phase != VG_GG_PH_OFF;
}

static void vg_GG_Timelimit(void)
{
	vg_gg_pl_t pl[MAX_CLIENTS];
	int        act[MAX_CLIENTS];
	int        i, tied = 0, lead;

	if (s_gg.r.phase != VG_GG_PH_PLAY)
	{
		return;
	}
	for (i = 0; i < level.maxclients && i < MAX_CLIENTS; i++)
	{
		act[i] = vg_GG_Team(&g_entities[i]) ? 1 : 0;
		pl[i]  = s_gg.cl[i].p;
	}
	lead = vg_GG_Leader(pl, act, i, &tied);
	/* The map is out of time: the furthest player wins the round; a tie
	 * at the very top is a draw (nobody is credited). */
	if (vg_GG_EndNow(&s_gg.r, level.time, vg_GG_Get(VG_GG_ENDTIME) * 1000, tied ? -1 : lead, VG_GG_R_TIME) & VG_GG_EV_ROUND_END)
	{
		vg_GG_OnRoundEnd();
		vg_GG_BuildCS();
	}
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_GG_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_gg.cs[0])
	{
		Info_SetValueForKey(info, VG_GG_CS_KEY, s_gg.cs);
	}
}

static void vg_GG_RoundInfo(vg_mode_cs_t *out)
{
	int teamwin = vg_GG_Get(VG_GG_TEAMWIN);

	switch (s_gg.r.phase)
	{
	case VG_GG_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_GG_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_GG_PH_PLAY: out->phase = VG_MODE_PH_PLAY; break;
	case VG_GG_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:            out->phase = VG_MODE_PH_IDLE; break;
	}
	out->round     = s_gg.r.round;
	out->maxRounds = vg_GG_Get(VG_GG_ROUNDS);
	out->phaseEnd  = s_gg.r.phaseEnd > 0 ? s_gg.r.phaseEnd : 0;
	/* The round banner names the player ("<NAME> WINS THE ROUND"); the
	 * team's credit is in the round wins. A timelimit tie is a draw, an
	 * abort shows "round cancelled". */
	if (s_gg.r.winner >= 0)
	{
		out->winner = VG_MODE_WIN_PLAYER;
	}
	else if (s_gg.r.reason == VG_GG_R_TIME)
	{
		out->winner = VG_MODE_WIN_DRAW;
	}
	else
	{
		out->winner = VG_MODE_WIN_NONE;
	}
	out->axisWins   = teamwin ? s_gg.wins[1] : 0;
	out->alliesWins = teamwin ? s_gg.wins[2] : 0;
	/* mvp = the winner of the last round with a winner (the banner
	 * during END, the intermission bar after it). */
	out->mvp = s_gg.r.winner >= 0 ? s_gg.r.winner : s_gg.mapWinner;
}

static void vg_GG_AddInfo(char *buf, int size)
{
	if (s_gg.r.phase == VG_GG_PH_OFF && !vg_Mode_IsSelected(VG_GG_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	Q_strcat(buf, size, vg_Tr("Gun Game (%d steps, kills per step: %d)", s_gg.ladder.n, vg_GG_Get(VG_GG_KILLSPERSTEP)));
}

static const char *vg_GG_StatusLine(int i)
{
	/* Marked for the .pot: the admin reads them through vg_TrStr. */
	static const char *phases[] = { VG_N_("off"), VG_N_("waiting"), VG_N_("starting"), VG_N_("race"), VG_N_("round over") };
	int               ph        = (s_gg.r.phase >= 0 && s_gg.r.phase <= VG_GG_PH_END) ? s_gg.r.phase : 0;

	(void)vg_GG_Get(VG_GG_KILLSPERSTEP);
	switch (i)
	{
	case 0:
		return vg_Tr("Gun Game: round %d, phase %s, %d steps, round wins Axis %d / Allies %d", s_gg.r.round,
		             vg_TrStr(phases[ph]), s_gg.ladder.n, s_gg.wins[1], s_gg.wins[2]);
	case 1:
		if (s_gg.leader < 0 || s_gg.leader >= MAX_CLIENTS || !g_entities[s_gg.leader].client)
		{
			return NULL;
		}
		return vg_Tr("leader: %s^7 on step %d of %d (%s)", g_entities[s_gg.leader].client->pers.netname,
		             s_gg.cl[s_gg.leader].p.step + 1, s_gg.ladder.n, vg_GG_StepName(s_gg.leader));
	default:
		return NULL;
	}
}

static int vg_GG_RestartRound(void)
{
	/* !mode restart: a running race is void (nobody wins it), the next
	 * countdown follows after the banner; in the countdown or the
	 * banner it just skips ahead. */
	if (s_gg.r.phase == VG_GG_PH_PLAY)
	{
		vg_GG_EndNow(&s_gg.r, level.time, 3000, -1, VG_GG_R_ABORT);
		vg_GG_OnRoundEnd();
		return 1;
	}
	if (s_gg.r.phase == VG_GG_PH_PREP || s_gg.r.phase == VG_GG_PH_END)
	{
		s_gg.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_GG_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "winnerclient=%d steps=%d steals=%d demotions=%d", s_gg.mapWinner, s_gg.ladder.n,
	            s_gg.steals, s_gg.demotions);
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_mode_gungame_maptime and, as the round limit that has to end
 *        the map when the clock is off, vg_mode_gungame_rounds (0 = none, then
 *        maptime 0 falls back to the map's timelimit, g_vg_mode.c).
 */
static int vg_GG_MapClock(int *roundLimit)
{
	*roundLimit = vg_GG_Get(VG_GG_ROUNDS);
	return vg_GG_Get(VG_GG_MAPTIME);
}

/*
 * Gun Game in the framework's table. No legacy switch (the mode is new
 * with the framework), no own round HUD (the shared line and banner
 * plus cgame's Gun Game line), and not in Last Man Standing (no
 * respawns there, the ladder could never be climbed).
 */
static const vg_mode_def_t s_vg_ggMode =
{
	VG_GG_MODE_NAME,                  /* name: vg_mode gungame, !mode gungame, callvote mode gungame */
	VG_N_("Gun Game"),                /* displayName                                                  */
	NULL,                             /* legacyCvar: none                                             */
	VG_MODE_F_NO_LMS,
	vg_GG_RegisterCvars,
	vg_GG_Init,
	vg_GG_Frame,
	NULL,                             /* selected: the frame starts the rounds itself                */
	NULL,                             /* deselected: the frame stops them (EV_STOP)                  */
	vg_GG_PreMove,
	vg_GG_SpawnRule,
	vg_GG_PlayerDie,
	vg_GG_ClientDisconnect,
	vg_GG_DamageAllowed,
	vg_GG_SpawnWeapons,
	vg_GG_CanPickupWeapon,
	NULL,                             /* teamCommand: teams stay free, the step goes along           */
	NULL,                             /* snapshotVisible: everybody sees everybody                   */
	vg_GG_BlocksObjectiveEnd,
	vg_GG_Timelimit,
	vg_GG_AppendConfigstring,
	vg_GG_RoundInfo,
	vg_GG_AddInfo,
	vg_GG_StatusLine,
	vg_GG_RestartRound,
	vg_GG_StatsFields,
	NULL,                             /* damageScale: stock damage                                   */
	NULL,                             /* maxHealth: stock max health                                 */
	NULL,                             /* postMove: nothing per move (Trickjump's run timer hook)     */
	NULL,                             /* damageFinal: stock damage after the hit region              */
	vg_GG_BotCmdWeapon,               /* botWeapon: the step weapon instead of the idle knife        */
	NULL,                             /* freeForAll: the VG_MODE_F_* flags decide (v0.22.0)          */
	vg_GG_MapClock        /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_ModeGungame_Def(void)
{
	return &s_vg_ggMode;
}
