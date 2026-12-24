/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * bg_vg_rules.h - SDK-free core of the small play rules (v0.26):
 * a table of cvars with defaults and limits, the packed values the client
 * predicts with, and the few sums that need more than one line.
 *
 * Why one table: these are about sixty small switches. With name, default
 * and limits in one place the registration, the clamping, the map-setting
 * check in the tests and the documentation cannot drift apart. The game
 * code asks vg_Rule(VG_RL_...) and gets the stock value in cup mode.
 *
 * Every default is the stock game, bit for bit.
 *
 * Clean-room note: other ET mods have switches like these. Only the ideas
 * and their public server manuals were used, no foreign code.
 *
 * This file must not include any SDK header.
 */

#ifndef VANGUARD_GAME_BG_VG_RULES_H
#define VANGUARD_GAME_BG_VG_RULES_H

/** The order is the order of the table in bg_vg_rules.c. */
typedef enum
{
	/* damage between and to players */
	VG_RL_FF_LANDMINES = 0,    /* 1: landmines hurt team mates with friendly fire off  */
	VG_RL_FF_TRIPMINES,        /* 1: trip mines too                                    */
	VG_RL_FF_BOOST,            /* 1: team mates' blasts push with friendly fire off     */
	VG_RL_SELFDAMAGE,          /* 0: players cannot hurt themselves                    */
	VG_RL_PLAYERDAMAGE,        /* 0: players cannot hurt each other                    */
	VG_RL_INSTAGIB_DAMAGE,     /* 0: just lethal; else at least this much              */
	VG_RL_KNIFE_GIB,           /* 1: a stab gibs a body                                */
	VG_RL_GIB_DAMAGE,          /* damage a body takes before it is gone (stock 113)    */
	/* mines and dynamite */
	VG_RL_LANDMINE_TEAM,       /* who sets off / defuses own mines: 0 stock, 1, 2      */
	VG_RL_TRIPMINE_TEAM,       /* 1: own trip mines go off for team mates too          */
	VG_RL_DYNAMITE_DEFUSE,     /* 0: own team cannot defuse its dynamite               */
	VG_RL_DYNAMITE_TIMER,      /* 0 off, 1 own team, 2 enemy sees it without the time  */
	VG_RL_MINESPOT,            /* range in which battle sense 4 reveals mines          */
	/* medic */
	VG_RL_MEDIC_OWNPACKS,      /* 0 never, 1 stock, 2 heal but do not cure poison      */
	VG_RL_MEDIC_FULLREVIVE,    /* 1: a first aid 4 medic is always revived to full     */
	VG_RL_MEDIC_AKIMBO,        /* 0: medics get one pistol                             */
	VG_RL_MEDIC_SMG,           /* 0: medics spawn with a pistol only                   */
	VG_RL_MEDIC_ADRENALINE,    /* 0: no adrenaline syringe for medics                  */
	VG_RL_ADRENALINE_CHARGE,   /* percent of the charge bar it costs                   */
	/* field ops */
	VG_RL_AIRSTRIKE_REFUND,    /* percent of the charge back when it is aborted        */
	VG_RL_AIRSTRIKE_TEAMBLOCK, /* 0: team mates over the smoke do not block it         */
	VG_RL_AIRSTRIKE_SKILL,     /* signals level from which no player blocks it, 0 none */
	VG_RL_AIRSTRIKE_NOTICE,    /* 1: everyone reads who blocked it                     */
	VG_RL_AIRSTRIKE_XP,        /* battle sense XP for the enemy who blocked it         */
	VG_RL_AMMOPACK_HELMET,     /* 1: ammo packs give the helmet back                   */
	/* weapons */
	VG_RL_SOLDIER_PISTOL,      /* 1: with the SMG as side arm he keeps his pistol      */
	VG_RL_SOLDIER_SMG,         /* 0: no MP40 / Thompson as the soldier's main weapon   */
	VG_RL_SMG_CHOICE,          /* 1: both SMGs in the limbo menu of both teams         */
	VG_RL_SMG_RATE,            /* percent, fire rate of the hand-held SMGs             */
	VG_RL_MORTAR_SIZE,         /* half width of a mortar shell, 0 stock                */
	VG_RL_DROP_AMMO,           /* 1: a dropped weapon carries its spare ammo           */
	VG_RL_DROP_HINT,           /* 1: picking up tells the ammo, empty weapons are told */
	/* covert ops */
	VG_RL_COVERT_SPREAD,       /* percent, scoped spread of a level 4 covert ops       */
	VG_RL_SATCHEL_SWITCH,      /* 1: back to the main weapon after the blast           */
	VG_RL_DISGUISE_DAMAGE,     /* percent of direct damage he takes in disguise        */
	VG_RL_DISGUISE_SPLASH,     /* percent of blast damage he takes in disguise         */
	VG_RL_DISGUISE_SEEN,       /* 0: silent shots seen by an enemy keep the uniform    */
	VG_RL_DISGUISE_LOUD,       /* 0: loud weapons keep the uniform                     */
	VG_RL_DISGUISE_MG,         /* 0: a mounted gun keeps the uniform                   */
	VG_RL_DISGUISE_ANY,        /* 1: any weapon gives him away when an enemy looks     */
	VG_RL_SMOKE_XP,            /* XP when his smoke covers a revive or dynamite        */
	/* /kill, spawn, teams */
	VG_RL_KILL_CHARGE,         /* percent of the charge bar after /kill, -1 stock      */
	VG_RL_KILL_POISONED,       /* 0: no /kill while poisoned                           */
	VG_RL_KILL_MAX,            /* /kill per map, -1 no limit                           */
	VG_RL_SPAWNSHIELD,         /* seconds                                              */
	VG_RL_SPAWNSHIELD_FIRE,    /* 0: the first shot ends it                            */
	VG_RL_TEAMCHANGE_FREE,     /* 1: one team change per life without dying            */
	VG_RL_OBJECTIVE_DROPS,     /* times a player may drop the objective per life, 0 no limit */
	/* movement, fun */
	VG_RL_JUMP_STAMINA,        /* percent of stamina needed to jump                    */
	VG_RL_DEATHPACK_SPEED,     /* speed of the packs a dead medic / field ops drops    */
	VG_RL_GOOMBA_TEAM,         /* 1: goomba stomps hurt team mates                     */
	VG_RL_GOOMBA_SELF,         /* percent of the fall damage the stomper takes         */
	VG_RL_GOOMBA_GIB,          /* 1: a stomp always gibs                               */
	VG_RL_REVIVE_NOTICE,       /* 1: revives are announced                             */
	/* hit sounds, server side */
	VG_RL_HITSOUND_WOUNDED,    /* 0: none for shots at a body on the ground            */
	VG_RL_HITSOUND_BLAST,      /* 0: none for explosives                               */
	VG_RL_HITSOUND_TEAM,       /* 0: none for team mates                               */
	/* kills and deaths */
	VG_RL_KILL_HEALTH,         /* health points for killing an enemy                   */
	VG_RL_DEATHNADE,           /* percent, chance that the dead drops a live grenade   */
	/* classes */
	VG_RL_SWITCH_SPEED,        /* percent, speed of changing the weapon                */
	VG_RL_BREATH,              /* seconds of air under water                           */
	VG_RL_REVIVE_ALL,          /* seconds everybody needs to revive with activate, 0 off */
	VG_RL_REVIVE_ALL_HEALTH,   /* percent of full health after such a revive           */
	VG_RL_CABINET_REFILL,      /* percent of a cabinet one pack fills, 0 off           */
	VG_RL_DISGUISE_VOICE,      /* 1: in disguise his calls for a medic / ammo go to the enemy */
	VG_RL_HEALTH_SOLDIER,      /* full health of the class, 0 stock                    */
	VG_RL_HEALTH_MEDIC,
	VG_RL_HEALTH_ENGINEER,
	VG_RL_HEALTH_FIELDOPS,
	VG_RL_HEALTH_COVERTOPS,
	VG_RL_TANK_WAIT,           /* seconds before he may man a tank gun again           */
	/* respawn time */
	VG_RL_SPAWNTIME_PLAYERS,   /* players for the map's full respawn time, 0 off       */
	VG_RL_SPAWNTIME_MIN,       /* percent of it on an empty server                     */
	/* on the player's screen */
	VG_RL_GRENADE_WARN,        /* units in which a live grenade is shown, 0 off        */
	VG_RL_ARTILLERY_WARN,      /* 1: warned in the area of the own team's bombs        */
	VG_RL_WOUNDED_NAMES,       /* 1: medics see the names of wounded team mates        */
	VG_RL_AMMO_VIEW,           /* 1: field ops see the ammo of the team mate they aim at */
	VG_RL_COUNT
} vg_rule_t;

typedef struct
{
	const char *cvar;
	int        def;        /* the stock game */
	int        min;
	int        max;
} vg_ruleDef_t;

/** @brief Row of the table; row 0 for a number outside it. */
const vg_ruleDef_t *vg_RL_Def(int rule);

/** @brief Value inside the rule's limits. */
int vg_RL_Clamp(int rule, int value);

/* ------------------------------------------------------------------ */
/* What the client predicts with                                       */
/* ------------------------------------------------------------------ */

/** Key in CS_VG_FUN; only present while one of the values is not stock. */
#define VG_RL_CS_KEY "vgrl"

typedef struct
{
	int smgRate;           /* percent */
	int jumpStamina;       /* percent */
	int adrenalineCharge;  /* percent */
	int smgChoice;
	int satchelSwitch;
	int gunShowsHim;       /* 1 = manning a mounted gun takes the uniform (stock) */
	int switchSpeed;       /* percent */
	int breath;            /* seconds */
	int grenadeWarn;       /* units, 0 = off */
	int woundedNames;
} vg_rulesPm_t;

void vg_RL_PmDefault(vg_rulesPm_t *p);

/**
 * @brief Pack for the configstring.
 * @return length, 0 = everything is stock (then the key is not sent)
 */
int vg_RL_PmPack(const vg_rulesPm_t *p, char *out, int size);

/** @brief Unpack; no text or a broken one gives the stock values. */
void vg_RL_PmUnpack(const char *text, vg_rulesPm_t *p);

/** @brief Time between two shots at a fire rate in percent, at least 10 ms. */
int vg_RL_ShotTime(int stockMs, int ratePercent);

/* ------------------------------------------------------------------ */
/* Sums                                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Does this player set off a landmine?
 * @param rule      vg_fun_landmine_team
 * @param sameTeam  the mine belongs to his team
 * @param engineer  he is an engineer
 * @param owner     he planted it
 */
int vg_RL_MineTriggers(int rule, int sameTeam, int engineer, int owner);

/** @brief May he defuse it? Enemy mines always. */
int vg_RL_MineDefuse(int rule, int sameTeam, int owner);

/** Why a covert ops would lose the uniform. */
typedef enum
{
	VG_DS_NEVER = 0,   /* a weapon that never gives him away (knife, smoke ...) */
	VG_DS_SILENT,      /* only when an enemy sees it                            */
	VG_DS_LOUD,        /* always                                                */
	VG_DS_MOUNTED      /* mounted gun                                           */
} vg_disguiseShot_t;

/** @brief Does the shot take the uniform? The four rules as set. */
int vg_RL_DisguiseLost(int shot, int seen, int ruleSeen, int ruleLoud, int ruleMounted, int ruleAny);

/**
 * @brief class weapon time that leaves the charge bar at percent.
 * @param now         level time
 * @param chargeTime  time for a full bar
 */
int vg_RL_ChargeStart(int now, int chargeTime, int percent);

/**
 * @brief Respawn time for the players who are here (vg_fun_spawntime_*).
 * @param stockMs     the map's time
 * @param fullAt      players for the full time, 0 = off
 * @param minPercent  share of it with nobody here; in between it grows evenly
 * @return whole seconds in ms, at least one, never more than the map's time
 */
int vg_RL_SpawnTime(int stockMs, int players, int fullAt, int minPercent);

/**
 * @brief Is a point near a line of bombs? All in the plane, height does not count.
 * @param px,py  the point, ax,ay the start of the line, dx,dy its length
 */
int vg_RL_NearLine(float px, float py, float ax, float ay, float dx, float dy, float range);

/** @brief Percent of a value, rounded down, 100 = unchanged bit for bit. */
int vg_RL_Percent(int value, int percent);

#endif /* VANGUARD_GAME_BG_VG_RULES_H */
