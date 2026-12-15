/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_botfreeze.c — pins the bot freeze decisions
 * (src/game/g_vg_botfreeze_core.c, cvar vg_bot_freeze): every bit and
 * combination on a full command, bot vs human, dead bots, the release
 * of held buttons when the freeze starts and ends, the frozen view
 * (capture, per life, drop on unfreeze), the turned movement, the
 * dropped Omni-bot "kill" and the inactivity exemption. Why each rule
 * exists: g_vg_botfreeze_core.h.
 */

#include <stdio.h>
#include <string.h>

#include "g_vg_botfreeze_core.h"

static int s_pass, s_fail;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_pass++;
	}
	else
	{
		s_fail++;
		printf("FAIL %s\n", what);
	}
}

/* Every button the filter knows, plus bits it must never touch
 * (BUTTON_TALK 2, BUTTON_GESTURE 8, WBUTTON_ZOOM 2, WBUTTON_DROP 64), so
 * a test sees both what is cleared and what survives. */
#define ALL_BUTTONS  (VG_BF_BUTTON_ATTACK | 2 | 8 | VG_BF_BUTTON_WALKING | VG_BF_BUTTON_SPRINT | VG_BF_BUTTON_ACTIVATE)
#define ALL_WBUTTONS (VG_BF_WBUTTON_ATTACK2 | 2 | VG_BF_WBUTTON_RELOAD | VG_BF_WBUTTON_LEANLEFT | VG_BF_WBUTTON_LEANRIGHT | 64 | VG_BF_WBUTTON_PRONE)

static void fullCmd(vg_bf_cmd_t *c)
{
	c->buttons     = ALL_BUTTONS;
	c->wbuttons    = ALL_WBUTTONS;
	c->forwardmove = 127;
	c->rightmove   = -64;
	c->upmove      = 127;
	c->doubleTap   = 3;
}

static void liveBot(vg_bf_in_t *in)
{
	memset(in, 0, sizeof(*in));
	in->isBot       = 1;
	in->alive       = 1;
	in->life        = 1;
	in->view[0]     = 5.f;
	in->view[1]     = 90.f;
	in->lastView[0] = 10.f;
	in->lastView[1] = 30.f;
}

static int sameCmd(const vg_bf_cmd_t *a, const vg_bf_cmd_t *b)
{
	return a->buttons == b->buttons && a->wbuttons == b->wbuttons && a->forwardmove == b->forwardmove
	       && a->rightmove == b->rightmove && a->upmove == b->upmove && a->doubleTap == b->doubleTap;
}

static void test_normalize(void)
{
	int i;
	int distinct = 1;

	check(vg_BotFreeze_Normalize(0) == 0, "normalize: 0 = off");
	check(vg_BotFreeze_Normalize(-1) == 0 && vg_BotFreeze_Normalize(-7) == 0, "normalize: negative = off");
	check(vg_BotFreeze_Normalize(3) == 3 && vg_BotFreeze_Normalize(7) == 7, "normalize: 3 and 7 kept");
	check(vg_BotFreeze_Normalize(8) == 7 && vg_BotFreeze_Normalize(9) == 7 && vg_BotFreeze_Normalize(99999) == 7,
	      "normalize: above 7 clamped to 7 (like !bot freeze)");
	check(VG_BF_TARGETS == 3 && VG_BF_STATUES == 7, "presets: targets 3, statues 7");

	check(vg_BotFreeze_Phrase(0)[0] == '\0', "phrase: none for 0");
	for (i = 1; i <= VG_BF_ALL; i++)
	{
		int j;

		check(vg_BotFreeze_Phrase(i)[0] != '\0', "phrase: every mask 1..7 has one");
		for (j = 1; j < i; j++)
		{
			if (!strcmp(vg_BotFreeze_Phrase(i), vg_BotFreeze_Phrase(j)))
			{
				distinct = 0;
			}
		}
	}
	check(distinct, "phrase: seven different phrases");
	check(!strcmp(vg_BotFreeze_Phrase(3), "no movement, hold fire"), "phrase: 3 is the owner's wording");
	check(!strcmp(vg_BotFreeze_Phrase(7), "no movement, hold fire, no turning"), "phrase: 7");
	check(!strcmp(vg_BotFreeze_Phrase(11), vg_BotFreeze_Phrase(7)) && vg_BotFreeze_Phrase(-3)[0] == '\0',
	      "phrase: clamped mask");
}

/* Each bit and every combination on a full command of a standing,
 * unmounted bot without a pending shot. */
static void test_bits(void)
{
	int mask;

	for (mask = 0; mask <= VG_BF_ALL; mask++)
	{
		vg_bf_in_t    in;
		vg_bf_cmd_t   c, orig;
		vg_bf_state_t st;
		vg_bf_out_t   out;
		int           expButtons  = ALL_BUTTONS;
		int           expWbuttons = ALL_WBUTTONS;
		char          what[64];

		liveBot(&in);
		memset(&st, 0, sizeof(st));
		fullCmd(&c);
		orig = c;
		vg_BotFreeze_Filter(mask, &in, &c, &st, &out);

		if (mask & VG_BF_MOVE)
		{
			expButtons  &= ~(VG_BF_BUTTON_SPRINT | VG_BF_BUTTON_WALKING | VG_BF_BUTTON_ACTIVATE);
			expWbuttons &= ~(VG_BF_WBUTTON_LEANLEFT | VG_BF_WBUTTON_LEANRIGHT | VG_BF_WBUTTON_PRONE);
		}
		if (mask & VG_BF_FIRE)
		{
			expButtons  &= ~(VG_BF_BUTTON_ATTACK | VG_BF_BUTTON_ACTIVATE);
			expWbuttons &= ~(VG_BF_WBUTTON_ATTACK2 | VG_BF_WBUTTON_RELOAD);
		}

		sprintf(what, "mask %d: buttons", mask);
		check(c.buttons == expButtons, what);
		sprintf(what, "mask %d: wbuttons", mask);
		check(c.wbuttons == expWbuttons, what);
		/* talk, gesture, zoom and drop are never touched */
		sprintf(what, "mask %d: unrelated bits kept", mask);
		check((c.buttons & (2 | 8)) == (2 | 8) && (c.wbuttons & (2 | 64)) == (2 | 64), what);

		sprintf(what, "mask %d: movement", mask);
		if (mask & VG_BF_MOVE)
		{
			check(c.forwardmove == 0 && c.rightmove == 0 && c.upmove == 0 && c.doubleTap == 0, what);
		}
		else if (mask & VG_BF_TURN)
		{
			/* turned (see test_rotate), jump and double tap kept */
			check(c.upmove == 127 && c.doubleTap == 3 && (c.forwardmove != orig.forwardmove || c.rightmove != orig.rightmove), what);
		}
		else
		{
			check(c.forwardmove == 127 && c.rightmove == -64 && c.upmove == 127 && c.doubleTap == 3, what);
		}

		sprintf(what, "mask %d: view", mask);
		if (mask & VG_BF_TURN)
		{
			check(out.setView && out.view[0] == 10.f && out.view[1] == 30.f && st.captured, what);
		}
		else
		{
			check(!out.setView && !st.captured, what);
		}
		sprintf(what, "mask %d: filtered flag, no dismount/cancel", mask);
		check(out.filtered == (mask != 0) && !out.dismount && !out.cancelShot, what);
		if (!mask)
		{
			check(sameCmd(&c, &orig), "mask 0: command unchanged");
		}
	}
}

/* Humans are never filtered, whatever the mask and state. */
static void test_human(void)
{
	int mask;

	for (mask = 0; mask <= VG_BF_ALL; mask++)
	{
		vg_bf_in_t    in;
		vg_bf_cmd_t   c, orig;
		vg_bf_state_t st;
		vg_bf_out_t   out;

		liveBot(&in);
		in.isBot       = 0;
		in.prone       = 1;
		in.mounted     = 1;
		in.shotPending = 1;
		memset(&st, 0, sizeof(st));
		fullCmd(&c);
		orig = c;
		vg_BotFreeze_Filter(mask, &in, &c, &st, &out);
		check(sameCmd(&c, &orig) && !out.filtered && !out.setView && !out.cancelShot && !out.dismount && !st.captured,
		      "human: never filtered");
	}
	check(!vg_BotFreeze_KeepsActive(7, 0, 1), "human: inactivity timer unchanged");
}

/* Dead, wounded or limbo bots keep their input (tap out, respawn) and
 * lose the captured view. */
static void test_dead(void)
{
	vg_bf_in_t    in;
	vg_bf_cmd_t   c, orig;
	vg_bf_state_t st;
	vg_bf_out_t   out;

	liveBot(&in);
	memset(&st, 0, sizeof(st));
	fullCmd(&c);
	vg_BotFreeze_Filter(VG_BF_ALL, &in, &c, &st, &out);
	check(st.captured, "dead: captured while alive");
	in.alive = 0;
	fullCmd(&c);
	orig = c;
	vg_BotFreeze_Filter(VG_BF_ALL, &in, &c, &st, &out);
	check(sameCmd(&c, &orig) && !out.filtered && !out.setView, "dead: command passes (tap out / respawn)");
	check(!st.captured, "dead: capture dropped");
	check(!vg_BotFreeze_KeepsActive(VG_BF_ALL, 1, 0), "dead: no inactivity exemption needed");
}

/* Prone: frozen movement gets the bot up; a standing bot never goes
 * down. */
static void test_prone(void)
{
	vg_bf_in_t    in;
	vg_bf_cmd_t   c;
	vg_bf_state_t st;
	vg_bf_out_t   out;

	liveBot(&in);
	memset(&st, 0, sizeof(st));
	memset(&c, 0, sizeof(c));
	in.prone = 1;
	vg_BotFreeze_Filter(VG_BF_MOVE, &in, &c, &st, &out);
	check(c.wbuttons == VG_BF_WBUTTON_PRONE, "prone + move: press prone to get up");
	in.prone = 0;
	c.wbuttons = VG_BF_WBUTTON_PRONE;
	vg_BotFreeze_Filter(VG_BF_MOVE, &in, &c, &st, &out);
	check(c.wbuttons == 0, "standing + move: no going prone");
	in.prone = 1;
	c.wbuttons = 0;
	vg_BotFreeze_Filter(VG_BF_FIRE, &in, &c, &st, &out);
	check(c.wbuttons == 0, "prone + fire only: stance untouched");
	in.prone = 1;
	c.upmove = -127;
	vg_BotFreeze_Filter(VG_BF_FIRE | VG_BF_TURN, &in, &c, &st, &out);
	check(c.upmove == -127, "fire|turn: crouch allowed");
}

/* A shot already on its way is cancelled only under hold fire; a
 * mounted bot is dismounted under move or fire, not under turn alone. */
static void test_shot_and_mount(void)
{
	vg_bf_in_t    in;
	vg_bf_cmd_t   c;
	vg_bf_state_t st;
	vg_bf_out_t   out;
	int           mask;

	for (mask = 0; mask <= VG_BF_ALL; mask++)
	{
		char what[64];

		liveBot(&in);
		memset(&st, 0, sizeof(st));
		in.shotPending = 1;
		in.mounted     = 1;
		fullCmd(&c);
		vg_BotFreeze_Filter(mask, &in, &c, &st, &out);
		sprintf(what, "mask %d: cancel pending shot", mask);
		check(out.cancelShot == ((mask & VG_BF_FIRE) ? 1 : 0), what);
		sprintf(what, "mask %d: dismount", mask);
		check(out.dismount == ((mask & (VG_BF_MOVE | VG_BF_FIRE)) ? 1 : 0), what);
	}
	liveBot(&in);
	memset(&st, 0, sizeof(st));
	fullCmd(&c);
	vg_BotFreeze_Filter(VG_BF_ALL, &in, &c, &st, &out);
	check(!out.cancelShot && !out.dismount, "nothing pending, not mounted: no extra work");
}

/* Held buttons: released the frame the freeze starts, and the frame it
 * ends the bot's own command passes untouched - the filter never holds
 * or injects anything after the unfreeze. */
static void test_release(void)
{
	vg_bf_in_t    in;
	vg_bf_cmd_t   c, orig;
	vg_bf_state_t st;
	vg_bf_out_t   out;

	liveBot(&in);
	memset(&st, 0, sizeof(st));

	/* playing: Omni-bot holds attack, sprint, lean, crouch */
	fullCmd(&c);
	orig = c;
	vg_BotFreeze_Filter(0, &in, &c, &st, &out);
	check(sameCmd(&c, &orig), "release: before the freeze everything passes");

	/* freeze 3 while the same buttons are held: all released */
	fullCmd(&c);
	vg_BotFreeze_Filter(VG_BF_TARGETS, &in, &c, &st, &out);
	check(!(c.buttons & (VG_BF_BUTTON_ATTACK | VG_BF_BUTTON_SPRINT | VG_BF_BUTTON_ACTIVATE))
	      && !(c.wbuttons & (VG_BF_WBUTTON_ATTACK2 | VG_BF_WBUTTON_RELOAD | VG_BF_WBUTTON_LEANLEFT | VG_BF_WBUTTON_LEANRIGHT | VG_BF_WBUTTON_PRONE))
	      && c.forwardmove == 0 && c.upmove == 0, "release: freeze lets go of every held button");

	/* stays released on every frozen frame */
	fullCmd(&c);
	vg_BotFreeze_Filter(VG_BF_TARGETS, &in, &c, &st, &out);
	check(!(c.buttons & VG_BF_BUTTON_ATTACK) && c.forwardmove == 0, "release: second frozen frame too");

	/* unfreeze while Omni-bot holds nothing: nothing appears */
	memset(&c, 0, sizeof(c));
	in.prone = 1;
	vg_BotFreeze_Filter(0, &in, &c, &st, &out);
	check(c.buttons == 0 && c.wbuttons == 0 && c.forwardmove == 0 && !out.filtered,
	      "release: unfreeze injects nothing (not even the get-up press)");

	/* unfreeze while Omni-bot holds buttons: they pass as pressed now */
	fullCmd(&c);
	orig = c;
	vg_BotFreeze_Filter(0, &in, &c, &st, &out);
	check(sameCmd(&c, &orig) && !st.captured, "release: after the unfreeze the bot's own command passes");
}

/* The frozen view: captured from the previous frame's view, kept while
 * Omni-bot keeps turning, per life, dropped on unfreeze. */
static void test_view(void)
{
	vg_bf_in_t    in;
	vg_bf_cmd_t   c;
	vg_bf_state_t st;
	vg_bf_out_t   out;

	liveBot(&in);
	memset(&st, 0, sizeof(st));
	memset(&c, 0, sizeof(c));
	in.lastView[0] = -12.f;
	in.lastView[1] = 45.f;
	in.lastView[2] = 0.f;
	in.view[1]     = 170.f;
	vg_BotFreeze_Filter(VG_BF_TURN, &in, &c, &st, &out);
	check(out.setView && out.view[0] == -12.f && out.view[1] == 45.f, "view: capture the view before this frame");

	/* Omni-bot turns on, the game (and lastView) stay frozen */
	in.view[1]     = -100.f;
	in.lastView[1] = 45.f;
	vg_BotFreeze_Filter(VG_BF_STATUES, &in, &c, &st, &out);
	check(out.setView && out.view[1] == 45.f, "view: kept while the bot wants to turn");
	/* a lastView that drifted (another source) does not move the capture */
	in.lastView[1] = 90.f;
	vg_BotFreeze_Filter(VG_BF_STATUES, &in, &c, &st, &out);
	check(out.view[1] == 45.f, "view: capture is not re-taken in the same life");

	/* new life (respawn): the spawn view becomes the frozen view */
	in.life        = 2;
	in.lastView[1] = 270.f;
	vg_BotFreeze_Filter(VG_BF_STATUES, &in, &c, &st, &out);
	check(out.view[1] == 270.f && st.life == 2, "view: respawn captures the spawn view");

	/* mask without TURN: no view set, capture dropped */
	vg_BotFreeze_Filter(VG_BF_TARGETS, &in, &c, &st, &out);
	check(!out.setView && !st.captured, "view: 3 looks around, capture dropped");
	/* re-freeze captures afresh */
	in.lastView[1] = 12.f;
	vg_BotFreeze_Filter(VG_BF_STATUES, &in, &c, &st, &out);
	check(out.view[1] == 12.f, "view: re-freeze captures the current view");
	/* unfreeze */
	vg_BotFreeze_Filter(0, &in, &c, &st, &out);
	check(!out.setView && !st.captured, "view: unfreeze drops the capture");
}

/* Turned movement for "turn frozen, may walk": hand-checked quarter
 * turns (ET: yaw grows counter-clockwise, right = (sin y, -cos y)). */
static void test_rotate(void)
{
	int f, r;

	f = 127; r = 0;
	vg_BotFreeze_Rotate(&f, &r, 0.f, 0.f);
	check(f == 127 && r == 0, "rotate: same yaw unchanged");
	f = 127; r = 0;
	vg_BotFreeze_Rotate(&f, &r, 90.f, 0.f);
	check(f == 0 && r == -127, "rotate: wanted yaw 90 left of frozen 0 -> strafe left");
	f = 127; r = 0;
	vg_BotFreeze_Rotate(&f, &r, -90.f, 0.f);
	check(f == 0 && r == 127, "rotate: wanted yaw -90 -> strafe right");
	f = 127; r = 0;
	vg_BotFreeze_Rotate(&f, &r, 180.f, 0.f);
	check(f == -127 && r == 0, "rotate: wanted behind -> walk backwards");
	f = 0; r = 127;
	vg_BotFreeze_Rotate(&f, &r, 90.f, 0.f);
	check(f == 127 && r == 0, "rotate: strafe right of yaw 90 = forward of yaw 0");
	f = 127; r = 0;
	vg_BotFreeze_Rotate(&f, &r, 370.f, 10.f);
	check(f == 127 && r == 0, "rotate: whole turns ignored");
	f = 127; r = 127;
	vg_BotFreeze_Rotate(&f, &r, 45.f, 0.f);
	check(f == 127 && r == 0, "rotate: clamped to 127");
	f = 64; r = 0;
	vg_BotFreeze_Rotate(&f, &r, 60.f, 0.f);
	check(f == 32 && r == -55, "rotate: 60 degrees rounded");

	/* through the filter: mask 4 turns, mask 5 zeroes */
	{
		vg_bf_in_t    in;
		vg_bf_cmd_t   c;
		vg_bf_state_t st;
		vg_bf_out_t   out;

		liveBot(&in);
		memset(&st, 0, sizeof(st));
		memset(&c, 0, sizeof(c));
		in.lastView[1] = 0.f;
		in.view[1]     = 90.f;
		c.forwardmove  = 127;
		vg_BotFreeze_Filter(VG_BF_TURN, &in, &c, &st, &out);
		check(c.forwardmove == 0 && c.rightmove == -127, "rotate: turn-only freeze keeps the walking direction");
		c.forwardmove = 127;
		c.rightmove   = 0;
		vg_BotFreeze_Filter(VG_BF_TURN | VG_BF_MOVE, &in, &c, &st, &out);
		check(c.forwardmove == 0 && c.rightmove == 0, "rotate: move frozen too -> no movement");
	}
}

static void test_commands(void)
{
	check(vg_BotFreeze_BlockCommand(VG_BF_MOVE, "kill"), "kill: dropped while move-frozen");
	check(vg_BotFreeze_BlockCommand(VG_BF_STATUES, "KILL"), "kill: any case");
	check(vg_BotFreeze_BlockCommand(VG_BF_TARGETS, "  kill"), "kill: leading blanks");
	check(vg_BotFreeze_BlockCommand(VG_BF_MOVE, "kill 1"), "kill: with an argument");
	check(!vg_BotFreeze_BlockCommand(VG_BF_MOVE, "killme"), "kill: not a prefix match");
	check(!vg_BotFreeze_BlockCommand(VG_BF_MOVE, "team r"), "kill: other commands pass");
	check(!vg_BotFreeze_BlockCommand(VG_BF_MOVE, ""), "kill: empty passes");
	check(!vg_BotFreeze_BlockCommand(VG_BF_MOVE, NULL), "kill: NULL passes");
	check(!vg_BotFreeze_BlockCommand(VG_BF_FIRE | VG_BF_TURN, "kill"), "kill: allowed while the bot may walk");
	check(!vg_BotFreeze_BlockCommand(0, "kill"), "kill: allowed when off");

	check(vg_BotFreeze_KeepsActive(VG_BF_MOVE, 1, 1) && vg_BotFreeze_KeepsActive(VG_BF_FIRE, 1, 1)
	      && vg_BotFreeze_KeepsActive(VG_BF_STATUES, 1, 1), "inactivity: frozen bots are active");
	check(!vg_BotFreeze_KeepsActive(VG_BF_TURN, 1, 1) && !vg_BotFreeze_KeepsActive(0, 1, 1),
	      "inactivity: turn-only or off: normal timer");
}

int main(void)
{
	test_normalize();
	test_bits();
	test_human();
	test_dead();
	test_prone();
	test_shot_and_mount();
	test_release();
	test_view();
	test_rotate();
	test_commands();
	printf("vg_botfreeze: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
