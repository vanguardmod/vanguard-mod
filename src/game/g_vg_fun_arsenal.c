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
 * g_vg_fun_arsenal.c - server side of the extra fun mode weapons.
 * Rules and settings: bg_vg_arsenal.h, client: cg_vg_arsenal.c,
 * description: docs/VG_FUN_MODE.md "PPSh and bundle grenade", "Shotgun and
 * Molotov cocktail".
 *
 * PPSh and shotgun: primary weapons like the MP40. The class table decides
 * who gets them (bg_vg_arsenal_table.c), so nothing here hands them out.
 *
 * Bundle grenade and Molotov cocktail: he has a few, and one arrives again
 * some time after a throw (the "supply" below). What the bottle does when
 * it breaks is in g_vg_fun_molotov.c.
 *
 * Bundle grenade: a tool a soldier earns. It is thrown like a hand
 * grenade, but slower, and one arrives again some time after the throw.
 * Its blast has the hand grenade's numbers and its explosive class, so an
 * objective that needs satchel or dynamite ignores it and every other one
 * is hurt exactly as by a hand grenade. Only players and vehicles get
 * numbers of their own (vg_FunBundle_Damage).
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_rules.h"   /* VanguardMod: small play rules */
#include "bg_vg_arsenal_table.h"
#include "bg_vg_i18n.h"
#include "g_vg_fun_arsenal.h"

/* g_client.c, not exported through g_local.h (as in g_vg_fun_venom.c). */
void AddWeaponToPlayer(gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent);
/* g_weapon.c, same reason. */
gentity_t *weapon_grenadelauncher_fire(gentity_t *ent);

/* script_mover spawnflags as documented for map makers (g_script.c). */
#define VG_SMF_EXPLOSIVEONLY  4
#define VG_SMF_MOUNTEDGUN   128

/* weapon_grenadelauncher_fire throws everything that is no hand grenade
 * at under half a hand grenade's speed (dynamite, satchel). Six heads on
 * one stick fly further than that, but not as far as one. */
#define VG_BN_THROW         1.6f

static struct
{
	int       nextRead;
	vg_ppsh_t ppsh;
	int       ppshOn;

	vg_shotgun_t sg;
	int          sgOn, sgPellets, sgDamage, sgSpread;

	/* bundle grenade */
	int classes, engineer, heavy;
	int damage, radius, vehicle, tank;

	/* Molotov cocktail */
	int mtClasses, mtDamage, mtRadius, mtDuration;
} s_ar;

/* The two things a player gets back after a while. */
enum { VG_SUP_BUNDLE = 0, VG_SUP_MOLOTOV, VG_SUP_COUNT };

typedef struct
{
	weapon_t weapon;
	int      on, count, cooldown;

	/* Per player: does this life's loadout include it, and when does the
	 * next one arrive (0 = none is due)? */
	qboolean life[MAX_CLIENTS];
	int      next[MAX_CLIENTS];
	qboolean thrown[MAX_CLIENTS];   /* he has used one in this life */
	int      left[MAX_CLIENTS];     /* how many he has */
} vg_supply_t;

static vg_supply_t s_sup[VG_SUP_COUNT];

void vg_FunArsenal_RegisterCvars(void)
{
	vg_Fun_RegisterCvar("vg_fun_ppsh",                 "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_ppsh_classes",         "13",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_ppsh_teams",           "3",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_ppsh_clip",            "35",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_ppsh_ammo",            "70",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_ppsh_rate",            "140", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle",               "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_classes",       "1",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_engineer",      "3",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_heavy",         "4",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_count",         "1",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_cooldown",      "60",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_damage",        "400", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_radius",        "300", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_vehicledamage", "600", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bundle_tankdamage",    "250", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun",              "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_classes",      "13",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_teams",        "3",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_pellets",      "8",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_damage",       "12",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_spread",       "900", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_clip",         "5",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_ammo",         "15",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_rate",         "900", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_shotgun_reload",       "550", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov",              "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov_classes",      "5",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov_count",        "1",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov_cooldown",     "45",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov_damage",       "25",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov_radius",       "110", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_molotov_duration",     "8",   CVAR_ARCHIVE);
	Com_Memset(&s_ar, 0, sizeof(s_ar));
	Com_Memset(s_sup, 0, sizeof(s_sup));
	s_sup[VG_SUP_BUNDLE].weapon  = WP_VG_BUNDLE;
	s_sup[VG_SUP_MOLOTOV].weapon = WP_VG_MOLOTOV;
}

void vg_FunArsenal_Refresh(void)
{
	qboolean fun = vg_Fun_IsActive();

	/* A smaller level.time means a new map has started. */
	if (level.time < s_ar.nextRead && s_ar.nextRead - level.time <= 250)
	{
		return;
	}
	s_ar.nextRead = level.time + 250;

	vg_PP_Default(&s_ar.ppsh);
	s_ar.ppshOn = fun && vg_Fun_GetInt("vg_fun_ppsh", 0);
	if (fun)
	{
		s_ar.ppsh.classes = s_ar.ppshOn ? vg_Fun_GetInt("vg_fun_ppsh_classes", 13) : 0;
		s_ar.ppsh.teams   = vg_Fun_GetInt("vg_fun_ppsh_teams", 3);
		s_ar.ppsh.clip    = vg_Fun_GetInt("vg_fun_ppsh_clip", 35);
		s_ar.ppsh.ammo    = vg_Fun_GetInt("vg_fun_ppsh_ammo", 70);
		s_ar.ppsh.rate    = vg_Fun_GetInt("vg_fun_ppsh_rate", 140);
		vg_PP_Clamp(&s_ar.ppsh);
	}

	vg_SG_Default(&s_ar.sg);
	s_ar.sgOn = fun && vg_Fun_GetInt("vg_fun_shotgun", 0);
	if (fun)
	{
		s_ar.sg.classes = s_ar.sgOn ? vg_Fun_GetInt("vg_fun_shotgun_classes", 13) : 0;
		s_ar.sg.teams   = vg_Fun_GetInt("vg_fun_shotgun_teams", 3);
		s_ar.sg.clip    = vg_Fun_GetInt("vg_fun_shotgun_clip", 5);
		s_ar.sg.ammo    = vg_Fun_GetInt("vg_fun_shotgun_ammo", 15);
		s_ar.sg.rate    = vg_Fun_GetInt("vg_fun_shotgun_rate", 900);
		s_ar.sg.reload  = vg_Fun_GetInt("vg_fun_shotgun_reload", 550);
		vg_SG_Clamp(&s_ar.sg);
	}
	s_ar.sgPellets = (int)Com_Clamp(1, VG_SG_PELLETS_MAX, vg_Fun_GetInt("vg_fun_shotgun_pellets", 8));
	s_ar.sgDamage  = (int)Com_Clamp(0, 500, vg_Fun_GetInt("vg_fun_shotgun_damage", 12));
	s_ar.sgSpread  = (int)Com_Clamp(0, 4000, vg_Fun_GetInt("vg_fun_shotgun_spread", 900));
	/* vg_fun_smg_choice, vg_fun_ppsh, vg_fun_shotgun */
	vg_BG_ClassWeaponsApply(vg_Rules_Pm()->smgChoice, &s_ar.ppsh, &s_ar.sg);

	s_sup[VG_SUP_MOLOTOV].on       = fun && vg_Fun_GetInt("vg_fun_molotov", 0);
	s_sup[VG_SUP_MOLOTOV].count    = (int)Com_Clamp(1, 10, vg_Fun_GetInt("vg_fun_molotov_count", 1));
	s_sup[VG_SUP_MOLOTOV].cooldown = (int)Com_Clamp(0, 600, vg_Fun_GetInt("vg_fun_molotov_cooldown", 45)) * 1000;
	s_ar.mtClasses                 = vg_Fun_GetInt("vg_fun_molotov_classes", 5);
	s_ar.mtDamage                  = (int)Com_Clamp(0, 500, vg_Fun_GetInt("vg_fun_molotov_damage", 25));
	s_ar.mtRadius                  = (int)Com_Clamp(32, 400, vg_Fun_GetInt("vg_fun_molotov_radius", 110));
	s_ar.mtDuration                = (int)Com_Clamp(1, 60, vg_Fun_GetInt("vg_fun_molotov_duration", 8)) * 1000;

	s_sup[VG_SUP_BUNDLE].on       = fun && vg_Fun_GetInt("vg_fun_bundle", 0);
	s_ar.classes  = vg_Fun_GetInt("vg_fun_bundle_classes", 1);
	s_ar.engineer = vg_Fun_GetInt("vg_fun_bundle_engineer", 3);
	s_ar.heavy    = vg_Fun_GetInt("vg_fun_bundle_heavy", 4);
	s_sup[VG_SUP_BUNDLE].count    = (int)Com_Clamp(1, 10, vg_Fun_GetInt("vg_fun_bundle_count", 1));
	s_sup[VG_SUP_BUNDLE].cooldown = (int)Com_Clamp(0, 600, vg_Fun_GetInt("vg_fun_bundle_cooldown", 60)) * 1000;
	s_ar.damage   = (int)Com_Clamp(0, 1000, vg_Fun_GetInt("vg_fun_bundle_damage", 400));
	s_ar.radius   = (int)Com_Clamp(1, 1000, vg_Fun_GetInt("vg_fun_bundle_radius", 300));
	s_ar.vehicle  = (int)Com_Clamp(0, 10000, vg_Fun_GetInt("vg_fun_bundle_vehicledamage", 600));
	s_ar.tank     = (int)Com_Clamp(0, 10000, vg_Fun_GetInt("vg_fun_bundle_tankdamage", 250));
}

void vg_FunArsenal_AppendConfigstring(char *info, int size)
{
	char         packed[64];
	vg_ppsh_t    def;
	vg_shotgun_t sgDef;

	(void)size;
	/* Only while there is something to tell: a server without the gun
	 * sends nothing extra, a cup server never. A PPSh war hands the gun
	 * out without vg_fun_ppsh, hence the comparison of the numbers. */
	vg_PP_Default(&def);
	if (vg_Fun_IsActive()
	    && (s_ar.ppsh.classes || s_ar.ppsh.clip != def.clip || s_ar.ppsh.ammo != def.ammo || s_ar.ppsh.rate != def.rate)
	    && vg_PP_Pack(packed, sizeof(packed), &s_ar.ppsh))
	{
		Info_SetValueForKey(info, VG_PP_CS_KEY, packed);
	}
	vg_SG_Default(&sgDef);
	if (vg_Fun_IsActive()
	    && (s_ar.sg.classes || s_ar.sg.clip != sgDef.clip || s_ar.sg.ammo != sgDef.ammo || s_ar.sg.rate != sgDef.rate || s_ar.sg.reload != sgDef.reload)
	    && vg_SG_Pack(packed, sizeof(packed), &s_ar.sg))
	{
		Info_SetValueForKey(info, VG_SG_CS_KEY, packed);
	}
}

static void vg_Arsenal_Info(char *buf, int size, int on, const char *what)
{
	if (on)
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, what);
	}
}

void vg_FunArsenal_AddInfo(char *buf, int size)
{
	vg_Arsenal_Info(buf, size, s_ar.ppshOn, vg_Tr("PPSh"));
	vg_Arsenal_Info(buf, size, s_ar.sgOn, vg_Tr("shotgun"));
	vg_Arsenal_Info(buf, size, s_sup[VG_SUP_BUNDLE].on, vg_Tr("bundle grenades"));
	vg_Arsenal_Info(buf, size, s_sup[VG_SUP_MOLOTOV].on, vg_Tr("Molotov cocktails"));
}

/* ------------------------------------------------------------------ */
/* Shotgun                                                            */
/* ------------------------------------------------------------------ */

/* g_weapon.c, not exported through g_local.h. */
void Bullet_Endpos(gentity_t *ent, float spread, vec3_t *end);
void Bullet_Fire_Extended(gentity_t *source, gentity_t *attacker, vec3_t start, vec3_t end, vec3_t dir, int damage, qboolean distance_falloff, meansOfDeath_t mod);
extern vec3_t muzzleTrace;

/*
 * Every pellet is a bullet like that of any other gun: same trace, same
 * player positions (one rewind for all of them), same hit regions, same
 * loss over distance. Only the spread is the gun's own and does not depend
 * on how the player moves: a shotgun scatters by itself.
 */
gentity_t *vg_FunShotgun_Fire(gentity_t *ent)
{
	vec3_t end, dir;
	int    i;

	AngleVectors(ent->client->ps.viewangles, dir, NULL, NULL);
	G_HistoricalTraceBegin(ent);
	for (i = 0; i < s_ar.sgPellets; i++)
	{
		Bullet_Endpos(ent, (float)s_ar.sgSpread, &end);
		/* For each pellet anew: whoever fell to the one before it is a
		 * body now, and bullets pass those. */
		G_TempTraceIgnoreBodies();
		Bullet_Fire_Extended(ent, ent, muzzleTrace, end, dir, s_ar.sgDamage, qtrue, MOD_VG_SHOTGUN);
		G_ResetTempTraceIgnoreEnts();
	}
	G_HistoricalTraceEnd(ent);

	/* FireWeapon counts one shot. The hits are counted by pellet, so the
	 * shots have to be as well, or the accuracy would read 800 %. */
#ifndef DEBUG_STATS
	if (g_gamestate.integer == GS_PLAYING)
#endif
	{
		ent->client->sess.aWeaponStats[WS_VG_SHOTGUN].atts += s_ar.sgPellets - 1;
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Supply of bundle grenades and Molotov cocktails                    */
/* ------------------------------------------------------------------ */

static qboolean vg_Sup_Allowed(const vg_supply_t *s, const gclient_t *cl)
{
	if (!s->on)
	{
		return qfalse;
	}
	if (s->weapon == WP_VG_MOLOTOV)
	{
		return (cl->sess.playerType >= 0 && (s_ar.mtClasses & (1 << cl->sess.playerType))) ? qtrue : qfalse;
	}
	return vg_BN_Earned(s_ar.classes, cl->sess.playerType,
	                    cl->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION], s_ar.engineer,
	                    cl->sess.skill[SK_HEAVY_WEAPONS], s_ar.heavy) ? qtrue : qfalse;
}

/** Take a weapon out of the hands and the pockets; cgame picks the next. */
static void vg_Arsenal_Strip(gentity_t *ent, weapon_t w)
{
	gclient_t *cl = ent->client;

	COM_BitClear(cl->ps.weapons, w);
	cl->ps.ammo[w]     = 0;
	cl->ps.ammoclip[w] = 0;
	if (cl->ps.weapon == w)
	{
		cl->ps.weapon          = 0;
		cl->ps.grenadeTimeLeft = 0;
		G_AddEvent(ent, EV_WEAPONSWITCHED, 0);
	}
}

/*
 * Called at the end of the stock loadout only: weapon wars, knife rounds
 * and game modes with a loadout of their own have returned before.
 */
void vg_FunArsenal_Spawn(gclient_t *client)
{
	int num = client->ps.clientNum, k;

	for (k = 0; k < VG_SUP_COUNT; k++)
	{
		vg_supply_t *s = &s_sup[k];
		int         n  = s->thrown[num] ? s->left[num] : s->count;

		s->life[num] = qfalse;
		/* Omni-bot has no such weapons and would only carry them around. */
		if (g_entities[num].r.svFlags & SVF_BOT)
		{
			continue;
		}
		/* Also while it is switched off: an admin who switches it on does
		 * not have to wait for the next spawn. */
		s->life[num] = qtrue;
		if (n > 0 && vg_Sup_Allowed(s, client))
		{
			AddWeaponToPlayer(client, s->weapon, 0, n, qfalse);
		}
	}
}

/*
 * The loadout is also built anew in the middle of a life: on a revive, a
 * class change (vg_fun_classsteal) and an XP reset. None of them may hand
 * out fresh grenades, so only a real spawn starts over.
 */
void vg_FunArsenal_NewLife(gclient_t *client)
{
	int num = client->ps.clientNum, k;

	for (k = 0; k < VG_SUP_COUNT; k++)
	{
		/* Set again by vg_FunArsenal_Spawn. A weapon war, a knife round or
		 * a game mode gives a loadout of its own and never gets there: with
		 * the "yes" of the last life left over, vg_Sup_Think would hand a
		 * Molotov to a player who has just spawned for a knife war. */
		s_sup[k].life[num]   = qfalse;
		s_sup[k].next[num]   = 0;
		s_sup[k].left[num]   = 0;
		s_sup[k].thrown[num] = qfalse;
	}
}

static void vg_Sup_Think(vg_supply_t *s, gentity_t *ent)
{
	gclient_t *cl = ent->client;
	int       num = (int)(ent - g_entities), have;
	weapon_t  w   = s->weapon;

	if (!s->on || !s->life[num])
	{
		if (COM_BitCheck(cl->ps.weapons, w))
		{
			vg_Arsenal_Strip(ent, w);
		}
		return;
	}
	if (ent->health <= 0 || (cl->ps.pm_flags & PMF_LIMBO))
	{
		return;
	}
	have         = COM_BitCheck(cl->ps.weapons, w) ? cl->ps.ammoclip[w] : 0;
	s->left[num] = have;
	if (!have)
	{
		/* The last one is thrown. While it is still selected the client
		 * is about to switch by itself (EV_NOAMMO). */
		if (cl->ps.weapon != w)
		{
			COM_BitClear(cl->ps.weapons, w);
		}
	}
	if (!vg_Sup_Allowed(s, cl))
	{
		return;
	}
	/* A player who reaches the level in this life gets his first one. */
	if (!have && !s->next[num])
	{
		if (!s->thrown[num])
		{
			AddWeaponToPlayer(cl, w, 0, s->count, qfalse);
		}
		return;
	}
	if (vg_BN_Arrives(have, s->count, s->next[num], level.time))
	{
		AddWeaponToPlayer(cl, w, 0, have + 1, qfalse);
		s->next[num] = (have + 1 < s->count && s->cooldown) ? level.time + s->cooldown : 0;
	}
}

static void vg_Sup_Used(vg_supply_t *s, gclient_t *client)
{
	int num = client->ps.clientNum;

	s->thrown[num] = qtrue;
	s->left[num]   = client->ps.ammoclip[s->weapon];
	if (s->cooldown && !s->next[num])
	{
		s->next[num] = level.time + s->cooldown;
	}
}

void vg_FunArsenal_ClientThink(gentity_t *ent)
{
	int      k;
	/* The weapons of this file that are not the war's own go away at once
	 * when a weapon war starts, like the kinds of mines and smoke grenades
	 * and the trip mines do. Afterwards the grenades come back by
	 * themselves, the shotgun with the next spawn. */
	qboolean war = (vg_FunWeaponWar_Mode() != VG_WW_NONE) ? qtrue : qfalse;

	if (war && COM_BitCheck(ent->client->ps.weapons, WP_VG_SHOTGUN))
	{
		vg_Arsenal_Strip(ent, WP_VG_SHOTGUN);
	}
	/* Back to cup mode in the middle of a life. */
	if (!vg_Fun_IsActive())
	{
		if (COM_BitCheck(ent->client->ps.weapons, WP_VG_PPSH))
		{
			vg_Arsenal_Strip(ent, WP_VG_PPSH);
		}
		if (COM_BitCheck(ent->client->ps.weapons, WP_VG_SHOTGUN))
		{
			vg_Arsenal_Strip(ent, WP_VG_SHOTGUN);
		}
	}
	for (k = 0; k < VG_SUP_COUNT; k++)
	{
		if (!war)
		{
			vg_Sup_Think(&s_sup[k], ent);
		}
		else if (COM_BitCheck(ent->client->ps.weapons, s_sup[k].weapon))
		{
			vg_Arsenal_Strip(ent, s_sup[k].weapon);
		}
	}
}

void vg_FunMolotov_Settings(int *damage, int *radius, int *duration)
{
	*damage   = s_ar.mtDamage;
	*radius   = s_ar.mtRadius;
	*duration = s_ar.mtDuration;
}

void vg_FunMolotov_Used(gclient_t *client)
{
	vg_Sup_Used(&s_sup[VG_SUP_MOLOTOV], client);
}

/* ------------------------------------------------------------------ */
/* Bundle grenade                                                     */
/* ------------------------------------------------------------------ */

gentity_t *vg_FunBundle_Fire(gentity_t *ent)
{
	gentity_t *m   = weapon_grenadelauncher_fire(ent);
	int       num = (int)(ent - g_entities);

	if (m)
	{
		VectorScale(m->s.pos.trDelta, VG_BN_THROW, m->s.pos.trDelta);
		SnapVector(m->s.pos.trDelta);   /* save net bandwidth, as fire_missile */
	}
	vg_FunBundle_Used(ent->client);
	if (g_developer.integer)
	{
		G_Printf("VG_Bundle: client=%d thrown, left=%d next in %d s\n", num, ent->client->ps.ammoclip[WP_VG_BUNDLE],
		         s_sup[VG_SUP_BUNDLE].next[num] ? (s_sup[VG_SUP_BUNDLE].next[num] - level.time) / 1000 : 0);
	}
	return m;
}

void vg_FunBundle_Used(gclient_t *client)
{
	vg_Sup_Used(&s_sup[VG_SUP_BUNDLE], client);
}

int vg_FunBundle_Damage(const gentity_t *targ, int damage)
{
	int           stock = GetWeaponTableData(WP_VG_BUNDLE)->splashDamage;
	vg_bnTarget_t kind;
	int           r;

	/* A vehicle = a script mover that only explosives hurt and that has
	 * health. Walls that a script moves have neither. A mounted gun makes
	 * it a tank: Gold Rush's truck has none, the tanks of Gold Rush and
	 * Fuel Dump have one. */
	kind = vg_BN_Target(targ->client ? 1 : 0,
	                    targ->s.eType == ET_MOVER && !targ->isProp && targ->scriptName && targ->count > 0
	                    && (targ->spawnflags & VG_SMF_EXPLOSIVEONLY) ? 1 : 0,
	                    (targ->spawnflags & VG_SMF_MOUNTEDGUN) ? 1 : 0);
	switch (kind)
	{
	case VG_BN_PLAYER:  r = vg_BN_Damage(damage, stock, s_ar.damage);  break;
	case VG_BN_VEHICLE: r = vg_BN_Damage(damage, stock, s_ar.vehicle); break;
	case VG_BN_TANK:    r = vg_BN_Damage(damage, stock, s_ar.tank);    break;
	default:            return damage;
	}
	if (g_developer.integer)
	{
		G_Printf("VG_Bundle: target=%d kind=%d damage %d -> %d\n", (int)(targ - g_entities), (int)kind, damage, r);
	}
	return r;
}

float vg_FunBundle_PlayerRadius(void)
{
	return (float)s_ar.radius;
}
