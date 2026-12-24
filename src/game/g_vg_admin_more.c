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
 * g_vg_admin_more.c - !stats, !records, !givexp, !userlist and
 * !userdelete.
 *
 * Map records: at the end of a map the best human player per kind goes
 * into vg_records.txt (g_vg_records_core.c). The file is read each time
 * it is needed, which is rare, so deleting it is all it takes to start
 * over. Only where the counters are those of ONE map in the normal game:
 * not in a campaign, stopwatch or a game mode.
 *
 * Clean-room note: the command names are known from other ET mods; only
 * their public command descriptions were used.
 */

#include "g_vg_admin_local.h"
#include "g_vg_house.h"   /* VanguardMod: house rules of a server */
#include "g_vg_mode.h"
#include "g_vg_records_core.h"

#define VG_REC_FILE     "vg_records.txt"
#define VG_REC_MIN_ATTS 100    /* shots before an accuracy counts        */
#define VG_USERLIST_MAX 15
#define VG_GIVEXP_MAX   1000

static vg_rec_table_t s_rec;

/* ------------------------------------------------------------------ */
/* Numbers of one player on this map                                  */
/* ------------------------------------------------------------------ */

typedef struct
{
	int headshots;
	int revives;
	int atts;
	int accuracy;       /* tenths of a percent                         */
} vg_sum_t;

static void vg_more_sum(const gclient_t *cl, vg_sum_t *s)
{
	unsigned int hits = 0, atts = 0;
	int          i;

	memset(s, 0, sizeof(*s));
	for (i = 0; i < WS_MAX; i++)
	{
		/* Guns only: a grenade or a medic's needle is no aim. */
		if (aWeaponInfo[i].fHasHeadShots)
		{
			atts         += cl->sess.aWeaponStats[i].atts;
			hits         += cl->sess.aWeaponStats[i].hits;
			s->headshots += (int)cl->sess.aWeaponStats[i].headshots;
		}
	}
	/* The syringe counts a revive as a hit (g_weapon.c). */
	/* ... and poisoning an enemy as well (vg_FunPO_Inject). */
	s->revives = (int)cl->sess.aWeaponStats[WS_SYRINGE].hits - cl->pers.vgPoisonStats.injected;
	if (s->revives < 0)
	{
		s->revives = 0;
	}
	s->atts     = (int)atts;
	s->accuracy = atts ? (int)(1000.0f * hits / atts) : 0;
}

/* !stats [player]: open information (the scoreboard and /stats show the
 * same), so no protection rule. */
void vg_admin_cmdStats(vg_admin_ctx_t *ctx)
{
	int       t;
	gclient_t *cl;
	vg_sum_t  s;
	char      nm[VG_ADMIN_NAME_MAX];

	if (ctx->args.argc < 2 && ctx->clientNum < 0)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !stats <player>");
		return;
	}
	t = ctx->args.argc < 2 ? ctx->clientNum : vg_Admin_Resolve(ctx, 1, qtrue);
	if (t < 0)
	{
		return;
	}
	cl = &level.clients[t];
	vg_more_sum(cl, &s);
	vg_Admin_SlotName(t, nm, sizeof(nm));
	vg_Admin_Reply(ctx, "^3!stats:^7 %s^7 on this map", nm);
	vg_Admin_Reply(ctx, "  kills ^2%d^7, deaths ^1%d^7, kills per death %.2f", cl->sess.kills, cl->sess.deaths,
	               (float)cl->sess.kills / (cl->sess.deaths > 0 ? cl->sess.deaths : 1));
	vg_Admin_Reply(ctx, "  headshots %d, accuracy %.1f percent, revives %d", s.headshots, s.accuracy / 10.0f, s.revives);
	vg_Admin_Reply(ctx, "  damage given %d, received %d, XP %d", cl->sess.damage_given, cl->sess.damage_received,
	               cl->ps.stats[STAT_XP]);
	if (vg_Fun_GetInt("vg_fun_throwknives", 0))
	{
		const vg_tk_stats_t *k = &cl->pers.vgKnifeStats;

		vg_Admin_Reply(ctx, "  knives thrown %d, hits %d, kills %d, farthest hit %d m", k->thrown, k->hits, k->kills, vg_TK_Metres(k->farthest));
	}
	if (vg_FunPO_On())
	{
		const vg_po_stats_t *p = &cl->pers.vgPoisonStats;

		vg_Admin_Reply(ctx, "  enemies poisoned %d, poison damage %d, kills %d", p->injected, p->damage, p->kills);
	}
}

/* ------------------------------------------------------------------ */
/* Map records                                                        */
/* ------------------------------------------------------------------ */

static void vg_rec_load(void)
{
	fileHandle_t f;
	int          len, done = 0, n = 0, i;
	char         chunk[1024], line[VG_REC_LINE_MAX];

	s_rec.num = 0;
	len       = trap_FS_FOpenFile(VG_REC_FILE, &f, FS_READ);
	if (len < 0 || !f)
	{
		return;
	}
	while (done < len)
	{
		int want = len - done > (int)sizeof(chunk) ? (int)sizeof(chunk) : len - done;

		trap_FS_Read(chunk, want, f);
		done += want;
		for (i = 0; i < want; i++)
		{
			if (chunk[i] == '\n')
			{
				line[n] = '\0';
				vg_Rec_ParseLine(&s_rec, line);
				n = 0;
			}
			else if (n < (int)sizeof(line) - 1)
			{
				line[n++] = chunk[i];
			}
		}
	}
	trap_FS_FCloseFile(f);
}

/* Temp file and rename, as the admin database: a full disk or a crash
 * leaves the old records intact. */
static void vg_rec_save(void)
{
	fileHandle_t f;
	int          i;
	qboolean     ok = qtrue;
	char         line[VG_REC_LINE_MAX];

	if (trap_FS_FOpenFile(VG_REC_FILE ".tmp", &f, FS_WRITE) < 0 || !f)
	{
		G_Printf("^3vg_records: could not write %s\n", VG_REC_FILE);
		return;
	}
	for (i = 0; i < s_rec.num && ok; i++)
	{
		int len;

		vg_Rec_Format(&s_rec.r[i], line);
		len = (int)strlen(line);
		ok  = trap_FS_Write(line, len, f) == len ? qtrue : qfalse;
	}
	trap_FS_FCloseFile(f);
	if (!ok)
	{
		G_Printf("^3vg_records: could not write %s (disk full?)\n", VG_REC_FILE);
		return;
	}
	trap_FS_Rename(VG_REC_FILE ".tmp", VG_REC_FILE);
}

/* A whole line per kind (no glued words: docs/I18N.md). */
static const char *vg_rec_text(const vg_rec_t *r)
{
	switch (r->kind)
	{
	case VG_REC_KILLS:
		return vg_Tr("most kills: ^2%d^7 by %s", r->value, r->name);
	case VG_REC_HEADSHOTS:
		return vg_Tr("most headshots: ^2%d^7 by %s", r->value, r->name);
	case VG_REC_DAMAGE:
		return vg_Tr("most damage: ^2%d^7 by %s", r->value, r->name);
	case VG_REC_SPREE:
		return vg_Tr("most kills without dying: ^2%d^7 by %s", r->value, r->name);
	case VG_REC_REVIVES:
		return vg_Tr("most revives: ^2%d^7 by %s", r->value, r->name);
	default:
		return vg_Tr("best accuracy: ^2%.1f percent^7 by %s", r->value / 10.0f, r->name);
	}
}

/* From BeginIntermission, once per map end. */
void vg_Records_MapEnd(void)
{
	int      i, k, now, changed = 0;
	int      best[VG_REC_KINDS], who[VG_REC_KINDS];
	char     map[MAX_QPATH], nm[VG_ADMIN_NAME_MAX];
	vg_sum_t s;

	if (!vg_records.integer || vg_Mode_Selected() || g_gamestate.integer != GS_PLAYING
	    || (g_gametype.integer != GT_WOLF && g_gametype.integer != GT_WOLF_MAPVOTE))
	{
		return;
	}
	memset(best, 0, sizeof(best));
	memset(who, 0, sizeof(who));
	for (i = 0; i < level.maxclients; i++)
	{
		gclient_t *cl = &level.clients[i];
		int       v[VG_REC_KINDS];

		/* Kills against bots do count: many servers live from bots, and
		 * the record belongs to this server only. */
		if (cl->pers.connected != CON_CONNECTED || (g_entities[i].r.svFlags & SVF_BOT))
		{
			continue;
		}
		vg_more_sum(cl, &s);
		v[VG_REC_KILLS]     = cl->sess.kills;
		v[VG_REC_HEADSHOTS] = s.headshots;
		v[VG_REC_DAMAGE]    = cl->sess.damage_given;
		v[VG_REC_REVIVES]   = s.revives;
		v[VG_REC_ACCURACY]  = s.atts >= VG_REC_MIN_ATTS ? s.accuracy : 0;
		v[VG_REC_SPREE]     = vg_House_BestSpree(i);
		for (k = 0; k < VG_REC_KINDS; k++)
		{
			if (v[k] > best[k])
			{
				best[k] = v[k];
				who[k]  = i;
			}
		}
	}
	vg_rec_load();
	trap_Cvar_VariableStringBuffer("mapname", map, sizeof(map));
	now = vg_Admin_Now();
	for (k = 0; k < VG_REC_KINDS; k++)
	{
		int res;

		if (!best[k])
		{
			continue;
		}
		vg_Admin_SlotName(who[k], nm, sizeof(nm));
		res = vg_Rec_Offer(&s_rec, map, k, best[k], now, nm);
		if (res != VG_REC_NO)
		{
			changed++;
		}
		/* The first ones on a map are no news, only a beaten one is. */
		if (res == VG_REC_BEATEN)
		{
			vg_Admin_Announce("^3New record on %s:^7 %s", map, vg_rec_text(&s_rec.r[vg_Rec_Find(&s_rec, map, k)]));
		}
	}
	if (changed)
	{
		vg_rec_save();
	}
}

void vg_admin_cmdRecords(vg_admin_ctx_t *ctx)
{
	char map[MAX_QPATH], date[32];
	int  k, i, shown = 0;

	if (!vg_records.integer)
	{
		vg_Admin_Reply(ctx, "^3!records:^7 the records are off on this server (vg_records 0)");
		return;
	}
	trap_Cvar_VariableStringBuffer("mapname", map, sizeof(map));
	if (ctx->args.argc > 1)
	{
		Q_strncpyz(map, ctx->args.argv[1], sizeof(map));
	}
	if (!vg_Admin_ValidMapName(map))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !records [mapname]");
		return;
	}
	vg_rec_load();
	for (k = 0; k < VG_REC_KINDS; k++)
	{
		if ((i = vg_Rec_Find(&s_rec, map, k)) < 0)
		{
			continue;
		}
		if (!shown++)
		{
			vg_Admin_Reply(ctx, "^3!records:^7 the best on %s", map);
		}
		vg_Admin_FormatDate(s_rec.r[i].date, date, sizeof(date));
		date[10] = '\0';      /* the day is enough */
		vg_Admin_Reply(ctx, "  %s ^9(%s)", vg_rec_text(&s_rec.r[i]), date);
	}
	if (!shown)
	{
		vg_Admin_Reply(ctx, "^3!records:^7 no records on %s yet, they are made at the end of a map", map);
	}
}

/* ------------------------------------------------------------------ */
/* !givexp                                                            */
/* ------------------------------------------------------------------ */

void vg_admin_cmdGivexp(vg_admin_ctx_t *ctx)
{
	static const struct
	{
		const char  *word;
		skillType_t skill;
	} skills[] =
	{
		{ "battle",   SK_BATTLE_SENSE                             },
		{ "engineer", SK_EXPLOSIVES_AND_CONSTRUCTION              },
		{ "medic",    SK_FIRST_AID                                },
		{ "signals",  SK_SIGNALS                                  },
		{ "light",    SK_LIGHT_WEAPONS                            },
		{ "heavy",    SK_HEAVY_WEAPONS                            },
		{ "covert",   SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS }
	};
	int       t, points, i, team;
	int       skill = SK_BATTLE_SENSE;
	gclient_t *cl;
	float     teamXp;
	int       teamScore;
	char      nm[VG_ADMIN_NAME_MAX];

	if (ctx->args.argc < 3 || vg_Admin_ParseInt(ctx->args.argv[2], &points) != 0 || points < 1 || points > VG_GIVEXP_MAX)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !givexp <player> <1-1000> [battle|engineer|medic|signals|light|heavy|covert]");
		return;
	}
	if (ctx->args.argc > 3)
	{
		for (i = 0; i < (int)ARRAY_LEN(skills) && Q_stricmp(ctx->args.argv[3], skills[i].word); i++)
		{
		}
		if (i == (int)ARRAY_LEN(skills))
		{
			vg_Admin_Reply(ctx, "^3usage:^7 !givexp <player> <1-1000> [battle|engineer|medic|signals|light|heavy|covert]");
			return;
		}
		skill = skills[i].skill;
	}
	/* Skill levels change health, ammo and weapons: never on a cup
	 * server. */
	if (!vg_fun.integer)
	{
		vg_Admin_Reply(ctx, "^3!givexp:^7 not on a cup server (needs vg_fun 1)");
		return;
	}
	if ((t = vg_Admin_Target(ctx, 1, qtrue)) < 0)
	{
		return;
	}
	cl   = &level.clients[t];
	team = cl->sess.sessionTeam;
	/* The cases in which G_AddSkillPoints silently does nothing. */
	if (g_gamestate.integer != GS_PLAYING || level.intermissiontime || g_gametype.integer == GT_WOLF_LMS
	    || cl->pers.connected != CON_CONNECTED || (team != TEAM_AXIS && team != TEAM_ALLIES))
	{
		vg_Admin_Reply(ctx, "^3!givexp:^7 only while a match is running, for a player in a team");
		return;
	}
	/* A present for the player, not for his team's score. */
	teamXp    = level.teamXP[skill][team - TEAM_AXIS];
	teamScore = level.teamScores[team];
	G_AddSkillPoints(&g_entities[t], (skillType_t)skill, (float)points, VG_N_("admin present"));
	level.teamXP[skill][team - TEAM_AXIS] = teamXp;
	level.teamScores[team]                = teamScore;
	CalculateRanks();
	vg_Admin_SlotName(t, nm, sizeof(nm));
	vg_Admin_Announce("^3givexp:^7 %s^7 got %d XP from %s", nm, points, ctx->name);
	vg_Admin_Log(ctx, "ok", t, va("givexp %d", points));
}

/* ------------------------------------------------------------------ */
/* !userlist / !userdelete                                            */
/* ------------------------------------------------------------------ */

/* The stored players (name history), newest visit first. */
void vg_admin_cmdUserlist(vg_admin_ctx_t *ctx)
{
	vg_admin_db_t *db = vg_Admin_DB();
	int           m[VG_USERLIST_MAX];
	int           n = 0, i, k;
	char          sid[VG_ADMIN_SHORTID_LEN + 1], date[32];

	if (ctx->args.argc > 1)
	{
		n = vg_AdminDB_SearchName(db, vg_Admin_ArgsRest(&ctx->args, 1), m, VG_USERLIST_MAX);
	}
	else
	{
		for (i = 0; i < db->numPlayers; i++, n++)
		{
			/* Insertion sort into the newest VG_USERLIST_MAX. */
			k = n < VG_USERLIST_MAX ? n : VG_USERLIST_MAX;
			while (k > 0 && db->players[m[k - 1]].last < db->players[i].last)
			{
				if (k < VG_USERLIST_MAX)
				{
					m[k] = m[k - 1];
				}
				k--;
			}
			if (k < VG_USERLIST_MAX)
			{
				m[k] = i;
			}
		}
	}
	if (!n)
	{
		vg_Admin_Reply(ctx, "^3!userlist:^7 no stored player found");
		return;
	}
	vg_Admin_Reply(ctx, "^3!userlist:^7 %d stored players (id, level, last visit, name)", n);
	for (i = 0; i < n && i < VG_USERLIST_MAX; i++)
	{
		const vg_admin_player_t *pl = &db->players[m[i]];

		vg_Admin_ShortId(pl->id, sid);
		vg_Admin_FormatDate(pl->last, date, sizeof(date));
		vg_Admin_Reply(ctx, "  #%s %3d  %s  %s", sid, vg_AdminDB_LevelOf(db, pl->id), date, pl->numAliases ? pl->aliases[0] : "?");
	}
	if (n > VG_USERLIST_MAX)
	{
		vg_Admin_Reply(ctx, "  ... %d more: !userlist <part of a name>, details: !finger #id", n - VG_USERLIST_MAX);
	}
}

/* Forget a player: level, names and warnings. Needs "setlevel", because
 * it takes a level away. */
void vg_admin_cmdUserdelete(vg_admin_ctx_t *ctx)
{
	vg_admin_db_t *db = vg_Admin_DB();
	int           slot, kind, now = vg_Admin_Now();
	char          id[VG_ADMIN_ID_LEN + 1], nm[VG_ADMIN_NAME_MAX], sid[VG_ADMIN_SHORTID_LEN + 1];

	if (ctx->args.argc < 2 || ctx->args.argv[1][0] != '#')
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !userdelete <#id> (the ids: !userlist)");
		return;
	}
	kind = vg_Admin_TargetAny(ctx, 1, qfalse, qtrue, &slot, id);
	if (kind == VG_ADMIN_TGT_NONE)
	{
		return;
	}
	if (kind == VG_ADMIN_TGT_ONLINE)
	{
		vg_Admin_Reply(ctx, "^3!userdelete:^7 that player is here now and would be stored again at once");
		return;
	}
	/* Not a way around !unban and !unmute, which are other permissions. */
	if (vg_AdminDB_FindBan(db, id, now) >= 0 || vg_AdminDB_FindMute(db, id, now) >= 0)
	{
		vg_Admin_Reply(ctx, "^3!userdelete:^7 that player is banned or muted; lift that first (!unban, !unmute)");
		return;
	}
	Q_strncpyz(nm, vg_AdminDB_KnownName(db, id), sizeof(nm));
	vg_Admin_ShortId(id, sid);
	if (!vg_AdminDB_DeleteUser(db, id))
	{
		vg_Admin_Reply(ctx, "^3!userdelete:^7 nothing is stored about that player");
		return;
	}
	if (!vg_Admin_SaveDB())
	{
		vg_Admin_Reply(ctx, "^3!userdelete:^7 deleted, but the file could not be written (see the server console)");
		vg_Admin_LogId(ctx, "failed", id, nm, "not saved");
		return;
	}
	vg_Admin_Reply(ctx, "^3!userdelete:^7 %s^7 (#%s) was deleted: level, names and warnings", nm[0] ? nm : "?", sid);
	vg_Admin_LogId(ctx, "ok", id, nm, NULL);
}

/* ------------------------------------------------------------------ */
/* !dewarn / !baninfo                                                 */
/* ------------------------------------------------------------------ */

void vg_admin_cmdDewarn(vg_admin_ctx_t *ctx)
{
	vg_admin_db_t *db = vg_Admin_DB();
	int           slot, kind, n, left;
	qboolean      all = qfalse;
	char          id[VG_ADMIN_ID_LEN + 1], nm[VG_ADMIN_NAME_MAX];

	if (ctx->args.argc > 2)
	{
		all = !Q_stricmp(ctx->args.argv[2], "all") ? qtrue : qfalse;
	}
	if (ctx->args.argc < 2 || ctx->args.argc > 3 || (ctx->args.argc == 3 && !all))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !dewarn <player|#id> [all]");
		return;
	}
	/* Not for oneself, and with the protection rule like !warn. */
	kind = vg_Admin_TargetAny(ctx, 1, qfalse, qtrue, &slot, id);
	if (kind == VG_ADMIN_TGT_NONE)
	{
		return;
	}
	if (!id[0])
	{
		vg_Admin_Reply(ctx, "^3!dewarn:^7 nothing is stored about that player (a bot, or no valid cl_guid)");
		return;
	}
	if (kind == VG_ADMIN_TGT_ONLINE)
	{
		vg_Admin_SlotName(slot, nm, sizeof(nm));
	}
	else
	{
		Q_strncpyz(nm, vg_AdminDB_KnownName(db, id), sizeof(nm));
	}
	n = all ? vg_AdminDB_ClearWarns(db, id) : vg_AdminDB_RemoveLastWarn(db, id);
	if (!n)
	{
		vg_Admin_Reply(ctx, "^3!dewarn:^7 %s^7 has no warnings", nm);
		return;
	}
	vg_Admin_SaveDB();
	left = vg_AdminDB_CountWarns(db, id, vg_Admin_Now(), vg_Admin_WarnSecs());
	if (kind == VG_ADMIN_TGT_ONLINE)
	{
		/* The warning was public, so is taking it back. */
		vg_Admin_Announce("^3dewarn:^7 a warning of %s^7 was taken back by %s^7, left: %d", nm, ctx->name, left);
		vg_Admin_Log(ctx, "ok", slot, va("%d removed, %d left", n, left));
	}
	else
	{
		vg_Admin_Reply(ctx, "^3!dewarn:^7 warnings of %s^7 left: %d", nm, left);
		vg_Admin_LogId(ctx, "ok", id, nm, va("%d removed, %d left", n, left));
	}
}

/* !note <player|#id> [text]: write a note, or without a text read them.
 * Only admins with "warn" see them; the player learns nothing. */
void vg_admin_cmdNote(vg_admin_ctx_t *ctx)
{
	vg_admin_db_t *db = vg_Admin_DB();
	int           slot, kind, i, n;
	char          id[VG_ADMIN_ID_LEN + 1], nm[VG_ADMIN_NAME_MAX], text[VG_ADMIN_REASON_MAX], date[32];

	if (ctx->args.argc < 2)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !note <player|#id> [text]   (without a text: read the notes)");
		return;
	}
	kind = vg_Admin_TargetAny(ctx, 1, qtrue, qtrue, &slot, id);
	if (kind == VG_ADMIN_TGT_NONE)
	{
		return;
	}
	if (!id[0])
	{
		vg_Admin_Reply(ctx, "^3!note:^7 nothing can be stored about that player (a bot, or no valid cl_guid)");
		return;
	}
	if (kind == VG_ADMIN_TGT_ONLINE)
	{
		vg_Admin_SlotName(slot, nm, sizeof(nm));
	}
	else
	{
		Q_strncpyz(nm, vg_AdminDB_KnownName(db, id), sizeof(nm));
	}
	if (ctx->args.argc < 3)
	{
		for (n = 1; (i = vg_AdminDB_FindNote(db, id, n)) >= 0; n++)
		{
			vg_Admin_FormatDate(db->notes[i].created, date, sizeof(date));
			vg_Admin_Reply(ctx, "  %d. %s  %s^7 (%s^7)", n, date, db->notes[i].reason, db->notes[i].by);
		}
		vg_Admin_Reply(ctx, "^3!note:^7 %d notes about %s", n - 1, nm);
		return;
	}
	vg_Admin_Sanitize(vg_Admin_ArgsRest(&ctx->args, 2), text, sizeof(text));
	if (vg_AdminDB_AddNote(db, id, nm, text, ctx->name, vg_Admin_Now()) != 0)
	{
		vg_Admin_Reply(ctx, "^3!note:^7 not stored");
		return;
	}
	vg_Admin_SaveDB();
	vg_Admin_Reply(ctx, "^3!note:^7 stored for %s^7", nm);
	vg_Admin_LogId(ctx, "ok", id, nm, text);
}

/* !delnote <player|#id> <number|all> */
void vg_admin_cmdDelnote(vg_admin_ctx_t *ctx)
{
	vg_admin_db_t *db = vg_Admin_DB();
	int           slot, n = 0, gone;
	char          id[VG_ADMIN_ID_LEN + 1];

	if (ctx->args.argc != 3 || (Q_stricmp(ctx->args.argv[2], "all") && (vg_Admin_ParseInt(ctx->args.argv[2], &n) != 0 || n < 1)))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !delnote <player|#id> <number|all>   (numbers: !note <player>)");
		return;
	}
	if (vg_Admin_TargetAny(ctx, 1, qtrue, qtrue, &slot, id) == VG_ADMIN_TGT_NONE)
	{
		return;
	}
	gone = id[0] ? vg_AdminDB_RemoveNotes(db, id, n) : 0;
	if (gone)
	{
		vg_Admin_SaveDB();
		vg_Admin_LogId(ctx, "ok", id, vg_AdminDB_KnownName(db, id), va("%d removed", gone));
	}
	vg_Admin_Reply(ctx, "^3!delnote:^7 %d notes deleted", gone);
}

void vg_admin_cmdBaninfo(vg_admin_ctx_t *ctx)
{
	vg_admin_db_t        *db = vg_Admin_DB();
	const vg_admin_rec_t *b;
	int                  num, i, now = vg_Admin_Now();
	char                 date[32], left[32], sid[VG_ADMIN_SHORTID_LEN + 1];

	if (ctx->args.argc < 2 || vg_Admin_ParseInt(ctx->args.argv[1][0] == '#' ? ctx->args.argv[1] + 1 : ctx->args.argv[1], &num) != 0)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !baninfo <ban number>   (numbers: !showbans)");
		return;
	}
	if ((i = vg_AdminDB_FindBanNum(db, num)) < 0)
	{
		vg_Admin_Reply(ctx, "^3!baninfo:^7 there is no local ban #%d", num);
		return;
	}
	b = &db->bans[i];
	vg_Admin_ShortId(b->id, sid);
	vg_Admin_Reply(ctx, "^3!baninfo:^7 local ban #%d: %s^7 (#%s)", b->num, b->name, sid);
	vg_Admin_FormatDate(b->created, date, sizeof(date));
	vg_Admin_Reply(ctx, "  banned on %s UTC by %s", date, b->by);
	if (!b->expires)
	{
		vg_Admin_Reply(ctx, "  permanent");
	}
	else if (b->expires <= now)
	{
		vg_Admin_Reply(ctx, "  expired");
	}
	else
	{
		vg_Admin_FormatDate(b->expires, date, sizeof(date));
		vg_Admin_FormatDuration(b->expires - now, left, sizeof(left));
		vg_Admin_Reply(ctx, "  until %s UTC, %s left", date, left);
	}
	vg_Admin_Reply(ctx, "  reason: %s", b->reason);
}

/* ------------------------------------------------------------------ */
/* !country / !teamstats / !resetmyxp                                 */
/* ------------------------------------------------------------------ */

extern const char *country_name[MAX_COUNTRY_NUM];

/* From the flag the scoreboard already shows, never from the address.
 * Players who hide it (cg_allowGeoIP 0) stay hidden. */
static void vg_more_country(vg_admin_ctx_t *ctx, int t)
{
	unsigned int c = level.clients[t].sess.uci;
	char         nm[VG_ADMIN_NAME_MAX];

	vg_Admin_SlotName(t, nm, sizeof(nm));
	/* 0 = bot, 246 = unknown, local or hidden (ClientConnect). */
	if (c == 0 || c == 246 || c >= MAX_COUNTRY_NUM)
	{
		vg_Admin_Reply(ctx, "  %s^7: unknown", nm);
	}
	else
	{
		vg_Admin_Reply(ctx, "  %s^7: %s", nm, country_name[c]);
	}
}

void vg_admin_cmdCountry(vg_admin_ctx_t *ctx)
{
	int i, n = 0;

	/* Off by the server owner means off here, too. */
	if (!g_countryflags.integer)
	{
		vg_Admin_Reply(ctx, "^3!country:^7 countries are off on this server (g_countryflags 0)");
		return;
	}
	if (ctx->args.argc > 1)
	{
		if ((i = vg_Admin_Resolve(ctx, 1, qtrue)) >= 0)
		{
			vg_Admin_Reply(ctx, "^3!country:^7");
			vg_more_country(ctx, i);
		}
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected != CON_CONNECTED || (g_entities[i].r.svFlags & SVF_BOT))
		{
			continue;
		}
		if (!n++)
		{
			vg_Admin_Reply(ctx, "^3!country:^7");
		}
		vg_more_country(ctx, i);
	}
	if (!n)
	{
		vg_Admin_Reply(ctx, "^3!country:^7 only bots are here");
	}
}

void vg_admin_cmdTeamstats(vg_admin_ctx_t *ctx)
{
	int team, i;

	vg_Admin_Reply(ctx, "^3!teamstats:^7 the players who are in the teams now, on this map");
	for (team = TEAM_AXIS; team <= TEAM_ALLIES; team++)
	{
		int      players = 0, bots = 0, kills = 0, deaths = 0, given = 0, revives = 0, heads = 0;
		float    hits = 0.f, atts = 0.f;
		vg_sum_t s;

		for (i = 0; i < level.maxclients; i++)
		{
			gclient_t *cl = &level.clients[i];

			if (cl->pers.connected != CON_CONNECTED || cl->sess.sessionTeam != team)
			{
				continue;
			}
			players++;
			bots += (g_entities[i].r.svFlags & SVF_BOT) ? 1 : 0;
			vg_more_sum(cl, &s);
			kills   += cl->sess.kills;
			deaths  += cl->sess.deaths;
			given   += cl->sess.damage_given;
			revives += s.revives;
			heads   += s.headshots;
			atts    += s.atts;
			hits    += s.atts * (s.accuracy / 1000.0f);
		}
		/* A whole line per team (no glued words: docs/I18N.md). */
		if (team == TEAM_AXIS)
		{
			vg_Admin_Reply(ctx, "^1Axis^7: %d players (%d bots)", players, bots);
		}
		else
		{
			vg_Admin_Reply(ctx, "^4Allies^7: %d players (%d bots)", players, bots);
		}
		vg_Admin_Reply(ctx, "  kills ^2%d^7, deaths ^1%d^7, damage given %d", kills, deaths, given);
		vg_Admin_Reply(ctx, "  headshots %d, accuracy %.1f percent, revives %d", heads, atts > 0.f ? 100.0f * hits / atts : 0.f, revives);
	}
}

/* For everybody: it only takes away what is one's own. */
void vg_admin_cmdResetmyxp(vg_admin_ctx_t *ctx)
{
	if (ctx->clientNum < 0)
	{
		vg_Admin_Reply(ctx, "^3!resetmyxp:^7 only in the game");
		return;
	}
	/* There is no way back, so a typo must not be enough. */
	if (ctx->args.argc != 2 || Q_stricmp(ctx->args.argv[1], "yes"))
	{
		vg_Admin_Reply(ctx, "^3!resetmyxp:^7 this sets your XP and skills back to zero for good. Sure? Then type: !resetmyxp yes");
		return;
	}
	G_ResetXP(&g_entities[ctx->clientNum]);
	ClientUserinfoChanged(ctx->clientNum);
	vg_Admin_Reply(ctx, "^3!resetmyxp:^7 your XP and skills are back to zero");
	vg_Admin_Log(ctx, "ok", ctx->clientNum, NULL);
}
