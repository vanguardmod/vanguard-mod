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
 * bg_vg_blueprint.c — SDK-free Blueprint rules, see bg_vg_blueprint.h
 * for the why. C90 and only <string.h>: qagame and cgame compile it,
 * and tests/blueprint/ builds it with -std=c90 -pedantic -Werror.
 *
 * Portability note: C90 leaves the rounding of "/" and "%" with a
 * negative operand to the compiler. Every division here that can see a
 * negative number (the Foundry meter, yaw, coordinates) works on the
 * absolute value and puts the sign back, so the result is the same on
 * every compiler and in the 32-bit build.
 */

#include <string.h>

#include "bg_vg_blueprint.h"
#include "bg_vg_mode.h"   /* VG_MODE_PH_*: the coarse phase mapping   */
#include "bg_vg_i18n.h"   /* VG_N_: marks the stage names for the .pot */

/* ------------------------------------------------------------------ */
/* Small helpers                                                      */
/* ------------------------------------------------------------------ */

static int vg_bp_clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static int vg_bp_clampDt(int dt)
{
	return vg_bp_clampi(dt, 0, VG_BP_MAX_DT);
}

/* Teams / sides. */

int vg_BP_TeamSide(int team)
{
	if (team == VG_BP_TEAM_AXIS)
	{
		return VG_BP_SIDE_AXIS;
	}
	if (team == VG_BP_TEAM_ALLIES)
	{
		return VG_BP_SIDE_ALLIES;
	}
	return -1;
}

int vg_BP_SideTeam(int side)
{
	if (side == VG_BP_SIDE_AXIS)
	{
		return VG_BP_TEAM_AXIS;
	}
	if (side == VG_BP_SIDE_ALLIES)
	{
		return VG_BP_TEAM_ALLIES;
	}
	return VG_BP_TEAM_NONE;
}

int vg_BP_OtherTeam(int team)
{
	if (team == VG_BP_TEAM_AXIS)
	{
		return VG_BP_TEAM_ALLIES;
	}
	if (team == VG_BP_TEAM_ALLIES)
	{
		return VG_BP_TEAM_AXIS;
	}
	return VG_BP_TEAM_NONE;
}

const char *vg_BP_TeamWord(int team)
{
	if (team == VG_BP_TEAM_AXIS)
	{
		return "axis";
	}
	if (team == VG_BP_TEAM_ALLIES)
	{
		return "allies";
	}
	return "none";
}

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Defaults and ranges = the cvar table of the concept (owner-approved
 * 2026-12-14: dynamite sabotages too, power-on = arm 5 s + 30 s
 * defended countdown; every other default "set by us" stands). Why the
 * main numbers:
 *   - costs 3/4/5/6, build 10/12/14/16 s: late knockdowns hurt more and
 *     the race stretches to the clock in an even game (concept 2.5);
 *   - Foundry tick 10 s, stock cap 6, capture 6 s count-independent: no
 *     zerg capping, the cap forces hauling;
 *   - carry 3, pickup every 0.75 s: several trips per stage;
 *   - shield 30 s, knockdown 1, floor 0: "exactly one level" with a
 *     rebuild window, no sabotage loops;
 *   - respawn 10 s per player, base spawns: fair on asymmetric maps and
 *     a real revive window for "the medic saves the salvage";
 *   - maptime 0: the race has its own clock and ends the map (the Hide
 *     'n Seek reasoning), not the framework's -1.
 * The ranges keep every intermediate of the maths below 2^31 (see the
 * bounds at each function and tests/blueprint/).
 */
static const vg_bp_setting_def_t s_vg_bp_settings[VG_BP_NUM_SETTINGS] =
{
	/* Race and map. */
	{ "vg_mode_bp_rounds",          "1",     0,   20    },
	{ "vg_mode_bp_wins",            "0",     0,   20    },
	{ "vg_mode_bp_roundtime",       "1200",  60,  7200  },
	{ "vg_mode_bp_overtime",        "1",     0,   1     },
	{ "vg_mode_bp_preptime",        "15",    3,   120   },
	{ "vg_mode_bp_endtime",         "10",    3,   60    },
	{ "vg_mode_bp_minplayers",      "2",     2,   64    },
	{ "vg_mode_bp_maptime",         "0",    -1,   1440  },
	{ "vg_mode_bp_nosites",         "1",     0,   1     },
	{ "vg_mode_bp_respawn",         "10",   -1,   60    },
	{ "vg_mode_bp_spawns",          "1",     0,   1     },
	{ "vg_mode_bp_spawnradius",     "800",   100, 4000  },
	/* Stages and building. */
	{ "vg_mode_bp_stages",          "5",     2,   8     },
	{ "vg_mode_bp_cost",            "3",     0,   50    },
	{ "vg_mode_bp_coststep",        "1",     0,   20    },
	{ "vg_mode_bp_buildtime",       "10",    1,   120   },
	{ "vg_mode_bp_buildstep",       "2",     0,   60    },
	{ "vg_mode_bp_buildstack",      "50",    0,   200   },
	{ "vg_mode_bp_buildmax",        "3",     1,   8     },
	{ "vg_mode_bp_chargecost",      "50",    0,   200   },
	{ "vg_mode_bp_builddecay",      "0",     0,   100   },
	{ "vg_mode_bp_powerbuild",      "5",     1,   60    },
	{ "vg_mode_bp_powertime",       "30",    0,   180   },
	{ "vg_mode_bp_powercost",       "0",     0,   50    },
	/* Sabotage. */
	{ "vg_mode_bp_satchel",         "1",     0,   1     },
	{ "vg_mode_bp_dynamite",        "1",     0,   1     },
	{ "vg_mode_bp_knockdown",       "1",     1,   3     },
	{ "vg_mode_bp_sabotagecd",      "30",    0,   300   },
	{ "vg_mode_bp_sabotagefloor",   "0",     0,   7     },
	{ "vg_mode_bp_sabotagemargin",  "32",    0,   256   },
	/* Foundry and salvage. */
	{ "vg_mode_bp_tick",            "10",    1,   120   },
	{ "vg_mode_bp_stockmax",        "6",     1,   50    },
	{ "vg_mode_bp_capturetime",     "6",     1,   60    },
	{ "vg_mode_bp_capturedecay",    "10",    0,   100   },
	{ "vg_mode_bp_contestpause",    "1",     0,   1     },
	{ "vg_mode_bp_carry",           "3",     1,   10    },
	{ "vg_mode_bp_pickupms",        "750",   100, 5000  },
	{ "vg_mode_bp_killdrop",        "1",     0,   5     },
	{ "vg_mode_bp_killdropprot",    "5",     0,   30    },
	{ "vg_mode_bp_droplife",        "30",    5,   300   },
	{ "vg_mode_bp_dropmax",         "24",    1,   64    },
	{ "vg_mode_bp_carrytimeout",    "120",   0,   600   },
	{ "vg_mode_bp_carryspeed",      "100",   50,  150   },
	{ "vg_mode_bp_catchup",         "25",    0,   100   },
	{ "vg_mode_bp_catchupmax",      "75",    0,   300   },
	{ "vg_mode_bp_supplyboost",     "50",    0,   300   },
	{ "vg_mode_bp_supplytime",      "15",    0,   120   },
	{ "vg_mode_bp_supplycap",       "45",    0,   300   },
	/* Zones (defaults for placement). */
	{ "vg_mode_bp_siteradius",      "192",   64,  1024  },
	{ "vg_mode_bp_foundryradius",   "320",   64,  2048  },
	{ "vg_mode_bp_zoneheight",      "192",   64,  1024  },
	/* Loadout, XP, look. */
	{ "vg_mode_bp_mines",           "1",     0,   1     },
	{ "vg_mode_bp_airstrikes",      "1",     0,   1     },
	{ "vg_mode_bp_cleanup",         "1",     0,   1     },
	{ "vg_mode_bp_xp_build",        "5",     0,   100   },
	{ "vg_mode_bp_xp_haul",         "1",     0,   20    },
	{ "vg_mode_bp_xp_sabotage",     "5",     0,   100   },
	{ "vg_mode_bp_xp_capture",      "3",     0,   100   },
	{ "vg_mode_bp_xp_save",         "3",     0,   100   },
	{ "vg_mode_bp_xp_win",          "10",    0,   100   },
	{ "vg_mode_bp_markers",         "1",     0,   1     },
	{ "vg_mode_bp_carriervisible",  "2",     0,   2     },
	{ "vg_mode_bp_victorycam",      "1",     0,   1     },
	/* Appended (index rule, bg_vg_blueprint.h): 2 = catch-up is the
	 * default since the balance pass (see VG_BP_KDM_*). */
	{ "vg_mode_bp_killdropmode",    "2",     0,   2     }
};

const vg_bp_setting_def_t *vg_BP_Setting(int i)
{
	return (i >= 0 && i < VG_BP_NUM_SETTINGS) ? &s_vg_bp_settings[i] : NULL;
}

int vg_BP_Clamp(int i, int value)
{
	const vg_bp_setting_def_t *d = vg_BP_Setting(i);

	if (!d)
	{
		return 0;
	}
	return vg_bp_clampi(value, d->min, d->max);
}

/* ------------------------------------------------------------------ */
/* Words                                                              */
/* ------------------------------------------------------------------ */

const char *vg_BP_PhaseWord(int phase)
{
	static const char *const words[VG_BP_PH_COUNT] =
	{
		"off", "nosites", "wait", "prep", "active", "overtime", "end", "mapend"
	};

	return (phase >= 0 && phase < VG_BP_PH_COUNT) ? words[phase] : "off";
}

int vg_BP_HoldInPlace(int phase)
{
	return phase == VG_BP_PH_PREP;
}

int vg_BP_CoarsePhase(int phase)
{
	switch (phase)
	{
	case VG_BP_PH_NOSITES:
	case VG_BP_PH_WAIT:
		return VG_MODE_PH_WAIT;
	case VG_BP_PH_PREP:
		return VG_MODE_PH_PREP;
	case VG_BP_PH_ACTIVE:
	case VG_BP_PH_OVERTIME:
		return VG_MODE_PH_PLAY;
	case VG_BP_PH_END:
	case VG_BP_PH_MAPEND:
		return VG_MODE_PH_END;
	default:
		return VG_MODE_PH_IDLE;
	}
}

const char *vg_BP_ReasonWord(int reason)
{
	static const char *const words[VG_BP_R_COUNT] =
	{
		"none", "poweron", "stages", "salvage", "hold", "draw", "abort"
	};

	return (reason >= 0 && reason < VG_BP_R_COUNT) ? words[reason] : "none";
}

const char *vg_BP_DropWord(int why)
{
	static const char *const words[VG_BP_DROP_COUNT] =
	{
		"limbo", "death", "cmd", "timeout", "disconnect", "team", "hazard"
	};

	return (why >= 0 && why < VG_BP_DROP_COUNT) ? words[why] : "none";
}

const char *vg_BP_ToolWord(int tool)
{
	if (tool == VG_BP_TOOL_SATCHEL)
	{
		return "satchel";
	}
	if (tool == VG_BP_TOOL_DYNAMITE)
	{
		return "dynamite";
	}
	return "none";
}

/* ------------------------------------------------------------------ */
/* Stages                                                             */
/* ------------------------------------------------------------------ */

/* The names, in the order the build stages take them (concept 2.9);
 * the power-on is always last. VG_N_ marks the msgids for the .pot
 * (the glue sends them with vg_TrStr, the cgame translates them).
 * "Blueprint" and "Foundry" are never translated (owner's pitch), the
 * stage names are. */
static const char *const s_vg_bp_nameMsgid[VG_BP_NUM_NAMES] =
{
	VG_N_("Frame"),
	VG_N_("Walls"),
	VG_N_("Power coupling"),
	VG_N_("Antenna"),
	VG_N_("Bunker"),
	VG_N_("Supply shed"),
	VG_N_("Signal mast"),
	VG_N_("Power-on")
};

static const char *const s_vg_bp_nameWord[VG_BP_NUM_NAMES] =
{
	"frame", "walls", "coupling", "antenna", "bunker", "shed", "mast", "poweron"
};

static int vg_bp_stages(int stages)
{
	return vg_bp_clampi(stages, VG_BP_MIN_STAGES, VG_BP_MAX_STAGES);
}

int vg_BP_StageNameIdx(int k, int stages)
{
	int s = vg_bp_stages(stages);

	if (k < 1 || k > s)
	{
		return -1;
	}
	return k == s ? VG_BP_NAME_POWERON : k - 1;
}

const char *vg_BP_NameMsgid(int nameIdx)
{
	return (nameIdx >= 0 && nameIdx < VG_BP_NUM_NAMES) ? s_vg_bp_nameMsgid[nameIdx] : "";
}

const char *vg_BP_StageName(int k, int stages)
{
	return vg_BP_NameMsgid(vg_BP_StageNameIdx(k, stages));
}

const char *vg_BP_NameWord(int nameIdx)
{
	return (nameIdx >= 0 && nameIdx < VG_BP_NUM_NAMES) ? s_vg_bp_nameWord[nameIdx] : "none";
}

int vg_BP_StageCost(int k, int stages, int cost, int coststep, int powercost)
{
	int s = vg_bp_stages(stages);

	if (k < 1 || k > s)
	{
		return -1;
	}
	if (k == s)
	{
		return vg_BP_Clamp(VG_BP_POWERCOST, powercost);
	}
	return vg_BP_Clamp(VG_BP_COST, cost) + (k - 1) * vg_BP_Clamp(VG_BP_COSTSTEP, coststep);
}

int vg_BP_StageTime(int k, int stages, int buildtime, int buildstep, int powerbuild)
{
	int s = vg_bp_stages(stages);

	if (k < 1 || k > s)
	{
		return -1;
	}
	if (k == s)
	{
		return vg_BP_Clamp(VG_BP_POWERBUILD, powerbuild);
	}
	/* buildtime >= 1 (range), so the result is >= 1: FULL is never 0
	 * and nothing below divides by zero. */
	return vg_BP_Clamp(VG_BP_BUILDTIME, buildtime) + (k - 1) * vg_BP_Clamp(VG_BP_BUILDSTEP, buildstep);
}

int vg_BP_StageFull(int k, int stages, int buildtime, int buildstep, int powerbuild)
{
	int t = vg_BP_StageTime(k, stages, buildtime, buildstep, powerbuild);

	return t > 0 ? t * 1000 * VG_BP_PROG_PER_MS : 0;
}

int vg_BP_Prog20(int prog, int full)
{
	/* full is a multiple of 100 000 (vg_BP_StageFull), so full / 20 is
	 * exact and a progress just below full never shows 20 (full) yet. */
	if (full <= 0 || prog <= 0)
	{
		return 0;
	}
	if (prog >= full)
	{
		return 20;
	}
	return prog / (full / 20);
}

int vg_BP_ProgMille(int prog, int full)
{
	if (full < 1000 || prog <= 0)
	{
		return 0;
	}
	if (prog >= full)
	{
		return 1000;
	}
	return prog / (full / 1000);
}

/* ------------------------------------------------------------------ */
/* Stage pieces (concept 2.8)                                         */
/* ------------------------------------------------------------------ */

#define VG_BP_MDL_CM_SANDBAGS  "models/mapobjects/cmarker/cmarker_sandbags.md3"
#define VG_BP_MDL_SANDBAG45    "models/mapobjects/miltary_trim/sandbag1_45.md3"
#define VG_BP_MDL_SANDBAG45S   "models/mapobjects/miltary_trim/sandbag1_45s.md3"
#define VG_BP_MDL_BARBWIRE     "models/mapobjects/miltary_trim/barbwire.mdc"
#define VG_BP_MDL_SPOOL        "models/mapobjects/spool_sd/spool.md3"
#define VG_BP_MDL_WIRES        "models/mapobjects/spool_sd/wires.md3"
#define VG_BP_MDL_RADAR_BASE   "models/mapobjects/portable_radar_sd/portable_radar_base.md3"
#define VG_BP_MDL_RADAR_BOX    "models/mapobjects/portable_radar_sd/portable_radar_box.md3"
#define VG_BP_MDL_RADAR_TOP    "models/mapobjects/portable_radar_sd/portable_radar_top.md3"
#define VG_BP_RADIO(t, s)      "models/mapobjects/radios_sd/compost" t s ".md3"

/*
 * The piece table. Offsets are first guesses from the model sizes
 * (the stock flag stands in the centre of the site: it is the site
 * anchor itself, drawn by the glue, not a piece); the rig agent tunes
 * them here, in ONE place, with screenshots on all four MVP maps
 * (concept 2.8 "Realistic for the MVP"). Every path was checked in the
 * stock pak0.pk3 file list (2026-12-14). Pieces are non-solid in the
 * MVP (phase 2 "_solid"), so a guess that clips into a wall never
 * blocks a player.
 * Columns: model[ax, al], skin[ax, al], modelOn[ax, al],
 * modelDamaged[ax, al], ofs (forward, left, up), yaw, scale %, flags.
 */
static const vg_bp_piece_t s_vg_bp_pieces[VG_BP_NUM_NAMES][VG_BP_MAX_PIECES] =
{
	/* 0 Frame: the stock construction-marker crates and sandbags in
	 * team colours ("building materials laid out"). */
	{
		{ { VG_BP_MDL_CRATES, VG_BP_MDL_CRATES },
		  { "models/mapobjects/cmarker/axis_crates.skin", "models/mapobjects/cmarker/allied_crates.skin" },
		  { NULL, NULL }, { NULL, NULL }, { -40, 48, 0 }, 30, 100, 0 },
		{ { VG_BP_MDL_CM_SANDBAGS, VG_BP_MDL_CM_SANDBAGS },
		  { "models/mapobjects/cmarker/axis_sandbags.skin", "models/mapobjects/cmarker/allied_sandbags.skin" },
		  { NULL, NULL }, { NULL, NULL }, { -40, -48, 0 }, -20, 100, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	},
	/* 1 Walls: three sandbag walls in a U behind the centre, barbed
	 * wire in front. */
	{
		{ { VG_BP_MDL_SANDBAG45, VG_BP_MDL_SANDBAG45 }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -96, 0, 0 }, 0, 100, 0 },
		{ { VG_BP_MDL_SANDBAG45, VG_BP_MDL_SANDBAG45 }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -64, 80, 0 }, 45, 100, 0 },
		{ { VG_BP_MDL_SANDBAG45, VG_BP_MDL_SANDBAG45 }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -64, -80, 0 }, -45, 100, 0 },
		{ { VG_BP_MDL_BARBWIRE, VG_BP_MDL_BARBWIRE }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { 96, 0, 0 }, 90, 100, 0 }
	},
	/* 2 Power coupling: the closed command-post radio crate (opens at
	 * the power-up, flashes damaged on a sabotage) with a cable spool. */
	{
		{ { VG_BP_RADIO("axis", "closed"), VG_BP_RADIO("allied", "closed") }, { NULL, NULL },
		  { VG_BP_RADIO("axis", "opened"), VG_BP_RADIO("allied", "opened") },
		  { VG_BP_RADIO("axis", "damaged"), VG_BP_RADIO("allied", "damaged") },
		  { 40, 0, 0 }, 180, 100, VG_BP_PF_LIGHT | VG_BP_PF_DAMAGEFLASH },
		{ { VG_BP_MDL_SPOOL, VG_BP_MDL_SPOOL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { 16, 64, 0 }, 0, 100, 0 },
		{ { VG_BP_MDL_WIRES, VG_BP_MDL_WIRES }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { 24, 32, 0 }, 0, 100, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	},
	/* 3 Antenna: the portable radar of the Radar map, static until the
	 * power-up spins its top. */
	{
		{ { VG_BP_MDL_RADAR_BASE, VG_BP_MDL_RADAR_BASE }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -16, -56, 0 }, 0, 100, 0 },
		{ { VG_BP_MDL_RADAR_BOX, VG_BP_MDL_RADAR_BOX }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -16, -56, 0 }, 0, 100, 0 },
		{ { VG_BP_MDL_RADAR_TOP, VG_BP_MDL_RADAR_TOP }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -16, -56, 0 }, 0, 100, VG_BP_PF_SPIN },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	},
	/* 4 Bunker (only with vg_mode_bp_stages > 5): the short sandbag
	 * walls closing the U at the front corners. */
	{
		{ { VG_BP_MDL_SANDBAG45S, VG_BP_MDL_SANDBAG45S }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { 72, 88, 0 }, 135, 100, 0 },
		{ { VG_BP_MDL_SANDBAG45S, VG_BP_MDL_SANDBAG45S }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { 72, -88, 0 }, -135, 100, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	},
	/* 5 Supply shed: an ammo supply stand. */
	{
		{ { VG_BP_MDL_STAND, VG_BP_MDL_STAND }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -8, -100, 0 }, 90, 100, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	},
	/* 6 Signal mast: a second radar head on its base (reuses indexed
	 * models: no extra model index). */
	{
		{ { VG_BP_MDL_RADAR_BASE, VG_BP_MDL_RADAR_BASE }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -16, 100, 0 }, 0, 100, 0 },
		{ { VG_BP_MDL_RADAR_TOP, VG_BP_MDL_RADAR_TOP }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL },
		  { -16, 100, 0 }, 0, 100, VG_BP_PF_SPIN },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	},
	/* 7 Power-on: no pieces of its own; the existing ones animate
	 * (modelOn, VG_BP_PF_SPIN, VG_BP_PF_LIGHT). */
	{
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 },
		{ { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { NULL, NULL }, { 0, 0, 0 }, 0, 0, 0 }
	}
};

const vg_bp_piece_t *vg_BP_StagePieces(int nameIdx, int *n)
{
	int k = 0;

	if (n)
	{
		*n = 0;
	}
	if (nameIdx < 0 || nameIdx >= VG_BP_NUM_NAMES)
	{
		return NULL;
	}
	/* The rows are filled from the front; the first empty model ends
	 * the list. */
	while (k < VG_BP_MAX_PIECES && s_vg_bp_pieces[nameIdx][k].model[0])
	{
		k++;
	}
	if (n)
	{
		*n = k;
	}
	return k ? s_vg_bp_pieces[nameIdx] : NULL;
}

/* ------------------------------------------------------------------ */
/* Zones                                                              */
/* ------------------------------------------------------------------ */

int vg_BP_InZone(const int c[3], int radius, int height, int margin, const float p[3])
{
	float dx, dy, r;

	if (!c || !p || radius <= 0)
	{
		return 0;
	}
	if (margin < 0)
	{
		margin = 0;
	}
	if (p[2] < (float)(c[2] - VG_BP_ZONE_BELOW - margin) || p[2] > (float)(c[2] + height + margin))
	{
		return 0;
	}
	dx = p[0] - (float)c[0];
	dy = p[1] - (float)c[1];
	r  = (float)(radius + margin);
	return dx * dx + dy * dy <= r * r;
}

/* ------------------------------------------------------------------ */
/* The Foundry                                                        */
/* ------------------------------------------------------------------ */

void vg_BP_FoundryReset(vg_bp_foundry_t *f)
{
	if (f)
	{
		memset(f, 0, sizeof(*f));
	}
}

int vg_BP_CatchupBonus(int levelOwner, int levelOther, int catchup, int catchupmax)
{
	int behind = levelOther - levelOwner, b;

	if (behind <= 0)
	{
		return 0;
	}
	catchup    = vg_BP_Clamp(VG_BP_CATCHUP, catchup);
	catchupmax = vg_BP_Clamp(VG_BP_CATCHUPMAX, catchupmax);
	if (behind > VG_BP_MAX_STAGES)
	{
		behind = VG_BP_MAX_STAGES;   /* keeps catchup * behind small */
	}
	b = catchup * behind;
	return b > catchupmax ? catchupmax : b;
}

int vg_BP_FoundryStep(vg_bp_foundry_t *f, int dtMs, int axisIn, int alliesIn, int capturetime,
                      int capturedecay, int contestpause, int tick, int stockmax, int bonus)
{
	int cap, dt, ev = 0, paused, side;

	if (!f)
	{
		return 0;
	}
	capturetime  = vg_BP_Clamp(VG_BP_CAPTURETIME, capturetime);
	capturedecay = vg_BP_Clamp(VG_BP_CAPTUREDECAY, capturedecay);
	tick         = vg_BP_Clamp(VG_BP_TICK, tick);
	stockmax     = vg_BP_Clamp(VG_BP_STOCKMAX, stockmax);
	bonus        = vg_bp_clampi(bonus, 0, 300);
	dt           = vg_bp_clampDt(dtMs);
	cap          = capturetime * 1000;
	axisIn       = axisIn ? 1 : 0;
	alliesIn     = alliesIn ? 1 : 0;

	/* The capture time may have changed mid-race: keep the meter on
	 * the scale (an owner stays the owner). */
	f->meter = vg_bp_clampi(f->meter, -cap, cap);

	/* 1. The meter. */
	if (axisIn && alliesIn)
	{
		if (!f->contested)
		{
			ev |= VG_BP_FEV_CONTESTED;
		}
		f->contested = 1;
	}
	else
	{
		f->contested = 0;
		if (axisIn)
		{
			f->meter = f->meter - dt < -cap ? -cap : f->meter - dt;
		}
		else if (alliesIn)
		{
			f->meter = f->meter + dt > cap ? cap : f->meter + dt;
		}
		else
		{
			/* Drift back towards the owner's full side (no owner: to
			 * neutral) at capturedecay % of a full swing per second:
			 * dt * decay / 100 * cap / 1000 = dt * decay * capturetime
			 * / 100 (exact order, bound 250 * 100 * 60 = 1.5e6). */
			int target = f->owner == VG_BP_TEAM_AXIS ? -cap : (f->owner == VG_BP_TEAM_ALLIES ? cap : 0);
			int step   = dt * capturedecay * capturetime / 100;

			if (f->meter < target)
			{
				f->meter = f->meter + step > target ? target : f->meter + step;
			}
			else if (f->meter > target)
			{
				f->meter = f->meter - step < target ? target : f->meter - step;
			}
		}
	}

	/* 2. Ownership: lost at (or past) neutral, won at a full side. */
	if ((f->owner == VG_BP_TEAM_AXIS && f->meter >= 0) || (f->owner == VG_BP_TEAM_ALLIES && f->meter <= 0))
	{
		f->owner = VG_BP_TEAM_NONE;
		f->acc   = 0;
		ev      |= VG_BP_FEV_NEUTRAL;
	}
	if (f->owner != VG_BP_TEAM_AXIS && f->meter == -cap)
	{
		f->owner = VG_BP_TEAM_AXIS;
		f->acc   = 0;
		ev      |= VG_BP_FEV_CAPTURED;
	}
	else if (f->owner != VG_BP_TEAM_ALLIES && f->meter == cap)
	{
		f->owner = VG_BP_TEAM_ALLIES;
		f->acc   = 0;
		ev      |= VG_BP_FEV_CAPTURED;
	}

	/* 3. Production and 4. hold time. Both start the frame AFTER a
	 * capture: the capturing frame belongs to the capture, so a tick
	 * lasts exactly `tick` s of ownership and the hold time counts whole
	 * owned frames (tested at 20 and 40 Hz). */
	side = vg_BP_TeamSide(f->owner);
	if (side < 0 || (ev & VG_BP_FEV_CAPTURED))
	{
		f->acc = 0;
		return ev;
	}
	f->hold[side] += dt;
	paused         = contestpause && (f->owner == VG_BP_TEAM_AXIS ? alliesIn : axisIn);
	if (f->stock >= stockmax)
	{
		f->acc = 0;   /* no stored ticks at the cap */
	}
	else if (!paused)
	{
		int full = tick * 1000 * 100;

		f->acc += dt * (100 + bonus);
		if (f->acc >= full)
		{
			f->acc -= full;
			f->stock++;
			ev |= VG_BP_FEV_PRODUCED;
			if (f->stock >= stockmax)
			{
				f->acc = 0;
			}
		}
	}
	return ev;
}

int vg_BP_Meter10(const vg_bp_foundry_t *f, int capturetime)
{
	int cap, m, v;

	if (!f)
	{
		return 0;
	}
	cap = vg_BP_Clamp(VG_BP_CAPTURETIME, capturetime) * 1000;
	m   = vg_bp_clampi(f->meter, -cap, cap);
	/* Truncation towards 0 on the absolute value (see the file
	 * comment): +-10 only at a full side. */
	v = (m < 0 ? -m : m) * 10 / cap;
	return m < 0 ? -v : v;
}

int vg_BP_CapturePct(const vg_bp_foundry_t *f, int capturetime, int team)
{
	int cap, m;

	if (!f)
	{
		return 0;
	}
	cap = vg_BP_Clamp(VG_BP_CAPTURETIME, capturetime) * 1000;
	m   = vg_bp_clampi(f->meter, -cap, cap);
	if (team == VG_BP_TEAM_AXIS && m < 0)
	{
		return -m * 100 / cap;
	}
	if (team == VG_BP_TEAM_ALLIES && m > 0)
	{
		return m * 100 / cap;
	}
	return 0;
}

int vg_BP_PickupNext(const int *ready, int n, int *last)
{
	int start, k;

	if (!ready || !last || n <= 0)
	{
		return -1;
	}
	start = (*last >= 0 && *last < n) ? *last : n - 1;
	for (k = 1; k <= n; k++)
	{
		int i = (start + k) % n;

		if (ready[i])
		{
			*last = i;
			return i;
		}
	}
	return -1;
}

/* ------------------------------------------------------------------ */
/* Sites                                                              */
/* ------------------------------------------------------------------ */

void vg_BP_SiteReset(vg_bp_site_t *s)
{
	if (s)
	{
		memset(s, 0, sizeof(*s));
	}
}

int vg_BP_Powering(const vg_bp_site_t *s, int now)
{
	return s && s->powerEnd && now < s->powerEnd;
}

int vg_BP_SiteState(const vg_bp_site_t *s, int stages, int now)
{
	if (!s)
	{
		return VG_BP_SITE_IDLE;
	}
	if (s->powerEnd)
	{
		return now >= s->powerEnd ? VG_BP_SITE_ONLINE : VG_BP_SITE_POWERING;
	}
	if (s->level >= vg_bp_stages(stages) - 1)
	{
		return VG_BP_SITE_READY;
	}
	return s->prog > 0 ? VG_BP_SITE_BUILDING : VG_BP_SITE_IDLE;
}

int vg_BP_CanBuild(const vg_bp_site_t *s, int stages, int cost, int coststep, int powercost, int now)
{
	int k, c;

	(void)now;
	if (!s || s->powerEnd)
	{
		return 0;   /* a power-up runs or completed: nothing to build */
	}
	k = s->level + 1;
	c = vg_BP_StageCost(k, stages, cost, coststep, powercost);
	return c >= 0 && s->bank >= c;
}

int vg_BP_BuildFactor(int n, int buildstack, int buildmax, int supplied, int supplyboost)
{
	int m;

	if (n <= 0)
	{
		return 0;
	}
	m = vg_BP_Clamp(VG_BP_BUILDMAX, buildmax);
	if (n > m)
	{
		n = m;
	}
	return 100 + (n - 1) * vg_BP_Clamp(VG_BP_BUILDSTACK, buildstack)
	       + (supplied ? vg_BP_Clamp(VG_BP_SUPPLYBOOST, supplyboost) : 0);
}

int vg_BP_BuildStep(vg_bp_site_t *s, const vg_bp_build_cfg_t *set, int dtMs, int factor, int now)
{
	int st, k, full, dt;

	if (!s || !set || s->powerEnd)
	{
		return VG_BP_BUILD_NONE;
	}
	st = vg_bp_stages(set->stages);
	k  = s->level + 1;
	if (k > st)
	{
		return VG_BP_BUILD_NONE;
	}
	dt   = vg_bp_clampDt(dtMs);
	full = vg_BP_StageFull(k, st, set->buildtime, set->buildstep, set->powerbuild);
	factor = vg_bp_clampi(factor, 0, 1800);
	if (factor > 0 && vg_BP_CanBuild(s, st, set->cost, set->coststep, set->powercost, now))
	{
		s->prog += dt * factor;
		if (s->prog < full)
		{
			return dt > 0 ? VG_BP_BUILD_PROGRESS : VG_BP_BUILD_NONE;
		}
		/* Completed: the cost is paid now (concept 2.2 "paid at
		 * completion": nothing to refund on a death or a sabotage). */
		s->bank -= vg_BP_StageCost(k, st, set->cost, set->coststep, set->powercost);
		s->prog  = 0;
		if (k < st)
		{
			s->level++;
			return VG_BP_BUILD_STAGE;
		}
		/* The power-on is armed. Level time 0 never happens in a
		 * running game, but 0 means "none" here: keep it >= 1. */
		s->powerStart = now > 0 ? now : 1;
		s->shieldEnd  = 0;   /* no power-up under the own shield */
		if (vg_BP_Clamp(VG_BP_POWERTIME, set->powertime) == 0)
		{
			s->powerEnd = s->powerStart;
			return VG_BP_BUILD_WON;
		}
		s->powerEnd = s->powerStart + vg_BP_Clamp(VG_BP_POWERTIME, set->powertime) * 1000;
		return VG_BP_BUILD_ARMED;
	}
	/* Nobody builds (or no salvage): the optional decay. The order
	 * (full / 1000) * decay * dt / 100 keeps it below 1.2e9. */
	if (s->prog > 0)
	{
		int decay = vg_BP_Clamp(VG_BP_BUILDDECAY, set->builddecay);

		if (decay > 0)
		{
			s->prog -= (full / 1000) * decay * dt / 100;
			if (s->prog < 0)
			{
				s->prog = 0;
			}
		}
	}
	return VG_BP_BUILD_NONE;
}

int vg_BP_BuilderShare(int dtMs, int factor, int n)
{
	if (n <= 0)
	{
		return 0;
	}
	return vg_bp_clampDt(dtMs) * vg_bp_clampi(factor, 0, 1800) / n;
}

int vg_BP_ChargeFull(int chargeTime, int chargecost, int skilled)
{
	int v = vg_bp_clampi(chargeTime, 0, 120000) * vg_BP_Clamp(VG_BP_CHARGECOST, chargecost) / 100;

	/* The stock construction skill discount of ReadyToConstruct
	 * (x 0.66), in integers: 2.4e5 * 66 stays far below 2^31. */
	return skilled ? v * 66 / 100 : v;
}

int vg_BP_ChargeTarget(int work, int full, int chargeFull)
{
	int mille;

	if (full < 1000 || work <= 0 || chargeFull <= 0)
	{
		return 0;
	}
	mille = work / (full / 1000);
	if (mille > 1000)
	{
		mille = 1000;
	}
	return mille * vg_bp_clampi(chargeFull, 0, 240000) / 1000;
}

int vg_BP_BuildXpShare(int work, int full)
{
	return vg_BP_ProgMille(work, full) >= 200;
}

int vg_BP_Supply(vg_bp_site_t *s, int now, int supplytime, int supplycap)
{
	int st, capEnd, base, end;

	if (!s)
	{
		return 0;
	}
	st = vg_BP_Clamp(VG_BP_SUPPLYTIME, supplytime);
	if (st == 0)
	{
		return 0;
	}
	capEnd = now + vg_BP_Clamp(VG_BP_SUPPLYCAP, supplycap) * 1000;
	base   = s->supplyEnd > now ? s->supplyEnd : now;
	if (base >= capEnd)
	{
		return 0;   /* full: the pack stays a normal ammo pack */
	}
	end          = base + st * 1000;
	s->supplyEnd = end > capEnd ? capEnd : end;
	return 1;
}

int vg_BP_Supplied(const vg_bp_site_t *s, int now)
{
	return s && s->supplyEnd && now < s->supplyEnd;
}

int vg_BP_Sabotage(vg_bp_site_t *s, int now, int knockdown, int floor, int sabotagecd, int *powerAborted)
{
	int kd, fl, cd;

	if (powerAborted)
	{
		*powerAborted = 0;
	}
	if (!s)
	{
		return VG_BP_SAB_EMPTY;
	}
	if (s->shieldEnd && now < s->shieldEnd)
	{
		return VG_BP_SAB_SHIELDED;
	}
	kd = vg_BP_Clamp(VG_BP_KNOCKDOWN, knockdown);
	fl = vg_BP_Clamp(VG_BP_SABOTAGEFLOOR, floor);
	cd = vg_BP_Clamp(VG_BP_SABOTAGECD, sabotagecd);
	if (s->level > fl || s->prog > 0 || s->powerEnd)
	{
		int result = VG_BP_SAB_WORK;

		if (s->level > fl)
		{
			s->level = s->level - kd < fl ? fl : s->level - kd;
			result   = VG_BP_SAB_LEVEL;
		}
		if (s->powerEnd && powerAborted)
		{
			*powerAborted = 1;
		}
		s->prog       = 0;
		s->powerStart = 0;
		s->powerEnd   = 0;
		/* Shield 0 = off: 0 means "none" in the state. */
		s->shieldEnd = cd > 0 ? now + cd * 1000 : 0;
		return result;
	}
	return VG_BP_SAB_EMPTY;
}

int vg_BP_PowerWinner(const vg_bp_site_t *axis, const vg_bp_site_t *allies, int now)
{
	int ax = axis && axis->powerEnd && now >= axis->powerEnd;
	int al = allies && allies->powerEnd && now >= allies->powerEnd;

	if (ax && al)
	{
		if (axis->powerStart < allies->powerStart)
		{
			return VG_BP_WIN_AXIS;
		}
		if (allies->powerStart < axis->powerStart)
		{
			return VG_BP_WIN_ALLIES;
		}
		return VG_BP_WIN_DRAW;
	}
	if (ax)
	{
		return VG_BP_WIN_AXIS;
	}
	if (al)
	{
		return VG_BP_WIN_ALLIES;
	}
	return VG_BP_WIN_NONE;
}

/* ------------------------------------------------------------------ */
/* Race end                                                           */
/* ------------------------------------------------------------------ */

int vg_BP_Tiebreak(int levelAx, int bankAx, int holdAx, int levelAl, int bankAl, int holdAl, int *reason)
{
	int r = VG_BP_R_DRAW, w = VG_BP_WIN_DRAW;

	if (levelAx != levelAl)
	{
		r = VG_BP_R_STAGES;
		w = levelAx > levelAl ? VG_BP_WIN_AXIS : VG_BP_WIN_ALLIES;
	}
	else if (bankAx != bankAl)
	{
		r = VG_BP_R_SALVAGE;
		w = bankAx > bankAl ? VG_BP_WIN_AXIS : VG_BP_WIN_ALLIES;
	}
	else if (holdAx != holdAl)
	{
		r = VG_BP_R_HOLD;
		w = holdAx > holdAl ? VG_BP_WIN_AXIS : VG_BP_WIN_ALLIES;
	}
	if (reason)
	{
		*reason = r;
	}
	return w;
}

int vg_BP_ClockEndOvertime(int overtime, int axisPowering, int alliesPowering)
{
	return overtime && (axisPowering || alliesPowering);
}

int vg_BP_WinsReached(int wins, int axisWins, int alliesWins)
{
	return wins > 0 && (axisWins >= wins || alliesWins >= wins);
}

int vg_BP_MapOver(int rounds, int wins, int axisWins, int alliesWins, int race)
{
	return (rounds > 0 && race >= rounds) || vg_BP_WinsReached(wins, axisWins, alliesWins);
}

int vg_BP_MatchLine(int rounds, int wins, int *showWins)
{
	int kind = rounds <= 0 ? VG_BP_ML_CLOCK : (rounds == 1 ? VG_BP_ML_ONE : VG_BP_ML_N);

	if (showWins)
	{
		*showWins = wins > 0 && (rounds <= 0 || wins < rounds);
	}
	return kind;
}

/* ------------------------------------------------------------------ */
/* Salvage                                                            */
/* ------------------------------------------------------------------ */

int vg_BP_KillDrop(int killdrop, int killdropprot, int aliveMs, int enemyKill)
{
	if (!enemyKill)
	{
		return 0;
	}
	/* The spawn guard: aliveMs < prot * 1000 drops nothing (prot <= 30
	 * s, so the product is tiny). */
	if (aliveMs < vg_BP_Clamp(VG_BP_KILLDROPPROT, killdropprot) * 1000)
	{
		return 0;
	}
	return vg_BP_Clamp(VG_BP_KILLDROP, killdrop);
}

int vg_BP_KillDropAllowed(int mode, int victimLevel, int attackerLevel)
{
	switch (vg_BP_Clamp(VG_BP_KILLDROPMODE, mode))
	{
	case VG_BP_KDM_ALL:
		return 1;
	case VG_BP_KDM_CATCHUP:
		/* Strictly ahead: equal stages are no lead (also the race start,
		 * 0:0, so the first kills of a race drop nothing). */
		return victimLevel > attackerLevel ? 1 : 0;
	default:
		return 0;
	}
}

int vg_BP_CanTake(int carrying, int carry, int offer)
{
	int room = carry - carrying;

	if (room <= 0 || offer <= 0)
	{
		return 0;
	}
	return offer < room ? offer : room;
}

int vg_BP_CarryTimedOut(int since, int now, int timeoutS)
{
	int t = vg_BP_Clamp(VG_BP_CARRYTIMEOUT, timeoutS);

	return t > 0 && since > 0 && now - since >= t * 1000;
}

int vg_BP_RoundScore(int builtMille, int hauled, int sabotages, int captures, int saves, int defuses)
{
	return builtMille / 100 + hauled + 5 * sabotages + 2 * captures + 3 * saves + 3 * defuses;
}

/* ------------------------------------------------------------------ */
/* Text helpers (layout file, configstring, score command)            */
/* ------------------------------------------------------------------ */

/** Append a decimal integer (with '-') to out at *n; 0 when it does not fit. */
static int vg_bp_putInt(char *out, int size, int *n, int v)
{
	char         tmp[12];
	int          len = 0, i, neg = v < 0;
	unsigned int u   = neg ? 0u - (unsigned int)v : (unsigned int)v;

	do
	{
		tmp[len++] = (char)('0' + (int)(u % 10u));
		u         /= 10u;
	}
	while (u && len < 11);
	if (*n + len + neg + 1 > size)
	{
		return 0;
	}
	if (neg)
	{
		out[(*n)++] = '-';
	}
	for (i = len - 1; i >= 0; i--)
	{
		out[(*n)++] = tmp[i];
	}
	out[*n] = '\0';
	return 1;
}

/** Append a string; 0 when it does not fit. */
static int vg_bp_putStr(char *out, int size, int *n, const char *s)
{
	int len = (int)strlen(s);

	if (*n + len + 1 > size)
	{
		return 0;
	}
	memcpy(out + *n, s, (size_t)len);
	*n     += len;
	out[*n] = '\0';
	return 1;
}

/** Append " <int>" ; 0 when it does not fit. */
static int vg_bp_putSpInt(char *out, int size, int *n, int v)
{
	return vg_bp_putStr(out, size, n, " ") && vg_bp_putInt(out, size, n, v);
}

static int vg_bp_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int vg_bp_strieq(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (vg_bp_lower((unsigned char)*a) != vg_bp_lower((unsigned char)*b))
		{
			return 0;
		}
		a++;
		b++;
	}
	return *a == *b;
}

static int vg_bp_isBlank(int c)
{
	return c == ' ' || c == '\t' || c == '\r';
}

/**
 * Read one integer word at *p (optional '-', at most 9 digits, so it
 * stays below 2^31), then require a blank, the line end or a "//".
 * Moves *p past it. 0 on garbage.
 */
static int vg_bp_readInt(const char **p, int *v)
{
	const char *q = *p;
	int        neg = 0, digits = 0, x = 0;

	while (vg_bp_isBlank((unsigned char)*q))
	{
		q++;
	}
	if (*q == '-')
	{
		neg = 1;
		q++;
	}
	while (*q >= '0' && *q <= '9')
	{
		if (++digits > 9)
		{
			return 0;
		}
		x = x * 10 + (*q - '0');
		q++;
	}
	if (!digits || (*q && !vg_bp_isBlank((unsigned char)*q) && !(q[0] == '/' && q[1] == '/')))
	{
		return 0;
	}
	*v = neg ? -x : x;
	*p = q;
	return 1;
}

/** Read one word (letters, digits, '_', '-', '.') into out; 0 on none or too long. */
static int vg_bp_readWord(const char **p, char *out, int size)
{
	const char *q = *p;
	int        n  = 0;

	while (vg_bp_isBlank((unsigned char)*q))
	{
		q++;
	}
	while (*q && !vg_bp_isBlank((unsigned char)*q))
	{
		if (n + 1 >= size)
		{
			return 0;
		}
		out[n++] = *q++;
	}
	out[n] = '\0';
	*p     = q;
	return n > 0;
}

/** 1 when only blanks or a "//" comment follow at p. */
static int vg_bp_lineEnds(const char *p)
{
	while (vg_bp_isBlank((unsigned char)*p))
	{
		p++;
	}
	return !*p || (p[0] == '/' && p[1] == '/');
}

/** The side of a team word ("axis" / "allies"), -1 else. */
static int vg_bp_sideWord(const char *w)
{
	if (vg_bp_strieq(w, "axis"))
	{
		return VG_BP_SIDE_AXIS;
	}
	if (vg_bp_strieq(w, "allies"))
	{
		return VG_BP_SIDE_ALLIES;
	}
	return -1;
}

/** Yaw into 0..359 with positive operands only (see the file comment). */
static int vg_bp_normYaw(int yaw)
{
	if (yaw >= 0)
	{
		return yaw % 360;
	}
	return 359 - ((-yaw - 1) % 360);
}

static int vg_bp_coordOk(const int o[3])
{
	int k;

	for (k = 0; k < 3; k++)
	{
		if (o[k] < -VG_BP_COORD_MAX || o[k] > VG_BP_COORD_MAX)
		{
			return 0;
		}
	}
	return 1;
}

/** Read n integers into v; 1 when all are there. */
static int vg_bp_readInts(const char **p, int *v, int n)
{
	int k;

	for (k = 0; k < n; k++)
	{
		if (!vg_bp_readInt(p, &v[k]))
		{
			return 0;
		}
	}
	return 1;
}

/* ------------------------------------------------------------------ */
/* Layout                                                             */
/* ------------------------------------------------------------------ */

void vg_BP_LayoutClear(vg_bp_layout_t *l)
{
	if (l)
	{
		memset(l, 0, sizeof(*l));
	}
}

int vg_BP_LayoutOk(const vg_bp_layout_t *l)
{
	return l && l->foundry.set && l->site[0].set && l->site[1].set;
}

/** Keep a phase-2 line (trimmed copy); 0 when the list is full or it is too long. */
static int vg_bp_keepExtra(vg_bp_layout_t *l, const char *start, const char *end)
{
	int len;

	while (start < end && vg_bp_isBlank((unsigned char)*start))
	{
		start++;
	}
	while (end > start && vg_bp_isBlank((unsigned char)end[-1]))
	{
		end--;
	}
	len = (int)(end - start);
	if (len <= 0 || len >= VG_BP_EXTRA_LEN || l->numExtra >= VG_BP_MAX_EXTRA)
	{
		return 0;
	}
	memcpy(l->extra[l->numExtra], start, (size_t)len);
	l->extra[l->numExtra][len] = '\0';
	l->numExtra++;
	return 1;
}

/** Parse one non-comment line; 1 = good, 0 = bad. */
static int vg_bp_parseLine(vg_bp_layout_t *l, const char *line, const char *end)
{
	const char *p = line;
	char       word[24], team[24];
	int        v[5], side;

	if (!vg_bp_readWord(&p, word, sizeof(word)))
	{
		return 0;
	}
	if (vg_bp_strieq(word, "foundry"))
	{
		if (!vg_bp_readInts(&p, v, 4) || !vg_bp_lineEnds(p) || !vg_bp_coordOk(v)
		    || v[3] < VG_BP_FOUNDRY_RMIN || v[3] > VG_BP_FOUNDRY_RMAX)
		{
			return 0;
		}
		if (l->foundry.set)
		{
			/* A further Foundry = the phase-2 rotation: kept, unused. */
			return vg_bp_keepExtra(l, line, end);
		}
		l->foundry.set    = 1;
		l->foundry.org[0] = v[0];
		l->foundry.org[1] = v[1];
		l->foundry.org[2] = v[2];
		l->foundry.radius = v[3];
		return 1;
	}
	if (vg_bp_strieq(word, "flag"))
	{
		/* Phase 2 "flag <scriptname> lock": kept, unused. */
		return vg_bp_readWord(&p, team, sizeof(team)) && vg_bp_keepExtra(l, line, end);
	}
	if (!vg_bp_readWord(&p, team, sizeof(team)))
	{
		return 0;
	}
	if (vg_bp_strieq(word, "site") && vg_bp_strieq(team, "shared"))
	{
		/* Phase 2 stopwatch variant: kept, unused. */
		return vg_bp_keepExtra(l, line, end);
	}
	side = vg_bp_sideWord(team);
	if (side < 0)
	{
		return 0;
	}
	if (vg_bp_strieq(word, "site"))
	{
		if (!vg_bp_readInts(&p, v, 5) || !vg_bp_lineEnds(p) || !vg_bp_coordOk(v)
		    || v[4] < VG_BP_SITE_RMIN || v[4] > VG_BP_SITE_RMAX)
		{
			return 0;
		}
		memset(&l->site[side], 0, sizeof(l->site[side]));
		l->site[side].set    = 1;
		l->site[side].org[0] = v[0];
		l->site[side].org[1] = v[1];
		l->site[side].org[2] = v[2];
		l->site[side].yaw    = vg_bp_normYaw(v[3]);
		l->site[side].radius = v[4];
		return 1;
	}
	if (vg_bp_strieq(word, "base"))
	{
		if (!vg_bp_readInts(&p, v, 3) || !vg_bp_lineEnds(p) || !vg_bp_coordOk(v))
		{
			return 0;
		}
		memset(&l->base[side], 0, sizeof(l->base[side]));
		l->base[side].set    = 1;
		l->base[side].org[0] = v[0];
		l->base[side].org[1] = v[1];
		l->base[side].org[2] = v[2];
		return 1;
	}
	if (vg_bp_strieq(word, "spawn"))
	{
		vg_bp_point_t *sp;

		if (!vg_bp_readInts(&p, v, 4) || !vg_bp_lineEnds(p) || !vg_bp_coordOk(v)
		    || l->numSpawns[side] >= VG_BP_MAX_SPAWNS)
		{
			return 0;
		}
		sp = &l->spawn[side][l->numSpawns[side]++];
		memset(sp, 0, sizeof(*sp));
		sp->set    = 1;
		sp->org[0] = v[0];
		sp->org[1] = v[1];
		sp->org[2] = v[2];
		sp->yaw    = vg_bp_normYaw(v[3]);
		return 1;
	}
	if (vg_bp_strieq(word, "camera"))
	{
		if (!vg_bp_readInts(&p, v, 5) || !vg_bp_lineEnds(p) || !vg_bp_coordOk(v) || v[3] < -89 || v[3] > 89)
		{
			return 0;
		}
		memset(&l->camera[side], 0, sizeof(l->camera[side]));
		l->camera[side].set    = 1;
		l->camera[side].org[0] = v[0];
		l->camera[side].org[1] = v[1];
		l->camera[side].org[2] = v[2];
		l->camera[side].pitch  = v[3];
		l->camera[side].yaw    = vg_bp_normYaw(v[4]);
		return 1;
	}
	return 0;
}

int vg_BP_LayoutParse(const char *text, vg_bp_layout_t *l, int *bad)
{
	const char *p;
	int        nbad = 0;

	if (bad)
	{
		*bad = 0;
	}
	if (!l)
	{
		return 0;
	}
	vg_BP_LayoutClear(l);
	p = text ? text : "";
	while (*p)
	{
		const char *start = p, *end, *q;
		char       line[256];
		int        len;

		while (*p && *p != '\n')
		{
			p++;
		}
		end = p;
		if (*p == '\n')
		{
			p++;
		}
		/* A copy, so the line parser sees a terminated string (and a
		 * CR of a CRLF file is just a trailing blank). */
		len = (int)(end - start);
		if (len >= (int)sizeof(line))
		{
			nbad++;
			continue;
		}
		memcpy(line, start, (size_t)len);
		line[len] = '\0';
		q         = line;
		while (vg_bp_isBlank((unsigned char)*q))
		{
			q++;
		}
		if (!*q || *q == '#' || (q[0] == '/' && q[1] == '/'))
		{
			continue;
		}
		if (!vg_bp_parseLine(l, q, line + len))
		{
			nbad++;
		}
	}
	if (bad)
	{
		*bad = nbad;
	}
	return vg_BP_LayoutOk(l);
}

int vg_BP_LayoutCount(const vg_bp_layout_t *l)
{
	int n = 0, s;

	if (!l)
	{
		return 0;
	}
	n += l->foundry.set ? 1 : 0;
	for (s = 0; s < 2; s++)
	{
		n += (l->site[s].set ? 1 : 0) + (l->base[s].set ? 1 : 0) + (l->camera[s].set ? 1 : 0);
		n += vg_bp_clampi(l->numSpawns[s], 0, VG_BP_MAX_SPAWNS);
	}
	return n + vg_bp_clampi(l->numExtra, 0, VG_BP_MAX_EXTRA);
}

/** Write "<word> <team> " + ints + "\n". */
static int vg_bp_itemLine(char *out, int size, const char *word, const char *team, const int *v, int nv)
{
	int n = 0, k;

	out[0] = '\0';
	if (!vg_bp_putStr(out, size, &n, word))
	{
		return 0;
	}
	if (team && (!vg_bp_putStr(out, size, &n, " ") || !vg_bp_putStr(out, size, &n, team)))
	{
		out[0] = '\0';
		return 0;
	}
	for (k = 0; k < nv; k++)
	{
		if (!vg_bp_putSpInt(out, size, &n, v[k]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	if (!vg_bp_putStr(out, size, &n, "\n"))
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

int vg_BP_LayoutLine(const vg_bp_layout_t *l, int i, char *out, int size)
{
	static const char *const teams[2] = { "axis", "allies" };
	const vg_bp_point_t      *pt;
	int                      v[5], s, ns;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!l || i < 0)
	{
		return 0;
	}
	/* The fixed order of the contract (vg_BP_LayoutLine in the header). */
	if (l->foundry.set)
	{
		if (i == 0)
		{
			pt   = &l->foundry;
			v[0] = pt->org[0];
			v[1] = pt->org[1];
			v[2] = pt->org[2];
			v[3] = pt->radius;
			return vg_bp_itemLine(out, size, "foundry", NULL, v, 4);
		}
		i--;
	}
	for (s = 0; s < 2; s++)
	{
		if (l->site[s].set)
		{
			if (i == 0)
			{
				pt   = &l->site[s];
				v[0] = pt->org[0];
				v[1] = pt->org[1];
				v[2] = pt->org[2];
				v[3] = pt->yaw;
				v[4] = pt->radius;
				return vg_bp_itemLine(out, size, "site", teams[s], v, 5);
			}
			i--;
		}
	}
	for (s = 0; s < 2; s++)
	{
		if (l->base[s].set)
		{
			if (i == 0)
			{
				pt = &l->base[s];
				return vg_bp_itemLine(out, size, "base", teams[s], pt->org, 3);
			}
			i--;
		}
	}
	for (s = 0; s < 2; s++)
	{
		ns = vg_bp_clampi(l->numSpawns[s], 0, VG_BP_MAX_SPAWNS);
		if (i < ns)
		{
			pt   = &l->spawn[s][i];
			v[0] = pt->org[0];
			v[1] = pt->org[1];
			v[2] = pt->org[2];
			v[3] = pt->yaw;
			return vg_bp_itemLine(out, size, "spawn", teams[s], v, 4);
		}
		i -= ns;
	}
	for (s = 0; s < 2; s++)
	{
		if (l->camera[s].set)
		{
			if (i == 0)
			{
				pt   = &l->camera[s];
				v[0] = pt->org[0];
				v[1] = pt->org[1];
				v[2] = pt->org[2];
				v[3] = pt->pitch;
				v[4] = pt->yaw;
				return vg_bp_itemLine(out, size, "camera", teams[s], v, 5);
			}
			i--;
		}
	}
	if (i < vg_bp_clampi(l->numExtra, 0, VG_BP_MAX_EXTRA))
	{
		int n = 0;

		if (!vg_bp_putStr(out, size, &n, l->extra[i]) || !vg_bp_putStr(out, size, &n, "\n"))
		{
			out[0] = '\0';
			return 0;
		}
		return n;
	}
	return 0;
}

int vg_BP_LayoutWrite(const vg_bp_layout_t *l, const char *map, char *out, int size)
{
	char line[VG_BP_EXTRA_LEN + 64], name[64];
	int  n = 0, i, k = 0, count;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!l)
	{
		return 0;
	}
	/* The map name goes into a comment: keep only harmless characters
	 * (a newline would start a real line). */
	for (i = 0; map && map[i] && k < (int)sizeof(name) - 1; i++)
	{
		int c = (unsigned char)map[i];

		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')
		{
			name[k++] = (char)c;
		}
	}
	name[k] = '\0';
	if (!vg_bp_putStr(out, size, &n, "// VanguardMod Blueprint layout for ")
	    || !vg_bp_putStr(out, size, &n, k ? name : "?")
	    || !vg_bp_putStr(out, size, &n, " (vgbp 1)\n")
	    || !vg_bp_putStr(out, size, &n, "// foundry x y z radius | site axis|allies x y z yaw radius | base axis|allies x y z\n")
	    || !vg_bp_putStr(out, size, &n, "// spawn axis|allies x y z yaw (max 16 per team) | camera axis|allies x y z pitch yaw\n"))
	{
		out[0] = '\0';
		return 0;
	}
	count = vg_BP_LayoutCount(l);
	for (i = 0; i < count; i++)
	{
		if (!vg_BP_LayoutLine(l, i, line, sizeof(line)) || !vg_bp_putStr(out, size, &n, line))
		{
			out[0] = '\0';
			return 0;
		}
	}
	return n;
}

unsigned int vg_BP_LayoutHash(const vg_bp_layout_t *l)
{
	char         line[VG_BP_EXTRA_LEN + 64];
	unsigned int h = 2166136261u;
	int          i, count, k;

	count = vg_BP_LayoutCount(l);
	if (count <= 0)
	{
		return 0;
	}
	/* FNV-1a over the canonical lines: the same items in another file
	 * order give the same text, so the same hash. */
	for (i = 0; i < count; i++)
	{
		vg_BP_LayoutLine(l, i, line, sizeof(line));
		for (k = 0; line[k]; k++)
		{
			h ^= (unsigned char)line[k];
			h *= 16777619u;
		}
	}
	return h ? h : 1u;   /* 0 means "no layout" to the callers */
}

void vg_BP_HashHex(unsigned int h, char out[9])
{
	static const char hex[] = "0123456789abcdef";
	int               i;

	for (i = 0; i < 8; i++)
	{
		out[i] = hex[(h >> (28 - 4 * i)) & 0xfu];
	}
	out[8] = '\0';
}

int vg_BP_HexHash(const char *in, unsigned int *h)
{
	unsigned int v = 0;
	int          i;

	if (!in || !h)
	{
		return 0;
	}
	for (i = 0; i < 8; i++)
	{
		int c = (unsigned char)in[i], d;

		if (c >= '0' && c <= '9')
		{
			d = c - '0';
		}
		else if (c >= 'a' && c <= 'f')
		{
			d = c - 'a' + 10;
		}
		else if (c >= 'A' && c <= 'F')
		{
			d = c - 'A' + 10;
		}
		else
		{
			return 0;
		}
		v = (v << 4) | (unsigned int)d;
	}
	*h = v;
	return 1;
}

int vg_BP_BalanceWarn(int a, int b, int pct)
{
	int hi = a > b ? a : b, lo = a > b ? b : a;

	if (hi <= 0)
	{
		return 0;
	}
	/* (hi - lo) * 100 > pct * hi without a division: distances are at
	 * most ~227 000 units (3 * 131 070), so the products stay < 2^31. */
	return (hi - lo) * 100 > vg_bp_clampi(pct, 0, 100) * hi;
}

int vg_BP_Dist(const int a[3], const int b[3])
{
	double s = 0.0;
	int    k, lo = 0, hi = 262144;

	for (k = 0; k < 3; k++)
	{
		double d = (double)a[k] - (double)b[k];

		s += d * d;
	}
	/* Integer square root by bisection (no <math.h> in the SDK-free
	 * core): the largest r with r * r <= s; 2^18 covers 3 * 131 070. */
	while (lo < hi)
	{
		int mid = lo + (hi - lo + 1) / 2;

		if ((double)mid * (double)mid <= s)
		{
			lo = mid;
		}
		else
		{
			hi = mid - 1;
		}
	}
	return lo;
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

#define VG_BP_CS_VERSION   1
#define VG_BP_CS_HEAD      13   /* version .. carry                      */
#define VG_BP_CS_SITE      12   /* per side                              */
#define VG_BP_CS_FOUNDRY   7    /* fOwner .. catchupAl                   */
#define VG_BP_CS_GEO       14   /* fx .. alr                             */
#define VG_BP_CS_PRE       (VG_BP_CS_HEAD + 2 * VG_BP_CS_SITE + VG_BP_CS_FOUNDRY)

char vg_BP_CarryChar(int n)
{
	if (n < 0 || n > VG_BP_MAX_CARRY)
	{
		return VG_BP_CH_NONE;
	}
	return n == 10 ? 'A' : (char)('0' + n);
}

int vg_BP_CharCarry(int c)
{
	if (c == VG_BP_CH_NONE)
	{
		return -1;
	}
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c == 'A')
	{
		return 10;
	}
	return -2;
}

static int vg_bp_in(int v, int lo, int hi)
{
	return v >= lo && v <= hi;
}

/** The range rule shared by pack and unpack: 1 when every field is sane. */
static int vg_bp_csValid(const vg_bp_cs_t *s)
{
	int i, k;

	if (!(vg_bp_in(s->phase, 0, VG_BP_PH_COUNT - 1) && vg_bp_in(s->round, 0, 9999)
	      && s->phaseEnd >= 0 && s->clockEnd >= 0
	      && vg_bp_in(s->stages, VG_BP_MIN_STAGES, VG_BP_MAX_STAGES)
	      && vg_bp_in(s->flags, 0, VG_BP_CSF_ALL) && VG_BP_CSF_CARRY(s->flags) <= 2
	      && vg_bp_in(s->respawn, -1, 60)
	      && vg_bp_in(s->lastWinner, VG_BP_WIN_NONE, VG_BP_WIN_DRAW)
	      && vg_bp_in(s->lastReason, 0, VG_BP_R_COUNT - 1)
	      && vg_bp_in(s->lastDuration, 0, 999999)
	      && vg_bp_in(s->zoneHeight, 0, 1024)
	      && vg_bp_in(s->carryMax, 1, VG_BP_MAX_CARRY)
	      && vg_bp_in(s->fOwner, VG_BP_TEAM_NONE, VG_BP_TEAM_ALLIES)
	      && vg_bp_in(s->fMeter, -10, 10)
	      && vg_bp_in(s->fStock, 0, 50) && vg_bp_in(s->fStockMax, 0, 50)
	      && vg_bp_in(s->fContested, 0, 1)
	      && vg_bp_in(s->catchup[0], 0, 300) && vg_bp_in(s->catchup[1], 0, 300)
	      && vg_bp_in(s->n, 0, VG_BP_MAX_SLOTS)))
	{
		return 0;
	}
	for (k = 0; k < 2; k++)
	{
		const vg_bp_cs_site_t *t = &s->site[k];

		if (!(vg_bp_in(t->level, 0, s->stages - 1) && vg_bp_in(t->bank, 0, 99999)
		      && vg_bp_in(t->nextCost, 0, 999) && vg_bp_in(t->prog20, 0, 20)
		      && t->shieldEnd >= 0 && t->powerStart >= 0 && t->powerEnd >= 0 && t->supplyEnd >= 0
		      && vg_bp_in(t->holdS, 0, 999999) && vg_bp_in(t->dynamite, 0, 9)
		      && t->sabotageAt >= 0 && vg_bp_in(t->sabotageTool, VG_BP_TOOL_NONE, VG_BP_TOOL_DYNAMITE)))
		{
			return 0;
		}
	}
	for (i = 0; i < s->n; i++)
	{
		if (!vg_bp_in(s->carry[i], -1, VG_BP_MAX_CARRY))
		{
			return 0;
		}
	}
	for (k = 0; k < 3; k++)
	{
		if (!vg_bp_in(s->foundry[k], -VG_BP_COORD_MAX, VG_BP_COORD_MAX)
		    || !vg_bp_in(s->siteGeo[0][k], -VG_BP_COORD_MAX, VG_BP_COORD_MAX)
		    || !vg_bp_in(s->siteGeo[1][k], -VG_BP_COORD_MAX, VG_BP_COORD_MAX))
		{
			return 0;
		}
	}
	return vg_bp_in(s->foundry[3], 0, VG_BP_FOUNDRY_RMAX)
	       && vg_bp_in(s->siteGeo[0][3], 0, 359) && vg_bp_in(s->siteGeo[1][3], 0, 359)
	       && vg_bp_in(s->siteGeo[0][4], 0, VG_BP_SITE_RMAX) && vg_bp_in(s->siteGeo[1][4], 0, VG_BP_SITE_RMAX);
}

/** The integers before the carriers string, in wire order. */
static void vg_bp_csPre(const vg_bp_cs_t *s, int *v)
{
	int k, n = 0;

	v[n++] = VG_BP_CS_VERSION;
	v[n++] = s->phase;
	v[n++] = s->round;
	v[n++] = s->phaseEnd;
	v[n++] = s->clockEnd;
	v[n++] = s->stages;
	v[n++] = s->flags;
	v[n++] = s->respawn;
	v[n++] = s->lastWinner;
	v[n++] = s->lastReason;
	v[n++] = s->lastDuration;
	v[n++] = s->zoneHeight;
	v[n++] = s->carryMax;
	for (k = 0; k < 2; k++)
	{
		const vg_bp_cs_site_t *t = &s->site[k];

		v[n++] = t->level;
		v[n++] = t->bank;
		v[n++] = t->nextCost;
		v[n++] = t->prog20;
		v[n++] = t->shieldEnd;
		v[n++] = t->powerStart;
		v[n++] = t->powerEnd;
		v[n++] = t->supplyEnd;
		v[n++] = t->holdS;
		v[n++] = t->dynamite;
		v[n++] = t->sabotageAt;
		v[n++] = t->sabotageTool;
	}
	v[n++] = s->fOwner;
	v[n++] = s->fMeter;
	v[n++] = s->fStock;
	v[n++] = s->fStockMax;
	v[n++] = s->fContested;
	v[n++] = s->catchup[0];
	v[n++] = s->catchup[1];
}

/** The inverse of vg_bp_csPre (version already checked). */
static void vg_bp_csSetPre(vg_bp_cs_t *s, const int *v)
{
	int k, n = 1;

	s->phase        = v[n++];
	s->round        = v[n++];
	s->phaseEnd     = v[n++];
	s->clockEnd     = v[n++];
	s->stages       = v[n++];
	s->flags        = v[n++];
	s->respawn      = v[n++];
	s->lastWinner   = v[n++];
	s->lastReason   = v[n++];
	s->lastDuration = v[n++];
	s->zoneHeight   = v[n++];
	s->carryMax     = v[n++];
	for (k = 0; k < 2; k++)
	{
		vg_bp_cs_site_t *t = &s->site[k];

		t->level        = v[n++];
		t->bank         = v[n++];
		t->nextCost     = v[n++];
		t->prog20       = v[n++];
		t->shieldEnd    = v[n++];
		t->powerStart   = v[n++];
		t->powerEnd     = v[n++];
		t->supplyEnd    = v[n++];
		t->holdS        = v[n++];
		t->dynamite     = v[n++];
		t->sabotageAt   = v[n++];
		t->sabotageTool = v[n++];
	}
	s->fOwner     = v[n++];
	s->fMeter     = v[n++];
	s->fStock     = v[n++];
	s->fStockMax  = v[n++];
	s->fContested = v[n++];
	s->catchup[0] = v[n++];
	s->catchup[1] = v[n++];
}

int vg_BP_PackCS(char *out, int size, const vg_bp_cs_t *s)
{
	int  pre[VG_BP_CS_PRE], geo[VG_BP_CS_GEO], i, n = 0, slots;
	char hex[9];

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_bp_csValid(s))
	{
		return 0;
	}
	vg_bp_csPre(s, pre);
	for (i = 0; i < VG_BP_CS_PRE; i++)
	{
		if ((i > 0 && !vg_bp_putStr(out, size, &n, " ")) || !vg_bp_putInt(out, size, &n, pre[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	/* The carriers string, at least one character (a lone '-' when no
	 * slot is listed), so the unpacker always sees the field. */
	slots = s->n > 0 ? s->n : 1;
	if (n + 1 + slots + 1 > size)
	{
		out[0] = '\0';
		return 0;
	}
	out[n++] = ' ';
	for (i = 0; i < slots; i++)
	{
		out[n++] = i < s->n ? vg_BP_CarryChar(s->carry[i]) : VG_BP_CH_NONE;
	}
	out[n] = '\0';
	for (i = 0; i < 4; i++)
	{
		geo[i] = s->foundry[i];
	}
	for (i = 0; i < 5; i++)
	{
		geo[4 + i] = s->siteGeo[0][i];
		geo[9 + i] = s->siteGeo[1][i];
	}
	for (i = 0; i < VG_BP_CS_GEO; i++)
	{
		if (!vg_bp_putSpInt(out, size, &n, geo[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	vg_BP_HashHex(s->layoutHash, hex);
	if (!vg_bp_putStr(out, size, &n, " ") || !vg_bp_putStr(out, size, &n, hex))
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

/** Read one CS integer: exactly one blank before it unless first. */
static int vg_bp_csInt(const char **p, int first, int *v)
{
	const char *q = *p;
	int        neg = 0, digits = 0, x = 0;

	if (!first)
	{
		if (*q != ' ')
		{
			return 0;
		}
		q++;
	}
	if (*q == '-')
	{
		neg = 1;
		q++;
	}
	while (*q >= '0' && *q <= '9')
	{
		/* Level times are up to 10 digits; 9 keep v below 2^31 and
		 * still cover 11.5 days of map time (the Freeze Tag rule). */
		if (++digits > 9)
		{
			return 0;
		}
		x = x * 10 + (*q - '0');
		q++;
	}
	if (!digits || (*q && *q != ' '))
	{
		return 0;
	}
	*v = neg ? -x : x;
	*p = q;
	return 1;
}

int vg_BP_UnpackCS(const char *in, vg_bp_cs_t *s)
{
	int        pre[VG_BP_CS_PRE], geo[VG_BP_CS_GEO], i, len;
	const char *p = in;

	if (!s)
	{
		return 0;
	}
	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_BP_CS_PRE; i++)
	{
		if (!vg_bp_csInt(&p, i == 0, &pre[i]))
		{
			goto bad;
		}
	}
	if (pre[0] != VG_BP_CS_VERSION || *p != ' ')
	{
		goto bad;
	}
	p++;
	for (len = 0; p[len] && p[len] != ' '; len++)
	{
		int c;

		if (len >= VG_BP_MAX_SLOTS)
		{
			goto bad;
		}
		c = vg_BP_CharCarry((unsigned char)p[len]);
		if (c < -1)
		{
			goto bad;
		}
		s->carry[len] = c;
	}
	if (len < 1)
	{
		goto bad;
	}
	s->n = len;
	p   += len;
	for (i = 0; i < VG_BP_CS_GEO; i++)
	{
		if (!vg_bp_csInt(&p, 0, &geo[i]))
		{
			goto bad;
		}
	}
	if (*p != ' ' || strlen(p + 1) != 8 || !vg_BP_HexHash(p + 1, &s->layoutHash))
	{
		goto bad;
	}
	vg_bp_csSetPre(s, pre);
	for (i = 0; i < 4; i++)
	{
		s->foundry[i] = geo[i];
	}
	for (i = 0; i < 5; i++)
	{
		s->siteGeo[0][i] = geo[4 + i];
		s->siteGeo[1][i] = geo[9 + i];
	}
	if (!vg_bp_csValid(s))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	return 0;
}

int vg_BP_CSCarry(const vg_bp_cs_t *s, int slot)
{
	return (s && slot >= 0 && slot < s->n) ? s->carry[slot] : -1;
}

/* ------------------------------------------------------------------ */
/* Scoreboard companion command                                       */
/* ------------------------------------------------------------------ */

int vg_BP_BuildScoreCmd(char *out, int size, const int *eligible, const vg_bp_score_t *sc, int n)
{
	char body[1100];
	int  bn = 0, k = 0, i, on = 0;

	if (!out || size <= 0)
	{
		return -1;
	}
	out[0]  = '\0';
	body[0] = '\0';
	if (!eligible || !sc || n < 0)
	{
		return -1;
	}
	if (n > VG_BP_MAX_SLOTS)
	{
		n = VG_BP_MAX_SLOTS;
	}
	for (i = 0; i < n; i++)
	{
		const vg_bp_score_t *e = &sc[i];
		char                tmp[64];
		int                 tn = 0;

		if (!eligible[i] || !(e->builtMille || e->hauled || e->sabotages || e->captures || e->saves || e->defuses))
		{
			continue;
		}
		tmp[0] = '\0';
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, i);
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, vg_bp_clampi(e->builtMille, 0, VG_BP_SCORE_MAX_BUILT));
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, vg_bp_clampi(e->hauled, 0, VG_BP_SCORE_MAX));
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, vg_bp_clampi(e->sabotages, 0, VG_BP_SCORE_MAX));
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, vg_bp_clampi(e->captures, 0, VG_BP_SCORE_MAX));
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, vg_bp_clampi(e->saves, 0, VG_BP_SCORE_MAX));
		vg_bp_putSpInt(tmp, sizeof(tmp), &tn, vg_bp_clampi(e->defuses, 0, VG_BP_SCORE_MAX));
		/* "vgbps " + up to 2 digits = 8 characters of head room. */
		if (8 + bn + tn + 1 > size || bn + tn + 1 > (int)sizeof(body))
		{
			break;   /* the rest does not fit: what is sent stays valid */
		}
		memcpy(body + bn, tmp, (size_t)tn);
		bn      += tn;
		body[bn] = '\0';
		k++;
	}
	if (!vg_bp_putStr(out, size, &on, VG_BP_SCORE_CMD) || !vg_bp_putSpInt(out, size, &on, k)
	    || !vg_bp_putStr(out, size, &on, body))
	{
		out[0] = '\0';
		return -1;
	}
	return k;
}

/** A non-negative decimal argument (at most 9 digits); -1 on garbage. */
static int vg_bp_argNum(const char *a)
{
	int v = 0, d = 0;

	if (!a || !*a)
	{
		return -1;
	}
	for (; *a; a++)
	{
		if (*a < '0' || *a > '9' || ++d > 9)
		{
			return -1;
		}
		v = v * 10 + (*a - '0');
	}
	return v;
}

int vg_BP_ParseScoreCmd(vg_bp_argfn argv, int argc, vg_bp_score_t *sc, int maxClients)
{
	int k, i, seen[VG_BP_MAX_SLOTS];

	if (!sc || maxClients <= 0)
	{
		return -1;
	}
	if (maxClients > VG_BP_MAX_SLOTS)
	{
		maxClients = VG_BP_MAX_SLOTS;
	}
	memset(sc, 0, sizeof(*sc) * (size_t)maxClients);
	memset(seen, 0, sizeof(seen));
	if (!argv || argc < 2)
	{
		return -1;
	}
	k = vg_bp_argNum(argv(1));
	if (k < 0 || k > VG_BP_MAX_SLOTS || argc != 2 + 7 * k)
	{
		return -1;
	}
	for (i = 0; i < k; i++)
	{
		int base = 2 + 7 * i, v[7], j;

		for (j = 0; j < 7; j++)
		{
			v[j] = vg_bp_argNum(argv(base + j));
			if (v[j] < 0)
			{
				goto bad;
			}
		}
		if (v[0] >= maxClients || seen[v[0]])
		{
			goto bad;
		}
		seen[v[0]]               = 1;
		sc[v[0]].builtMille      = vg_bp_clampi(v[1], 0, VG_BP_SCORE_MAX_BUILT);
		sc[v[0]].hauled          = vg_bp_clampi(v[2], 0, VG_BP_SCORE_MAX);
		sc[v[0]].sabotages       = vg_bp_clampi(v[3], 0, VG_BP_SCORE_MAX);
		sc[v[0]].captures        = vg_bp_clampi(v[4], 0, VG_BP_SCORE_MAX);
		sc[v[0]].saves           = vg_bp_clampi(v[5], 0, VG_BP_SCORE_MAX);
		sc[v[0]].defuses         = vg_bp_clampi(v[6], 0, VG_BP_SCORE_MAX);
	}
	return k;

bad:
	memset(sc, 0, sizeof(*sc) * (size_t)maxClients);
	return -1;
}

/* ------------------------------------------------------------------ */
/* Cursor hint                                                        */
/* ------------------------------------------------------------------ */

int vg_BP_HintVal(int progMille)
{
	return vg_bp_clampi(progMille, 0, 1000) * 255 / 1000;
}

/* ------------------------------------------------------------------ */
/* Bots (concept 2.10)                                                */
/* ------------------------------------------------------------------ */

int vg_BP_BotAnswer(int what, const vg_bp_botq_t *q)
{
	int room;

	if (!q)
	{
		return -1;
	}
	room = q->carried < q->carry;
	switch (what)
	{
	case VG_BP_BQ_HASFLAG:
		/* Still loading: in the own Foundry with stock and room the bot
		 * stays (the pickup runs every _pickupms); only then home. */
		if (!q->racing || q->carried <= 0)
		{
			return 0;
		}
		if (q->botInFoundry && q->fOwner == q->botTeam && q->fStock > 0 && room)
		{
			return 0;
		}
		return 1;
	case VG_BP_BQ_CANGRAB:
		if (!q->racing || !room)
		{
			return 0;
		}
		if (q->target == VG_BP_BT_FOUNDRY)
		{
			if (q->botTeam == VG_BP_TEAM_NONE)
			{
				return 0;
			}
			/* Owner: load while there is stock. Not the owner: "grab" =
			 * go and stand in the zone to capture it. The stock
			 * checkpoint goal holds a bot only ~3 s and then pauses it
			 * 10 s, while a capture takes vg_mode_bp_capturetime (6 s):
			 * a lone bot never finished one (rig batch 1: Axis bots 0
			 * captures in 5 races). The flag goal keeps the bot in the
			 * zone ~5 s more while this stays 1, and it turns into
			 * loading by itself once the capture is done. */
			if (q->fOwner == q->botTeam)
			{
				return q->fStock > 0 ? 1 : 0;
			}
			return 1;
		}
		return q->target == VG_BP_BT_PILE ? 1 : 0;
	case VG_BP_BQ_CONSTRUCT:
		if (q->target != VG_BP_BT_SITE || q->botTeam == VG_BP_TEAM_NONE || q->targetTeam != q->botTeam)
		{
			return -1;
		}
		/* 0 ("built") whenever the pliers would do nothing: the stock
		 * build goal holds the pliers while the state is != 0 and only
		 * gives up after ~10 s with a FULL charge, so a bot without
		 * salvage, without charge or under a running power-up would
		 * stand there (risk R3 of the spike). */
		if (!q->racing || q->powering || !q->canBuild || !q->chargeOk)
		{
			return 0;
		}
		return 1;
	case VG_BP_BQ_DESTROY:
		if (!q->racing || q->target != VG_BP_BT_SITE || q->botTeam == VG_BP_TEAM_NONE || q->targetTeam == q->botTeam
		    || !q->canSabotage || q->shielded)
		{
			return 0;
		}
		/* A running power-up is the most urgent target (a sabotage
		 * aborts it) - but only for a charge that goes off before the
		 * countdown ends (phase 3: stock dynamite never does); otherwise
		 * only a site that would lose something. */
		if (q->powering)
		{
			return vg_BP_BotChargeInTime(q->powerLeft, q->fuse, q->travel);
		}
		return (q->level > q->floor || q->prog > 0) ? 1 : 0;
	case VG_BP_BQ_CTRLTEAM:
		if (q->target == VG_BP_BT_FOUNDRY)
		{
			return q->fOwner;
		}
		return q->target == VG_BP_BT_SITE ? q->targetTeam : VG_BP_TEAM_NONE;
	default:
		return -1;
	}
}

int vg_BP_BotCampWanted(int phase, int powering)
{
	return (phase == VG_BP_PH_ACTIVE || phase == VG_BP_PH_OVERTIME) && powering ? 1 : 0;
}

int vg_BP_BotCampSlot(int side, int k, int *raid, int *team, int *num)
{
	int own;

	if ((side != VG_BP_SIDE_AXIS && side != VG_BP_SIDE_ALLIES) || k < 0 || k >= VG_BP_BOT_CAMP_SLOTS || !raid || !team || !num)
	{
		return 0;
	}
	own = vg_BP_SideTeam(side);
	if (k < VG_BP_BOT_RAID_SLOTS)
	{
		*raid = VG_BP_CAMP_RAID;
		*team = vg_BP_OtherTeam(own);
		*num  = k + 1;
	}
	else if (k < VG_BP_BOT_RAID_SLOTS + VG_BP_BOT_HOLD_SLOTS)
	{
		*raid = VG_BP_CAMP_HOLD;
		*team = own;
		*num  = k - VG_BP_BOT_RAID_SLOTS + 1;
	}
	else
	{
		*raid = VG_BP_CAMP_STRIKE;
		*team = vg_BP_OtherTeam(own);
		*num  = k - VG_BP_BOT_RAID_SLOTS - VG_BP_BOT_HOLD_SLOTS + 1;
	}
	return 1;
}

int vg_BP_BotDefendCap(int teamBots)
{
	const int half = teamBots > 0 ? teamBots / 2 : 0;

	return half > VG_BP_BOT_DEFEND_MIN ? half : VG_BP_BOT_DEFEND_MIN;
}

int vg_BP_BotHoldUsers(int teamBots, int h)
{
	const int cap = vg_BP_BotDefendCap(teamBots);

	if (h < 0 || h >= VG_BP_BOT_HOLD_SLOTS)
	{
		return 0;
	}
	/* Even spread, the remainder to the first slots: all slots sit on
	 * the same site, the split only exists because one goal entry is
	 * what Omni-bot counts users on. */
	return cap / VG_BP_BOT_HOLD_SLOTS + (h < cap % VG_BP_BOT_HOLD_SLOTS ? 1 : 0);
}

int vg_BP_BotTravelMs(int dist)
{
	if (dist <= 0)
	{
		return 0;
	}
	/* Whole map distances (< 2^31 / 1000 units) never overflow. */
	return dist >= 2000000 ? 2000000000 : dist * 1000 / VG_BP_BOT_RUN_UPS;
}

int vg_BP_BotChargeInTime(int powerLeft, int fuse, int travel)
{
	if (powerLeft <= 0)
	{
		return 1;
	}
	if (fuse < 0)
	{
		fuse = 0;
	}
	if (travel < 0)
	{
		travel = 0;
	}
	/* travel + ARM + fuse < powerLeft, as subtractions so that no input
	 * can overflow (every value is >= 0 here). */
	if (fuse >= powerLeft)
	{
		return 0;
	}
	return travel < powerLeft - fuse - VG_BP_BOT_ARM_MS ? 1 : 0;
}

int vg_BP_BotPlantAccepts(int xplo, int covertOps)
{
	/* mapgoal_blowuptarget.gm UpgradeVersion: ToInt(Props.ExplosiveType,
	 * ExplosiveTypeDynamite) - a goal given without the property is a
	 * dynamite goal. */
	if (!xplo)
	{
		xplo = VG_BP_BOT_XPLO_DYNAMITE;
	}
	return (xplo & (covertOps ? VG_BP_BOT_XPLO_SATCHEL : VG_BP_BOT_XPLO_DYNAMITE)) ? 1 : 0;
}
