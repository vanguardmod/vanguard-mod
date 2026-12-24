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
 * g_vg_tuning.c - fun mode: the server's own numbers for weapons, medics,
 * cabinets, stamina and friendly fire.
 *
 * Every default is "as in the stock game", and with vg_fun 0 all of them
 * are ignored (vg_Fun_Get* returns the cup default), so a cup server never
 * notices this file.
 *
 * Why damage is scaled in G_Damage and not written into weaponTable: the
 * table is shared by the whole module, other features and Lua read it, and
 * a changed value would survive a switch back to vg_fun 0. It would also
 * change what explosives do to objectives. Here only hits on PLAYERS are
 * changed: a tank, a barrier or a command post takes exactly the damage
 * the map was made for.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "bg_vg_tuning.h"
#include "g_vg_fun_arsenal.h"
#include "g_vg_fun_kinds.h"     /* the bouncing mine has its own numbers */
#include "bg_vg_arsenal.h"
#include "bg_vg_i18n.h"

/* g_vg_mode_trickjump.c */
int vg_ModeTrickjump_Running(void);

static struct
{
	int nextRead;                 /* level.time of the next read of the damage lists */
	qboolean anyDamage;           /* one of the two lists differs from stock */
	int dmg[VG_DG_COUNT];
	int radius[VG_DG_COUNT];
	int headMin;
	int adrenaline;               /* percent of the damage that gets through */
	int regenLow, regenHigh;      /* medic: HP per second below / above 90 % */
	int regenPause;               /* ms without self-healing after a hit */
	int cabHealth, cabAmmo;       /* ms per refill */
	int stamina;                  /* percent */
	float reflect;
	int reflectMask;
	qboolean hitVolume;
	qboolean reflecting;          /* inside a reflected hit, see vg_Tune_Reflect */
} s_tu;

void vg_Tune_RegisterCvars(void)
{
	int i;

	for (i = 0; i < VG_DG_COUNT; i++)
	{
		const vg_dmgGroupDef_t *g = vg_TU_Group(i);

		vg_Fun_RegisterCvar(g->dmgCvar, "-1", CVAR_ARCHIVE);
		if (g->radiusCvar)
		{
			vg_Fun_RegisterCvar(g->radiusCvar, "-1", CVAR_ARCHIVE);
		}
	}
	vg_Fun_RegisterCvar("vg_fun_headshot_min",      "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_adrenaline_damage", "50",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_medicregen",        "3",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_medicregen_high",   "2",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_medicregen_pause",  "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_cabinet_health",    "10",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_cabinet_ammo",      "60",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_stamina",           "1.0", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_reflect",           "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_reflect_weapons",   "31",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_hitvolume",         "0",   CVAR_ARCHIVE);
	s_tu.nextRead   = 0;
	s_tu.reflecting = qfalse;
}

void vg_Tune_Refresh(void)
{
	int i;

	/* The 29 damage values change once in a blue moon: twice a second is
	 * enough. A smaller level.time means a new map has started. */
	if (level.time >= s_tu.nextRead || s_tu.nextRead - level.time > 500)
	{
		s_tu.nextRead  = level.time + 500;
		s_tu.anyDamage = qfalse;
		for (i = 0; i < VG_DG_COUNT; i++)
		{
			const vg_dmgGroupDef_t *g = vg_TU_Group(i);

			s_tu.dmg[i]    = vg_TU_ClampSetting(vg_Fun_GetInt(g->dmgCvar, VG_TU_STOCK));
			s_tu.radius[i] = g->radiusCvar ? vg_TU_ClampSetting(vg_Fun_GetInt(g->radiusCvar, VG_TU_STOCK)) : VG_TU_STOCK;
			if (s_tu.dmg[i] >= 0 || s_tu.radius[i] >= 0)
			{
				s_tu.anyDamage = qtrue;
			}
		}
	}

	s_tu.headMin     = (int)Com_Clamp(0, 500, vg_Fun_GetInt("vg_fun_headshot_min", 0));
	s_tu.adrenaline  = (int)Com_Clamp(0, 100, vg_Fun_GetInt("vg_fun_adrenaline_damage", 50));
	s_tu.regenLow    = (int)Com_Clamp(0, 50, vg_Fun_GetInt("vg_fun_medicregen", 3));
	s_tu.regenHigh   = (int)Com_Clamp(0, 50, vg_Fun_GetInt("vg_fun_medicregen_high", 2));
	s_tu.regenPause  = (int)Com_Clamp(0, 60000, vg_Fun_GetInt("vg_fun_medicregen_pause", 0));
	s_tu.cabHealth   = 1000 * (int)Com_Clamp(1, 600, vg_Fun_GetInt("vg_fun_cabinet_health", 10));
	s_tu.cabAmmo     = 1000 * (int)Com_Clamp(1, 600, vg_Fun_GetInt("vg_fun_cabinet_ammo", 60));
	s_tu.stamina     = (int)(Com_Clamp(0.0f, 10.0f, vg_Fun_GetFloat("vg_fun_stamina", 1.0f)) * 100.0f + 0.5f);
	s_tu.reflect     = Com_Clamp(0.0f, 5.0f, vg_Fun_GetFloat("vg_fun_reflect", 0.0f));
	s_tu.reflectMask = vg_Fun_GetInt("vg_fun_reflect_weapons", 31) & VG_RF_ALL;
	s_tu.hitVolume   = vg_Fun_GetInt("vg_fun_hitvolume", 0) ? qtrue : qfalse;
	/* Trickjump: a course time must not depend on the server's stamina
	 * setting (same rule as air control and slides, g_vg_funmove.c). */
	if (vg_ModeTrickjump_Running())
	{
		s_tu.stamina = 100;
	}
}

/**
 * @brief Weapon group of a means of death, -1 for everything the settings
 *        do not cover (own settings exist for the Venom, trip mines,
 *        poison, falling, ...). *rep is a weapon whose table row holds the
 *        group's stock numbers.
 */
static int vg_TU_GroupOf(meansOfDeath_t mod, weapon_t *rep)
{
	switch (mod)
	{
	case MOD_KNIFE:
	case MOD_KNIFE_KABAR:
		*rep = WP_KNIFE;
		return VG_DG_KNIFE;
	case MOD_STEN:
	case MOD_MP34:
		*rep = WP_STEN;
		return VG_DG_STEN;
	case MOD_FG42:
		*rep = WP_FG42;
		return VG_DG_FG42;
	case MOD_FG42SCOPE:
		*rep = WP_FG42_SCOPE;
		return VG_DG_FG42SCOPE;
	case MOD_LUGER:
	case MOD_COLT:
	case MOD_SILENCER:
	case MOD_SILENCED_COLT:
	case MOD_AKIMBO_COLT:
	case MOD_AKIMBO_LUGER:
	case MOD_AKIMBO_SILENCEDCOLT:
	case MOD_AKIMBO_SILENCEDLUGER:
		*rep = WP_LUGER;
		return VG_DG_PISTOL;
	case MOD_MP40:
	case MOD_THOMPSON:
		*rep = WP_MP40;
		return VG_DG_SMG;
	case MOD_VG_PPSH:
		*rep = WP_VG_PPSH;
		return VG_DG_PPSH;
	case MOD_MOBILE_MG42:
	case MOD_MOBILE_BROWNING:
		*rep = WP_MOBILE_MG42;
		return VG_DG_MG;
	case MOD_MACHINEGUN:
	case MOD_BROWNING:
	case MOD_MG42:
		*rep = WP_DUMMY_MG42;
		return VG_DG_EMPLACED;
	case MOD_K43:
	case MOD_GARAND:
	case MOD_KAR98:
	case MOD_CARBINE:
		*rep = WP_K43;
		return VG_DG_RIFLE;
	case MOD_K43_SCOPE:
	case MOD_GARAND_SCOPE:
		*rep = WP_K43_SCOPE;
		return VG_DG_SNIPER;
	case MOD_FLAMETHROWER:
		*rep = WP_FLAMETHROWER;
		return VG_DG_FLAMER;
	case MOD_GRENADE_LAUNCHER:
	case MOD_GRENADE_PINEAPPLE:
		*rep = WP_GRENADE_LAUNCHER;
		return VG_DG_GRENADE;
	case MOD_GPG40:
	case MOD_M7:
		*rep = WP_GPG40;
		return VG_DG_RIFLENADE;
	case MOD_LANDMINE:
		*rep = WP_LANDMINE;
		return VG_DG_LANDMINE;
	case MOD_SATCHEL:
		*rep = WP_SATCHEL;
		return VG_DG_SATCHEL;
	case MOD_PANZERFAUST:
	case MOD_BAZOOKA:
		*rep = WP_PANZERFAUST;
		return VG_DG_PANZER;
	case MOD_MORTAR:
	case MOD_MORTAR2:
		*rep = WP_MORTAR_SET;
		return VG_DG_MORTAR;
	case MOD_DYNAMITE:
		*rep = WP_DYNAMITE;
		return VG_DG_DYNAMITE;
	case MOD_AIRSTRIKE:
		*rep = WP_AIRSTRIKE;
		return VG_DG_AIRSTRIKE;
	case MOD_ARTY:
		*rep = WP_ARTY;
		return VG_DG_ARTILLERY;
	default:
		return -1;
	}
}

int vg_Tune_Damage(gentity_t *targ, gentity_t *inflictor, gentity_t *attacker, meansOfDeath_t mod, int damage)
{
	weapon_t rep = WP_NONE;
	int      group, own;
	float    ownRadius;

	/* The bundle grenade has settings of its own, and it is the one
	 * weapon that also has a number for vehicles (g_vg_fun_arsenal.c). */
	if (mod == MOD_VG_BUNDLE && !s_tu.reflecting)
	{
		return vg_FunBundle_Damage(targ, damage);
	}
	/* So has the bouncing mine, for players (g_vg_fun_kinds.c). What it does
	 * to anything else stays the landmine's. */
	if (mod == MOD_LANDMINE && !s_tu.reflecting && targ->client && vg_FunKinds_Blast(&own, &ownRadius))
	{
		return vg_BN_Damage(damage, GetWeaponTableData(WP_LANDMINE)->splashDamage, own);
	}
	/* A reflected hit already has the right number. */
	if (!s_tu.anyDamage || s_tu.reflecting || !targ->client)
	{
		return damage;
	}
	group = vg_TU_GroupOf(mod, &rep);
	if (group < 0 || s_tu.dmg[group] < 0)
	{
		return damage;
	}
	/* MOD_KNIFE is borrowed by the thrown knife (the knife itself hits,
	 * not the player) and by the pliers war; both have their own cvars. */
	if (group == VG_DG_KNIFE
	    && (inflictor != attacker || !attacker->client
	        || !(GetWeaponTableData(attacker->client->ps.weapon)->type & WEAPON_TYPE_MELEE)))
	{
		return damage;
	}
	return vg_TU_Scale(damage,
	                   GetWeaponTableData(rep)->splashDamage > 0 && vg_TU_Group(group)->radiusCvar
	                   ? GetWeaponTableData(rep)->splashDamage : GetWeaponTableData(rep)->damage,
	                   s_tu.dmg[group]);
}

float vg_Tune_PlayerRadius(meansOfDeath_t mod, float radius)
{
	weapon_t rep = WP_NONE;
	int      group, own;
	float    ownRadius;

	if (mod == MOD_VG_BUNDLE)
	{
		return vg_FunBundle_PlayerRadius();
	}
	if (mod == MOD_LANDMINE && vg_FunKinds_Blast(&own, &ownRadius))
	{
		return ownRadius;
	}
	if (!s_tu.anyDamage)
	{
		return radius;
	}
	group = vg_TU_GroupOf(mod, &rep);
	if (group < 0)
	{
		return radius;
	}
	return vg_TU_Radius(radius, GetWeaponTableData(rep)->splashRadius, s_tu.radius[group]);
}

int vg_Tune_Headshot(int stockHead)
{
	return vg_TU_Headshot(stockHead, s_tu.headMin);
}

int vg_Tune_Adrenaline(int take)
{
	/* 50 is the stock line, bit for bit. */
	return s_tu.adrenaline == 50 ? (int)(take * .5f) : take * s_tu.adrenaline / 100;
}

int vg_Tune_MedicRegen(qboolean high)
{
	return high ? s_tu.regenHigh : s_tu.regenLow;
}

qboolean vg_Tune_SelfHealPaused(gentity_t *ent)
{
	return (s_tu.regenPause > 0 && ent->client->sess.playerType == PC_MEDIC
	        && ent->client->lasthurt_time > 0
	        && level.time - ent->client->lasthurt_time < s_tu.regenPause) ? qtrue : qfalse;
}

int vg_Tune_CabinetTime(qboolean ammo)
{
	/* A cabinet can think before the first refresh of the map. */
	int t = ammo ? s_tu.cabAmmo : s_tu.cabHealth;

	return t > 0 ? t : (ammo ? 60000 : 10000);
}

int vg_Tune_StaminaPercent(void)
{
	return s_tu.stamina;
}

void vg_Tune_AppendConfigstring(char *info, int size)
{
	(void)size;
	/* Only while it differs from stock: an empty value removes the key,
	 * and CS_VG_FUN has little room left (MAX_INFO_STRING). */
	Info_SetValueForKey(info, "vgsr", s_tu.stamina != 100 ? va("%d", s_tu.stamina) : "");
}

int vg_Tune_HitParm(int hitType, int take)
{
	/* The level is only sent when the server allows it: how much damage a
	 * hit did is information a cup client does not get. */
	return s_tu.hitVolume ? (hitType | (vg_TU_HitLevel(take) << 2)) : hitType;
}

/**
 * @brief Reflect bit of a means of death, 0 = never reflected.
 */
static int vg_TU_ReflectBit(meansOfDeath_t mod)
{
	weapon_t rep;
	int      group;

	switch (mod)
	{
	case MOD_BACKSTAB:
		return VG_RF_KNIVES;
	case MOD_VG_TRIPMINE:
		return VG_RF_MINES;
	case MOD_VENOM:
		return VG_RF_GUNS;
	case MOD_VG_BUNDLE:
		return VG_RF_GRENADES;
	default:
		group = vg_TU_GroupOf(mod, &rep);
		return group < 0 ? 0 : vg_TU_Group(group)->reflectBit;
	}
}

void vg_Tune_Reflect(gentity_t *targ, gentity_t *attacker, meansOfDeath_t mod, int damage)
{
	int back;

	/* The caller has checked "same team" (which is never true in a
	 * free-for-all mode). The flag makes a loop impossible: the damage
	 * that comes back is a hit of the shooter on himself. */
	if (s_tu.reflect <= 0.0f || s_tu.reflecting || damage <= 0
	    || !targ->client || !attacker || !attacker->client || targ == attacker
	    || attacker->health <= 0 || !(s_tu.reflectMask & vg_TU_ReflectBit(mod)))
	{
		return;
	}
	back = vg_TU_Reflect(damage, s_tu.reflect);
	if (g_developer.integer)
	{
		G_Printf("VG_Reflect: shooter=%d target=%d damage=%d back=%d mod=%s\n",
		         (int)(attacker - g_entities), (int)(targ - g_entities), damage, back, GetMODTableData(mod)->modName);
	}
	s_tu.reflecting = qtrue;
	G_Damage(attacker, attacker, attacker, NULL, NULL, back, DAMAGE_NO_KNOCKBACK, mod);
	s_tu.reflecting = qfalse;
}

void vg_Tune_AddInfo(char *buf, int size)
{
#define VG_TU_ADD(text) \
	do { if (buf[0]) { Q_strcat(buf, size, ", "); } Q_strcat(buf, size, (text)); } while (0)

	if (s_tu.anyDamage || s_tu.headMin > 0 || s_tu.adrenaline != 50)
	{
		VG_TU_ADD(vg_Tr("changed weapon damage"));
	}
	if (s_tu.reflect > 0.0f)
	{
		VG_TU_ADD(vg_Tr("team damage hits back x%.1f", (double)s_tu.reflect));
	}
	if (s_tu.regenLow != 3 || s_tu.regenHigh != 2 || s_tu.regenPause > 0)
	{
		VG_TU_ADD(vg_Tr("changed medic healing"));
	}
	if (s_tu.stamina != 100)
	{
		VG_TU_ADD(vg_Tr("stamina recharge x%.1f", (double)s_tu.stamina / 100.0));
	}
#undef VG_TU_ADD
}
