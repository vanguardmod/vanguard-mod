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
 * g_vg_fun_warcmds.c — admin commands !war and !insanity (v0.14.0).
 *
 *   !war                    show the running weapon war and the modes
 *   !war <mode|off>         set vg_fun_weaponwar (next spawn)
 *   !insanity               list the switchable fun features + state
 *   !insanity <feat> <0|1>  switch one of them
 *   !insanity firesupport <default|1-600|nolimit>
 *                           strikes per team per minute while no
 *                           charge cost is on (v0.25.0-dev2)
 *
 * What they may touch: ONLY the cvars in the tables of bg_vg_funwar.c
 * (the war modes, the !insanity feature whitelist and, since
 * v0.25.0-dev2, the one fire-support cvar VG_FS_CVAR, whose values are
 * whitelisted by vg_FS_Parse: a word or a number 1..600). The command
 * never takes a cvar name from the player, so it cannot be abused to
 * set anything else (rcon passwords, g_* settings, other vg_fun_*
 * tunables). tests/funwar pins the whitelist.
 *
 * Gates, checked on every use:
 *   1. the admin permission of the command ("war" / "insanity", one
 *      each, so an operator can hand out weapon wars without the
 *      "insanity" switches; levels file / !levinfo / docs/ADMIN.md);
 *   2. fun mode: vg_fun must be 1 (the latched, current value). On a cup
 *      server every vg_fun_* cvar is ignored anyway (vg_Fun_Get* returns
 *      the cup default), so setting them would only plant a surprise for
 *      the day the server goes fun; the command refuses with a clear
 *      reason instead. Unlike the "tyranny" commands they need no extra
 *      vg_fun_tyranny switch: they change server settings, exactly what
 *      rcon would, nobody is hurt by an admin;
 *   3. not during the intermission (the change would only show up on
 *      the next map anyway; refusing avoids "it did nothing").
 *
 * Every change is announced to everybody (players should know why
 * everyone suddenly has a flamethrower) and written to the admin log
 * (vg_Admin_Log). Replies go through vg_Admin_Reply, so the admin panel
 * shows them as well.
 *
 * Map settings: a map may suggest a value for these cvars
 * (g_vg_funmap.c). An operator change during the map normally drops the
 * map's value; if the effective value still differs after the change
 * (the admin wrote the cvar's previous value, which does not count as a
 * change), the reply says so instead of pretending success.
 *
 * Clean-room note: !war / !insanity with one button per mode are the
 * community's wish, modelled on what they saw in NoQuarter's admin
 * menu. Only the idea was taken; the tables and code are ours.
 */

#include "g_vg_admin_local.h"
#include "g_vg_fun_venom.h"   /* Venom gate + refusal text (v0.14.0) */
#include "g_vg_fun_hns.h"     /* !hns status and round restart (v0.16.0) */
#include "g_vg_mode.h"        /* v0.18.0 game-mode framework: !mode, Hide 'n Seek = mode "hns" */

/* "^3!war:^7 " — the reply prefix of the other admin commands
 * (expanded by tools/vg_i18n_extract.py, so the msgids stay whole). */
#define VG_ADMIN_PFX "^3!%s:^7 "

/**
 * @brief Gates 2 and 3 (permission = gate 1 is checked by the
 *        dispatcher). Prints the reason and returns qfalse when the
 *        command may not change anything.
 */
static qboolean vg_FW_Ready(vg_admin_ctx_t *ctx)
{
	if (!vg_fun.integer)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this is a cup server (vg_fun 0): fun settings have no effect here", ctx->args.argv[0]);
		vg_Admin_Log(ctx, "refused", -1, "cup mode");
		return qfalse;
	}
	if (level.intermissiontime)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "not during the intermission", ctx->args.argv[0]);
		return qfalse;
	}
	return qtrue;
}

/**
 * @brief Space-separated list of all war mode words, for usage lines.
 */
static const char *vg_FW_ModeList(void)
{
	static char buf[256];
	int         i;

	buf[0] = '\0';
	for (i = VG_WW_NONE + 1; i < VG_WW_COUNT; i++)
	{
		Q_strcat(buf, sizeof(buf), vg_WW_Name(i));
		Q_strcat(buf, sizeof(buf), " ");
	}
	Q_strcat(buf, sizeof(buf), "off");
	return buf;
}

/**
 * @brief After a change: send the new state to the admin who made it,
 *        if his FUN panel can show it (it is open while he clicks), so
 *        the green frames move at once. The panel's own refresh request
 *        (vgadm_perms) is rate-limited to one per second and would often
 *        be dropped right after the panel opened. Other admins get the
 *        state the next time they open the panel.
 */
static void vg_FW_PushState(const vg_admin_ctx_t *ctx)
{
	if (ctx->clientNum >= 0 && ctx->level > 0 && vg_Admin_PanelClient(ctx->clientNum))
	{
		vg_FunWar_SendState(ctx->clientNum);
	}
}

/**
 * @brief v0.18.0: is an insanity switch on? For every switch the value
 *        of its cvar decides, except "hns": since the game-mode
 *        framework Hide 'n Seek is the mode "hns" and can also be on
 *        through vg_mode (or a map's vg_mode), with vg_fun_hns 0. The
 *        list, the switch's success check and the FUN panel's green
 *        frame must show what really runs, so ask the framework.
 */
static int vg_FW_SwitchOn(const vg_ins_feature_t *f)
{
	if (!Q_stricmp(f->cvar, "vg_fun_hns"))
	{
		return vg_Mode_IsSelected("hns");
	}
	return vg_INS_IsOn(f, vg_Fun_GetInt(f->cvar, 0));
}

/*
 * !war [mode|off]
 *
 * Writes the canonical mode word (aliases like "mp40" become "smg") or
 * "off". "off" rather than "": a map setting can only be overridden by a
 * value different from the cvar's baseline (see the file comment), and
 * "" is usually that baseline.
 */
void vg_admin_cmdWar(vg_admin_ctx_t *ctx)
{
	char           cur[32];
	vg_weaponwar_t mode;
	int            known;
	const char     *name;

	vg_Fun_GetString("vg_fun_weaponwar", "", cur, sizeof(cur));
	if (ctx->args.argc < 2)
	{
		/* v0.15.0: the mode word through vg_TrStr like the announcement
		 * (the words are catalogued in g_vg_funmods.c's VG_N_ list);
		 * v0.14.0 showed German admins "Waffenkrieg: smg". */
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "weapon war: %s", ctx->args.argv[0], vg_TrStr(vg_WW_Name(vg_WW_Parse(cur, NULL))));
		vg_Admin_Reply(ctx, "^3usage:^7 !war <%s>", vg_FW_ModeList());
		return;
	}
	if (!vg_FW_Ready(ctx))
	{
		return;
	}

	mode = vg_WW_Parse(ctx->args.argv[1], &known);
	if (!known)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "unknown mode \"%s\" (use: %s)", ctx->args.argv[0], ctx->args.argv[1], vg_FW_ModeList());
		return;
	}
	/* v0.14.0: the Venom war needs the Venom's assets (and fun mode,
	 * already checked above). Refuse before touching the cvar so a
	 * running war is not replaced by a silent "no war". */
	if (mode == VG_WW_VENOM && !vg_FunVenom_Allowed())
	{
		/* vg_FW_Ready ruled out cup mode, so the missing assets are the
		 * reason. The format itself is the msgid (vg_Admin_Reply encodes
		 * it as a vg_Tr segment), the same text as
		 * vg_FunVenom_RefuseText's, so de.po has it once. */
		vg_Admin_Reply(ctx, "^3Venom:^7 Venom assets not installed. The weapon stays off until its models and sounds are in the mod pk3.");
		vg_Admin_Log(ctx, "refused", -1, "war venom (assets not installed)");
		return;
	}
	name = vg_WW_Name(mode);
	trap_Cvar_Set("vg_fun_weaponwar", name);

	/* Effective value after the change (cup lock, map setting). */
	vg_Fun_GetString("vg_fun_weaponwar", "", cur, sizeof(cur));
	if (vg_WW_Parse(cur, NULL) != mode)
	{
		/* v0.15.0: translated mode word, see the status reply above. */
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this map's settings keep the weapon war at %s", ctx->args.argv[0], vg_TrStr(vg_WW_Name(vg_WW_Parse(cur, NULL))));
		vg_Admin_Log(ctx, "overridden", -1, va("war %s (map keeps %s)", name, cur));
		vg_FW_PushState(ctx);
		return;
	}

	if (mode == VG_WW_NONE)
	{
		vg_Admin_Announce("^3war:^7 the weapon war was ended by %s^7 (from the next spawn)", ctx->name);
	}
	else
	{
		vg_Admin_Announce("^3war:^7 %s^7 started a weapon war: %s (from the next spawn)", ctx->name, vg_TrStr(name));
	}
	vg_Admin_Log(ctx, "ok", -1, va("war %s", name));
	vg_FW_PushState(ctx);
}

/*
 * !crazygravity / !crazyspeed [on|off]: the switches of the two random
 * features; no argument = the other way round. Permission "insanity",
 * like the other switches of this kind.
 */
static void vg_FW_Crazy(vg_admin_ctx_t *ctx, const char *cvar, const char *label)
{
	int on = vg_Fun_GetInt(cvar, 0) ? 0 : 1;

	if (ctx->args.argc > 1 && (on = vg_INS_ParseSwitch(ctx->args.argv[1])) < 0)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !%s [on|off]", ctx->args.argv[0]);
		return;
	}
	if (!vg_FW_Ready(ctx))
	{
		return;
	}
	trap_Cvar_Set(cvar, on ? "1" : "0");
	if ((vg_Fun_GetInt(cvar, 0) != 0) != on)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this map's settings keep %s as it is", ctx->args.argv[0], vg_TrStr(label));
		vg_Admin_Log(ctx, "overridden", -1, va("%s %d", cvar, on));
		return;
	}
	if (on)
	{
		vg_Admin_Announce("^3insanity:^7 %s^7 switched on: %s", ctx->name, vg_TrStr(label));
	}
	else
	{
		vg_Admin_Announce("^3insanity:^7 %s^7 switched off: %s", ctx->name, vg_TrStr(label));
	}
	vg_Admin_Log(ctx, "ok", -1, va("%s %d", cvar, on));
}

void vg_admin_cmdCrazygravity(vg_admin_ctx_t *ctx)
{
	vg_FW_Crazy(ctx, "vg_fun_crazygravity", VG_N_("crazy gravity"));
}

void vg_admin_cmdCrazyspeed(vg_admin_ctx_t *ctx)
{
	vg_FW_Crazy(ctx, "vg_fun_crazyspeed", VG_N_("crazy speed"));
}

/*
 * !hns [on|off|restart] (v0.16.0)
 *
 * Without arguments: the Hide 'n Seek state (switch, round, phase, time
 * left, seeking team, hiders left, round wins). on/off switch vg_fun_hns
 * exactly like "!insanity hns 1/0" (same permission, same gates, same
 * map-settings rule). restart voids the running round (it is logged as
 * aborted) and the next one starts after the short countdown; useful
 * when a hider is stuck in a wall or the teams changed a lot.
 */
void vg_admin_cmdHns(vg_admin_ctx_t *ctx)
{
	const char *line;
	int        i, on;

	if (ctx->args.argc < 2 || !Q_stricmp(ctx->args.argv[1], "status"))
	{
		for (i = 0; (line = vg_FunHns_StatusLine(i)) != NULL; i++)
		{
			/* The line is already a translated segment (vg_Tr). */
			vg_Admin_Reply(ctx, "^3!hns:^7 %s", line);
		}
		vg_Admin_Reply(ctx, "^3usage:^7 !hns [on|off|restart]");
		return;
	}
	if (!vg_FW_Ready(ctx))
	{
		return;
	}
	if (!Q_stricmp(ctx->args.argv[1], "restart"))
	{
		/* v0.18.0: "on" = the framework selected the mode (vg_fun_hns 1
		 * or vg_mode hns or a map setting), not just the old cvar. */
		if (!vg_Mode_IsSelected("hns"))
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "Hide 'n Seek is off (!hns on)", ctx->args.argv[0]);
			return;
		}
		if (!vg_FunHns_RestartRound())
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "no round to restart yet (waiting for players or the match)", ctx->args.argv[0]);
			return;
		}
		vg_Admin_Announce("^3hns:^7 %s^7 restarted the Hide 'n Seek round", ctx->name);
		vg_Admin_Log(ctx, "ok", -1, "hns restart");
		return;
	}
	on = vg_INS_ParseSwitch(ctx->args.argv[1]);
	if (on < 0)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !hns [on|off|restart]");
		return;
	}
	if (on && g_gametype.integer == GT_WOLF_LMS)
	{
		/* Last Man Standing ends rounds by itself; see bg_vg_hns.h. */
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "Hide 'n Seek does not run in Last Man Standing", ctx->args.argv[0]);
		return;
	}
	trap_Cvar_Set("vg_fun_hns", on ? "1" : "0");
	/* v0.18.0: keep vg_mode in line (on selects "hns" even when vg_mode
	 * named another mode, off also clears vg_mode "hns"), then check
	 * the effective selection: a map setting may still keep it. */
	vg_Mode_LegacySwitch("hns", on);
	if (vg_Mode_IsSelected("hns") != on)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this map's settings keep %s as it is", ctx->args.argv[0], vg_TrStr(VG_N_("Hide 'n Seek")));
		vg_Admin_Log(ctx, "overridden", -1, va("hns %d", on));
		vg_FW_PushState(ctx);
		return;
	}
	/* The same announcement as "!insanity hns", so de.po has it once. */
	if (on)
	{
		vg_Admin_Announce("^3insanity:^7 %s^7 switched on: %s", ctx->name, vg_TrStr(VG_N_("Hide 'n Seek")));
	}
	else
	{
		vg_Admin_Announce("^3insanity:^7 %s^7 switched off: %s", ctx->name, vg_TrStr(VG_N_("Hide 'n Seek")));
	}
	vg_Admin_Log(ctx, "ok", -1, va("hns %d", on));
	vg_FW_PushState(ctx);
}

/*
 * !mode [<name>|none|restart] (v0.18.0, permission "mode", letter g)
 *
 * The admin door of the game-mode framework (g_vg_mode.c,
 * docs/GAME_MODES.md). Without arguments: the selected mode, where the
 * selection comes from (cvar, map, legacy switch), the registered modes
 * and the mode's own status lines (Hide 'n Seek: round, phase, hiders
 * left). With a name: vg_mode = that mode (takes effect at once; the
 * mode starts its first round after its own countdown). "none" (also
 * off / normal): the normal game, vg_mode "" and every legacy switch
 * (vg_fun_hns) 0. "restart": the selected mode's round restart (same as
 * !hns restart for Hide 'n Seek).
 *
 * Same gates as !war / !hns: the permission, fun mode (cup servers
 * refuse), no change during the intermission. A map setting (vg_mode or
 * vg_fun_hns in the map's .vgfun / worldspawn) beats the cvar for the
 * rest of the map; the reply says so, as !hns did since v0.16.0.
 */
void vg_admin_cmdMode(vg_admin_ctx_t *ctx)
{
	const vg_mode_def_t *cur, *m;
	char                norm[VG_MODE_NAME_MAX], list[256];
	const char          *line;
	int                 i, r;

	cur = vg_Mode_Selected();
	if (ctx->args.argc < 2 || !Q_stricmp(ctx->args.argv[1], "status") || !Q_stricmp(ctx->args.argv[1], "list"))
	{
		/* The display name is a nested segment: German admins read
		 * "Verstecken", the log keeps the English one. */
		if (cur)
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "game mode: %s (%s, from %s)", ctx->args.argv[0],
			               vg_TrStr(vg_Mode_DisplayName(cur)), cur->name, vg_Mode_Source());
			for (i = 0; cur->statusLine && (line = cur->statusLine(i)) != NULL; i++)
			{
				vg_Admin_Reply(ctx, "^3!%s:^7 %s", ctx->args.argv[0], line);
			}
		}
		else
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "game mode: none (the normal game)", ctx->args.argv[0]);
		}
		list[0] = '\0';
		for (i = 0; i < vg_Mode_Count(); i++)
		{
			Q_strcat(list, sizeof(list), vg_Mode_Get(i)->name);
			Q_strcat(list, sizeof(list), "|");
		}
		Q_strcat(list, sizeof(list), "none");
		vg_Admin_Reply(ctx, "^3usage:^7 !mode [%s|restart]", list);
		return;
	}
	if (!vg_FW_Ready(ctx))
	{
		return;
	}
	if (!Q_stricmp(ctx->args.argv[1], "restart"))
	{
		if (!cur || !cur->restartRound)
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "no game mode with rounds is running", ctx->args.argv[0]);
			return;
		}
		if (!cur->restartRound())
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "no round to restart yet (waiting for players or the match)", ctx->args.argv[0]);
			return;
		}
		vg_Admin_Announce("^3mode:^7 %s^7 restarted the round of %s", ctx->name, vg_TrStr(vg_Mode_DisplayName(cur)));
		vg_Admin_Log(ctx, "ok", -1, va("mode restart %s", cur->name));
		return;
	}

	r = vg_Mode_NormName(ctx->args.argv[1], norm, sizeof(norm));
	m = (r == VG_MODE_NAME_OK) ? vg_Mode_Find(norm) : NULL;
	if (r == VG_MODE_NAME_BAD || r == VG_MODE_NAME_UNSET || (r == VG_MODE_NAME_OK && !m))
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "unknown game mode \"%s\" (!mode lists them)", ctx->args.argv[0], ctx->args.argv[1]);
		return;
	}
	if (m && (m->flags & VG_MODE_F_NO_LMS) && g_gametype.integer == GT_WOLF_LMS)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "%s does not run in Last Man Standing", ctx->args.argv[0], vg_TrStr(vg_Mode_DisplayName(m)));
		return;
	}
	if (cur == m)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "that game mode is already running", ctx->args.argv[0]);
		return;
	}
	if (!vg_Mode_AdminApply(m ? m->name : ""))
	{
		cur = vg_Mode_Selected();
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this map's settings keep the game mode at %s", ctx->args.argv[0],
		               cur ? vg_TrStr(vg_Mode_DisplayName(cur)) : vg_TrStr(VG_N_("normal game")));
		vg_Admin_Log(ctx, "overridden", -1, va("mode %s", m ? m->name : "none"));
		vg_FW_PushState(ctx);
		return;
	}
	if (m)
	{
		char why[MAX_STRING_CHARS];

		vg_Admin_Announce("^3mode:^7 %s^7 switched the game mode to %s", ctx->name, vg_TrStr(vg_Mode_DisplayName(m)));
		/* The mode's own switch check (voteCheck, added with Blueprint):
		 * a vote is refused on it, but an admin may still switch - he is
		 * the one who can fix it (Blueprint: select the mode, then place
		 * the layout with /vg_bp_place). So only a warning here. The
		 * reason is a vg_Tr text; as an argument it is translated as a
		 * nested segment. */
		if (!vg_Mode_CheckSwitch(m, why, sizeof(why)))
		{
			vg_Admin_Reply(ctx, VG_ADMIN_PFX "note: %s", ctx->args.argv[0], why);
		}
	}
	else
	{
		vg_Admin_Announce("^3mode:^7 %s^7 switched back to the normal game", ctx->name);
	}
	vg_Admin_Log(ctx, "ok", -1, va("mode %s", m ? m->name : "none"));
	vg_FW_PushState(ctx);
}

/**
 * @brief One listing line of !insanity: "ammo      ON  (vg_fun_infiniteammo 3)".
 */
static void vg_FW_InsanityLine(vg_admin_ctx_t *ctx, const vg_ins_feature_t *f)
{
	int v = vg_Fun_GetInt(f->cvar, 0);

	/* v0.14.0: the Venom switch can be "on" in the cvar while the gun
	 * stays off (assets missing, e.g. an archived value from an earlier
	 * install): say so instead of a plain "on". */
	if (!Q_stricmp(f->cvar, "vg_fun_venom") && vg_INS_IsOn(f, v) && !vg_FunVenom_Allowed())
	{
		vg_Admin_Reply(ctx, "  %-13s %s^7  (%s %d, assets not installed)", f->name, "^3on ", f->cvar, v);
		return;
	}
	vg_Admin_Reply(ctx, "  %-13s %s^7  (%s %d)", f->name, vg_FW_SwitchOn(f) ? "^2on " : "^1off", f->cvar, v);
}

/**
 * @brief v0.25.0-dev2: the !insanity listing line of the fire-support
 *        budget (vg_fun_nocharge_firesupport). Its own line because it
 *        is a number, not an on/off switch. Sentences (letters outside
 *        the conversions), so vg_Admin_Reply sends them as translatable
 *        segments; German admins read "Standardbudget" etc.
 */
static void vg_FW_FireSupportLine(vg_admin_ctx_t *ctx)
{
	int v = vg_FS_Clamp(vg_Fun_GetInt(VG_FS_CVAR, VG_FS_STOCK));

	if (v == VG_FS_STOCK)
	{
		vg_Admin_Reply(ctx, "  %-13s ^7standard budget^7  (%s %d, only with nocharge)", VG_FS_WORD, VG_FS_CVAR, v);
	}
	else if (v == VG_FS_NOLIMIT)
	{
		vg_Admin_Reply(ctx, "  %-13s ^2no limit^7  (%s %d, only with nocharge)", VG_FS_WORD, VG_FS_CVAR, v);
	}
	else
	{
		vg_Admin_Reply(ctx, "  %-13s ^2%d per team and minute^7  (%s %d, only with nocharge)", VG_FS_WORD, v, VG_FS_CVAR, v);
	}
}

/**
 * @brief v0.25.0-dev2: "!insanity firesupport [value]".
 *
 * Sets vg_fun_nocharge_firesupport, the team's airstrike / artillery
 * budget per minute while no charge cost is on (g_weapon.c,
 * G_VG_FunFireSupport). The value is whitelisted by vg_FS_Parse
 * (bg_vg_funwar.c): default/standard = 0 (stock budget), a number
 * 1..600, nolimit = -1. Same gates as the switches (permission
 * "insanity", fun mode, not in the intermission), same announcement and
 * admin log, same map-setting check.
 */
static void vg_FW_FireSupport(vg_admin_ctx_t *ctx)
{
	int        nv, cur, now;
	const char *what;

	if (ctx->args.argc < 3)
	{
		vg_FW_FireSupportLine(ctx);
		vg_Admin_Reply(ctx, "^3usage:^7 !insanity firesupport <default|1-600|nolimit>");
		return;
	}
	if (!vg_FS_Parse(ctx->args.argv[2], &nv))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !insanity firesupport <default|1-600|nolimit>");
		return;
	}
	if (!vg_FW_Ready(ctx))
	{
		return;
	}

	cur = vg_FS_Clamp(vg_Fun_GetInt(VG_FS_CVAR, VG_FS_STOCK));
	trap_Cvar_Set(VG_FS_CVAR, va("%d", nv));
	now = vg_FS_Clamp(vg_Fun_GetInt(VG_FS_CVAR, VG_FS_STOCK));
	if (now != nv)
	{
		/* A map setting (.vgfun / worldspawn) beats the cvar for the
		 * rest of the map, as for every switch (see the file comment). */
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this map's settings keep %s as it is", ctx->args.argv[0], vg_TrStr(VG_N_("fire support")));
		vg_Admin_Log(ctx, "overridden", -1, va("insanity firesupport %d", nv));
		vg_FW_PushState(ctx);
		return;
	}

	/* The new budget in words, as a nested segment (translated by each
	 * player's cgame, like the switch labels). */
	if (nv == VG_FS_STOCK)
	{
		what = vg_TrStr(VG_N_("the standard budget"));
	}
	else if (nv == VG_FS_NOLIMIT)
	{
		what = vg_TrStr(VG_N_("no limit"));
	}
	else
	{
		what = vg_Tr("%d strikes per team and minute", nv);
	}
	vg_Admin_Announce("^3insanity:^7 %s^7 set the fire support to: %s", ctx->name, what);
	/* The value only counts while no charge cost is on; tell the admin
	 * instead of letting him wonder why nothing changed. */
	if (nv != VG_FS_STOCK && !vg_Fun_GetInt("vg_fun_nocharge", 0))
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "fire support only counts while no charge cost is on (!insanity nocharge 1)", ctx->args.argv[0]);
	}
	vg_Admin_Log(ctx, "ok", -1, va("insanity firesupport (%s %d -> %d)", VG_FS_CVAR, cur, nv));
	vg_FW_PushState(ctx);
}

/*
 * !insanity [feature 0|1]
 *
 * Without arguments: the list with the current state of every feature
 * (effective values: on a map that forces a feature, the map's value).
 * With a feature and 0/1: switch it. BITS features only touch their own
 * bits of a bitmask cvar, VALUE features (guided / homing rockets share
 * one cvar) switch "their" value and leave another one alone.
 */
void vg_admin_cmdInsanity(vg_admin_ctx_t *ctx)
{
	const vg_ins_feature_t *f;
	int                    idx, on, cur, nv, i;

	if (ctx->args.argc < 2)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "fun switches (use !insanity <name> <0|1>):", ctx->args.argv[0]);
		for (i = 0; i < vg_INS_Count(); i++)
		{
			vg_FW_InsanityLine(ctx, vg_INS_Get(i));
		}
		/* v0.25.0-dev2: the fire-support budget (a value, not a switch) */
		vg_FW_FireSupportLine(ctx);
		return;
	}

	/* v0.25.0-dev2: "!insanity firesupport <value>" has its own value
	 * words (vg_FS_Parse), so it is handled before the switch table. */
	if (vg_FS_IsWord(ctx->args.argv[1]))
	{
		vg_FW_FireSupport(ctx);
		return;
	}

	idx = vg_INS_Find(ctx->args.argv[1]);
	if (idx < 0)
	{
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "\"%s\" is not one of the switches (!insanity lists them)", ctx->args.argv[0], ctx->args.argv[1]);
		return;
	}
	f = vg_INS_Get(idx);

	if (ctx->args.argc < 3)
	{
		vg_FW_InsanityLine(ctx, f);
		return;
	}
	on = vg_INS_ParseSwitch(ctx->args.argv[2]);
	if (on < 0)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !insanity %s <0|1>", f->name);
		return;
	}
	if (!vg_FW_Ready(ctx))
	{
		return;
	}

	/* v0.14.0: switching the Venom on needs its assets; off always works. */
	if (on && !Q_stricmp(f->cvar, "vg_fun_venom") && !vg_FunVenom_Allowed())
	{
		/* vg_FW_Ready ruled out cup mode, so the missing assets are the
		 * reason. The format itself is the msgid (vg_Admin_Reply encodes
		 * it as a vg_Tr segment), the same text as
		 * vg_FunVenom_RefuseText's, so de.po has it once. */
		vg_Admin_Reply(ctx, "^3Venom:^7 Venom assets not installed. The weapon stays off until its models and sounds are in the mod pk3.");
		vg_Admin_Log(ctx, "refused", -1, "insanity venom 1 (assets not installed)");
		return;
	}

	cur = vg_Fun_GetInt(f->cvar, 0);
	nv  = vg_INS_NewValue(f, cur, on);
	trap_Cvar_Set(f->cvar, va("%d", nv));
	/* v0.18.0: "!insanity hns 1/0" is the same legacy switch as !hns. */
	if (!Q_stricmp(f->cvar, "vg_fun_hns"))
	{
		vg_Mode_LegacySwitch("hns", on);
	}

	if (vg_FW_SwitchOn(f) != on)
	{
		/* v0.15.0: the translated label, not the raw command word (see
		 * the announcement below). */
		vg_Admin_Reply(ctx, VG_ADMIN_PFX "this map's settings keep %s as it is", ctx->args.argv[0], vg_TrStr(f->label));
		vg_Admin_Log(ctx, "overridden", -1, va("insanity %s %d", f->name, on));
		vg_FW_PushState(ctx);
		return;
	}

	/* v0.15.0 (v0.14.0 release QA): the feature goes out as its label
	 * wrapped in vg_TrStr - a nested segment the cgame translates like
	 * the war mode in !war's announcement. v0.14.0 sent f->name, the
	 * untranslated command word, so every player (German ones too) read
	 * "switched killercam on". The label comes last, after a colon, so
	 * the translations can use the label as it is (nominative) instead
	 * of needing an inflected form of every feature name. */
	if (on)
	{
		vg_Admin_Announce("^3insanity:^7 %s^7 switched on: %s", ctx->name, vg_TrStr(f->label));
	}
	else
	{
		vg_Admin_Announce("^3insanity:^7 %s^7 switched off: %s", ctx->name, vg_TrStr(f->label));
	}
	vg_Admin_Log(ctx, "ok", -1, va("insanity %s %d (%s %d -> %d)", f->name, on, f->cvar, cur, nv));
	vg_FW_PushState(ctx);
}

/*
 * vgadm_war <funmode 0|1> <mode index> <insanity bits> <firesupport>
 *           (v0.14.0; the fourth field since v0.25.0-dev2)
 *
 * State line for the WEAPON WAR / INSANITY rows of the admin menu's FUN
 * panel (etmain/ui/vg_adminfun.menu). Sent by g_vg_admin.c right after
 * vgadm_fun, to the same admins (level > 0, panel-capable cgame), so the
 * panel can frame the running war mode and every switch that is on.
 *
 *   funmode   vg_fun (the commands refuse on a cup server, so the
 *             buttons are greyed there);
 *   mode      index into the war table of bg_vg_funwar.c (0 = off);
 *             an index, not the word, so cgame can range-check it
 *             against VG_WW_COUNT and the UI never sees server text;
 *   bits      bit i = !insanity feature i (vg_INS_Get order) is on,
 *             from the effective values (map settings included);
 *   firesupport  the effective vg_fun_nocharge_firesupport, -1..600
 *             (vg_FS_Clamp), so the panel can frame the matching
 *             STANDARD / 30 / 60 / NO LIMIT button. Appended last: a
 *             cgame that reads three fields still parses the line.
 *
 * Purely cosmetic like every vgadm_* line: the commands check all gates
 * again. Only sent to clients that announced the panel protocol
 * (vg_Admin_PanelClient), like vgadm_fun; their cgame comes from this
 * server's mod pk3, so it knows the line (cg_vg_admin.c).
 */
void vg_FunWar_SendState(int slot)
{
	char cur[32];
	int  bits = 0;
	int  i;

	vg_Fun_GetString("vg_fun_weaponwar", "", cur, sizeof(cur));
	for (i = 0; i < vg_INS_Count() && i < 30; i++)
	{
		const vg_ins_feature_t *f = vg_INS_Get(i);

		if (vg_FW_SwitchOn(f))
		{
			bits |= 1 << i;
		}
	}
	trap_SendServerCommand(slot, va("vgadm_war %d %d %d %d", vg_fun.integer ? 1 : 0,
	                                (int)vg_WW_Parse(cur, NULL), bits,
	                                vg_FS_Clamp(vg_Fun_GetInt(VG_FS_CVAR, VG_FS_STOCK))));
}
