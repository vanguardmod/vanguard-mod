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
 * cg_vg_throwknife.c - throwing knives on the client. Server side and
 * rules: src/game/g_vg_throwknife.c; the wind-up itself runs in pmove
 * (bg_pmove.c, vg_pm_throwknife); docs: docs/VG_FUN_MODE.md.
 *
 * The key: weapalt and vg_throwknife are plain commands, they have no
 * key-up. So, like aim down sights on the same key (cg_vg_adsalt.c), the
 * bound keys are polled while held and the engine's +useitem button is
 * pressed for that long. pmove reads the button in every user command, so
 * the hold time is exact at any ping. The hold bookkeeping is the tested
 * one of aim down sights (vg_ADS_AltHold*, bg_vg_ads.c), with a state of
 * its own; the two never run for the same weapon.
 *
 * Clean-room: own design and code.
 */

#include "cg_local.h"
#include "cg_vg_ads.h"
#include "cg_vg_throwknife.h"
#include "../game/bg_vg_ads.h"
#include "../game/bg_vg_throwknife.h"

static struct
{
	vg_ads_althold_t hold;   /* the running key hold */
	int throwTime;           /* cg.time of the last throw of the viewed player */
	int throwClient;         /* ... and who that was (following switches players) */
	float wind;              /* shown wind-up 0..1, follows the real one smoothly */
	int windTime;            /* cg.time of the last update of wind */
	sfxHandle_t swing[3];
	sfxHandle_t ring;
	sfxHandle_t pickup;
} s_vgKnife;

static qboolean CG_VgKnife_IsKnife(int weapon)
{
	return (weapon == WP_KNIFE || weapon == WP_KNIFE_KABAR) ? qtrue : qfalse;
}

qboolean CG_VgKnife_ShowCount(void)
{
	const char *cs = CG_ConfigString(CS_VG_FUN);

	return (atoi(Info_ValueForKey(cs, "vg_fun")) != 0
	        && atoi(Info_ValueForKey(cs, "vg_fun_throwknives")) != 0) ? qtrue : qfalse;
}

/** On here, and for this class? (mask as in vg_fun_doublejump_classes, 0 = all) */
static qboolean CG_VgKnife_Allowed(void)
{
	int classes;

	if (!CG_VgKnife_ShowCount())
	{
		return qfalse;
	}
	classes = atoi(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), "vg_fun_throwknives_classes"));
	return (classes == 0 || (classes & (1 << cg.predictedPlayerState.stats[STAT_PLAYER_CLASS]))) ? qtrue : qfalse;
}

/** The knife is really in the hand, not just selected during a switch. */
static qboolean CG_VgKnife_InHand(void)
{
	return (cg.snap && CG_VgAds_PlayerActive() && CG_VgKnife_IsKnife(cg.weaponSelect)
	        && cg.predictedPlayerState.weapon == cg.weaponSelect) ? qtrue : qfalse;
}

static int CG_VgKnife_KeyDown(int key)
{
	return (key > 0 && trap_Key_IsDown(key)) ? 1 : 0;
}

/** Start holding the key(s) bound to this command. */
static void CG_VgKnife_Press(const char *binding)
{
	int k1 = -1, k2 = -1, key;

	if (cg.predictedPlayerState.ammo[GetWeaponTableData(cg.predictedPlayerState.weapon)->ammoIndex] <= 0)
	{
		/* None left: the server answers with its notice. */
		trap_SendClientCommand("vg_throwknife");
		return;
	}
	trap_Key_KeysForBinding(binding, &k1, &k2);
	key = vg_ADS_AltHoldBegin(&s_vgKnife.hold, k1, k2, CG_VgKnife_KeyDown(k1), CG_VgKnife_KeyDown(k2));
	if (key == VG_ADS_KEY_FREE)
	{
		/* No key to watch (console, script, up again already): a tap. */
		trap_SendClientCommand("vg_throwknife");
	}
	else if (key != VG_ADS_KEY_BUSY)
	{
		/* The key's number is the button's id, see cg_vg_adsalt.c. */
		trap_SendConsoleCommand(va("+useitem %d\n", key));
	}
}

qboolean CG_VgKnife_Weapalt(void)
{
	if (!CG_VgKnife_InHand() || !CG_VgKnife_Allowed())
	{
		return qfalse;
	}
	CG_VgKnife_Press("weapalt");
	return qtrue;
}

void CG_VgKnife_f(void)
{
	if (CG_VgKnife_InHand() && CG_VgKnife_Allowed())
	{
		CG_VgKnife_Press("vg_throwknife");
	}
	else
	{
		/* The server knows why not (feature off, other weapon, class). */
		trap_SendClientCommand("vg_throwknife");
	}
}

void CG_VgKnife_Frame(void)
{
	usercmd_t cmd;
	int       key;

	if (!vg_ADS_AltHoldActive(&s_vgKnife.hold))
	{
		return;
	}
	/* Attack calls the throw off (pmove). Let go of the button as well, or
	 * the still held key would wind up again right after the stab. */
	trap_GetUserCmd(trap_GetCurrentCmdNumber(), &cmd);
	key = vg_ADS_AltHoldPoll(&s_vgKnife.hold,
	                         CG_VgKnife_InHand() && CG_VgKnife_Allowed() && !(cmd.buttons & BUTTON_ATTACK),
	                         CG_VgKnife_KeyDown(s_vgKnife.hold.k1), CG_VgKnife_KeyDown(s_vgKnife.hold.k2));
	if (key != VG_ADS_KEY_FREE)
	{
		trap_SendConsoleCommand(va("-useitem %d\n", key));
	}
}

void CG_VgKnife_Init(void)
{
	int i;

	Com_Memset(&s_vgKnife, 0, sizeof(s_vgKnife));
	vg_ADS_AltHoldReset(&s_vgKnife.hold);
	s_vgKnife.throwClient = -1;

	/* Stock files only, nothing of ours is shipped for this. */
	for (i = 0; i < 3; i++)
	{
		s_vgKnife.swing[i] = trap_S_RegisterSound(va("sound/weapons/knife/knife_slash%d.wav", i + 1), qfalse);
	}
	s_vgKnife.ring   = trap_S_RegisterSound("sound/weapons/knife/knife_hitwall1.wav", qfalse);
	s_vgKnife.pickup = trap_S_RegisterSound("sound/misc/w_pkup.wav", qfalse);
}

void CG_VgKnife_Shutdown(void)
{
	int key = vg_ADS_AltHoldPoll(&s_vgKnife.hold, 0, 0, 0);

	if (key != VG_ADS_KEY_FREE)
	{
		trap_SendConsoleCommand(va("-useitem %d\n", key));
	}
}

void CG_VgKnife_Event(centity_t *cent, vec3_t position)
{
	switch (cent->currentState.eventParm)
	{
	case VG_TK_EV_THROW:
		trap_S_StartSound(NULL, cent->currentState.number, CHAN_WEAPON, s_vgKnife.swing[rand() % 3]);
		if (cg.snap && cent->currentState.number == cg.snap->ps.clientNum)
		{
			s_vgKnife.throwTime   = cg.time;
			s_vgKnife.throwClient = cent->currentState.number;
			s_vgKnife.wind        = 0.f;
		}
		break;
	case VG_TK_EV_PICKUP:
		trap_S_StartSound(NULL, cent->currentState.number, CHAN_AUTO, s_vgKnife.pickup);
		break;
	case VG_TK_EV_BOUNCE:
		/* Quieter than the first hit, which has the stock effect. */
		trap_S_StartSoundVControl(position, ENTITYNUM_WORLD, CHAN_AUTO, s_vgKnife.ring, 110);
		break;
	default:
		break;
	}
}

/** Charge of the viewed player right now, 0..VG_TK_FULL, -1 = not winding up. */
static int CG_VgKnife_ChargeNow(const playerState_t *ps)
{
	const char *time;

	if (!CG_VgKnife_IsKnife(ps->weapon) || ps->weaponstate != WEAPON_FIRINGALT || ps->stats[STAT_HEALTH] <= 0)
	{
		return -1;
	}
	time = Info_ValueForKey(CG_ConfigString(CS_VG_FUN), "vg_fun_throwknives_chargetime");
	return vg_TK_Charge(ps->weaponDelay, *time ? atoi(time) : VG_TK_CHARGE_DEFAULT);
}

void CG_VgKnife_ViewWeapon(refEntity_t *hand, const playerState_t *ps)
{
	int    charge = CG_VgKnife_ChargeNow(ps);
	int    since  = -1;
	int    dt     = cg.time - s_vgKnife.windTime;
	float  target = 0.f, step;
	float  move[3], turn[3];
	vec3_t local[3], base[3];
	int    i;

	if (!CG_VgKnife_IsKnife(ps->weapon))
	{
		s_vgKnife.wind = 0.f;
		return;
	}
	/* The arm is back after a fixed short time, not at full charge: a slow
	 * creep would not read as winding up. The bar shows the charge. */
	if (charge >= 0)
	{
		target = 1.f;
	}
	dt                  = dt < 0 ? 0 : (dt > 100 ? 100 : dt);
	step                = dt / 180.f;
	s_vgKnife.windTime  = cg.time;
	s_vgKnife.wind      = target > s_vgKnife.wind ? MIN(target, s_vgKnife.wind + step) : MAX(target, s_vgKnife.wind - step);

	if (s_vgKnife.throwClient == ps->clientNum && charge < 0
	    && cg.time >= s_vgKnife.throwTime && cg.time - s_vgKnife.throwTime < VG_TK_THROW_MS)
	{
		since = cg.time - s_vgKnife.throwTime;
	}
	if (since < 0 && s_vgKnife.wind <= 0.f)
	{
		return;
	}

	vg_TK_HandPose(s_vgKnife.wind, since, move, turn);
	for (i = 0; i < 3; i++)
	{
		VectorMA(hand->origin, move[i], cg.refdef_current->viewaxis[i], hand->origin);
	}
	AnglesToAxis(turn, local);
	AxisCopy(hand->axis, base);
	MatrixMultiply(local, base, hand->axis);
}

void CG_VgKnife_Draw2D(void)
{
	static vec4_t back = { 0.f, 0.f, 0.f, .5f };
	static vec4_t fill = { 1.f, 1.f, 1.f, .8f };
	static vec4_t full = { 1.f, .75f, .1f, .95f };
	const float   w    = 46.f, h = 3.f;
	float         x    = Ccg_WideX(SCREEN_WIDTH) * .5f - w * .5f;
	float         y    = SCREEN_HEIGHT * .5f + 22.f;
	int           charge;

	if (!cg.snap || cg.renderingThirdPerson)
	{
		return;
	}
	charge = CG_VgKnife_ChargeNow(&cg.predictedPlayerState);
	if (charge < 0)
	{
		return;
	}
	CG_FillRect(x - 1.f, y - 1.f, w + 2.f, h + 2.f, back);
	CG_FillRect(x, y, w * charge / (float)VG_TK_FULL, h, charge >= VG_TK_FULL ? full : fill);
}

qboolean CG_VgKnife_StatsTail(int *iArg, vg_tk_stats_t *out)
{
	int v[4];

	if (!vg_StatTail_Parse(CG_Argv, *iArg, VG_TK_WS_TAIL, v, 4))
	{
		return qfalse;
	}
	*iArg        += 5;
	out->thrown   = v[0];
	out->hits     = v[1];
	out->kills    = v[2];
	out->farthest = v[3];
	/* Switched off since the command was sent? Then nothing. */
	return CG_VgKnife_ShowCount();
}

void CG_VgKnife_WeaponStatsTail(unsigned int *iArg, void (*txt_dump)(const char *))
{
	vg_tk_stats_t k;
	int           arg  = (int)*iArg;
	qboolean      show = CG_VgKnife_StatsTail(&arg, &k);

	*iArg = (unsigned int)arg;
	if (show)
	{
		/* One sentence, translated as a whole, like the dog tag line. */
		txt_dump(va(__("^3Knives thrown: ^7%3d   ^3Hits: ^7%3d   ^3Kills: ^7%3d   ^3Farthest: ^7%d m\n"),
		            k.thrown, k.hits, k.kills, vg_TK_Metres(k.farthest)));   /* __() = CG_TranslateString, extractor form */
	}
}

/* Poison syringes: only their numbers, here because the two tails work
 * alike. The screen effect is in cg_vg_poison.c. */
qboolean CG_VgPoison_StatsTail(int *iArg, vg_po_stats_t *out)
{
	int v[3];

	if (!vg_StatTail_Parse(CG_Argv, *iArg, VG_PO_WS_TAIL, v, 3))
	{
		return qfalse;
	}
	*iArg        += 4;
	out->injected = v[0];
	out->damage   = v[1];
	out->kills    = v[2];
	return qtrue;
}

void CG_VgPoison_WeaponStatsTail(unsigned int *iArg, void (*txt_dump)(const char *))
{
	vg_po_stats_t p;
	int           arg = (int)*iArg;

	if (CG_VgPoison_StatsTail(&arg, &p))
	{
		txt_dump(va(__("^3Enemies poisoned: ^7%3d   ^3Kills: ^7%3d   ^3Damage: ^7%d\n"), p.injected, p.kills, p.damage));   /* __() = CG_TranslateString, extractor form */
	}
	*iArg = (unsigned int)arg;
}
