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
 * g_vg_botfreeze_core.c — bot freeze (vg_bot_freeze), the SDK-free
 * decisions: which parts of a bot's command survive, the frozen view,
 * the turned movement, the Omni-bot command that must not run and the
 * inactivity exemption. Design and reasons: g_vg_botfreeze_core.h and
 * docs/ADMIN.md "Bot freeze". Unit tests: tests/botfreeze.
 *
 * C90 (qagame builds with C_STANDARD 90); no engine header.
 */

#include <math.h>
#include <string.h>
#include "bg_vg_i18n.h"         /* VG_N_: the phrases go to the catalogue */
#include "g_vg_botfreeze_core.h"

/* C90 has no M_PI. */
#define VG_BF_PI 3.14159265358979323846

int vg_BotFreeze_Normalize(int value)
{
	/* Negative = off, above 7 = every bit (see the header for why a
	 * clamp and not a bit mask cut). */
	if (value < 0)
	{
		return 0;
	}
	return value > VG_BF_ALL ? VG_BF_ALL : value;
}

const char *vg_BotFreeze_Phrase(int mask)
{
	/* One whole phrase per combination, in the bit order MOVE, FIRE,
	 * TURN - German needs whole phrases (docs/I18N.md: never glue
	 * English parts), and the same order everywhere (announcement,
	 * admin page, !bot status) makes the state easy to read. */
	static const char *const phrases[VG_BF_ALL + 1] =
	{
		"",
		VG_N_("no movement"),
		VG_N_("hold fire"),
		VG_N_("no movement, hold fire"),
		VG_N_("no turning"),
		VG_N_("no movement, no turning"),
		VG_N_("hold fire, no turning"),
		VG_N_("no movement, hold fire, no turning")
	};

	return phrases[vg_BotFreeze_Normalize(mask)];
}

/* round half away from zero, then clamp to the usercmd range */
static int vg_bf_toMove(double v)
{
	int r = (int)(v < 0.0 ? v - 0.5 : v + 0.5);

	if (r > VG_BF_MOVE_MAX)
	{
		return VG_BF_MOVE_MAX;
	}
	if (r < -VG_BF_MOVE_MAX)
	{
		return -VG_BF_MOVE_MAX;
	}
	return r;
}

void vg_BotFreeze_Rotate(int *forward, int *right, float fromYaw, float toYaw)
{
	/* The world direction of a move (f, r) made against yaw D is
	 *   f * forward(D) + r * right(D),
	 * with ET's AngleVectors at pitch 0 / roll 0:
	 *   forward(y) = ( cos y,  sin y),  right(y) = ( sin y, -cos y).
	 * Expressed against yaw F, with d = D - F:
	 *   f' =  f * cos d + r * sin d
	 *   r' = -f * sin d + r * cos d
	 * (tests/botfreeze checks the quarter turns by hand). */
	double d = ((double)fromYaw - (double)toYaw) * VG_BF_PI / 180.0;
	double c = cos(d);
	double s = sin(d);
	double f = (double)*forward;
	double r = (double)*right;

	*forward = vg_bf_toMove(f * c + r * s);
	*right   = vg_bf_toMove(-f * s + r * c);
}

void vg_BotFreeze_Filter(int mask, const vg_bf_in_t *in, vg_bf_cmd_t *cmd, vg_bf_state_t *st, vg_bf_out_t *out)
{
	memset(out, 0, sizeof(*out));
	mask = vg_BotFreeze_Normalize(mask);

	/* Humans are never touched - the switch is for bots only, and a
	 * human's command is his own input. */
	if (!in->isBot)
	{
		return;
	}
	/* Off, or the bot is dead / wounded / in limbo: its command passes
	 * as it is, so tapping out (BUTTON_ACTIVATE), respawning and being
	 * revived work normally. The frozen view belongs to one life and is
	 * dropped here, so the next life (or the next freeze) captures its
	 * own. */
	if (!mask || !in->alive)
	{
		st->captured = 0;
		return;
	}
	out->filtered = 1;

	if (mask & VG_BF_MOVE)
	{
		cmd->forwardmove = 0;
		cmd->rightmove   = 0;
		cmd->upmove      = 0;      /* no jump (> 0), no crouch (< 0)   */
		cmd->doubleTap   = 0;      /* double-tap dodges / prone dive   */
		/* Sprint and walk only modify movement that no longer happens;
		 * cleared so nothing "held" survives into the unfreeze. "Use"
		 * mounts MGs and tanks, which moves the bot onto the gun. */
		cmd->buttons  &= ~(VG_BF_BUTTON_SPRINT | VG_BF_BUTTON_WALKING | VG_BF_BUTTON_ACTIVATE);
		cmd->wbuttons &= ~(VG_BF_WBUTTON_LEANLEFT | VG_BF_WBUTTON_LEANRIGHT | VG_BF_WBUTTON_PRONE);
		/* Prone is a toggle in pmove (PM_CheckProne): a press while
		 * lying gets the player up once the prone delay has passed.
		 * Omni-bot itself holds the button for that, so do the same:
		 * frozen bots stand (the "standing targets" of the presets),
		 * and a bot that lies when the freeze begins gets up. */
		if (in->prone)
		{
			cmd->wbuttons |= VG_BF_WBUTTON_PRONE;
		}
	}

	if (mask & VG_BF_FIRE)
	{
		/* Attack covers guns, knife, grenades, panzer, mortar,
		 * dynamite, landmines, satchel and detonator, airstrike
		 * canister, artillery (binoculars), syringe (revive), pliers
		 * (plant, arm, construct) and the packs. Alt-fire, reload
		 * ("reload spam") and "use" (mounting a gun) go too. */
		cmd->buttons  &= ~(VG_BF_BUTTON_ATTACK | VG_BF_BUTTON_ACTIVATE);
		cmd->wbuttons &= ~(VG_BF_WBUTTON_ATTACK2 | VG_BF_WBUTTON_RELOAD);
		/* A panzer / mortar shot, a cooked grenade or dynamite in hand
		 * goes off when its delay runs out, button or not (bg_pmove.c
		 * PM_Weapon / PM_CheckGrenade). Releasing the button would
		 * even THROW the cooked grenade. The glue zeroes the delay so
		 * the weapon goes back to ready without firing. */
		if (in->shotPending)
		{
			out->cancelShot = 1;
		}
	}

	/* A bot on an emplaced MG42, an AA gun or a tank would sit there:
	 * frozen fire cannot shoot and frozen movement cannot get off
	 * ("use" is cleared). Get it off, so it stands as a target like the
	 * others and Omni-bot's mount goal starts clean after the freeze. */
	if ((mask & (VG_BF_MOVE | VG_BF_FIRE)) && in->mounted)
	{
		out->dismount = 1;
	}

	if (mask & VG_BF_TURN)
	{
		int i;

		/* Capture once per life: the view the bot had BEFORE this
		 * frame (lastView - Omni-bot has already turned the bot to its
		 * new wish when the command arrives). A new life gets its own
		 * capture, i.e. the spawn view. */
		if (!st->captured || st->life != in->life)
		{
			for (i = 0; i < 3; i++)
			{
				st->angles[i] = in->lastView[i];
			}
			st->captured = 1;
			st->life     = in->life;
		}
		/* Moving but not turning (mask 4 / 6): keep the walking
		 * direction Omni-bot chose (see vg_BotFreeze_Rotate). */
		if (!(mask & VG_BF_MOVE))
		{
			vg_BotFreeze_Rotate(&cmd->forwardmove, &cmd->rightmove, in->view[1], st->angles[1]);
		}
		out->setView = 1;
		for (i = 0; i < 3; i++)
		{
			out->view[i] = st->angles[i];
		}
	}
	else
	{
		st->captured = 0;
	}
}

/* ASCII lower case without <ctype.h> locale surprises */
static int vg_bf_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

int vg_BotFreeze_BlockCommand(int mask, const char *cmd)
{
	static const char kill[] = "kill";
	int               i;

	if (!(vg_BotFreeze_Normalize(mask) & VG_BF_MOVE) || !cmd)
	{
		return 0;
	}
	while (*cmd == ' ' || *cmd == '\t')
	{
		cmd++;
	}
	for (i = 0; kill[i]; i++)
	{
		if (vg_bf_lower((unsigned char)cmd[i]) != kill[i])
		{
			return 0;
		}
	}
	/* "kill" alone or with arguments; not "killme" or similar */
	return cmd[i] == '\0' || cmd[i] == ' ' || cmd[i] == '\t' || cmd[i] == '\n' || cmd[i] == ';';
}

int vg_BotFreeze_KeepsActive(int mask, int isBot, int alive)
{
	/* Only a frozen bot (MOVE or FIRE: those keep it from sending what
	 * the inactivity timer counts), and only while alive - dead and
	 * limbo players are exempt in the timer already. TURN alone lets
	 * the bot walk and shoot. */
	return isBot && alive && (vg_BotFreeze_Normalize(mask) & (VG_BF_MOVE | VG_BF_FIRE)) ? 1 : 0;
}
