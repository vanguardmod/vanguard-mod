/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * bg_vg_hns.c — SDK-free rules of fun-mode Hide 'n Seek (v0.16.0).
 * See bg_vg_hns.h for the game and why this file has no game headers.
 * Only libc (stdio for sscanf/snprintf, string, stdlib) and
 * bg_vg_funwar.h (the weapon-war mode words, itself SDK-free).
 */

#include <stdio.h>
#include <string.h>
#include <math.h>   /* floor / ceil for the light grid (v0.17.1) */

#include "bg_vg_hns.h"
#include "bg_vg_funwar.h"

/*
 * The settings and why these defaults (all our own numbers):
 *
 *   hidetime 60      a minute is enough to cross half of a stock map
 *                    (oasis spawn to the old city ~35 s running) and
 *                    find a corner; the community wish named 60 s too.
 *   seektime 300     five minutes of hunting: long enough that good
 *                    hiders have to move, short enough that a round
 *                    with one clever hider does not eat the map.
 *   endtime 8        time to read the round banner and the chat
 *                    summary; also the countdown before round 1.
 *   maxrounds 8      (v0.22.0; 0 = no own limit before) the round limit
 *                    ends the map, because with maptime 0 (below) the
 *                    map clock is off. A round takes at most hidetime +
 *                    seektime + endtime = 60 + 300 + 8 s ~ 6 min and
 *                    usually less (it ends when every hider is found),
 *                    so 8 rounds fill about one map slot (30-50 min);
 *                    and an even number, so with swap 1 both teams seek
 *                    equally often (4 times each). 0 = no own limit
 *                    (then maptime 0 falls back to the map timelimit).
 *   minplayers 2     one hider and one seeker are a game.
 *   seekers 2        pick mode with two seekers: the classic feel (few
 *                    seekers, many hiders); infection makes the seekers
 *                    grow during the round. 0 = team mode.
 *   seekerteam 1     Axis seeks first (arbitrary; swap alternates).
 *   swap 1           the seeking team alternates, so both spawn areas
 *                    of the map get used for hiding.
 *   infect 1         found hiders join the hunt: nobody sits idle for
 *                    four minutes, and the last hiders feel the
 *                    pressure grow.
 *   found_delay 2000 the death animation and the obituary play before
 *                    the player switches team; a medic (hider tools on)
 *                    can still revive him within that time.
 *   seeker_respawn 3000  a knifed seeker is back quickly, but a hider who
 *                    stabbed him gets a head start.
 *   blind 1          what the game is about.
 *   hider_speed 110  a small edge for the hunted (with a knife only).
 *   seeker_speed 100 unchanged.
 *   hider_tools 0    knife only means knife only: no med packs, no
 *                    smoke, no dynamite on objectives by hiders.
 *   taunt 1          the hider sound (anti-camping); 2 = radar ping for
 *                    the seekers, 3 = both.
 *   taunt_interval 30, taunt_start 60  the first taunt after one minute of
 *                    seeking, then every 30 s: campers are found, but a
 *                    good hiding spot still pays off for a while.
 *   ping_time 3000   long enough to take a bearing, too short to walk
 *                    there by the marker alone.
 *   xp_find 5, xp_survive 1 per 30 s, xp_round 10, xp_seekwin 2
 *                    a find is worth about a normal kill (ET: 3-5 XP),
 *                    surviving a whole round pays more than one find so
 *                    hiding is worth it; seekers share a small bonus
 *                    when they find everybody.
 *   bots 1           bots seek (Omni-bot attacks visible enemies, which
 *                    is all a seeker does); they cannot hide, see
 *                    docs/VG_FUN_MODE.md "Bots".
 *   hidecam 1        (v0.17.1) the hider cam during the hide phase only:
 *                    the seekers are frozen and blind then, so looking
 *                    around corners gives away nothing about them, and
 *                    the cam is fair by construction. 2 = all round.
 *   hidecam_cooldown 30  mode 2: half a minute between two looks; a
 *                    hider can re-check his spot after moving, but not
 *                    use the cam as a periscope while being hunted.
 *   hidecam_time 5   mode 2: five seconds are enough to turn the camera
 *                    once around the body and read the meter; the max
 *                    60 s is for servers that want it relaxed.
 *   maptime 0        (v0.22.0, owner decision 2026-12-08: "unlimited,
 *                    because the rounds are decided by Hide 'n Seek")
 *                    no map clock while HnS runs: the round limit above
 *                    ends the map, a map timelimit no longer cuts the
 *                    last round short. -1 = the map's own timelimit (the
 *                    old behaviour), N = N minutes from the start of the
 *                    mode. Rules: bg_vg_mode.h "Map clock".
 */
static const vg_hns_setting_def_t vg_hns_settings[VG_HNS_NUM_SETTINGS] =
{
	{ "vg_fun_hns",                  "0",    0, 1     },
	{ "vg_fun_hns_hidetime",         "60",   5, 600   },
	{ "vg_fun_hns_seektime",         "300",  30, 3600 },
	{ "vg_fun_hns_endtime",          "8",    3, 60    },
	{ "vg_fun_hns_maxrounds",        "8",    0, 100   },
	{ "vg_fun_hns_minplayers",       "2",    2, 64    },
	{ "vg_fun_hns_seekers",          "2",    0, 32    },
	{ "vg_fun_hns_seekerteam",       "1",    1, 2     },
	{ "vg_fun_hns_swap",             "1",    0, 1     },
	{ "vg_fun_hns_infect",           "1",    0, 1     },
	{ "vg_fun_hns_found_delay",      "2000", 0, 10000 },
	{ "vg_fun_hns_seeker_respawn",   "3000", 0, 30000 },
	{ "vg_fun_hns_blind",            "1",    0, 1     },
	{ "vg_fun_hns_hider_speed",      "110",  50, 200  },
	{ "vg_fun_hns_seeker_speed",     "100",  50, 200  },
	{ "vg_fun_hns_hider_tools",      "0",    0, 1     },
	{ "vg_fun_hns_taunt",            "1",    0, 3     },
	{ "vg_fun_hns_taunt_interval",   "30",   5, 300   },
	{ "vg_fun_hns_taunt_start",      "60",   0, 3600  },
	{ "vg_fun_hns_ping_time",        "3000", 500, 10000 },
	{ "vg_fun_hns_xp_find",          "5",    0, 100   },
	{ "vg_fun_hns_xp_survive",       "1",    0, 100   },
	{ "vg_fun_hns_survive_interval", "30",   5, 600   },
	{ "vg_fun_hns_xp_round",         "10",   0, 100   },
	{ "vg_fun_hns_xp_seekwin",       "2",    0, 100   },
	{ "vg_fun_hns_bots",             "1",    0, 2     },
	{ "vg_fun_hns_hidecam",          "1",    0, 2     },
	{ "vg_fun_hns_hidecam_cooldown", "30",   0, 600   },
	{ "vg_fun_hns_hidecam_time",     "5",    1, 60    },
	{ "vg_fun_hns_maptime",         "0",    -1, 1440 }
};

const vg_hns_setting_def_t *vg_HNS_Setting(int i)
{
	return (i >= 0 && i < VG_HNS_NUM_SETTINGS) ? &vg_hns_settings[i] : NULL;
}

int vg_HNS_Clamp(int i, int value)
{
	const vg_hns_setting_def_t *d = vg_HNS_Setting(i);

	if (!d)
	{
		return 0;
	}
	if (value < d->min)
	{
		return d->min;
	}
	if (value > d->max)
	{
		return d->max;
	}
	return value;
}

/* ------------------------------------------------------------------ */
/* Loadouts                                                           */
/* ------------------------------------------------------------------ */

/** ASCII case-insensitive compare (no locale, no SDK). */
static int vg_hns_ieq(const char *a, const char *b)
{
	while (*a && *b)
	{
		char ca = *a, cb = *b;

		if (ca >= 'A' && ca <= 'Z')
		{
			ca = (char)(ca - 'A' + 'a');
		}
		if (cb >= 'A' && cb <= 'Z')
		{
			cb = (char)(cb - 'A' + 'a');
		}
		if (ca != cb)
		{
			return 0;
		}
		a++;
		b++;
	}
	return *a == *b;
}

int vg_HNS_Loadout(const char *word, int fallbackWar, int *warMode, int *known)
{
	int k = 0, mode;

	if (warMode)
	{
		*warMode = VG_WW_NONE;
	}
	if (known)
	{
		*known = 0;
	}
	if (!word || !word[0] || vg_hns_ieq(word, "class") || vg_hns_ieq(word, "default") || vg_hns_ieq(word, "stock"))
	{
		if (known)
		{
			*known = 1;
		}
		return VG_HNS_LO_CLASS;
	}
	mode = (int)vg_WW_Parse(word, &k);
	if (k && mode != VG_WW_NONE)
	{
		if (warMode)
		{
			*warMode = mode;
		}
		if (known)
		{
			*known = 1;
		}
		return VG_HNS_LO_WAR;
	}
	/* "off" / "none" parse as a known VG_WW_NONE, but "no weapon war"
	 * is no loadout here; it falls back like a typo. */
	if (fallbackWar > VG_WW_NONE && fallbackWar < VG_WW_COUNT)
	{
		if (warMode)
		{
			*warMode = fallbackWar;
		}
		return VG_HNS_LO_WAR;
	}
	return VG_HNS_LO_CLASS;
}

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

void vg_HNS_Reset(vg_hns_round_t *r)
{
	memset(r, 0, sizeof(*r));
	r->phase = VG_HNS_PH_OFF;
}

int vg_HNS_OtherTeam(int team)
{
	return team == 2 ? 1 : 2;
}

int vg_HNS_SeekTeamForRound(int baseTeam, int swap, int round)
{
	int base = (baseTeam == 2) ? 2 : 1;

	if (swap && round > 0 && (round % 2) == 0)
	{
		return vg_HNS_OtherTeam(base);
	}
	return base;
}

static void vg_hns_enter(vg_hns_round_t *r, int phase, int now, int len)
{
	r->phase      = phase;
	r->phaseStart = now;
	r->phaseEnd   = len > 0 ? now + len : 0;
}

/* Start round r->round + 1: HIDE phase, new seeking team. */
static int vg_hns_startRound(vg_hns_round_t *r, const vg_hns_in_t *in)
{
	r->round++;
	r->seekTeam = vg_HNS_SeekTeamForRound(in->baseSeekTeam, in->swap, r->round);
	r->winner   = VG_HNS_WIN_NONE;
	r->reason   = VG_HNS_R_NONE;
	vg_hns_enter(r, VG_HNS_PH_HIDE, in->now, in->hideMs);
	return VG_HNS_EV_ROUND_START;
}

static int vg_hns_endRound(vg_hns_round_t *r, int now, int endMs, int winner, int reason)
{
	r->winner = winner;
	r->reason = reason;
	vg_hns_enter(r, VG_HNS_PH_END, now, endMs);
	return VG_HNS_EV_ROUND_END;
}

int vg_HNS_Step(vg_hns_round_t *r, const vg_hns_in_t *in)
{
	int ev = 0;

	/* Leaving the mode (switched off, cup mode, intermission): a running
	 * round ends as aborted first, so the game logs and scores it, then
	 * STOP restores the teams. The round counter survives an off/on
	 * within the map (the log keeps counting), the state does not. */
	if (!in->active)
	{
		if (r->phase == VG_HNS_PH_HIDE || r->phase == VG_HNS_PH_SEEK)
		{
			ev |= vg_hns_endRound(r, in->now, 0, VG_HNS_WIN_NONE, VG_HNS_R_ABORT);
		}
		if (r->phase != VG_HNS_PH_OFF)
		{
			ev |= VG_HNS_EV_STOP;
		}
		vg_hns_enter(r, VG_HNS_PH_OFF, in->now, 0);
		return ev;
	}

	if (r->phase == VG_HNS_PH_OFF)
	{
		/* Bots mode 0 kicks the bots, the teams before the first round
		 * are remembered for the way back (g_vg_fun_hns.c). */
		ev |= VG_HNS_EV_BEGIN;
	}

	switch (r->phase)
	{
	case VG_HNS_PH_OFF:
	case VG_HNS_PH_WAIT:
		if (in->canStart)
		{
			/* A short countdown before the first round: players who just
			 * read "Hide 'n Seek is on" get to know their role first. */
			vg_hns_enter(r, VG_HNS_PH_PREP, in->now, in->endMs);
		}
		else if (r->phase == VG_HNS_PH_OFF)
		{
			vg_hns_enter(r, VG_HNS_PH_WAIT, in->now, 0);
			ev |= VG_HNS_EV_WAIT;
		}
		break;

	case VG_HNS_PH_PREP:
		if (!in->canStart)
		{
			vg_hns_enter(r, VG_HNS_PH_WAIT, in->now, 0);
			ev |= VG_HNS_EV_WAIT;
		}
		else if (in->now >= r->phaseEnd)
		{
			ev |= vg_hns_startRound(r, in);
		}
		break;

	case VG_HNS_PH_HIDE:
		/* Nobody left to hide or to seek before seeking even began: the
		 * round is void, not a win (nobody did anything). */
		if (in->hiders <= 0 || in->seekers <= 0)
		{
			ev |= vg_hns_endRound(r, in->now, in->endMs, VG_HNS_WIN_NONE, VG_HNS_R_ABORT);
		}
		else if (in->now >= r->phaseEnd)
		{
			vg_hns_enter(r, VG_HNS_PH_SEEK, in->now, in->seekMs);
			ev |= VG_HNS_EV_SEEK_START;
		}
		break;

	case VG_HNS_PH_SEEK:
		if (in->hiders <= 0)
		{
			ev |= vg_hns_endRound(r, in->now, in->endMs, VG_HNS_WIN_SEEKERS, VG_HNS_R_ALLFOUND);
		}
		else if (in->seekers <= 0)
		{
			/* Every seeker left the game: nobody can find the rest. */
			ev |= vg_hns_endRound(r, in->now, in->endMs, VG_HNS_WIN_NONE, VG_HNS_R_ABORT);
		}
		else if (in->now >= r->phaseEnd)
		{
			ev |= vg_hns_endRound(r, in->now, in->endMs, VG_HNS_WIN_HIDERS, VG_HNS_R_TIME);
		}
		break;

	case VG_HNS_PH_END:
		if (in->now >= r->phaseEnd)
		{
			if (in->maxRounds > 0 && r->round >= in->maxRounds)
			{
				/* The game ends the map (G_LogExit); stay in END until the
				 * intermission switches the mode off (active = 0). Pushing
				 * the end forward keeps MAPEND from firing every frame. */
				r->phaseEnd = in->now + 3600000;
				ev         |= VG_HNS_EV_MAPEND;
			}
			else if (in->canStart)
			{
				ev |= vg_hns_startRound(r, in);
			}
			else
			{
				vg_hns_enter(r, VG_HNS_PH_WAIT, in->now, 0);
				ev |= VG_HNS_EV_WAIT;
			}
		}
		break;

	default:
		vg_HNS_Reset(r);
		break;
	}
	return ev;
}

int vg_HNS_EndNow(vg_hns_round_t *r, int now)
{
	if (r->phase == VG_HNS_PH_SEEK)
	{
		return vg_hns_endRound(r, now, 0, VG_HNS_WIN_HIDERS, VG_HNS_R_MAPTIME);
	}
	if (r->phase == VG_HNS_PH_HIDE)
	{
		return vg_hns_endRound(r, now, 0, VG_HNS_WIN_NONE, VG_HNS_R_ABORT);
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Team assignment                                                    */
/* ------------------------------------------------------------------ */

int vg_HNS_Assign(const vg_hns_cand_t *c, int n, int seekers, int seekTeam, int botsMode,
                  int *outTeam, int *outHiders, int *outSeekers)
{
	int st = (seekTeam == 2) ? 2 : 1;
	int ht = vg_HNS_OtherTeam(st);
	int i, hiders = 0, seek = 0;

	if (n < 0)
	{
		n = 0;
	}

	if (seekers <= 0)
	{
		/* Team mode: everybody keeps his team; only bots in bots mode 1
		 * move to the seeking team (they cannot hide). */
		for (i = 0; i < n; i++)
		{
			outTeam[i] = (c[i].team == 2) ? 2 : 1;
			if (botsMode == 1 && c[i].isBot)
			{
				outTeam[i] = st;
			}
		}
	}
	else
	{
		int want = seekers, picked = 0, humans = 0;

		/* Everybody hides first; bots in mode 1 always seek. */
		for (i = 0; i < n; i++)
		{
			outTeam[i] = ht;
			if (botsMode == 1 && c[i].isBot)
			{
				outTeam[i] = st;
				picked++;
			}
			else
			{
				humans++;
			}
		}
		/* Keep at least one hider among the pickable players. */
		if (want > picked + humans - 1)
		{
			want = picked + humans - 1;
		}
		/* Fill up to `want` seekers, fewest rounds as seeker first, the
		 * random tiebreak second (lower wins): over a map everybody gets
		 * his turn, and equal players are not always picked in slot
		 * order. Selection by repeated minimum: n <= 64, no sort needed. */
		while (picked < want)
		{
			int best = -1;

			for (i = 0; i < n; i++)
			{
				if (outTeam[i] == st)
				{
					continue;
				}
				if (best < 0 || c[i].timesSeeker < c[best].timesSeeker
				    || (c[i].timesSeeker == c[best].timesSeeker && c[i].tiebreak < c[best].tiebreak))
				{
					best = i;
				}
			}
			if (best < 0)
			{
				break;
			}
			outTeam[best] = st;
			picked++;
		}
	}

	for (i = 0; i < n; i++)
	{
		if (outTeam[i] == st)
		{
			seek++;
		}
		else
		{
			hiders++;
		}
	}
	if (outHiders)
	{
		*outHiders = hiders;
	}
	if (outSeekers)
	{
		*outSeekers = seek;
	}
	return (hiders >= 1 && seek >= 1) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* Per-player rules                                                   */
/* ------------------------------------------------------------------ */

int vg_HNS_SpawnRule(int phase, int role, int found, int deadMs, int seekerRespawnMs)
{
	switch (phase)
	{
	case VG_HNS_PH_WAIT:
	case VG_HNS_PH_PREP:
		/* No round runs: nobody should wait for a reinforcement wave
		 * while the next round is about to respawn everybody anyway. */
		return role != VG_HNS_ROLE_NONE ? VG_HNS_SPAWN_NOW : VG_HNS_SPAWN_STOCK;
	case VG_HNS_PH_HIDE:
		if (role == VG_HNS_ROLE_SEEKER)
		{
			return VG_HNS_SPAWN_NOW;   /* spawns frozen and blind */
		}
		if (role == VG_HNS_ROLE_HIDER)
		{
			/* A late joiner can still hide; a found one stays out. */
			return found ? VG_HNS_SPAWN_BLOCK : VG_HNS_SPAWN_NOW;
		}
		return VG_HNS_SPAWN_STOCK;
	case VG_HNS_PH_SEEK:
		if (role == VG_HNS_ROLE_SEEKER)
		{
			return deadMs >= seekerRespawnMs ? VG_HNS_SPAWN_NOW : VG_HNS_SPAWN_BLOCK;
		}
		if (role == VG_HNS_ROLE_HIDER)
		{
			/* A dead hider is found (or about to be); a hider who joins
			 * after the hide phase waits for the next round, otherwise
			 * he would spawn next to the seekers' freshly searched
			 * spawn and could never be fair game. */
			return VG_HNS_SPAWN_BLOCK;
		}
		return VG_HNS_SPAWN_STOCK;
	case VG_HNS_PH_END:
		/* The next round respawns everybody at once. */
		return role != VG_HNS_ROLE_NONE ? VG_HNS_SPAWN_BLOCK : VG_HNS_SPAWN_STOCK;
	default:
		return VG_HNS_SPAWN_STOCK;
	}
}

int vg_HNS_DamageRule(int phase, int sameTeam)
{
	switch (phase)
	{
	case VG_HNS_PH_HIDE:
	case VG_HNS_PH_END:
		return 0;
	case VG_HNS_PH_SEEK:
		return sameTeam ? 0 : 1;
	default:
		return -1;
	}
}

int vg_HNS_SeekersFrozen(int phase)
{
	return phase == VG_HNS_PH_HIDE ? 1 : 0;
}

int vg_HNS_SeekersBlind(int phase, int blindSetting)
{
	return (phase == VG_HNS_PH_HIDE && blindSetting) ? 1 : 0;
}

int vg_HNS_Ticks(int start, int now, int first, int interval)
{
	int t;

	if (interval <= 0 || first < 0)
	{
		return 0;
	}
	t = now - start - first;
	if (t < 0)
	{
		return 0;
	}
	return t / interval + 1;
}

int vg_HNS_MapWinner(int axisWins, int alliesWins)
{
	if (axisWins > alliesWins)
	{
		return 0;
	}
	if (alliesWins > axisWins)
	{
		return 1;
	}
	return -2;
}

int vg_HNS_SpeedPercent(int phase, int role, int hiderSpeed, int seekerSpeed)
{
	if (phase != VG_HNS_PH_HIDE && phase != VG_HNS_PH_SEEK)
	{
		return 100;
	}
	if (role == VG_HNS_ROLE_HIDER)
	{
		return hiderSpeed;
	}
	if (role == VG_HNS_ROLE_SEEKER)
	{
		return seekerSpeed;
	}
	return 100;
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

int vg_HNS_PackCS(char *out, int size, const vg_hns_cs_t *s)
{
	char buf[192];
	int  len;

	if (!out || size <= 0)
	{
		return 0;
	}
	/* sprintf into a buffer that always fits eleven ints, then copy: C90
	 * has no snprintf guarantee for every toolchain we build with.
	 * v0.17.1 appended the hider-cam setting as the 11th field; cgame
	 * and qagame ship in the same pk3, so both sides always agree. */
	sprintf(buf, "%d %d %d %d %d %d %d %d %d %d %d", s->phase, s->round, s->phaseEnd, s->seekTeam,
	        s->hiders, s->hidersTotal, s->winner, s->reason, s->blind ? 1 : 0, s->infect ? 1 : 0,
	        s->hidecam);
	len = (int)strlen(buf);
	if (len >= size)
	{
		out[0] = '\0';
		return 0;
	}
	memcpy(out, buf, (size_t)len + 1);
	return len;
}

int vg_HNS_UnpackCS(const char *in, vg_hns_cs_t *s)
{
	vg_hns_cs_t t;
	const char  *p;
	int         n, tokens;

	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	/* Only digits, spaces and a minus sign: anything else is not ours.
	 * Count the fields on the way: sscanf would silently ignore a
	 * twelfth one, and a value with more fields than we know is not a
	 * state we can trust (v0.17.1 made the count 10 or 11). */
	tokens = 0;
	for (p = in; *p; p++)
	{
		if (!((*p >= '0' && *p <= '9') || *p == ' ' || *p == '-'))
		{
			return 0;
		}
		if (*p != ' ' && (p == in || p[-1] == ' '))
		{
			tokens++;
		}
	}
	if (tokens != 10 && tokens != 11)
	{
		return 0;
	}
	memset(&t, 0, sizeof(t));
	n = sscanf(in, "%d %d %d %d %d %d %d %d %d %d %d", &t.phase, &t.round, &t.phaseEnd, &t.seekTeam,
	           &t.hiders, &t.hidersTotal, &t.winner, &t.reason, &t.blind, &t.infect, &t.hidecam);
	/* Ten fields = a v0.16/v0.17.0 value (a demo recorded on such a
	 * server): still a valid round state, just without the hider cam
	 * (t.hidecam stays 0 from the memset). */
	if (n != tokens)
	{
		return 0;
	}
	if (t.phase < 0 || t.phase >= VG_HNS_PH_COUNT || t.round < 0 || t.round > 100000
	    || t.phaseEnd < 0 || (t.seekTeam != 0 && t.seekTeam != 1 && t.seekTeam != 2)
	    || t.hiders < 0 || t.hiders > 64 || t.hidersTotal < 0 || t.hidersTotal > 64
	    || t.winner < VG_HNS_WIN_NONE || t.winner > VG_HNS_WIN_SEEKERS
	    || t.reason < VG_HNS_R_NONE || t.reason > VG_HNS_R_MAPTIME
	    || (t.blind != 0 && t.blind != 1) || (t.infect != 0 && t.infect != 1)
	    || t.hidecam < VG_HNS_CAM_OFF || t.hidecam > VG_HNS_CAM_ROUND)
	{
		return 0;
	}
	*s = t;
	return 1;
}

/* ------------------------------------------------------------------ */
/* Hider cam (v0.17.1)                                                */
/* ------------------------------------------------------------------ */

/** The phase rule both switching on and staying on share. */
static int vg_hns_camPhaseOk(int setting, int phase)
{
	if (setting == VG_HNS_CAM_HIDE)
	{
		/* Only while the seekers are frozen and blind: nothing a look
		 * around a corner could reveal about them. */
		return phase == VG_HNS_PH_HIDE;
	}
	if (setting == VG_HNS_CAM_ROUND)
	{
		return phase == VG_HNS_PH_HIDE || phase == VG_HNS_PH_SEEK;
	}
	return 0;
}

int vg_HNS_CamRule(int setting, int phase, int role, int now, int readyAt)
{
	if (setting != VG_HNS_CAM_HIDE && setting != VG_HNS_CAM_ROUND)
	{
		return VG_HNS_CAMR_DISABLED;
	}
	/* Role before phase: a seeker asking during the seek phase in mode
	 * 1 should hear "hiders only", the rule he can never meet, not a
	 * phase hint that suggests waiting would help. */
	if (role != VG_HNS_ROLE_HIDER)
	{
		return VG_HNS_CAMR_ROLE;
	}
	if (!vg_hns_camPhaseOk(setting, phase))
	{
		return VG_HNS_CAMR_PHASE;
	}
	/* The cooldown only exists in mode 2; in mode 1 readyAt is never
	 * set, but ignoring it there keeps a stale value harmless. */
	if (setting == VG_HNS_CAM_ROUND && readyAt > 0 && now < readyAt)
	{
		return VG_HNS_CAMR_COOLDOWN;
	}
	return VG_HNS_CAMR_OK;
}

int vg_HNS_CamUntil(int setting, int now, int timeMs)
{
	if (setting == VG_HNS_CAM_ROUND)
	{
		return now + (timeMs > 0 ? timeMs : 1);
	}
	/* Mode 1: no own limit, the end of the hide phase ends it. */
	return 0;
}

int vg_HNS_CamKeep(int setting, int phase, int role, int now, int until)
{
	if (role != VG_HNS_ROLE_HIDER || !vg_hns_camPhaseOk(setting, phase))
	{
		return 0;
	}
	if (until > 0 && now >= until)
	{
		return 0;
	}
	return 1;
}

int vg_HNS_CamReadyAt(int setting, int now, int cooldownMs)
{
	if (setting == VG_HNS_CAM_ROUND && cooldownMs > 0)
	{
		return now + cooldownMs;
	}
	return now;
}

int vg_HNS_CamInputEnds(int forwardmove, int rightmove, int upmove, int fire)
{
	/* upmove > 0 is jump; < 0 (crouch held) is allowed on purpose. */
	return forwardmove != 0 || rightmove != 0 || upmove > 0 || fire != 0;
}

/* ------------------------------------------------------------------ */
/* Visibility meter (v0.17.1)                                         */
/* ------------------------------------------------------------------ */

/*
 * The numbers (our own, tuned on the stock maps' light grids, see
 * docs/VG_FUN_MODE.md "Visibility meter"):
 *   posture   standing 100 %, crouching 75 %, prone 50 % of the light
 *             score: roughly how much of the body still sticks out;
 *   movement  +20 for walking / crouch-walking (above 30 u/s), +40 for
 *             running (above 200 u/s; the stock run speed is 320):
 *             motion is seen even in the dark;
 *   levels    below 34 low, below 67 medium, else high: thirds of the
 *             scale, so "standing in full sun" is high, "prone in full
 *             sun" medium and "still in the shadow" low.
 */
#define VG_HNS_VIS_WALK_SPEED  30
#define VG_HNS_VIS_RUN_SPEED   200
#define VG_HNS_VIS_WALK_BONUS  20
#define VG_HNS_VIS_RUN_BONUS   40
#define VG_HNS_VIS_LOW_BELOW   34
#define VG_HNS_VIS_MED_BELOW   67

int vg_HNS_VisLightPct(int lum, int dark, int bright)
{
	int pct;

	if (bright <= dark)
	{
		/* A map without contrast (one flat light everywhere): every
		 * spot is the same, call it the middle. */
		return 50;
	}
	if (lum <= dark)
	{
		return 0;
	}
	if (lum >= bright)
	{
		return 100;
	}
	pct = (lum - dark) * 100 / (bright - dark);
	return pct;
}

int vg_HNS_VisScore(int lightPct, int pose, int speed)
{
	int score;

	if (lightPct < 0)
	{
		return VG_HNS_VIS_UNKNOWN;
	}
	if (lightPct > 100)
	{
		lightPct = 100;
	}
	switch (pose)
	{
	case VG_HNS_POSE_PRONE:
		score = lightPct * 50 / 100;
		break;
	case VG_HNS_POSE_CROUCH:
		score = lightPct * 75 / 100;
		break;
	default:
		score = lightPct;
		break;
	}
	if (speed > VG_HNS_VIS_RUN_SPEED)
	{
		score += VG_HNS_VIS_RUN_BONUS;
	}
	else if (speed > VG_HNS_VIS_WALK_SPEED)
	{
		score += VG_HNS_VIS_WALK_BONUS;
	}
	return score > 100 ? 100 : score;
}

int vg_HNS_VisLevel(int score)
{
	if (score < 0)
	{
		return VG_HNS_VIS_UNKNOWN;
	}
	if (score < VG_HNS_VIS_LOW_BELOW)
	{
		return VG_HNS_VIS_LOW;
	}
	if (score < VG_HNS_VIS_MED_BELOW)
	{
		return VG_HNS_VIS_MEDIUM;
	}
	return VG_HNS_VIS_HIGH;
}

int vg_HNS_GridSetup(const float mins[3], const float maxs[3], const float size[3],
                     float origin[3], int bounds[3])
{
	int    i;
	double total = 1.0;

	for (i = 0; i < 3; i++)
	{
		double top;

		if (!(size[i] > 0.f))
		{
			return 0;
		}
		/* The first grid point is the world's minimum rounded UP to the
		 * grid, the last one the maximum rounded DOWN: every grid point
		 * lies inside the world box. */
		origin[i] = (float)(size[i] * ceil(mins[i] / size[i]));
		top       = size[i] * floor(maxs[i] / size[i]);
		bounds[i] = (int)((top - origin[i]) / size[i]) + 1;
		if (bounds[i] < 1)
		{
			return 0;
		}
		total *= bounds[i];
	}
	/* 16M points (128 MB of grid) is far beyond any ET map (the stock
	 * maps have 10k..250k): treat it as a broken file. */
	if (total > 16777216.0)
	{
		return 0;
	}
	return (int)total;
}

/** Rec.601 luma of one rgb byte triple, 0..255, integer only. */
static int vg_hns_luma(const unsigned char *c)
{
	return (299 * c[0] + 587 * c[1] + 114 * c[2]) / 1000;
}

int vg_HNS_GridLum(const unsigned char *grid, int points, const float origin[3], const float size[3],
                   const int bounds[3], const float point[3])
{
	int    cell[3], i, j;
	float  frac[3];
	double sum = 0.0, weight = 0.0;

	if (!grid || points <= 0 || (double)bounds[0] * bounds[1] * bounds[2] > (double)points)
	{
		return -1;
	}
	for (i = 0; i < 3; i++)
	{
		double v;

		if (!(size[i] > 0.f) || bounds[i] < 1)
		{
			return -1;
		}
		v       = (point[i] - origin[i]) / size[i];
		cell[i] = (int)floor(v);
		frac[i] = (float)(v - cell[i]);
		/* Outside the grid: stick to the edge cell (a player can stand
		 * above the last grid row on a high roof). */
		if (cell[i] < 0)
		{
			cell[i] = 0;
			frac[i] = 0.f;
		}
		else if (cell[i] >= bounds[i] - 1)
		{
			cell[i] = bounds[i] - 1;
			frac[i] = 0.f;
		}
	}
	/* The eight corners of the cell, weighted by distance. */
	for (i = 0; i < 8; i++)
	{
		int                 idx[3], off;
		double              f = 1.0;
		const unsigned char *d;

		for (j = 0; j < 3; j++)
		{
			if (i & (1 << j))
			{
				f     *= frac[j];
				idx[j] = cell[j] + 1 < bounds[j] ? cell[j] + 1 : cell[j];
			}
			else
			{
				f     *= 1.0 - frac[j];
				idx[j] = cell[j];
			}
		}
		if (f <= 0.0)
		{
			continue;
		}
		off = (idx[2] * bounds[1] + idx[1]) * bounds[0] + idx[0];
		d   = grid + (size_t)off * 8;
		/* A point inside solid has no light at all: leave it out and
		 * re-weight the rest, so a wall next to the player does not
		 * pull the light down. */
		if (!(d[0] | d[1] | d[2] | d[3] | d[4] | d[5]))
		{
			continue;
		}
		sum    += f * (vg_hns_luma(d) + vg_hns_luma(d + 3));
		weight += f;
	}
	if (weight <= 0.0)
	{
		return -1;
	}
	return (int)(sum / weight + 0.5);
}
