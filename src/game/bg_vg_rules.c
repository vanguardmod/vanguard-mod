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
 * bg_vg_rules.c - see bg_vg_rules.h.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_rules.h"

/* Name, stock value, limits. The order is vg_rule_t. */
static const vg_ruleDef_t s_rules[VG_RL_COUNT] =
{
	{ "vg_fun_ff_landmines",       0,   0,  1    },
	{ "vg_fun_ff_tripmines",       0,   0,  1    },
	{ "vg_fun_ff_boost",           0,   0,  1    },
	{ "vg_fun_selfdamage",         1,   0,  1    },
	{ "vg_fun_playerdamage",       1,   0,  1    },
	{ "vg_fun_instagib_damage",    0,   0,  1000 },
	{ "vg_fun_knife_gib",          0,   0,  1    },
	{ "vg_fun_gib_damage",         113, 1,  174  },
	{ "vg_fun_landmine_team",      0,   0,  2    },
	{ "vg_fun_tripmine_team",      0,   0,  1    },
	{ "vg_fun_dynamite_defuse",    1,   0,  1    },
	{ "vg_fun_dynamite_timer",     0,   0,  2    },
	{ "vg_fun_minespot",           0,   0,  2048 },
	{ "vg_fun_medic_ownpacks",     1,   0,  2    },
	{ "vg_fun_medic_fullrevive",   0,   0,  1    },
	{ "vg_fun_medic_akimbo",       1,   0,  1    },
	{ "vg_fun_medic_smg",          1,   0,  1    },
	{ "vg_fun_medic_adrenaline",   1,   0,  1    },
	{ "vg_fun_adrenaline_charge",  100, 0,  100  },
	{ "vg_fun_airstrike_refund",   0,   0,  100  },
	{ "vg_fun_airstrike_teamblock", 1,  0,  1    },
	{ "vg_fun_airstrike_skill",    0,   0,  4    },
	{ "vg_fun_airstrike_notice",   0,   0,  1    },
	{ "vg_fun_airstrike_xp",       0,   0,  50   },
	{ "vg_fun_ammopack_helmet",    0,   0,  1    },
	{ "vg_fun_soldier_pistol",     0,   0,  1    },
	{ "vg_fun_soldier_smg",        1,   0,  1    },
	{ "vg_fun_smg_choice",         0,   0,  1    },
	{ "vg_fun_smg_rate",           100, 25, 400  },
	{ "vg_fun_mortar_size",        0,   0,  32   },
	{ "vg_fun_weapon_dropammo",    0,   0,  1    },
	{ "vg_fun_weapon_ammohint",    0,   0,  1    },
	{ "vg_fun_covert_spread",      100, 0,  100  },
	{ "vg_fun_satchel_switch",     0,   0,  1    },
	{ "vg_fun_disguise_damage",    100, 0,  100  },
	{ "vg_fun_disguise_splash",    100, 0,  100  },
	{ "vg_fun_disguise_seen",      1,   0,  1    },
	{ "vg_fun_disguise_loud",      1,   0,  1    },
	{ "vg_fun_disguise_mg",        1,   0,  1    },
	{ "vg_fun_disguise_any",       0,   0,  1    },
	{ "vg_fun_smoke_xp",           0,   0,  50   },
	{ "vg_fun_kill_charge",        -1,  -1, 100  },
	{ "vg_fun_kill_poisoned",      1,   0,  1    },
	{ "vg_fun_kill_max",           -1,  -1, 1000 },
	{ "vg_fun_spawnshield",        3,   0,  30   },
	{ "vg_fun_spawnshield_fire",   1,   0,  1    },
	{ "vg_fun_teamchange_free",    0,   0,  1    },
	{ "vg_fun_objective_drops",    0,   0,  100  },
	{ "vg_fun_jump_stamina",       0,   0,  100  },
	{ "vg_fun_deathpack_speed",    100, 0,  1000 },
	{ "vg_fun_goomba_team",        0,   0,  1    },
	{ "vg_fun_goomba_self",        100, 0,  100  },
	{ "vg_fun_goomba_gib",         0,   0,  1    },
	{ "vg_fun_revive_notice",      0,   0,  1    },
	{ "vg_fun_hitsound_wounded",   1,   0,  1    },
	{ "vg_fun_hitsound_blast",     1,   0,  1    },
	{ "vg_fun_hitsound_team",      1,   0,  1    },
	{ "vg_fun_kill_health",        0,   0,  200  },
	{ "vg_fun_deathnade",          0,   0,  100  },
	{ "vg_fun_switch_speed",       100, 25, 400  },
	/* 30: the air left travels as a signed 16 bit number of ms. */
	{ "vg_fun_breath",             12,  1,  30   },
	{ "vg_fun_revive_all",         0,   0,  30   },
	{ "vg_fun_revive_all_health",  25,  1,  100  },
	{ "vg_fun_cabinet_refill",     0,   0,  100  },
	{ "vg_fun_disguise_voice",     0,   0,  1    },
	{ "vg_fun_health_soldier",     0,   0,  500  },
	{ "vg_fun_health_medic",       0,   0,  500  },
	{ "vg_fun_health_engineer",    0,   0,  500  },
	{ "vg_fun_health_fieldops",    0,   0,  500  },
	{ "vg_fun_health_covertops",   0,   0,  500  },
	{ "vg_fun_tank_wait",          0,   0,  60   },
	{ "vg_fun_spawntime_players",  0,   0,  64   },
	{ "vg_fun_spawntime_min",      50,  10, 100  },
	{ "vg_fun_grenade_warn",       0,   0,  1000 },
	{ "vg_fun_artillery_warn",     0,   0,  1    },
	{ "vg_fun_wounded_names",      0,   0,  1    },
	{ "vg_fun_ammo_view",          0,   0,  1    }
};

const vg_ruleDef_t *vg_RL_Def(int rule)
{
	return &s_rules[rule >= 0 && rule < VG_RL_COUNT ? rule : 0];
}

int vg_RL_Clamp(int rule, int value)
{
	const vg_ruleDef_t *d = vg_RL_Def(rule);

	return value < d->min ? d->min : (value > d->max ? d->max : value);
}

void vg_RL_PmDefault(vg_rulesPm_t *p)
{
	p->smgRate          = 100;
	p->jumpStamina      = 0;
	p->adrenalineCharge = 100;
	p->smgChoice        = 0;
	p->satchelSwitch    = 0;
	p->gunShowsHim      = 1;
	p->switchSpeed      = 100;
	p->breath           = 12;
	p->grenadeWarn      = 0;
	p->woundedNames     = 0;
}

int vg_RL_PmPack(const vg_rulesPm_t *p, char *out, int size)
{
	char         buf[96];
	vg_rulesPm_t d;
	int          n;

	if (size < 1)
	{
		return 0;
	}
	out[0] = 0;
	vg_RL_PmDefault(&d);
	if (!memcmp(&d, p, sizeof(d)))
	{
		return 0;
	}
	/* Ten numbers inside their limits: 34 characters at most. */
	n = sprintf(buf, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", p->smgRate, p->jumpStamina, p->adrenalineCharge, p->smgChoice, p->satchelSwitch, p->gunShowsHim,
	            p->switchSpeed, p->breath, p->grenadeWarn, p->woundedNames);
	if (n >= size)
	{
		return 0;
	}
	memcpy(out, buf, (size_t)n + 1);
	return n;
}

void vg_RL_PmUnpack(const char *text, vg_rulesPm_t *p)
{
	vg_rulesPm_t v;

	vg_RL_PmDefault(p);
	if (!text || !text[0]
	    || sscanf(text, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &v.smgRate, &v.jumpStamina, &v.adrenalineCharge, &v.smgChoice, &v.satchelSwitch, &v.gunShowsHim,
	              &v.switchSpeed, &v.breath, &v.grenadeWarn, &v.woundedNames) != 10)
	{
		return;
	}
	/* The text comes from the server: the same limits as over there. */
	p->smgRate          = vg_RL_Clamp(VG_RL_SMG_RATE, v.smgRate);
	p->jumpStamina      = vg_RL_Clamp(VG_RL_JUMP_STAMINA, v.jumpStamina);
	p->adrenalineCharge = vg_RL_Clamp(VG_RL_ADRENALINE_CHARGE, v.adrenalineCharge);
	p->smgChoice        = v.smgChoice != 0;
	p->satchelSwitch    = v.satchelSwitch != 0;
	p->gunShowsHim      = v.gunShowsHim != 0;
	p->switchSpeed      = vg_RL_Clamp(VG_RL_SWITCH_SPEED, v.switchSpeed);
	p->breath           = vg_RL_Clamp(VG_RL_BREATH, v.breath);
	p->grenadeWarn      = vg_RL_Clamp(VG_RL_GRENADE_WARN, v.grenadeWarn);
	p->woundedNames     = v.woundedNames != 0;
}

int vg_RL_ShotTime(int stockMs, int ratePercent)
{
	int t;

	if (ratePercent == 100 || ratePercent <= 0)
	{
		return stockMs;
	}
	t = stockMs * 100 / ratePercent;
	return t < 10 ? 10 : t;
}

int vg_RL_MineTriggers(int rule, int sameTeam, int engineer, int owner)
{
	if (!sameTeam || rule <= 0)
	{
		return 1;
	}
	return rule == 1 ? (engineer ? 1 : 0) : (owner ? 1 : 0);
}

int vg_RL_MineDefuse(int rule, int sameTeam, int owner)
{
	return (rule < 2 || !sameTeam || owner) ? 1 : 0;
}

int vg_RL_DisguiseLost(int shot, int seen, int ruleSeen, int ruleLoud, int ruleMounted, int ruleAny)
{
	if (ruleAny && seen)
	{
		return 1;
	}
	switch (shot)
	{
	case VG_DS_SILENT:
		return (ruleSeen && seen) ? 1 : 0;
	case VG_DS_LOUD:
		return ruleLoud ? 1 : 0;
	case VG_DS_MOUNTED:
		return ruleMounted ? 1 : 0;
	default:
		return 0;
	}
}

int vg_RL_ChargeStart(int now, int chargeTime, int percent)
{
	if (percent < 0)
	{
		percent = 0;
	}
	if (percent > 100)
	{
		percent = 100;
	}
	/* The bar fills from this moment on; a full one started long ago. */
	return now - chargeTime * percent / 100;
}

int vg_RL_Percent(int value, int percent)
{
	/* Whole numbers on purpose: the mod is built with fast float maths,
	 * where 20 * 50 / 100 comes out as 9.99 and is cut to 9. */
	return percent == 100 ? value : value * percent / 100;
}

int vg_RL_SpawnTime(int stockMs, int players, int fullAt, int minPercent)
{
	int t;

	if (fullAt <= 0 || players >= fullAt || stockMs <= 1000)
	{
		return stockMs;
	}
	if (players < 0)
	{
		players = 0;
	}
	t = stockMs / 100 * (minPercent * fullAt + (100 - minPercent) * players) / fullAt;
	t = t / 1000 * 1000;
	return t < 1000 ? 1000 : t;
}

int vg_RL_NearLine(float px, float py, float ax, float ay, float dx, float dy, float range)
{
	float len = dx * dx + dy * dy, t = 0.0f;

	if (len > 0.0f)
	{
		t = ((px - ax) * dx + (py - ay) * dy) / len;
		t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	}
	px -= ax + t * dx;
	py -= ay + t * dy;
	return px * px + py * py <= range * range;
}
