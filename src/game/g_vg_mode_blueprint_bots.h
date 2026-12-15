/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * g_vg_mode_blueprint_bots.h - Omni-bot goals of the game mode Blueprint
 * (concept 2.10). The bot code (g_vg_mode_blueprint_bots.c) gives the
 * stock goal types to the mode's own entities and answers the stock goal
 * scripts' state questions; the mode's glue (g_vg_mode_blueprint.c)
 * keeps all the race state and shows the bot code what it needs through
 * the small "view" below. Two halves on purpose: the glue never deals
 * with Omni-bot, the bot code never changes the race.
 */

#ifndef VANGUARD_GAME_G_VG_MODE_BLUEPRINT_BOTS_H
#define VANGUARD_GAME_G_VG_MODE_BLUEPRINT_BOTS_H

struct gentity_s;

/* ------------------------------------------------------------------ */
/* Implemented by the glue (g_vg_mode_blueprint.c)                     */
/* ------------------------------------------------------------------ */

/** What the bot code may see of the race right now. */
typedef struct
{
	int               phase;        /* VG_BP_PH_*                                         */
	struct gentity_s *foundry;      /* the Foundry anchor, NULL while not spawned          */
	struct gentity_s *site[2];      /* the site anchors [VG_BP_SIDE_*], NULL = not spawned */
	int               fOwner;       /* VG_BP_TEAM_* owning the Foundry                     */
	int               fStock;       /* salvage waiting at the Foundry                      */
	/* Per site [VG_BP_SIDE_*], from its vg_bp_site_t at level.time: */
	int               canBuild[2];  /* vg_BP_CanBuild (the pliers' own rule)               */
	int               level[2];     /* completed stages                                    */
	int               prog[2];      /* progress on the next stage                          */
	int               powering[2];  /* vg_BP_Powering                                      */
	int               shielded[2];  /* level.time < shieldEnd                              */
	/* ms left on the power-up countdown (powerEnd - level.time), 0 = none.
	 * Why the bots need it (phase 3): only a sabotage aborts a power-up,
	 * and a charge that explodes after powerEnd hits a race that is
	 * already won (vg_BP_Explosion checks vg_BP_Running). The DESTROY
	 * answer compares it with the bot's travel + arming + fuse
	 * (vg_BP_BotChargeInTime), so engineers with the stock 30 s dynamite
	 * are not sent to a 30 s countdown they can never stop. */
	int               powerLeft[2];
	/* Effective (clamped) settings: */
	int               carry;        /* vg_mode_bp_carry                                    */
	int               floor;        /* vg_mode_bp_sabotagefloor                            */
	int               satchel;      /* vg_mode_bp_satchel                                  */
	int               dynamite;     /* vg_mode_bp_dynamite                                 */
} vg_bp_botview_t;

/** @brief Fill v; 0 (v untouched) while Blueprint is not the running mode. */
int vg_BP_BotView(vg_bp_botview_t *v);
/** @brief Salvage the client carries (0 for a bad client number). */
int vg_BP_BotCarried(int clientNum);
/** @brief 1 when ent is one of the mode's salvage piles. */
int vg_BP_BotIsPile(struct gentity_s *ent);
/** @brief 1 when ent stands in the Foundry zone (the pickup test). */
int vg_BP_BotInFoundry(struct gentity_s *ent);
/** @brief 1 when this engineer's charge lets him build right now (the
 *         same test the pliers hook makes). */
int vg_BP_BotChargeOk(struct gentity_s *ent);

/* ------------------------------------------------------------------ */
/* Implemented by the bot code, called by the glue                     */
/* ------------------------------------------------------------------ */

/** @brief Map start (init hook): forget every goal of the last map
 *         without telling Omni-bot (it loads the new map's goals). */
void vg_BP_Bot_Reset(void);
/**
 * @brief Every server frame while the mode is selected (frame hook).
 *        Gives Omni-bot the mode's goals once it takes goals and the
 *        anchors exist (and again for a new anchor entity), retries what
 *        it did not take yet, drops the goals of freed piles and
 *        dynamite, and removes everything when the phase no longer has
 *        a race (OFF, NOSITES, MAPEND).
 */
void vg_BP_Bot_Frame(void);
/** @brief Remove every goal of the mode now (deselected hook / STOP). */
void vg_BP_Bot_Remove(void);
/** @brief A salvage pile was spawned (add 1) or is about to be freed
 *         (add 0): its FLAG goal for both teams. */
void vg_BP_Bot_Pile(struct gentity_s *pile, int add);
/** @brief Enemy dynamite was armed in a site (siteSide VG_BP_SIDE_*):
 *         a DEFUSE goal for the site's team, dropped when the dynamite
 *         entity is freed. */
void vg_BP_Bot_Dynamite(struct gentity_s *dynamite, int siteSide);
/**
 * @brief The mode's botQuery hook (vg_Mode_BotQuery, g_vg_mode.c):
 *        answers what (VG_BOTQ_* of g_etbot_interface.h) for the mode's
 *        own entities and for salvage carriers. Returns 1 and sets
 *        *answer when it answers, 0 = the stock answer.
 */
int vg_BP_Bot_Query(int what, struct gentity_s *bot, struct gentity_s *target, int *answer);

#endif /* VANGUARD_GAME_G_VG_MODE_BLUEPRINT_BOTS_H */
