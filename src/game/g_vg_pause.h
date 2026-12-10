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
 * g_vg_pause.h — pause cooldown (vg_pause_cooldown, v0.23.0).
 *
 * THE PROBLEM: ETLegacy limits team pauses only by COUNT
 * (match_timeoutcount, per team and match). A team may spend its
 * timeouts back to back: unpause, wait for "FIGHT!", pause again a
 * second later. Cup rules usually want play to run for a while
 * between two pauses of the same team.
 *
 * THE RULE: after a pause called by a team has ended (the moment play
 * resumes, "FIGHT!"), that SAME team cannot call another pause for
 * vg_pause_cooldown seconds. Why per team and not global: a team that
 * just lost a player to a crash must be able to pause even if the
 * other team paused a minute ago; the cooldown is against one team
 * stringing pauses together. Referee and rcon pauses ("ref pause")
 * are never blocked and start no cooldown: the referee is the one who
 * enforces the rules. A refused pause costs no timeout.
 *
 * WHY A SEPARATE FILE: the decision is a pure function of three
 * numbers; keeping it SDK-free lets tests/pause/test_vg_pause.c pin it
 * (C90, -pedantic -Werror) without the game.
 */

#ifndef VANGUARD_GAME_G_VG_PAUSE_H
#define VANGUARD_GAME_G_VG_PAUSE_H

/* Upper clamp of vg_pause_cooldown in seconds: one hour. A longer
 * value would only be a typo (it would forbid every second pause of a
 * normal match); 0 or less switches the cooldown off. */
#define VG_PAUSE_COOLDOWN_MAX 3600

/*
 * Whole seconds a team still has to wait before it may pause again,
 * rounded UP (the message never says "0 seconds" while it still
 * refuses). 0 = may pause now.
 *   resumeTime  level.time when the team's last pause ended; <= 0 =
 *               the team has not paused on this map yet
 *   now         level.time
 *   cooldownSec vg_pause_cooldown; clamped to 0..VG_PAUSE_COOLDOWN_MAX
 */
int vg_Pause_CooldownLeft(int resumeTime, int now, int cooldownSec);

#endif /* VANGUARD_GAME_G_VG_PAUSE_H */
