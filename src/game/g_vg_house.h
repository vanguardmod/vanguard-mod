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
 * g_vg_house.h - house rules of a server (g_vg_house.c). Not part of the
 * fun mode: these are about running a server, not about how a match is
 * played, so they work with vg_fun 0 too. All off by default. Include
 * after g_local.h.
 */

#ifndef VANGUARD_GAME_G_VG_HOUSE_H
#define VANGUARD_GAME_G_VG_HOUSE_H

typedef enum
{
	VG_HS_PRIVATEMSG = 0,
	VG_HS_IGNORE_MAX,
	VG_HS_RENAME_MAX,
	VG_HS_MUTE_RENAME,
	VG_HS_IP_MAX,
	VG_HS_LEVEL_MIN,
	VG_HS_KICK_BAN,
	VG_HS_TEAMHITS_KICK,
	VG_HS_TEAMHITS_MIN,
	VG_HS_TEAMHITS_BAN,
	VG_HS_UNEVEN_DIFF,
	VG_HS_UNEVEN_TIME,
	VG_HS_XP_MAX,
	VG_HS_XP_WARN,
	VG_HS_XP_MAX_BOTS,
	VG_HS_XP_DECAY,
	VG_HS_XP_DECAY_FLOOR,
	VG_HS_XP_DECAY_CLASS,
	VG_HS_XP_DECAY_KEEP,
	VG_HS_VOTE_BLOCK,
	VG_HS_VOTE_WAIT,
	VG_HS_VOTE_MUTE,
	VG_HS_VOTE_TEAMS,
	VG_HS_VOTE_CUSTOM,
	VG_HS_MAPVOTE_INCLUDE,
	VG_HS_MAPS,                 /* g_vg_maps.c reads these three itself */
	VG_HS_MAPS_ROTATION,
	VG_HS_MAPS_RATE,
	VG_HS_PLAYERCFG,
	VG_HS_PLAYERCFG_BOTS,
	VG_HS_INACTIVE_FOLLOW,
	VG_HS_INACTIVE_ALWAYS,
	VG_HS_INACTIVE_ADMINS,
	VG_HS_MINE_NOTICE,
	VG_HS_OBJECTIVE_NOTICE,
	VG_HS_OBITUARY,
	VG_HS_GIB_NOTICE,
	VG_HS_WATERMARK,
	VG_HS_WATERMARK_TIME,
	VG_HS_DROPMSG,
	VG_HS_HIDDEN,
	VG_HS_SERVERMENU,
	/* g_vg_house_more.c */
	VG_HS_LASTKILL,
	VG_HS_START_SOUND,
	VG_HS_BALANCE,
	VG_HS_BALANCE_TIME,
	VG_HS_SHORTCUTS,
	VG_HS_NAME_MIN,
	VG_HS_TEAMCHANGE_WAIT,
	VG_HS_EMPTY_TIME,
	VG_HS_EMPTY_EXEC,
	VG_HS_XP_IDLE,
	VG_HS_VOTE_TIMELIMIT_MAX,
	VG_HS_MINE_CHARGE,
	VG_HS_COUNT
} vg_house_t;

void vg_House_Init(void);
void vg_House_Frame(void);
int vg_House(int rule);
const char *vg_House_Text(int rule);

void vg_House_ClientDisconnect(int slot);
/** @brief Refusal text, or NULL. Call after the admin system knows him. */
char *vg_House_ClientConnect(int slot, qboolean isBot);
/** @brief /m, /mt, /r, /teamhits, /servermenu ...; qtrue = handled. */
qboolean vg_House_ClientCommand(gentity_t *ent, const char *cmd);
qboolean vg_House_IgnoreOk(gentity_t *ent);
/**
 * @brief Next one to watch from limbo by cg_vgFollowFireteam.
 * @return slot, -1 = stock rules, -2 = nobody of the fireteam and he wants
 *         nobody else
 */
int vg_House_FollowFireteam(gentity_t *ent, int dir);
/** @brief May he take this new name? Puts the old one back when not. */
void vg_House_Name(int slot, const char *oldName, char *name, int size);
/** @brief Reason for a drop with vg_dropmsg behind it. */
const char *vg_House_DropText(const char *reason);
/** @brief Hidden admin (vg_admin_hidden): shown as level 0. */
qboolean vg_House_Hidden(int slot);

void vg_House_Hit(gentity_t *targ, gentity_t *attacker, qboolean sameTeam, int mod);
void vg_House_Revived(gentity_t *medic);

qboolean vg_House_VoteOk(gentity_t *ent, const char *vote);
void vg_House_VoteCast(gentity_t *ent, qboolean yes);
void vg_House_VoteStart(gentity_t *ent, qboolean yes);
void vg_House_VoteEnd(qboolean passed);
void vg_House_VotedMute(int slot);
/** @brief "callvote custom <name>": the server's own votes (vg_votes.cfg). */
int vg_House_CustomVote(gentity_t *ent, char *arg, char *arg2);

/** @brief Inactivity: is he left alone although he does nothing? */
qboolean vg_House_InactiveOk(gclient_t *client);

/** @brief Mine found: qtrue = the normal notice for it is sent. */
qboolean vg_House_MineFound(gentity_t *spotter);
/** @brief What a player did for an objective (vg_objective_notice). */
typedef enum { VG_HS_DID_BUILD, VG_HS_DID_PLANT, VG_HS_DID_DEFUSE, VG_HS_DID_DESTROY } vg_houseDid_t;
void vg_House_ObjectiveDone(gentity_t *ent, vg_houseDid_t did, const char *place);
void vg_House_Gibbed(gentity_t *victim, gentity_t *attacker);

/** @brief Kill streaks for !spree, whatever vg_fun_sprees says. */
void vg_House_Killed(gentity_t *victim, gentity_t *attacker);
/** @brief Longest streak of a player on this map. */
int vg_House_BestSpree(int slot);

/* g_vg_house_more.c */
void vg_HouseMore_Init(void);
void vg_HouseMore_Frame(void);
void vg_HouseMore_Killed(gentity_t *victim, gentity_t *attacker, int mod);
/** @brief vg_teamchange_wait: may he change to this team now? Tells him why not. */
qboolean vg_House_TeamOk(gentity_t *ent, int team);
/** @brief vg_chat_shortcuts: [h] and the like in a chat line. */
void vg_House_Shortcuts(gentity_t *ent, char *text, int size);
/** @brief vg_xp_idle: no XP for killing him, he has not moved for a while. */
qboolean vg_House_Idle(const gentity_t *victim);
/** @brief vg_vote_timelimit_max: may this time limit be voted? */
qboolean vg_House_TimelimitOk(gentity_t *ent, const char *minutes);
/** @brief vg_mine_charge: who gets the charge of a mine that is taken back. */
qboolean vg_House_MineCharge(const gentity_t *owner, const gentity_t *taker);

#endif /* VANGUARD_GAME_G_VG_HOUSE_H */
