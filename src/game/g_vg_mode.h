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
 * g_vg_mode.h — qagame side of the game-mode framework (v0.18.0).
 *
 * The stock game code calls the vg_Mode_* hooks below at fixed sites
 * (spawn, death, damage, team command, snapshot, objective end, ...).
 * The framework forwards each call to the registered modes, which are
 * plain tables of callbacks (vg_mode_def_t). Hide 'n Seek is the first
 * mode (g_vg_fun_hns.c); Gun Game, LMS, Zombie, Trickjump and Lua modes
 * plug in the same way:
 *
 *   1. write g_vg_mode_<name>.c with a static vg_mode_def_t and an
 *      accessor (const vg_mode_def_t *vg_ModeXyz_Def(void));
 *   2. add the accessor to s_vg_modeTable in g_vg_mode.c;
 *   3. every hook of the mode must be a no-op (one integer test) while
 *      the mode is neither selected (vg_Mode_IsSelected) nor winding
 *      down its last round, because the framework calls the hooks of
 *      every registered mode: that keeps the dispatch trivial and lets
 *      a deselected mode finish its own clean-up (restore teams, bots)
 *      in its frame hook without a second code path.
 *
 * Long form, selection rules and the log / configstring contracts:
 * docs/GAME_MODES.md.
 */

#ifndef VANGUARD_GAME_G_VG_MODE_H
#define VANGUARD_GAME_G_VG_MODE_H

#include "bg_vg_mode.h"

struct gentity_s;
struct gclient_s;
struct usercmd_s;

/* Mode flags (vg_mode_def_t.flags). */
#define VG_MODE_F_NO_LMS   1   /* refuses the Last Man Standing gametype (its own rounds) */
#define VG_MODE_F_OWNHUD   2   /* draws its own round HUD (cgame: VG_MODE_CSF_OWNHUD)     */
/* Every player is everybody's rival while the mode is selected (One in
 * the Chamber; a Lua mode with free_for_all = true). Added in v0.22.0:
 * the players keep their Axis / Allies team for spawns, uniforms and
 * Omni-bot, so without this flag the stock code treated a kill of a
 * "team mate" as a teamkill (obituary "You killed teammate", complaint
 * prompt, -3 score, no kill XP, sprees broken) and friendly fire
 * depended on g_friendlyFire. See vg_Mode_FreeForAll. A mode whose
 * answer depends on its settings (LMS: _teams 0) uses the freeForAll
 * hook instead. */
#define VG_MODE_F_FFA      4

/* vg_mode_def_t.spawnRule answers (the same values Hide 'n Seek used
 * since v0.16.0, VG_HNS_SPAWN_*, so g_active.c keeps its logic). */
#define VG_MODE_SPAWN_STOCK  -1   /* no opinion: the stock reinforcement rules */
#define VG_MODE_SPAWN_BLOCK   0   /* stay in limbo                             */
#define VG_MODE_SPAWN_NOW     1   /* respawn now                               */

/* vg_mode_def_t.teamCommand answers. A mode that puts a joiner on a
 * team by its own rules (Zombie: a joiner during a round is a zombie,
 * everybody is human in the countdown) makes the teams uneven on
 * purpose, and the stock g_teamForceBalance check in SetTeam would
 * then refuse the very team the mode chose ("The Axis has too many
 * players"). PLACED tells Cmd_Team_f to join with force, like the
 * mode's own moves. Older modes answer only 0 / 1. */
#define VG_MODE_TEAM_REFUSE   0   /* the request is refused (the mode told the player why) */
#define VG_MODE_TEAM_OK       1   /* stock rules continue (*team may be rewritten)          */
#define VG_MODE_TEAM_PLACED   2   /* the mode chose *team: join it without the balance check */

/**
 * @brief One game mode: its name and callbacks. Every callback may be
 *        NULL (= no opinion / nothing to do). The callbacks are called
 *        for every registered mode, see the file comment, point 3.
 */
typedef struct vg_mode_def_s
{
	const char *name;          /* the vg_mode word: [a-z0-9-], e.g. "hns"            */
	const char *displayName;   /* player-visible name, a VG_N_() msgid               */
	const char *legacyCvar;    /* a pre-framework on/off cvar ("vg_fun_hns") or NULL  */
	int        flags;          /* VG_MODE_F_*                                         */

	/* Life cycle. */
	void (*registerCvars)(void);   /* map start, with the other fun cvars          */
	void (*init)(void);            /* map start: forget all state of the last map  */
	void (*frame)(void);           /* once per server frame                        */
	void (*selected)(void);        /* became the selected mode (frame after)       */
	void (*deselected)(void);      /* lost the selection (another mode / none)     */

	/* Gameplay hooks (see g_vg_mode.c for the combination rules). */
	void (*preMove)(struct gentity_s *ent, struct usercmd_s *ucmd);
	int (*spawnRule)(struct gentity_s *ent);
	void (*playerDie)(struct gentity_s *self, struct gentity_s *attacker, int meansOfDeath);
	void (*clientDisconnect)(int clientNum);
	int (*damageAllowed)(struct gentity_s *targ, struct gentity_s *attacker);
	int (*spawnWeapons)(struct gclient_s *client);
	int (*canPickupWeapon)(struct gentity_s *ent);
	int (*teamCommand)(struct gentity_s *ent, int *team);
	int (*snapshotVisible)(int entityNum, int clientNum);
	int (*blocksObjectiveEnd)(void);
	void (*timelimit)(void);

	/* Presentation, admin and stats. */
	void (*appendConfigstring)(char *info, int size);   /* mode-private CS_VG_FUN keys */
	void (*roundInfo)(vg_mode_cs_t *out);               /* shared HUD + stats line     */
	void (*addInfo)(char *buf, int size);               /* vg_funinfo line             */
	const char *(*statusLine)(int i);                    /* !mode status, NULL ends     */
	int (*restartRound)(void);                           /* !mode restart               */
	void (*statsFields)(char *buf, int size);           /* extra VG_Mode: key=value    */

	/* Added with Zombie (after v0.19.2). Appended at the end on purpose:
	 * every older mode's table simply lists NULL for them. */
	int (*damageScale)(struct gentity_s *targ, struct gentity_s *attacker, int mod, int take);
	                                                     /* G_Damage: change the base damage */
	int (*maxHealth)(struct gclient_s *client, int stockMax);
	                                                     /* AddMedicTeamBonus: max health    */

	/* Added with Trickjump (v0.21.0), appended for the same reason
	 * as the Zombie hooks above: older tables stop before it (NULL). */
	void (*postMove)(struct gentity_s *ent, const float *oldOrigin, int oldTime);
	                                                     /* ClientThink_real: after Pmove     */

	/* Added with One in the Chamber (v0.22.0), appended for the same
	 * reason again: every older table lists them as NULL at its end. */
	int (*damageFinal)(struct gentity_s *targ, struct gentity_s *attacker, int mod, int take, int isHead);
	                                                     /* G_Damage: after the hit region   */
	int (*botWeapon)(struct gentity_s *ent, int wanted, int knifeFight);
	                                                     /* Omni-bot usercmd weapon request  */

	/* Added with the free-for-all teamkill fix (v0.22.0), appended
	 * for the same reason: older tables end before it (NULL = the flag
	 * VG_MODE_F_FFA alone decides). Asked only for the selected mode. */
	int (*freeForAll)(void);                             /* 1 = team mates are rivals now    */

	/* Added with the per-mode map clock (v0.22.0), appended for the same
	 * reason as above. Returns the mode's map-time setting (-1 = the
	 * map's timelimit, 0 = no map clock, N = N minutes from the mode's
	 * start; bg_vg_mode.h "Map clock") and writes the mode's own map-end
	 * limit (HnS maxrounds, rounds / matches; 0 = none) to *roundLimit,
	 * which the framework needs for the "0 needs a round limit" safety
	 * rule. NULL (Lua modes, older tables) = -1: the map's clock. */
	int (*mapClock)(int *roundLimit);
} vg_mode_def_t;

/* ------------------------------------------------------------------ */
/* Framework                                                          */
/* ------------------------------------------------------------------ */

/** @brief Register vg_mode, the vote cvars and every mode's cvars (vg_Fun_Init). */
void vg_Mode_RegisterCvars(void);

/** @brief Map start: every mode's init, selection forgotten (vg_Fun_Init). */
void vg_Mode_Init(void);

/** @brief Once per server frame (G_RunFrame): selection, mode frames, stats line. */
void vg_Mode_Frame(void);

/** @brief The selected mode, NULL for the normal game (cached, cheap). */
const vg_mode_def_t *vg_Mode_Selected(void);

/** @brief Is the mode with this name the selected one? */
int vg_Mode_IsSelected(const char *name);

/** @brief Look a registered mode up by name; NULL when unknown. */
const vg_mode_def_t *vg_Mode_Find(const char *name);

/** @brief Re-read the selection now (after !mode / a vote changed a cvar). */
void vg_Mode_Refresh(void);

/**
 * @brief The legacy on/off command of a mode (!hns on|off, !insanity hns
 *        1|0) changed its cvar: keep vg_mode in line, so "on" really
 *        selects the mode and "off" really ends it even when vg_mode
 *        named it (see docs/GAME_MODES.md "Old switches").
 */
void vg_Mode_LegacySwitch(const char *modeName, int on);

/** @brief Display name of the selected mode, untranslated msgid ("" = none). */
const char *vg_Mode_DisplayName(const vg_mode_def_t *m);

/* ------------------------------------------------------------------ */
/* Hooks called by the stock game code                                */
/* ------------------------------------------------------------------ */

void vg_Mode_PreMove(struct gentity_s *ent, struct usercmd_s *ucmd);
int vg_Mode_SpawnRule(struct gentity_s *ent);
void vg_Mode_PlayerDie(struct gentity_s *self, struct gentity_s *attacker, int meansOfDeath);
void vg_Mode_ClientDisconnect(int clientNum);
int vg_Mode_DamageAllowed(struct gentity_s *targ, struct gentity_s *attacker);
int vg_Mode_SpawnWeapons(struct gclient_s *client);
int vg_Mode_CanPickupWeapon(struct gentity_s *ent);
/**
 * @brief Cmd_Team_f: VG_MODE_TEAM_REFUSE when any mode refuses,
 *        VG_MODE_TEAM_PLACED when a mode placed the player (join with
 *        force), else VG_MODE_TEAM_OK.
 */
int vg_Mode_TeamCommand(struct gentity_s *ent, int *team);
int vg_Mode_SnapshotVisible(int entityNum, int clientNum);
int vg_Mode_BlocksObjectiveEnd(void);
void vg_Mode_Timelimit(void);

/**
 * @brief G_Damage, right after the weapon-war scale: every mode may
 *        change the base damage of a hit (Zombie: a zombie's knife hit
 *        deals at least vg_mode_zombie_damage). Applied in registry
 *        order, each mode gets the previous result; a mode without the
 *        hook (or an idle one) returns take unchanged.
 */
int vg_Mode_DamageScale(struct gentity_s *targ, struct gentity_s *attacker, int mod, int take);

/**
 * @brief AddMedicTeamBonus (every frame and at every spawn): the max
 *        health of a player, starting from the stock value (medic team
 *        bonus, battle sense). Zombie gives its zombies their own max
 *        health here, so the stock "count down health when over max"
 *        (ClientTimerActions) never eats a zombie's extra health and the
 *        HUD's health bar shows the right fraction. Chained like
 *        vg_Mode_DamageScale.
 */
int vg_Mode_MaxHealth(struct gclient_s *client, int stockMax);

/**
 * @brief ClientThink_real, right after Pmove (before the triggers): the
 *        move of one user command went from oldOrigin (at the old
 *        ps.commandTime oldTime) to ps.origin (at ps.commandTime).
 *        Trickjump times its runs from this segment, so a time does not
 *        depend on the server frame rate (bg_vg_trickjump.h "Timer
 *        precision"). Every mode is told; idle modes return at once.
 */
void vg_Mode_PostMove(struct gentity_s *ent, const float *oldOrigin, int oldTime);

/**
 * @brief G_Damage, after the hit region is known and after the fun
 *        rules' final damage (vg_FunDamage_Final): the running mode may
 *        change the damage of a hit that needs the region. One in the
 *        Chamber: a pistol hit kills, with headshot-only only a head
 *        hit (vg_mode_oitc_headshot). Chained like vg_Mode_DamageScale;
 *        an idle mode returns take unchanged. vg_Mode_DamageScale runs
 *        too early for this (before the region multipliers, and it
 *        cannot know whether the head was hit).
 * @param isHead 1 when the hit region is the head (HR_HEAD)
 */
int vg_Mode_DamageFinal(struct gentity_s *targ, struct gentity_s *attacker, int mod, int take, int isHead);

/**
 * @brief The Omni-bot interface (g_etbot_interface.cpp UpdateBotInput)
 *        asks for every bot input frame which weapon the usercmd should
 *        carry. Generalised in v0.22.0 from Gun Game's fix (vanguard#173):
 *        the framework keeps the "knife fight" memory (a knife request
 *        with attack pressed is honoured for a moment, so a swap never
 *        interrupts a real knife fight between two swings) and chains
 *        the modes' botWeapon hooks; an idle mode returns wanted.
 *        The pure decision is vg_Mode_BotWeapon (bg_vg_mode.c).
 * @param wanted  weapon number of the request (already the team's
 *                variant, e.g. WP_KNIFE_KABAR for the Allies)
 * @param attack  1 if the bot presses attack in this input frame
 * @return the weapon number to put into the usercmd
 */
int vg_Mode_BotCmdWeapon(struct gentity_s *ent, int wanted, int attack);

/**
 * @brief Is the selected mode free-for-all right now (VG_MODE_F_FFA or
 *        its freeForAll hook)? Then a hit or kill between two players of
 *        the same Axis / Allies team counts exactly like one between
 *        enemies: friendly fire always applies (g_friendlyFire is not
 *        asked and never touched), the kill is a normal kill (obituary,
 *        score, kill XP, sprees, stats) and never a teamkill (no
 *        complaint prompt, no -3 score, no team_kills). 0 without a
 *        selected mode and in cup mode. Cheap: one cached selection
 *        test, called on every hit.
 */
int vg_Mode_FreeForAll(void);

/**
 * @brief OnSameTeam for combat decisions: 1 only when both are on the
 *        same team AND no free-for-all mode runs (vg_Mode_FreeForAll).
 *        Chat, voice and the scoreboard keep using OnSameTeam: in a
 *        free-for-all mode team chat still goes to the ET team.
 */
int vg_Mode_SameTeamCombat(struct gentity_s *a, struct gentity_s *b);

/**
 * @brief 1 when a and b are two DIFFERENT players on the same ET team
 *        while a free-for-all mode runs: a hit or kill between them is
 *        a rival's, not a team mate's. For Omni-bot
 *        (g_etbot_interface.cpp): GEN_MSG_ISALLIED answers "not allied"
 *        for such a pair, so bots target same-team rivals and their
 *        scripts do not say "Hold your fire!" on their hits (fix before
 *        v0.24.0), and the "killed someone" event is not sent for such
 *        a pair (no "Sorry"/"Oops", backlog fix in v0.24.0).
 *        Self (a == b), enemies, the world and non-client entities are
 *        never affected; outside a free-for-all mode it is always 0.
 */
int vg_Mode_FfaTeammate(struct gentity_s *a, struct gentity_s *b);

/**
 * @brief The map's EFFECTIVE timelimit in minutes (v0.22.0): the
 *        timelimit cvar, unless the running mode's map-time setting
 *        overrides it (0 = no map clock, or a limit counted from the
 *        mode's start / from the moment a mode gave the clock back).
 *        Use it wherever the stock code read g_timelimit.value to ask
 *        "when does this map end" (CheckExitRules, vote timing, max
 *        lives scaling, Omni-bot's time left). Stopwatch / Last Man
 *        Standing gametypes always get the cvar. The cvar itself is
 *        never changed (bg_vg_mode.h "Map clock").
 */
float vg_Mode_MapTimelimit(void);

/** @brief CS_VG_FUN: "vgm" (shared round info) + the modes' own keys. */
void vg_Mode_AppendConfigstring(char *info, int size);

/** @brief vg_funinfo: the selected mode's info (adds ", " itself). */
void vg_Mode_AddInfo(char *buf, int size);

/* ------------------------------------------------------------------ */
/* Admin command and vote (g_vg_mode.c)                               */
/* ------------------------------------------------------------------ */

/**
 * @brief "callvote mode <name|none>" (g_vote.c table signature): checks
 *        on request, switches on success.
 */
int vg_Mode_Vote(struct gentity_s *ent, unsigned int dwVoteIndex, char *arg, char *arg2, int fRefereeCmd);

/**
 * @brief !mode (g_vg_fun_warcmds.c): switch to a normalised name, ""
 *        for the normal game (vg_mode "" and every legacy switch 0).
 * @return 1 when it applies now, 0 when a map setting keeps another mode
 */
int vg_Mode_AdminApply(const char *norm);

/** @brief Number of registered modes (for !mode's list). */
int vg_Mode_Count(void);

/** @brief Registered mode i, NULL out of range. */
const vg_mode_def_t *vg_Mode_Get(int i);

/** @brief Where the selection came from: none, cvar, map, map-legacy, legacy. */
const char *vg_Mode_Source(void);

/**
 * @brief v0.21.0, Lua modes: call right before a Lua script registers or
 *        drops a mode (the registry's Lua part changes), and
 *        vg_Mode_RegistryDidChange right after. The framework keeps the
 *        selection by index; the pair re-finds the selected mode after
 *        the change (or forgets it when it was dropped).
 */
void vg_Mode_RegistryWillChange(void);
void vg_Mode_RegistryDidChange(void);

/* ------------------------------------------------------------------ */
/* Registered modes (one accessor each, see s_vg_modeTable)           */
/* ------------------------------------------------------------------ */

/** @brief Gun Game, mode "gungame" (g_vg_mode_gungame.c). */
const vg_mode_def_t *vg_ModeGungame_Def(void);

/** @brief Zombie (infection), mode "zombie" (g_vg_mode_zombie.c). */
const vg_mode_def_t *vg_ModeZombie_Def(void);

/** @brief Trickjump (timed jump courses), mode "trickjump" (g_vg_mode_trickjump.c). */
const vg_mode_def_t *vg_ModeTrickjump_Def(void);

/**
 * @brief Trickjump client commands (g_cmds_ext.c table): /save, /load,
 *        /tjreset, /tjtop, /vg_tj_zone and the cgame's /vg_tj_sync.
 *        Each answers the player itself (also "not running" when the
 *        mode is off), so a bound key never does nothing silently.
 */
void vg_ModeTrickjump_SaveCmd(struct gentity_s *ent, unsigned int dwCommand, int value);
void vg_ModeTrickjump_LoadCmd(struct gentity_s *ent, unsigned int dwCommand, int value);
void vg_ModeTrickjump_ResetCmd(struct gentity_s *ent, unsigned int dwCommand, int value);
void vg_ModeTrickjump_TopCmd(struct gentity_s *ent, unsigned int dwCommand, int value);
void vg_ModeTrickjump_ZoneCmd(struct gentity_s *ent, unsigned int dwCommand, int value);
void vg_ModeTrickjump_SyncCmd(struct gentity_s *ent, unsigned int dwCommand, int value);

/** @brief Last Man Standing, mode "lms" (g_vg_mode_lms.c). */
const vg_mode_def_t *vg_ModeLms_Def(void);

/** @brief One in the Chamber, mode "oitc" (g_vg_mode_oitc.c, v0.22.0). */
const vg_mode_def_t *vg_ModeOitc_Def(void);

/** @brief 1v1 Duel, mode "duel" (g_vg_mode_duel.c). */
const vg_mode_def_t *vg_ModeDuel_Def(void);

/**
 * @brief 1v1 Duel client commands (g_cmds_ext.c table): /duel joins the
 *        queue, /leave leaves it (a duelist gives up his match). Both
 *        answer the player (also "not running" when the mode is off).
 */
void vg_ModeDuel_JoinCmd(struct gentity_s *ent, unsigned int dwCommand, int value);
void vg_ModeDuel_LeaveCmd(struct gentity_s *ent, unsigned int dwCommand, int value);

#endif /* VANGUARD_GAME_G_VG_MODE_H */
