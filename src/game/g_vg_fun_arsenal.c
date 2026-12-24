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
 * g_vg_fun_arsenal.c - server side of the two extra fun mode weapons.
 * Rules and settings: bg_vg_arsenal.h, client: cg_vg_arsenal.c,
 * description: docs/VG_FUN_MODE.md "PPSh and bundle grenade".
 *
 * PPSh: a primary weapon like the MP40. The class table decides who gets
 * it (bg_vg_arsenal_table.c), so nothing here hands it out.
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

	int on, classes, engineer, heavy, count, cooldown;
	int damage, radius, vehicle, tank;

	/* Per player: does this life's loadout include the bundle grenade,
	 * and when does the next one arrive (0 = none is due)? */
	qboolean life[MAX_CLIENTS];
	int      next[MAX_CLIENTS];
	qboolean thrown[MAX_CLIENTS];   /* he has used one in this life */
	int      left[MAX_CLIENTS];     /* how many he has */
} s_ar;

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
	Com_Memset(&s_ar, 0, sizeof(s_ar));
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
	vg_BG_SmgApply(vg_Rules_Pm()->smgChoice);   /* vg_fun_smg_choice */
	vg_BG_PpshApply(&s_ar.ppsh);

	s_ar.on       = fun && vg_Fun_GetInt("vg_fun_bundle", 0);
	s_ar.classes  = vg_Fun_GetInt("vg_fun_bundle_classes", 1);
	s_ar.engineer = vg_Fun_GetInt("vg_fun_bundle_engineer", 3);
	s_ar.heavy    = vg_Fun_GetInt("vg_fun_bundle_heavy", 4);
	s_ar.count    = (int)Com_Clamp(1, 10, vg_Fun_GetInt("vg_fun_bundle_count", 1));
	s_ar.cooldown = (int)Com_Clamp(0, 600, vg_Fun_GetInt("vg_fun_bundle_cooldown", 60)) * 1000;
	s_ar.damage   = (int)Com_Clamp(0, 1000, vg_Fun_GetInt("vg_fun_bundle_damage", 400));
	s_ar.radius   = (int)Com_Clamp(1, 1000, vg_Fun_GetInt("vg_fun_bundle_radius", 300));
	s_ar.vehicle  = (int)Com_Clamp(0, 10000, vg_Fun_GetInt("vg_fun_bundle_vehicledamage", 600));
	s_ar.tank     = (int)Com_Clamp(0, 10000, vg_Fun_GetInt("vg_fun_bundle_tankdamage", 250));
}

void vg_FunArsenal_AppendConfigstring(char *info, int size)
{
	char      packed[64];
	vg_ppsh_t def;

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
}

void vg_FunArsenal_AddInfo(char *buf, int size)
{
	if (s_ar.ppshOn)
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, vg_Tr("PPSh"));
	}
	if (s_ar.on)
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, vg_Tr("bundle grenades"));
	}
}

/* ------------------------------------------------------------------ */
/* Bundle grenade                                                     */
/* ------------------------------------------------------------------ */

static qboolean vg_BN_Allowed(const gclient_t *cl)
{
	return s_ar.on && vg_BN_Earned(s_ar.classes, cl->sess.playerType,
	                               cl->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION], s_ar.engineer,
	                               cl->sess.skill[SK_HEAVY_WEAPONS], s_ar.heavy);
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
void vg_FunBundle_Spawn(gclient_t *client)
{
	int num = client->ps.clientNum;
	int n   = s_ar.thrown[num] ? s_ar.left[num] : s_ar.count;

	s_ar.life[num] = qfalse;
	/* Omni-bot has no such weapon and would only carry it around. */
	if (g_entities[num].r.svFlags & SVF_BOT)
	{
		return;
	}
	/* Also while it is switched off: an admin who switches it on does not
	 * have to wait for the next spawn. */
	s_ar.life[num] = qtrue;
	if (n > 0 && vg_BN_Allowed(client))
	{
		AddWeaponToPlayer(client, WP_VG_BUNDLE, 0, n, qfalse);
	}
}

/*
 * The loadout is also built anew in the middle of a life: on a revive, a
 * class change (vg_fun_classsteal) and an XP reset. None of them may hand
 * out fresh grenades, so only a real spawn starts over.
 */
void vg_FunBundle_NewLife(gclient_t *client)
{
	int num = client->ps.clientNum;

	s_ar.next[num]   = 0;
	s_ar.left[num]   = 0;
	s_ar.thrown[num] = qfalse;
}

void vg_FunArsenal_ClientThink(gentity_t *ent)
{
	gclient_t *cl = ent->client;
	int       num = (int)(ent - g_entities), have;

	/* Back to cup mode in the middle of a life. */
	if (COM_BitCheck(cl->ps.weapons, WP_VG_PPSH) && !vg_Fun_IsActive())
	{
		vg_Arsenal_Strip(ent, WP_VG_PPSH);
	}
	if (!s_ar.on || !s_ar.life[num])
	{
		if (COM_BitCheck(cl->ps.weapons, WP_VG_BUNDLE))
		{
			vg_Arsenal_Strip(ent, WP_VG_BUNDLE);
		}
		return;
	}
	if (ent->health <= 0 || (cl->ps.pm_flags & PMF_LIMBO))
	{
		return;
	}
	have           = COM_BitCheck(cl->ps.weapons, WP_VG_BUNDLE) ? cl->ps.ammoclip[WP_VG_BUNDLE] : 0;
	s_ar.left[num] = have;
	if (!have)
	{
		/* The last one is thrown. While it is still selected the client
		 * is about to switch by itself (EV_NOAMMO). */
		if (cl->ps.weapon != WP_VG_BUNDLE)
		{
			COM_BitClear(cl->ps.weapons, WP_VG_BUNDLE);
		}
	}
	if (!vg_BN_Allowed(cl))
	{
		return;
	}
	/* A player who reaches the level in this life gets his first one. */
	if (!have && !s_ar.next[num])
	{
		if (!s_ar.thrown[num])
		{
			AddWeaponToPlayer(cl, WP_VG_BUNDLE, 0, s_ar.count, qfalse);
		}
		return;
	}
	if (vg_BN_Arrives(have, s_ar.count, s_ar.next[num], level.time))
	{
		AddWeaponToPlayer(cl, WP_VG_BUNDLE, 0, have + 1, qfalse);
		s_ar.next[num] = (have + 1 < s_ar.count && s_ar.cooldown) ? level.time + s_ar.cooldown : 0;
	}
}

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
		         s_ar.next[num] ? (s_ar.next[num] - level.time) / 1000 : 0);
	}
	return m;
}

void vg_FunBundle_Used(gclient_t *client)
{
	int num = client->ps.clientNum;

	s_ar.thrown[num] = qtrue;
	s_ar.left[num]   = client->ps.ammoclip[WP_VG_BUNDLE];
	if (s_ar.cooldown && !s_ar.next[num])
	{
		s_ar.next[num] = level.time + s_ar.cooldown;
	}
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
