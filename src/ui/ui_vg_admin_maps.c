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
 * ui_vg_admin_maps.c - the MAPS page of the admin menu (vg_maps, !maps;
 * etmain/ui/vg_adminmaps.menu). Design: docs/ADMIN.md.
 *
 * As on the other pages nothing is decided here: every button sends one
 * normal admin command that the server checks and logs. Switching maps on
 * and off only marks them in the list; SAVE sends all marks in one
 * "!maps set" (more than one line only for very many maps), because the
 * server allows five admin commands in ten seconds.
 */

#include "ui_local.h"
#include "ui_vg_admin.h"
#include "../game/bg_vg_maps.h"

/* Characters of names in one "!maps set": a command has at most 511. */
#define UI_VGM_LINE  430
#define UI_VGM_LINES 4        /* commands of one SAVE (rate limit 5)      */

typedef struct
{
	vg_map_t m;
	int      on, pin;         /* as marked, not sent yet                  */
} uiVgMap_t;

static struct
{
	uiVgMap_t r[VG_MAPS_MAX];
	int       num, expect;
	int       on, rotation, rate;
	int       today;               /* of the server                       */
	char      next[VG_MAPS_NAME];
	int       show[VG_MAPS_MAX];   /* rows that match the search          */
	int       numShow;
	char      find[32];
	char      sel[VG_MAPS_NAME];   /* by name: a new list may move it     */

	/* Marks that have not been sent, kept over a new list. */
	struct
	{
		char name[VG_MAPS_NAME];
		int  on, pin;
	} keep[VG_MAPS_MAX];
	int numKeep;
} uiVgMaps;

static uiVgMap_t *UI_VgMaps_Selected(void)
{
	int i;

	for (i = 0; i < uiVgMaps.num; i++)
	{
		if (!Q_stricmp(uiVgMaps.r[i].m.name, uiVgMaps.sel))
		{
			return &uiVgMaps.r[i];
		}
	}
	return NULL;
}

static qboolean UI_VgMaps_Marked(const uiVgMap_t *r)
{
	return r->on != r->m.on || r->pin != r->m.pin ? qtrue : qfalse;
}

/* "Dec 01" for a day of every year, else the whole date. */
static const char *UI_VgMaps_Day(int date)
{
	static char buf[4][24];
	static int  n;
	const char  *month;

	n = (n + 1) & 3;
	if (date >= 10000 || date < 100)
	{
		vg_Maps_FormatDate(date, buf[n], sizeof(buf[n]));
		return buf[n];
	}
	switch (date / 100)
	{
	case 1:  month = __("Jan"); break;
	case 2:  month = __("Feb"); break;
	case 3:  month = __("Mar"); break;
	case 4:  month = __("Apr"); break;
	case 5:  month = __("May"); break;
	case 6:  month = __("Jun"); break;
	case 7:  month = __("Jul"); break;
	case 8:  month = __("Aug"); break;
	case 9:  month = __("Sep"); break;
	case 10: month = __("Oct"); break;
	case 11: month = __("Nov"); break;
	default: month = __("Dec"); break;
	}
	Com_sprintf(buf[n], sizeof(buf[n]), "%s %02d", month, date % 100);
	return buf[n];
}

/* ------------------------------------------------------------------ */
/* Texts around the list                                               */
/* ------------------------------------------------------------------ */

static void UI_VgMaps_Status(void)
{
	int i, on = 0, marked = 0;

	for (i = 0; i < uiVgMaps.num; i++)
	{
		on     += uiVgMaps.r[i].on;
		marked += UI_VgMaps_Marked(&uiVgMaps.r[i]);
	}
	if (!uiVgMaps.on)
	{
		trap_Cvar_Set("ui_vg_admmap_st", __("The map list is off on this server: switch it on at the right."));
	}
	else if (marked)
	{
		trap_Cvar_Set("ui_vg_admmap_st", va(__("%d maps, %d on - ^3%d not saved yet"), uiVgMaps.num, on, marked));
	}
	else
	{
		trap_Cvar_Set("ui_vg_admmap_st", va(__("%d maps, %d on, next: %s"), uiVgMaps.num, on, uiVgMaps.next));
	}
	trap_Cvar_Set("ui_vg_admmap_on", uiVgMaps.on ? __("^2ON") : __("^1OFF"));
	trap_Cvar_Set("ui_vg_admmap_rot", uiVgMaps.rotation ? __("^2ON") : __("^1OFF"));
	trap_Cvar_Set("ui_vg_admmap_rate", uiVgMaps.rate ? __("^2ON") : __("^1OFF"));
}

static void UI_VgMaps_Details(qboolean fields)
{
	const uiVgMap_t *r = UI_VgMaps_Selected();
	char            date[16];

	if (!r)
	{
		trap_Cvar_Set("ui_vg_admmap_name", __("Select a map on the left"));
		trap_Cvar_Set("ui_vg_admmap_d1", "");
		trap_Cvar_Set("ui_vg_admmap_d2", "");
		trap_Cvar_Set("ui_vg_admmap_d3", "");
		trap_Cvar_Set("ui_vg_admmap_d4", "");
		return;
	}
	trap_Cvar_Set("ui_vg_admmap_name", va("^7%s", r->m.name));
	if (vg_Maps_Percent(&r->m) < 0)
	{
		trap_Cvar_Set("ui_vg_admmap_d1", __("Good: nobody has rated it yet"));
	}
	else
	{
		trap_Cvar_Set("ui_vg_admmap_d1", va(__("Good: ^3%d%%^* (%d of %d ratings)"), vg_Maps_Percent(&r->m), r->m.good, r->m.good + r->m.bad));
	}
	trap_Cvar_Set("ui_vg_admmap_d2", va(__("Played: %d times"), r->m.played));
	vg_Maps_FormatDate(r->m.last, date, sizeof(date));
	trap_Cvar_Set("ui_vg_admmap_d3", va(__("Last played: %s"), date[0] ? date : __("never")));
	trap_Cvar_Set("ui_vg_admmap_d4", va(__("Average players: %d"), r->m.players));
	if (fields)
	{
		vg_Maps_FormatDate(r->m.from, date, sizeof(date));
		trap_Cvar_Set("ui_vg_admmap_from", date);
		vg_Maps_FormatDate(r->m.until, date, sizeof(date));
		trap_Cvar_Set("ui_vg_admmap_until", date);
	}
}

/* ------------------------------------------------------------------ */
/* Data from cgame                                                     */
/* ------------------------------------------------------------------ */

/* vgadm_ui_maph <on> <rotation> <rate> <count> <today> <next> */
void UI_VgMaps_Header_f(void)
{
	int i;

	uiVgMaps.numKeep = 0;
	for (i = 0; i < uiVgMaps.num; i++)
	{
		if (UI_VgMaps_Marked(&uiVgMaps.r[i]))
		{
			Q_strncpyz(uiVgMaps.keep[uiVgMaps.numKeep].name, uiVgMaps.r[i].m.name, sizeof(uiVgMaps.keep[0].name));
			uiVgMaps.keep[uiVgMaps.numKeep].on  = uiVgMaps.r[i].on;
			uiVgMaps.keep[uiVgMaps.numKeep].pin = uiVgMaps.r[i].pin;
			uiVgMaps.numKeep++;
		}
	}
	uiVgMaps.on       = Q_atoi(UI_Argv(1)) ? 1 : 0;
	uiVgMaps.rotation = Q_atoi(UI_Argv(2)) ? 1 : 0;
	uiVgMaps.rate     = Q_atoi(UI_Argv(3)) ? 1 : 0;
	uiVgMaps.expect   = Com_Clamp(0, VG_MAPS_MAX, Q_atoi(UI_Argv(4)));
	uiVgMaps.today    = Q_atoi(UI_Argv(5));
	Q_strncpyz(uiVgMaps.next, vg_Maps_ValidName(UI_Argv(6)) ? UI_Argv(6) : "?", sizeof(uiVgMaps.next));
	uiVgMaps.num = 0;
	UI_VgMaps_Status();
	UI_VgMaps_Details(qfalse);
}

/* vgadm_ui_mapr <number of the first row> <row> ... */
void UI_VgMaps_Rows_f(void)
{
	int i, k, argc = trap_Argc();

	/* Lines come in order; anything else is a stale or a typed one. */
	if (Q_atoi(UI_Argv(1)) != uiVgMaps.num)
	{
		return;
	}
	for (i = 2; i < argc && uiVgMaps.num < uiVgMaps.expect; i++)
	{
		uiVgMap_t *r = &uiVgMaps.r[uiVgMaps.num];

		if (!vg_Maps_ParseRow(UI_Argv(i), &r->m))
		{
			return;
		}
		r->on  = r->m.on;
		r->pin = r->m.pin;
		for (k = 0; k < uiVgMaps.numKeep; k++)
		{
			if (!Q_stricmp(uiVgMaps.keep[k].name, r->m.name))
			{
				r->on  = uiVgMaps.keep[k].on;
				r->pin = uiVgMaps.keep[k].pin;
				break;
			}
		}
		uiVgMaps.num++;
	}
	if (uiVgMaps.num == uiVgMaps.expect)
	{
		if (!UI_VgMaps_Selected() && uiVgMaps.num)
		{
			Q_strncpyz(uiVgMaps.sel, uiVgMaps.r[0].m.name, sizeof(uiVgMaps.sel));
		}
		UI_VgMaps_Status();
		UI_VgMaps_Details(qtrue);
	}
}

/* ------------------------------------------------------------------ */
/* The list                                                            */
/* ------------------------------------------------------------------ */

int UI_VgMaps_FeederCount(void)
{
	char find[32];
	int  i;

	trap_Cvar_VariableStringBuffer("ui_vg_admmap_find", find, sizeof(find));
	if (Q_stricmp(find, uiVgMaps.find))
	{
		/* Another search: back to its first row. */
		menuDef_t *menu = Menus_FindByName("vg_adminmaps");

		Q_strncpyz(uiVgMaps.find, find, sizeof(uiVgMaps.find));
		if (menu)
		{
			itemDef_t *item = Menu_FindItemByName(menu, "vgMapList");

			if (item && item->typeData)
			{
				((listBoxDef_t *)item->typeData)->startPos = 0;
			}
		}
	}
	uiVgMaps.numShow = 0;
	for (i = 0; i < uiVgMaps.num; i++)
	{
		if (!find[0] || Q_stristr(uiVgMaps.r[i].m.name, find))
		{
			uiVgMaps.show[uiVgMaps.numShow++] = i;
		}
	}
	return uiVgMaps.numShow;
}

const char *UI_VgMaps_FeederItemText(int index, int column)
{
	const uiVgMap_t *r;
	const char      *dim;
	char            date[16];

	if (index < 0 || index >= uiVgMaps.numShow)
	{
		return "";
	}
	r   = &uiVgMaps.r[uiVgMaps.show[index]];
	dim = r->on ? "" : "^9";
	switch (column)
	{
	case 0:
		/* yellow = marked, not saved yet */
		return va("%s[%s]", r->on != r->m.on ? "^3" : (r->on ? "^2" : "^9"), r->on ? "x" : " ");
	case 1:
		return va("%s%s", dim, r->m.name);
	case 2:
		return va("%s%d", dim, r->m.played);
	case 3:
		vg_Maps_FormatDate(r->m.last, date, sizeof(date));
		return va("%s%s", dim, date[0] ? date : "-");
	case 4:
		return va("%s%d", dim, r->m.players);
	case 5:
		return vg_Maps_Percent(&r->m) < 0 ? va("%s-", dim) : va("^3%d%%", vg_Maps_Percent(&r->m));
	case 6:
		if (!r->on)
		{
			return va("^9%s", __("off"));
		}
		if (!r->m.from)
		{
			return __("always");
		}
		/* A window that is only once is too long here: see the right side. */
		dim = vg_Maps_InWindow(r->m.from, r->m.until, uiVgMaps.today) ? "" : "^9";      /* grey: not now */
		return r->m.from >= 10000 ? va("%s%s ...", dim, UI_VgMaps_Day(r->m.from))
		       : va("%s%s-%s", dim, UI_VgMaps_Day(r->m.from), UI_VgMaps_Day(r->m.until));
	case 7:
		return va("%s[%s]", r->pin != r->m.pin ? "^3" : (r->pin ? "^2" : "^9"), r->pin ? "x" : " ");
	default:
		return "";
	}
}

void UI_VgMaps_FeederSelection(int index)
{
	if (index >= 0 && index < uiVgMaps.numShow && Q_stricmp(uiVgMaps.sel, uiVgMaps.r[uiVgMaps.show[index]].m.name))
	{
		Q_strncpyz(uiVgMaps.sel, uiVgMaps.r[uiVgMaps.show[index]].m.name, sizeof(uiVgMaps.sel));
		UI_VgMaps_Details(qtrue);
	}
}

/* ------------------------------------------------------------------ */
/* Buttons                                                             */
/* ------------------------------------------------------------------ */

static void UI_VgMaps_Save(void)
{
	static const char *const words[4] = { "enable", "disable", "pin", "unpin" };
	char                     part[4][UI_VGM_LINE + VG_MAPS_NAME];
	int                      i, k, sent = 0, len = 0;

	Com_Memset(part, 0, sizeof(part));
	for (i = 0; i <= uiVgMaps.num; i++)
	{
		uiVgMap_t *r = i < uiVgMaps.num ? &uiVgMaps.r[i] : NULL;

		if (len && (!r || len > UI_VGM_LINE - 2 * VG_MAPS_NAME))
		{
			char line[512];

			Q_strncpyz(line, "!maps set", sizeof(line));
			for (k = 0; k < 4; k++)
			{
				if (part[k][0])
				{
					Q_strcat(line, sizeof(line), va(" %s=%s", words[k], part[k]));
				}
			}
			UI_VgAdmin_SendLine(line);
			Com_Memset(part, 0, sizeof(part));
			len = 0;
			if (++sent == UI_VGM_LINES)
			{
				break;
			}
		}
		if (!r || !UI_VgMaps_Marked(r))
		{
			continue;
		}
		for (k = 0; k < 4; k++)
		{
			if ((k == 0 && r->on > r->m.on) || (k == 1 && r->on < r->m.on) || (k == 2 && r->pin > r->m.pin) || (k == 3 && r->pin < r->m.pin))
			{
				Q_strcat(part[k], sizeof(part[k]), va("%s%s", part[k][0] ? "," : "", r->m.name));
				len += (int)strlen(r->m.name) + 1;
			}
		}
		/* Sent: no mark any more, the server's answer brings the truth. */
		r->m.on  = r->on;
		r->m.pin = r->pin;
	}
	if (!sent)
	{
		UI_VgAdmin_NoteText(__("Nothing to save: switch a map on or off first."));
	}
	else if (i < uiVgMaps.num)
	{
		UI_VgAdmin_NoteText(__("That were many maps: wait ten seconds and press SAVE again for the rest."));
	}
	UI_VgMaps_Status();
}

qboolean UI_VgMaps_Script(const char *action)
{
	uiVgMap_t *r;

	if (Q_stricmpn(action, "map", 3) || !action[3])
	{
		return qfalse;          /* "map" alone = CHANGE MAP of the admin menu */
	}
	if (!Q_stricmp(action, "mapsopen"))
	{
		UI_VgMaps_Open();
		return qtrue;
	}
	if (!Q_stricmp(action, "mapsave"))
	{
		UI_VgMaps_Save();
		return qtrue;
	}
	if (!Q_stricmp(action, "maplist"))
	{
		UI_VgAdmin_SendLine(uiVgMaps.on ? "!maps off" : "!maps on");
		return qtrue;
	}
	if (!Q_stricmp(action, "maporder"))
	{
		UI_VgAdmin_SendLine(uiVgMaps.rotation ? "!maps rotation off" : "!maps rotation on");
		return qtrue;
	}
	if (!Q_stricmp(action, "maprate"))
	{
		UI_VgAdmin_SendLine(uiVgMaps.rate ? "!maps rate off" : "!maps rate on");
		return qtrue;
	}
	if (!Q_stricmp(action, "mapwrite"))
	{
		UI_VgAdmin_SendLine("!maps write");
		return qtrue;
	}
	if (Q_stricmp(action, "maptoggle") && Q_stricmp(action, "mappin") && Q_stricmp(action, "mapdate") && Q_stricmp(action, "mapalways"))
	{
		return qfalse;
	}
	/* The rest is about the selected map. */
	if (!(r = UI_VgMaps_Selected()))
	{
		UI_VgAdmin_NoteText(__("Select a map first."));
		return qtrue;
	}
	if (!Q_stricmp(action, "maptoggle"))
	{
		r->on = !r->on;
	}
	else if (!Q_stricmp(action, "mappin"))
	{
		r->pin = !r->pin;
	}
	else if (!Q_stricmp(action, "mapalways"))
	{
		UI_VgAdmin_SendLine(va("!maps date %s always", r->m.name));
	}
	else
	{
		char a[32], b[32], d1[16], d2[16];
		int  from, until;

		trap_Cvar_VariableStringBuffer("ui_vg_admmap_from", a, sizeof(a));
		trap_Cvar_VariableStringBuffer("ui_vg_admmap_until", b, sizeof(b));
		from  = vg_Maps_ParseDate(a);
		until = vg_Maps_ParseDate(b);
		if (!from || !until || !vg_Maps_ValidWindow(from, until))
		{
			UI_VgAdmin_NoteText(__("Type both days like 12-01, 01.12. or Dec 01 (every year), or with the year (once)."));
			return qtrue;
		}
		vg_Maps_FormatDate(from, d1, sizeof(d1));
		vg_Maps_FormatDate(until, d2, sizeof(d2));
		UI_VgAdmin_SendLine(va("!maps date %s %s %s", r->m.name, d1, d2));
	}
	UI_VgMaps_Status();
	return qtrue;
}

void UI_VgMaps_Open(void)
{
	/* A fresh list every time; marks from before are dropped, a page that
	 * was left without SAVE has not changed anything. */
	uiVgMaps.num = 0;
	trap_Cvar_Set("ui_vg_admmap_find", "");
	trap_Cvar_Set("ui_vg_admmap_st", __("Asking the server for its maps ..."));
	UI_VgMaps_Details(qfalse);
	UI_VgAdmin_SendLine("vgadm_maps");
	UI_VgAdmin_OpenByName("vg_adminmaps");
}
