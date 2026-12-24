from common import *

GRID = '''
// button grid: 4 columns, 18 high, 22 apart, under the tabs
#define GRID_W			((VG_CW-13.5)*.25)
#define GRID_X(C)		(VG_CX+(C)*(GRID_W+4.5))
#define GRID_Y(R)		(124+(R)*22)
'''

def gx(slot): return 'GRID_X(%d)' % (slot % 4)
def gy(slot): return 'GRID_Y(%d)' % (slot // 4)

# slot, ghost text, [(item name, text, command suffix, flags)]
MISC = [
    (0, '_("START MATCH")', [('vgb_v0', '_("START MATCH")', 'startmatch', 'VG_NOEXTRA')]),
    (1, '_("SHUFFLE")', [('vgb_v1', '_("SHUFFLE")', 'shuffleteams', 'voteFlag CV_SVF_SHUFFLETEAMS')]),
    (2, '_("RESET MATCH")', [('vgb_v2', '_("RESET MATCH")', 'matchreset', 'voteFlag CV_SVF_MATCHRESET')]),
    (3, '_("NO RESTART SHUFFLE")', [('vgb_v3', '_("NO RESTART SHUFFLE")', 'shuffleteams_norestart', 'voteFlag CV_SVF_SHUFFLETEAMS_NORESTART')]),
    (4, '_("RESTART MAP")', [('bttn_restmap', '_("RESTART MAP")', 'maprestart', 'voteFlag CV_SVF_MAPRESTART'),
                             ('bttn_restcampaign', '_("RESTART CAMPAIGN")', 'restartcampaign', 'voteFlag CV_SVF_RESTARTCAMPAIGN')]),
    (5, '_("SWAP TEAMS")', [('vgb_v5', '_("SWAP TEAMS")', 'swapteams', 'voteFlag CV_SVF_SWAPTEAMS')]),
    (6, '_("NEXT MAP")', [('bttn_nextmap', '_("NEXT MAP")', 'nextmap', 'settingEnabled CV_SVS_NEXTMAP voteFlag CV_SVF_NEXTMAP'),
                          ('bttn_nextcampaign', '_("NEXT CAMPAIGN")', 'nextmap', 'settingEnabled CV_SVS_NEXTMAP voteFlag CV_SVF_NEXTMAP')]),
    (7, '_("MUTE SPECS")', [('vgb_v7', '_("MUTE SPECS")', 'mutespecs 1', 'settingDisabled CV_SVS_MUTESPECS voteFlag CV_SVF_MUTESPECS'),
                            ('vgb_v7', '_("UNMUTE SPECS")', 'mutespecs 0', 'settingEnabled CV_SVS_MUTESPECS voteFlag CV_SVF_MUTESPECS')]),
    (8, '_("ANTI-LAG ON")', [('vgb_v8', '_("ANTI-LAG ON")', 'antilag 1', 'settingDisabled CV_SVS_ANTILAG voteFlag CV_SVF_ANTILAG'),
                             ('vgb_v8', '_("ANTI-LAG OFF")', 'antilag 0', 'settingEnabled CV_SVS_ANTILAG voteFlag CV_SVF_ANTILAG')]),
    (9, '_("FRIENDLY FIRE ON")', [('vgb_v9', '_("FRIENDLY FIRE ON")', 'friendlyfire 1', 'settingDisabled CV_SVS_FRIENDLYFIRE voteFlag CV_SVF_FRIENDLYFIRE'),
                                  ('vgb_v9', '_("FRIENDLY FIRE OFF")', 'friendlyfire 0', 'settingEnabled CV_SVS_FRIENDLYFIRE voteFlag CV_SVF_FRIENDLYFIRE')]),
    (10, '_("SURRENDER")', [('vgb_v10', '_("SURRENDER")', 'surrender', 'voteFlag CV_SVF_SURRENDER')]),
    (11, '_("BALANCED TEAMS ON")', [('vgb_v11', '_("BALANCED TEAMS ON")', 'balancedteams 1', 'settingDisabled CV_SVS_BALANCEDTEAMS voteFlag CV_SVF_BALANCEDTEAMS'),
                                    ('vgb_v11', '_("BALANCED TEAMS OFF")', 'balancedteams 0', 'settingEnabled CV_SVS_BALANCEDTEAMS voteFlag CV_SVF_BALANCEDTEAMS')]),
    (12, '_("COINTOSS")', [('vgb_v12', '_("COINTOSS")', 'cointoss', 'voteFlag CV_SVF_COINTOSS')]),
]
REFX = [
    (13, None, [('vgb_v13', '_("PAUSE")', 'pause', 'settingDisabled CV_SVS_PAUSE cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }'),
                ('vgb_v13', '_("UNPAUSE")', 'unpause', 'settingEnabled CV_SVS_PAUSE cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }')]),
    (14, None, [('vgb_v14', '_("LOCK TEAMS")', 'lock', 'settingDisabled CV_SVS_LOCKTEAMS cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }'),
                ('vgb_v14', '_("UNLOCK TEAMS")', 'unlock', 'settingEnabled CV_SVS_LOCKTEAMS cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }')]),
    (15, None, [('vgb_v15', '_("LOCK SPECS")', 'speclock', 'settingDisabled CV_SVS_LOCKSPECS cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }'),
                ('vgb_v15', '_("UNLOCK SPECS")', 'specunlock', 'settingEnabled CV_SVS_LOCKSPECS cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }')]),
]

ONOPEN_MISC = '''	onOpen {
		// stage 3: fill warm-up damage / time limit from the server here
		// too - the page can be opened without the landing page (tabs of
		// other vote pages, vg_menupage, binds), and the time limit field
		// then stayed empty
		uiScript voteInitToggles ;
		// as the old window: campaign servers (g_gametype 4) get RESTART /
		// NEXT CAMPAIGN instead of RESTART / NEXT MAP; the game type list
		// starts at the running type (campaign is not in the list -> objective)
		conditionalScript g_gametype 3	// 3: cvartest
			( "hide bttn_nextmap ; show bttn_nextcampaign" )
			( "show bttn_nextmap ; hide bttn_nextcampaign" ) "4" ;

		conditionalScript g_gametype 3
			( "hide bttn_restmap ; show bttn_restcampaign" )
			( "show bttn_restmap ; hide bttn_restcampaign" ) "4" ;

		copyCvar g_gametype ui_voteGameType ;

		conditionalScript ui_voteGameType 3	// 3: cvartest
			( "setcvar ui_voteGameType 2" )
			( "clearFocus" ) "4" ;
	}
'''

# match settings panel (left column) and help panel (right column)
SET_Y = 216
ROW0 = SET_Y + 22
STEP = 19

# game modes of the vote page, in this order: (mode name for "callvote
# mode", button text, tooltip). "none" = the normal objective game.
MODES = [
    ('none', '_("NORMAL GAME")', '_("Vote to end the game mode and play the normal game")'),
    ('hns', '_("HIDE \'N SEEK")', '_("Vote for the Hide \'n Seek game mode")'),
    # Gun Game (g_vg_mode_gungame.c): weapon ladder, first kill on the last
    # step wins; same vote flag, the server refuses it on cup servers
    ('gungame', '_("GUN GAME")', '_("Vote for the Gun Game mode: every kill gives the next weapon of the ladder")'),
    # Zombie (g_vg_mode_zombie.c): infection rounds, patient zero turns the
    # humans into zombies; the fourth cell of the first grid row
    ('zombie', '_("ZOMBIE")', '_("Vote for the Zombie mode: patient zero infects the humans, the dead rise as zombies")'),
    # Trickjump (g_vg_mode_trickjump.c): no damage, timed runs over the
    # map's course, /save and /load; the first cell of the second grid row
    ('trickjump', '_("TRICKJUMP")', '_("Vote for the Trickjump mode: no damage, timed runs over the course, /save and /load")'),
    # Last Man Standing (g_vg_mode_lms.c) and 1v1 Duel (g_vg_mode_duel.c):
    # the second grid row (two rows hold 8 modes)
    ('lms', '_("LAST MAN STANDING")', '_("Vote for Last Man Standing: no respawn, the last one standing wins the round")'),
    ('duel', '_("1V1 DUEL")', '_("Vote for the 1v1 Duel mode: two players fight, the others queue with /duel")'),
    # One in the Chamber (g_vg_mode_oitc.c, v0.22.0): the last cell of the
    # second grid row - the two rows are full now (8 cells)
    ('oitc', '_("ONE IN THE CHAMBER")', '_("Vote for One in the Chamber: knife and one bullet, a pistol hit kills, a kill gives the bullet back")'),
    # Third grid row (v0.25.0-dev, Freeze Tag build): the two rows above
    # were full, so the next modes start row 2 (y = MODE_Y+20+2*22). The
    # layout needs no other change: the loop below places cell i at
    # column i % 4, row i // 4, and row 2 (411..429) still ends above
    # the footer line (VG_FOOTER, y 450).
    # Juggernaut (g_vg_mode_juggernaut.c, dev-first since v0.25.0-dev1)
    # had no button so far ("/callvote mode juggernaut" only); it gets
    # the first cell of the new row. "JUGGERNAUT" is already a msgid
    # (the mode's HUD banner), so the label needs no new translation.
    ('juggernaut', '_("JUGGERNAUT")', '_("Vote for Juggernaut: one strong player wears the crown, whoever kills him takes it")'),
    # Freeze Tag (g_vg_mode_freezetag.c): team rounds, a killed player is
    # frozen and his team mates thaw him by standing next to him; the
    # team that freezes every enemy wins the round. Second cell of row 2.
    ('freezetag', '_("FREEZE TAG")', '_("Vote for Freeze Tag: killed players freeze, team mates thaw them, freeze the whole enemy team to win the round")'),
    # Blueprint (g_vg_mode_blueprint.c, v0.25.0-dev, Blueprint build):
    # two teams race to build a structure from salvage that only the
    # contested Foundry makes; the first power-on that survives its
    # countdown wins. Third cell of row 2 (column 2): the cell index 10
    # gives column 10 % 4 = 2, row 10 // 4 = 2, so no layout change.
    # One cell of row 2 stays free after it. The server refuses the
    # vote on a map without a Blueprint layout (the mode's voteCheck
    # hook, "admins place them with /vg_bp_place"); the button cannot
    # know that in advance, so it stays live like every other mode
    # button and the refusal arrives as the usual vote answer.
    ('blueprint', '_("BLUEPRINT")', '_("Vote for Blueprint: hold the Foundry, haul salvage, build your structure and power it on first")'),
    # Team Deathmatch (g_vg_mode_tdm.c): the last free cell of row 2.
    ('tdm', '_("TEAM DEATHMATCH")', '_("Vote for Team Deathmatch: every enemy killed is a point, the better team wins the map")'),
    # Deathmatch (g_vg_mode_dm.c) opens row 3. Four rows fit above the
    # footer line (450) only 20 apart instead of 22: 367 + 3*20 + 18 = 445.
    ('dm', '_("DEATHMATCH")', '_("Vote for Deathmatch: everybody against everybody, who reaches the target first wins the map")'),
]
MODE_Y = 347

def formrow(name, typ, y, label, body, tooltip, flag):
    # a form row that leaves room for its OK button at the right end
    return '''	itemDef {
		name		"%s"
		group		"grpIngameVote"	// tooltip without the cvar name, as before
		rect		$evalfloat(VG_ROWX(0)) $evalfloat(%s+2) $evalfloat(VG_ROW_IN_W-40) $evalfloat(VG_ROW_H-4)
		type		%s
		text		""
		textfont	UI_FONT_ARIBLK_16
		textscale	.165
		textalignx	0
		textaligny	10
		vgValueX	$evalfloat(VG_VALUE_X-46)
		forecolor	VG_COL_LABEL
		%s
		voteFlag	%s
		tooltip		%s
		visible		1
		mouseEnter { setitemcolor "%s" forecolor VG_COL_WHITE }
		mouseExit { setitemcolor "%s" forecolor VG_COL_LABEL }
		action { play "sound/menu/filter.wav" }
	}
''' % (name, y, typ, body, flag, tooltip, name, name)

def misc_page(menu, ref):
    cmd = 'cmd ref ' if ref else 'cmd callvote '
    o = HEAD + '''
/* VANGUARD: %s - %s, redesigned (mockup esc-vote-misc, in-game menu
 * redesign stage 1). One page of the vote section: shell, VOTE / REFEREE /
 * RCON title, tabs, then every button of the old window in a 4-column
 * grid with the same command, vote flag and server setting as before.
 * ETL does not paint a button whose vote is switched off on the server
 * (voteFlag) - each slot has a dim twin underneath (ghost), so a
 * switched-off vote looks greyed instead of leaving a hole. Twins that
 * swap with the server setting (ANTI-LAG ON / OFF, ...) share one slot.
 * MATCH SETTINGS keeps its own OK per row: each row is a separate vote
 * (uiScript %sWarmupDamage / %sTimelimit / %sGame). The mockup's POLL
 * field is not here: ETL has no poll vote script (it is commented out in
 * the old window as well). Generated layout notes: docs/INGAME_MENU.md. */
''' % (menu, 'the referee / rcon variant of the MISC vote page' if ref else 'the MISC vote page',
       'ref' if ref else 'vote', 'ref' if ref else 'vote', 'ref' if ref else 'vote')
    o += GRID
    o += '''
menuDef {
	name		"%s"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY

%s
	onEsc {
		close %s ;
		open ingame_vote
	}

	VG_SHELL_INGAME(%s, _("IN GAME ^1//^9 VOTE ^1//^9 MISC"), VG_MARK_BIG(VG_IG_VOTE_Y))
	VG_VOTE_HEAD(_("VOTE ^1//^9 MISC"))
	VG_VOTE_TABS(%s)
	VG_TABON(VG_VOTE_TAB_MISC_X, VG_VOTE_TAB_WM, _("MISC"))

// Vote buttons //
''' % (menu, ONOPEN_MISC, menu, menu, menu)
    for slot, gtext, variants in MISC + (REFX if ref else []):
        if gtext:
            o += ghost(gx(slot), gy(slot), 'GRID_W', 18, gtext.replace('_("', '_("'), '.17')
        for name, text, suf, flags in variants:
            o += button(name, gx(slot), gy(slot), 'GRID_W', 18, text,
                        'exec "%s%s" ; uiScript closeingame' % (cmd, suf), flags)
    # match settings
    pre = 'ref' if ref else 'vote'
    o += '''
// Match settings: config, team size, warm-up damage, time limit, game type //
	VG_PANEL(VG_COL_X(0), %d, VG_COL_W, %d)
	VG_SECTION(VG_ROWX(0), %d, VG_ROW_IN_W, _("MATCH SETTINGS"))
''' % (SET_Y, 22 + 5 * STEP + 6, SET_Y + 2)
    vw = '(VG_ROW_IN_W-VG_VALUE_X+46)'
    vx = '(VG_ROWX(0)+VG_VALUE_X-46)'
    y = ROW0
    o += '\tVG_TEXT(VG_ROWX(0), %d+3, VG_VALUE_X, 12, _("Config:"), UI_FONT_ARIBLK_16, .165, ITEM_ALIGN_LEFT, 0, VG_COL_LABEL)\n' % y
    o += ghost(vx, y + 1, vw, 15, '_("PUBLIC")', '.15')
    o += button('vgb_cfgpub', vx, y + 1, vw, 15, '_("PUBLIC")', 'exec "%sconfig defaultpublic" ; uiScript closeingame' % cmd, 'voteFlag CV_SVF_CONFIG', '.15')
    o += '\tVG_ROWLINE(0, %d)\n' % y
    y += STEP
    o += '\tVG_TEXT(VG_ROWX(0), %d+3, VG_VALUE_X, 12, _("Team size:"), UI_FONT_ARIBLK_16, .165, ITEM_ALIGN_LEFT, 0, VG_COL_LABEL)\n' % y
    for i, (t, c) in enumerate([('1ON1', 'legacy1'), ('3ON3', 'legacy3'), ('5ON5', 'legacy5'), ('6ON6', 'legacy6')]):
        x = '(%s+%d*((%s-9)*.25+3))' % (vx, i, vw)
        w = '((%s-9)*.25)' % vw
        o += ghost(x, y + 1, w, 15, '_("%s")' % t, '.15')
        o += button('vgb_cfg%d' % i, x, y + 1, w, 15, '_("%s")' % t, 'exec "%sconfig %s" ; uiScript closeingame' % (cmd, c), 'voteFlag CV_SVF_CONFIG', '.15')
    o += '\tVG_ROWLINE(0, %d)\n' % y
    rows = [
        ('vgfWarmup', 'ITEM_TYPE_MULTI', '_("Warmup Damage:")', 'cvar "ui_voteWarmupDamage" cvarFloatList { "None" 0 "Enemies" 1 "Everyone" 2 }',
         '_("Enable or disable warmup damage")' if ref else '_("Select the warm-up damage mode to vote on")', 'CV_SVF_WARMUPDAMAGE', 'bttnextWarmupDamage', pre + 'WarmupDamage'),
        ('vgfTimelimit', 'ITEM_TYPE_NUMERICFIELD', '_("Time Limit:")', 'cvar "ui_voteTimelimit" maxChars 6',
         '_("Set the time limit for the server")' if ref else '_("Specify a time limit to vote on")', 'CV_SVF_TIMELIMIT', 'bttnextTimelimit', pre + 'Timelimit'),
        ('vgfGametype', 'ITEM_TYPE_MULTI', '_("Game Type:")', 'cvar "ui_voteGameType" cvarFloatList { _("Single-Map Objective") 2 _("Stopwatch") 3 _("Last Man Standing") 5 _("Map Voting") 6 }	// _(): the extractor sees the names (stage 3 German overrides)',
         '_("Set the game type")' if ref else '_("Select the game type to vote on")', 'CV_SVF_GAMETYPE', 'bttnextGameType', pre + 'Game'),
    ]
    for name, typ, label, body, tip, flag, okname, script in rows:
        y += STEP
        # the label is its own text: ETL does not paint a row whose vote
        # the server switched off, the label shall stay (with a greyed OK)
        o += '\tVG_TEXT(VG_ROWX(0), %d+3, VG_VALUE_X, 12, %s, UI_FONT_ARIBLK_16, .165, ITEM_ALIGN_LEFT, 0, VG_COL_LABEL)\n' % (y, label)
        # stage 3: value ghost - ETL does not paint a row whose vote flag
        # is off, so its value box vanished (the "Time limit" bug)
        o += '\t// stage 3: value ghost - the box stays visible (dim) when the server\n'
        o += '\t// switched this vote off; see VG_VALUEGHOST in vg_shell.h\n'
        o += '\tVG_VALUEGHOST(VG_ROWX(0), %d+2, VG_ROW_IN_W-40, VG_ROW_H-4, VG_VALUE_X-46)\n' % y
        o += formrow(name, typ, y, label, body, tip, flag)
        o += ghost('(VG_ROWX(0)+VG_ROW_IN_W-34)', y + 1, 34, 15, '_("OK")', '.15')
        o += button(okname, '(VG_ROWX(0)+VG_ROW_IN_W-34)', y + 1, 34, 15, '_("OK")', 'uiScript %s ; uiScript closeingame' % script, 'voteFlag ' + flag, '.15')
        o += '\tVG_ROWLINE(0, %d)\n' % y
    o += '''
// How voting works + the running vote (instead of the mockup's poll) //
	VG_PANEL(VG_COL_X(1), %d, VG_COL_W, %d)
	VG_SECTION(VG_ROWX(1), %d, VG_ROW_IN_W, _("CURRENT VOTE"))
	VG_CVARTEXT(VG_ROWX(1), %d, VG_ROW_IN_W, 12, "ui_vgig_vote", UI_FONT_ARIBLK_16, .17, VG_COL_TEXT)
''' % (SET_Y, 22 + 5 * STEP + 6, SET_Y + 2, ROW0 + 2)
    o += wrapped('VG_ROWX(1)', ROW0 + 22, 'VG_ROW_IN_W', 50,
                 '_("Every vote is shown to all players; F1 votes yes, F2 no. Greyed-out votes are switched off on this server.")', '.15', 'VG_COL_MUTED', 'UI_FONT_COURBD_21')
    # game modes (g_vg_mode.c, docs/GAME_MODES.md): one button per mode
    # in the 4-column grid, so a later mode (gungame, zombie, trickjump,
    # lms, ...) is one more MODES row; two grid rows fit 8 modes. The
    # third row holds Juggernaut, Freeze Tag, Blueprint and Team
    # Deathmatch and is full, too; a fourth row (y 433..451) would
    # touch the footer (y 450), so the 13th button needs a new layout
    # (smaller rows or a second page)
    o += '''
// Game mode: "callvote mode <name|none>" (docs/GAME_MODES.md). Greyed
// (ghost) when the server refuses mode votes: vg_vote_allow_mode 0 or a
// cup server (CV_SVF_MODE, src/game/g_vote.c G_voteFlags). //
	VG_SECTION(VG_CX, %d, VG_CW, _("GAME MODE"))
''' % MODE_Y
    for i, (mode, text, tip) in enumerate(MODES):
        x, y = 'GRID_X(%d)' % (i % 4), '%d+%d*20' % (MODE_Y + 20, i // 4)
        o += ghost(x, y, 'GRID_W', 18, text, '.17')
        o += button('vgb_mode%d' % i, x, y, 'GRID_W', 18, text,
                    'exec "%smode %s" ; uiScript closeingame' % (cmd, mode),
                    'voteFlag CV_SVF_MODE tooltip %s' % tip)
    o += '''
	VG_FOOTER(2)
}
'''
    return o

write('ingame_vote_misc.menu', misc_page('ingame_vote_misc', False))
write('ingame_vote_misc_refrcon.menu', misc_page('ingame_vote_misc_refrcon', True))
print('misc ok')

def page_start(menu, sub, crumb, tab_x, tab_w, tab_text, onopen='', extra_head=''):
    return '''
menuDef {
	name		"%s"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
%s
	onEsc {
		close %s ;
		open ingame_vote
	}

	VG_SHELL_INGAME(%s, %s, VG_MARK_BIG(VG_IG_VOTE_Y))
	VG_VOTE_HEAD(%s)
	VG_VOTE_TABS(%s)
	VG_TABON(%s, %s, %s)
''' % (menu, onopen, menu, menu, sub, crumb, menu, tab_x, tab_w, tab_text)

# ---------------- landing ----------------
CARD_Y, CARD_H = 92, 146
o = HEAD + '''
/* VANGUARD: ingame_vote - the vote section's landing page, redesigned
 * (mockup esc-vote, in-game menu redesign stage 1): one card per vote
 * page (MISC / MAPS / PLAYERS) with what it holds and an OPEN button,
 * then the running vote. The buttons are the old window's buttons with
 * the same auth-level and vote-flag rules (a page the server switched
 * off shows a greyed OPEN). Referees also get OMNI-BOT (the old REFEREE
 * BOTS button).
 *
 * "Voting is disabled": the old ESC menu checked it in its VOTE button;
 * the rail's VOTE only opens this page (vg_shell.h), so the check runs
 * here when the page opens and shows the dialog over it.
 *
 * Deviation from the mockup: its LAST VOTE box needs a vote history the
 * client does not have; the box shows the CURRENT vote (CS_VOTE_*,
 * ui_vgig_vote from ui_vg_ingame.c). */

#define CARD_W			((VG_CW-18)/3)
#define CARD_X(N)		(VG_CX+(N)*(CARD_W+9))
#define CARD_Y			%d
#define CARD_H			%d
''' % (CARD_Y, CARD_H)
o += '''
menuDef {
	name		"ingame_vote"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY

	onOpen {
		uiScript voteInitToggles ;
		uiScript clientCheckVote ;
		conditionalScript cg_ui_novote 0
			( "clearFocus ; open ingame_votedisabled" )
			( "clearFocus" )
	}

	onEsc {
		close ingame_vote ;
		open ingame_main
	}

	VG_SHELL_INGAME(ingame_vote, _("IN GAME ^1//^9 VOTE"), VG_MARK_BIG(VG_IG_VOTE_Y))
	VG_TEXT(VG_CX, VG_CRUMB_Y, VG_CW, 9, _("VOTE"), UI_FONT_COURBD_21, .145, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)
	VG_VOTE_TITLE(_("VOTE"), { RL_NONE })
	VG_VOTE_TITLE(_("REFEREE"), { RL_REFEREE })
	VG_VOTE_TITLE(_("RCON"), { RL_RCON })
	VG_OWNERDRAW(VG_CR-320, VG_TITLE_Y+8, 320, 10, UI_VG_IG_VOTESTATUS, 0)

// Cards //
'''
cards = [
    ('01', '_("MISC")', '_("Start, reset or restart the match, next map, shuffle or swap teams, mute spectators, anti-lag, friendly fire, balanced teams, surrender, coin toss, config, warm-up damage, time limit and game type.")',
     [('ingame_vote_misc', 'cvarTest "authLevel" showCVar { RL_NONE }'), ('ingame_vote_misc_refrcon', 'cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }')], False),
    ('02', '_("MAPS")', '_("Vote for the next map or campaign from the map list of this server.")',
     [('ingame_vote_map', 'cvarTest "authLevel" showCVar { RL_NONE } voteflag CV_SVF_MAP'), ('ingame_vote_map', 'cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }')], True),
    ('03', '_("PLAYERS")', '_("Kick or mute a player or make them referee; referees can also warn, ban and move players between the teams.")',
     [('ingame_vote_players', 'cvarTest "authLevel" showCVar { RL_NONE } voteFlag $evalint(CV_SVF_KICK + CV_SVF_REFEREE + CV_SVF_MUTING)'), ('ingame_vote_players', 'cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }')], True),
]
for i, (num, title, desc, targets, gh) in enumerate(cards):
    o += '\tVG_PANEL(CARD_X(%d), CARD_Y, CARD_W, CARD_H)\n' % i
    o += '\tVG_TEXT(CARD_X(%d)+12, CARD_Y+8, 40, 9, "%s", UI_FONT_COURBD_21, .13, ITEM_ALIGN_LEFT, 0, VG_COL_DIM)\n' % (i, num)
    o += '\tVG_TEXT(CARD_X(%d)+12, CARD_Y+20, CARD_W-24, 20, %s, UI_FONT_ARIBLK_27, .3, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)\n' % (i, title)
    o += wrapped('CARD_X(%d)+12' % i, 'CARD_Y+46', 'CARD_W-24', 60, desc, '.155')
    if gh:
        o += ghost('CARD_X(%d)+12' % i, 'CARD_Y+CARD_H-30', 'CARD_W-24', 18, '_("OPEN")', '.18')
    for t, ex in targets:
        o += button('vgb_card%d' % i, 'CARD_X(%d)+12' % i, 'CARD_Y+CARD_H-30', 'CARD_W-24', 18, '_("OPEN")',
                    'close ingame_vote ; open %s' % t, ex, '.18', red=(i == 0))
o += '''
// Current vote //
	VG_PANEL(VG_CX, CARD_Y+CARD_H+10, VG_CW, 38)
	VG_TEXT(VG_CX+12, CARD_Y+CARD_H+17, 200, 9, _("CURRENT VOTE"), UI_FONT_COURBD_21, .13, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)
	VG_CVARTEXT(VG_CX+12, CARD_Y+CARD_H+29, VG_CW-24, 12, "ui_vgig_vote", UI_FONT_ARIBLK_16, .17, VG_COL_TEXT)

// Referees: the Omni-Bot page (old REFEREE BOTS button) //
'''
o += button('vgb_bots', 'VG_CX', 'CARD_Y+CARD_H+58', 'CARD_W', 18, '_("OMNI-BOT")', 'close ingame_vote ; open ingame_vote_bot', 'cvarTest "authLevel" showCVar { RL_REFEREE }', '.18')
o += '''
	VG_FOOTER(2)
}
'''
write('ingame_vote.menu', o)

# ---------------- maps ----------------
o = HEAD + '''
/* VANGUARD: ingame_vote_map - the MAPS vote page, redesigned (mockup
 * esc-vote-maps, in-game menu redesign stage 1): the map list (or the
 * campaign list on campaign servers) on the left, the picked map's
 * levelshot, name and file on the right (UI_VG_IG_MAPINFO,
 * ui_vg_ingame.c), OK votes for it (referees: sets it). Lists, the
 * MAPS / CAMPAIGNS switch and the scripts are the old window's. */
'''
o += page_start('ingame_vote_map', '_("IN GAME ^1//^9 VOTE ^1//^9 MAPS")', '_("VOTE ^1//^9 MAPS")',
                'VG_VOTE_TAB_MAPS_X', 'VG_VOTE_TAB_W', '_("MAPS")', '''
	onOpen {
		copyCvar g_gametype ui_netgametype ;
		uiScript loadArenas ;
		conditionalScript ui_netgametype 3	// 3: cvartest
			( "hide bttnSelectionMaps ; hide bttnSelectionCampaigns ; hide mapList_maps ; show mapList_campaigns" )
			( "show bttnSelectionMaps ; show bttnSelectionCampaigns ; show mapList_maps ; hide mapList_campaigns" ) "4" ;
	}
''')
o += '''
// Map / campaign list //
'''
o += button('bttnSelectionMaps', 'VG_COL_X(0)', 124, '(VG_COL_W-4)*.5', 16, '_("MAPS")', 'copyCvar g_gametype ui_netgametype', 'VG_NOEXTRA', '.16')
o += button('bttnSelectionCampaigns', 'VG_COL_X(0)+(VG_COL_W+4)*.5', 124, '(VG_COL_W-4)*.5', 16, '_("CAMPAIGNS")', 'setcvar ui_netgametype 4', 'VG_NOEXTRA', '.16')
o += listbox('mapList_maps', 'VG_COL_X(0)', 144, 'VG_COL_W', 'VG_BODY_B-144', 'FEEDER_ALLMAPS', '0')
o += listbox('mapList_campaigns', 'VG_COL_X(0)', 124, 'VG_COL_W', 'VG_BODY_B-124', 'FEEDER_ALLMAPS', '0')
o += '''
// Preview of the pick //
	VG_PANEL(VG_COL_X(1), 124, VG_COL_W, VG_BODY_B-124)
	VG_OWNERDRAW(VG_COL_X(1)+10, 134, VG_COL_W-20, (VG_COL_W-20)*.75+30, UI_VG_IG_MAPINFO, 0)

// OK //
'''
for scr, lv in (('voteMap', 'RL_NONE'), ('refMap', 'RL_REFEREE'), ('refMap', 'RL_RCON')):
    o += button('vgb_ok', 'VG_CR-120', 'VG_BUTTONS_Y-4', 120, 20, '_("OK")', 'uiScript %s ; uiScript closeingame' % scr, 'cvarTest "authLevel" showCVar { %s }' % lv, '.2', red=True)
o += '''
	VG_FOOTER(2)
}
'''
write('ingame_vote_map.menu', o)

# ---------------- players ----------------
o = HEAD + '''
/* VANGUARD: ingame_vote_players - the PLAYERS vote page, redesigned
 * (mockup esc-vote-players, in-game menu redesign stage 1): player list
 * on the left, the selected player and the actions on the right. Every
 * action is the old window's button with its script, auth level, vote
 * flag and player flag (ownerdrawFlag: MUTE or UN-MUTE, ...); KICK /
 * MUTE / REFEREE have a greyed twin for a vote the server switched off,
 * the referee-only actions have it for referees. WARN opens the warn
 * dialog over this page. */

#define ACT_W			((VG_COL_W-24-6)*.5)
#define ACT_X(C)		(VG_COL_X(1)+12+(C)*(ACT_W+6))
#define ACT_Y(R)		(176+(R)*23)
'''
o += page_start('ingame_vote_players', '_("IN GAME ^1//^9 VOTE ^1//^9 PLAYERS")', '_("VOTE ^1//^9 PLAYERS")',
                'VG_VOTE_TAB_PLAYERS_X', 'VG_VOTE_TAB_WP', '_("PLAYERS")')
o += '\n// Players //\n'
o += listbox('playerList', 'VG_COL_X(0)', 124, 'VG_COL_W', 'VG_BODY_B-124', 'FEEDER_PLAYER_LIST', '1')
o += '''
// Selected player and actions //
	VG_PANEL(VG_COL_X(1), 124, VG_COL_W, VG_BODY_B-124)
	VG_OWNERDRAW(VG_COL_X(1)+12, 132, VG_COL_W-24, 32, UI_VG_IG_SELPLAYER, 0)
	VG_FILL(VG_COL_X(1)+12, 168, VG_COL_W-24, .6, VG_COL_BORDER)
'''
REFS = 'cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }'
acts = [
    (0, 0, '_("KICK")', None, [('vgb_kick', 'voteKick', 'cvarTest "authLevel" showCVar { RL_NONE } voteFlag CV_SVF_KICK'),
                         ('vgb_kick', 'refKick', 'cvarTest "authLevel" showCVar { RL_REFEREE }'),
                         ('vgb_kick', 'rconKick', 'cvarTest "authLevel" showCVar { RL_RCON }')]),
    (1, 0, '_("MUTE")', None, [('vgb_mute', 'voteMute', 'ownerdrawFlag UI_SHOW_PLAYERNOTMUTED cvarTest "authLevel" showCVar { RL_NONE } voteFlag CV_SVF_MUTING'),
                         ('vgb_mute', 'refMute', 'ownerdrawFlag UI_SHOW_PLAYERNOTMUTED cvarTest "authLevel" showCVar { RL_REFEREE }'),
                         ('vgb_mute', 'rconMute', 'ownerdrawFlag UI_SHOW_PLAYERNOTMUTED cvarTest "authLevel" showCVar { RL_RCON } voteFlag CV_SVF_MUTING'),
                         ('vgb_mute', 'voteUnMute', 'ownerdrawFlag UI_SHOW_PLAYERMUTED cvarTest "authLevel" showCVar { RL_NONE }', '_("UN-MUTE")'),
                         ('vgb_mute', 'refUnMute', 'ownerdrawFlag UI_SHOW_PLAYERMUTED cvarTest "authLevel" showCVar { RL_REFEREE }', '_("UN-MUTE")'),
                         ('vgb_mute', 'rconUnMute', 'ownerdrawFlag UI_SHOW_PLAYERMUTED cvarTest "authLevel" showCVar { RL_RCON }', '_("UN-MUTE")')]),
    (0, 1, '_("MAKE REFEREE")', None, [('vgb_ref', 'voteReferee', 'ownerdrawFlag UI_SHOW_PLAYERNOREFEREE cvarTest "authLevel" showCVar { RL_NONE } voteFlag CV_SVF_REFEREE'),
                         ('vgb_ref', 'refMakeReferee', 'ownerdrawFlag UI_SHOW_PLAYERNOREFEREE cvarTest "authLevel" showCVar { RL_REFEREE }'),
                         ('vgb_ref', 'rconMakeReferee', 'ownerdrawFlag UI_SHOW_PLAYERNOREFEREE cvarTest "authLevel" showCVar { RL_RCON }'),
                         ('vgb_ref', 'voteUnReferee', 'ownerdrawFlag UI_SHOW_PLAYERREFEREE cvarTest "authLevel" showCVar { RL_NONE } voteFlag CV_SVF_REFEREE', '_("UN-REFEREE")'),
                         ('vgb_ref', 'refUnReferee', 'ownerdrawFlag UI_SHOW_PLAYERREFEREE cvarTest "authLevel" showCVar { RL_REFEREE }', '_("UN-REFEREE")'),
                         ('vgb_ref', 'rconRemoveReferee', 'ownerdrawFlag UI_SHOW_PLAYERREFEREE cvarTest "authLevel" showCVar { RL_RCON }', '_("UN-REFEREE")')]),
    (1, 1, '_("MAKE AXIS")', REFS, [('vgb_axis', 'refMakeAxis', REFS)]),
    (0, 2, '_("MAKE ALLIED")', REFS, [('vgb_allied', 'refMakeAllied', REFS)]),
    (1, 2, '_("MAKE SPEC")', REFS, [('vgb_spec', 'refMakeSpec', REFS)]),
    (0, 3, '_("MAKE SHOUTCASTER")', REFS, [('vgb_sc', 'refMakeShoutcaster', 'ownerdrawFlag UI_SHOW_PLAYERNOSHOUTCASTER cvarTest "authLevel" showCVar { RL_REFEREE }'),
                         ('vgb_sc', 'rconMakeShoutcaster', 'ownerdrawFlag UI_SHOW_PLAYERNOSHOUTCASTER cvarTest "authLevel" showCVar { RL_RCON }'),
                         ('vgb_sc', 'refRemoveShoutcaster', 'ownerdrawFlag UI_SHOW_PLAYERSHOUTCASTER cvarTest "authLevel" showCVar { RL_REFEREE }', '_("UN-SHOUTCAST")'),
                         ('vgb_sc', 'rconRemoveShoutcaster', 'ownerdrawFlag UI_SHOW_PLAYERSHOUTCASTER cvarTest "authLevel" showCVar { RL_RCON }', '_("UN-SHOUTCAST")')]),
    (1, 3, '_("WARN")', REFS, [('vgb_warn', None, REFS)]),
    (0, 4, '_("BAN")', 'cvarTest "authLevel" showCVar { RL_RCON }', [('vgb_ban', 'rconBan', 'cvarTest "authLevel" showCVar { RL_RCON }')]),
]
for c, r, text, gex, variants in acts:
    o += ghost('ACT_X(%d)' % c, 'ACT_Y(%d)' % r, 'ACT_W', 18, text, '.16', gex or '')
    for v in variants:
        name, scr, ex = v[0], v[1], v[2]
        t = v[3] if len(v) > 3 else text
        act = 'open ingame_vote_players_warn' if scr is None else 'uiScript %s ; uiScript closeingame' % scr
        o += button(name, 'ACT_X(%d)' % c, 'ACT_Y(%d)' % r, 'ACT_W', 18, t, act, ex, '.16')
o += wrapped('VG_COL_X(1)+12', 'ACT_Y(5)+6', 'VG_COL_W-24', 40,
             '_("Pick a player in the list, then an action. Every vote is shown to all players; greyed-out actions are not available to you on this server.")', '.15', 'VG_COL_MUTED', 'UI_FONT_COURBD_21')
o += '''
	VG_FOOTER(2)
}
'''
write('ingame_vote_players.menu', o)

# ---------------- bots ----------------
o = HEAD + '''
/* VANGUARD: ingame_vote_bot - the referees' Omni-Bot page, redesigned
 * in the look of the vote pages (in-game menu redesign stage 1; no own
 * mockup). Same buttons and console commands as the old window. */

#define BOT_LX			(VG_CX+12)
#define BOT_BX			(VG_CX+130)
#define BOT_BW			44
#define BOT_X(N)		(BOT_BX+(N)*(BOT_BW+5))
#define BOT_Y(R)		(132+(R)*24)
'''
o += page_start('ingame_vote_bot', '_("IN GAME ^1//^9 VOTE ^1//^9 BOTS")', '_("VOTE ^1//^9 OMNI-BOT")',
                'VG_VOTE_TAB_BOTS_X', 'VG_VOTE_TAB_W', '_("BOTS")')
o += '\tVG_PANEL(VG_CX, 124, VG_CW, 154)\n'
rows = [
    ('_("Bot count:")', [('"^_8"', 'bot maxbots 8'), ('"1^_2"', 'bot maxbots 12'), ('"1^_6"', 'bot maxbots 16'), ('"2^_0"', 'bot maxbots 20'), ('"2^_4"', 'bot maxbots 24'), ('"^_32"', 'bot maxbots 32')]),
    ('_("Move skill:")', [('"M1"', 'bot moveskill 1'), ('"M2"', 'bot moveskill 2'), ('"M3"', 'bot moveskill 3'), ('_("RANDOM")', 'bot moveskill 4')]),
    ('_("Difficulty:")', [('"D1"', 'bot difficulty 1'), ('"D2"', 'bot difficulty 2'), ('"D3"', 'bot difficulty 3'), ('"D4"', 'bot difficulty 4'), ('"D5"', 'bot difficulty 5'), ('"D6"', 'bot difficulty 6')]),
]
n = 0
for r, (label, bts) in enumerate(rows):
    o += '\tVG_TEXT(BOT_LX, BOT_Y(%d)+3, 110, 12, %s, UI_FONT_ARIBLK_16, .17, ITEM_ALIGN_LEFT, 0, VG_COL_LABEL)\n' % (r, label)
    for i, (t, c) in enumerate(bts):
        w = 'BOT_BW*2+5' if t == '_("RANDOM")' else 'BOT_BW'
        o += button('vgb_bot%d' % n, 'BOT_X(%d)' % i, 'BOT_Y(%d)' % r, w, 18, t, 'exec "%s"' % c, 'VG_NOEXTRA', '.17')
        n += 1
o += '\tVG_FILL(VG_CX+12, BOT_Y(3)-3, VG_CW-24, .6, VG_COL_BORDER)\n'
o += button('vgb_botkick', 'VG_CX+12', 'BOT_Y(3)+2', 'VG_CW-24', 18, '_("KICK ALL BOTS")', 'exec "bot minbots -1;bot maxbots -1;bot kickall"', 'VG_NOEXTRA', '.17')
tw = '((VG_CW-24-10)/3)'
for i, (t, c) in enumerate([('_("AXIS BOTS")', 'set g_teamForceBalance 0; bot balanceteams 0; bot botteam 1; bot humanteam 2; bot kickall'),
                            ('_("ALLIED BOTS")', 'set g_teamForceBalance 0; bot balanceteams 0; bot botteam 2; bot humanteam 1; bot kickall'),
                            ('_("BALANCED")', 'set g_teamForceBalance 1; bot balanceteams 1; bot botteam -1')]):
    o += button('vgb_botteam%d' % i, '(VG_CX+12+%d*(%s+5))' % (i, tw), 'BOT_Y(4)+2', tw, 18, t, 'exec "%s"' % c, 'VG_NOEXTRA', '.17')
o += button('vgb_botson', 'VG_CR-2*130-6', 'VG_BUTTONS_Y-4', 130, 20, '_("MSGID_MENU_INGAME_REFEREE_BOTS_BOTS_ON")', 'exec "set omnibot_enable 1"', 'VG_NOEXTRA', '.18', red=True)
o += button('vgb_botsoff', 'VG_CR-130', 'VG_BUTTONS_Y-4', 130, 20, '_("MSGID_MENU_INGAME_REFEREE_BOTS_BOTS_OFF")', 'exec "bot minbots -1; bot maxbots -1;bot kickall;set omnibot_enable 0"', 'VG_NOEXTRA', '.18')
o += '''
	VG_FOOTER(2)
}
'''
write('ingame_vote_bot.menu', o)

# ---------------- dialogs ----------------
o = HEAD + '''
/* VANGUARD: ingame_votedisabled - "voting is disabled" as a dialog of the
 * redesign (vg_shell.h VG_DIALOG, in-game menu redesign stage 1). Opened
 * by the vote page itself (ingame_vote.menu onOpen); BACK / ESC close the
 * dialog AND the vote page and return to the ESC overview, as before.
 * DLG_H 104 (fix in v0.19.3, was 96): the second line reached into the
 * BACK button row (VG_DLG_MIN_GAP in gen_dialogs.py,
 * tests/menugen/test_menu_dialogs.py). */

#define DLG_H	104

menuDef {
	name		"ingame_votedisabled"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
	popup

	onESC {
		close ingame_votedisabled ;
		close ingame_vote ;
		open ingame_main
	}

	VG_DIALOG(DLG_H, _("VOTE"))
	VG_TEXT(VG_DLG_X+12, VG_DLG_Y(DLG_H)+38, VG_DLG_W-24, 12, _("Voting is disabled"), UI_FONT_ARIBLK_16, .18, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)
	VG_TEXT(VG_DLG_X+12, VG_DLG_Y(DLG_H)+51, VG_DLG_W-24, 12, _("on this server."), UI_FONT_ARIBLK_16, .18, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)
	VG_BUTTONRED("vgd_yes", VG_DLG_X+VG_DLG_W-12-VG_DLG_BTN_W, VG_DLG_Y(DLG_H)+DLG_H-34, VG_DLG_BTN_W, 22, _("MSGID_MENU_BACK"), .19, close ingame_votedisabled ; close ingame_vote ; open ingame_main, VG_NOEXTRA)
}
'''
write('ingame_vote_disabled.menu', o)

o = HEAD + '''
/* VANGUARD: ingame_vote_players_warn - the referee's WARN PLAYER dialog,
 * redesigned (vg_shell.h VG_DIALOG, in-game menu redesign stage 1). Opens
 * over the PLAYERS vote page, which stays open behind it: BACK / ESC only
 * close the dialog. Edit field (ui_warnreason) and script (refWarning)
 * are the old ones. */

#define DLG_H	104

menuDef {
	name		"ingame_vote_players_warn"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
	popup

	onOpen {
		setEditFocus "efleftWarning:"
	}

	onESC {
		close ingame_vote_players_warn
	}

	VG_DIALOG(DLG_H, _("WARN PLAYER"))
	itemDef {
		name		"efleftWarning:"
		group		"grpIngameVotePlayersWarn"
		rect		$evalfloat(VG_DLG_X+12) $evalfloat(VG_DLG_Y(DLG_H)+40) $evalfloat(VG_DLG_W-24) 14
		type		ITEM_TYPE_EDITFIELD
		text		_("Warning:")
		textfont	UI_FONT_ARIBLK_16
		textscale	.17
		textaligny	11
		vgValueX	64
		forecolor	VG_COL_LABEL
		cvar		"ui_warnreason"
		maxChars	128
		maxPaintChars	32
		tooltip		_("Warning message to send to a player")
		visible		1
	}
	VG_DLG_BTNS(DLG_H, _("MSGID_MENU_BACK"), close ingame_vote_players_warn, _("WARN"), uiScript refWarning ; uiScript closeingame)
}
'''
write('ingame_vote_players_warn.menu', o)
print('all vote ok')
