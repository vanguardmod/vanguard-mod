/* vg_profileform.h - row macros of the two CREATE PROFILE popups
 * (profile_create.menu from the PROFILE page, profile_create_initial.menu
 * on the very first start), menu redesign stage 2, owner-approved mockup
 * "profile-create.png" (2026-12-07).
 *
 * Why a file of its own: both popups have the same rows (alias,
 * language, quality, resolution, display mode, sensitivity, invert,
 * handedness) and must look the same; the row kinds vg_hubpage.h does
 * not have (a drop-down COMBO and a SLIDER in the row look) live here,
 * once. Include it after vg_hubpage.h (it uses its colours and
 * VGHP_ROWLABEL). Everything else comes from vg_hubpage.h. */

#ifndef VG_PROFILEFORM_H
#define VG_PROFILEFORM_H

/* Drop-down choice in the row look: the value box of VGHP_ROW_MULTI, but
 * the item is upstream's COMBO (a click opens the list - the resolution
 * list has 20 entries, cycling through them like a MULTI would be
 * tedious). ACTION runs when an entry is accepted (use "clearFocus" for
 * none), as in upstream's COMBO macro. Empty text "" and textalignx -3
 * for the same reason as VGHP_ROW_MULTI (vg_hubpage.h): the painter puts
 * the value 8 units after the text and needs a text to place it at all.
 * The drop-down arrow is the combo's own selector. */
#define VGPF_ROW_COMBO(X, Y, WD, HT, BOXW, LABEL, CVAR, LIST, ACTION)		\
	VGHP_ROWLABEL(X, Y, WD, HT, LABEL)											\
	itemDef {																\
		name		"cobox" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y-1) $evalfloat(BOXW) $evalfloat(HT+2)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	COL_FIELD												\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_BORDER												\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"co" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y-1) $evalfloat(BOXW) $evalfloat(HT+2)	\
		type		ITEM_TYPE_COMBO											\
		text		""														\
		textfont	UI_FONT_COURBD_21										\
		textscale	.17														\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	-3														\
		textaligny	$evalfloat(HT-1)										\
		forecolor	COL_TEXT												\
		cvar		CVAR													\
		LIST																\
		visible		1														\
		mouseEnter { setitemcolor "cobox" ## LABEL bordercolor COL_RED }	\
		mouseExit { setitemcolor "cobox" ## LABEL bordercolor COL_BORDER }	\
		accept {															\
			play "sound/menu/filter.wav" ;									\
			ACTION															\
		}																	\
	}

/* Slider in the row look: upstream's SLIDER item (stock bar and knob)
 * where the value box would be, the value as a number at the row's
 * right end (upstream showed it with CVARFLOATLABEL too). CVARFLOAT is
 * "cvar default min max" like upstream's SLIDER. */
#define VGPF_ROW_SLIDER(X, Y, WD, HT, BOXW, LABEL, CVARNAME, CVARFLOAT)		\
	VGHP_ROWLABEL(X, Y, WD, HT, LABEL)											\
	itemDef {																\
		name		"sl" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y) $evalfloat(BOXW-30) $evalfloat(HT)	\
		type		ITEM_TYPE_SLIDER										\
		textfont	UI_FONT_COURBD_21										\
		textscale	.17														\
		forecolor	COL_TEXT												\
		cvarFloat	CVARFLOAT												\
		visible		1														\
	}																		\
	itemDef {																\
		name		"slval" ## LABEL										\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-30) $evalfloat(Y) 30 $evalfloat(HT)		\
		type		ITEM_TYPE_TEXT											\
		textfont	UI_FONT_COURBD_21										\
		textscale	.17														\
		textalign	ITEM_ALIGN_RIGHT										\
		textalignx	30														\
		textaligny	$evalfloat(HT-2)										\
		forecolor	COL_TEXT												\
		cvar		CVARNAME												\
		visible		1														\
		decoration															\
		textasfloat															\
	}

#endif /* VG_PROFILEFORM_H */
