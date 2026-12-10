-- SPDX-License-Identifier: GPL-3.0-or-later
-- SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
--
-- example_oitc.lua — "One in the Chamber (teams)", a complete VanguardMod
-- game mode written in Lua. Shipped in the VanguardMod pk3 (lua/modes/,
-- source: etmain/lua/modes/ in the vanguard repository) as the worked
-- example of the manual chapter "Lua scripting".
--
-- Since v0.22.0 One in the Chamber is also a BUILT-IN mode (vg_mode
-- oitc, free-for-all, src/game/g_vg_mode_oitc.c): that is the one to
-- play. Lua modes may not use a built-in name, so this tutorial
-- registers the team edition as "oitc-teams" (and its cvars are
-- vg_lua_oitc_teams_*). The file name stays, so a server.cfg that
-- loads it keeps working.
--
--   server.cfg:  set lua_modules "lua/modes/example_oitc.lua"
--                set vg_fun 1
--                set vg_mode oitc-teams   (or: !mode oitc-teams, /callvote mode oitc-teams)
--
-- Rules (team edition, Axis against Allies):
--   * everybody has a knife and a pistol with ONE bullet;
--   * a pistol hit kills at once, whatever the health;
--   * a kill puts one bullet back into the killer's pistol;
--   * every player has vg_lua_oitc_teams_lives lives (default 3) per
--     round; a player without lives stays dead until the next round;
--   * a team without lives left loses the round; when the round clock
--     (vg_lua_oitc_teams_roundtime) runs out, the team with more lives
--     left wins it.
-- XP: vg_lua_oitc_teams_xp battle-sense points per kill (default 2).
-- Map settings: every vg_lua_oitc_teams_* cvar can be set per map in
-- the map's .vgfun file (e.g. "vg_lua_oitc_teams_lives 5").

local CV_LIVES = "vg_lua_oitc_teams_lives"
local CV_XP    = "vg_lua_oitc_teams_xp"

vg.i18n.add{
	["One bullet, one kill. %d lives - a kill refills your bullet."] =
		"Eine Kugel, ein Treffer. %d Leben - ein Abschuss lädt nach.",
	["Lives %d   Kills %d   Bullets %d"]    = "Leben %d   Abschüsse %d   Kugeln %d",
	["Still in: Axis %d : %d Allies"]       = "Noch dabei: Achse %d : %d Alliierte",
	["%s^7 is out of lives"]                = "%s^7 hat keine Leben mehr",
	["You are out - wait for the next round"] = "Du bist raus - warte auf die nächste Runde",
	["You are out this round"]              = "Du bist in dieser Runde raus",
}

-- ------------------------------------------------------------------
-- Helpers
-- ------------------------------------------------------------------

local function in_game(c)
	local t = vg.player.team(c)
	return t == vg.AXIS or t == vg.ALLIES
end

-- The team's pistol and knife (Allies: Colt and Ka-Bar).
local function pistol(c)
	return vg.player.team(c) == vg.AXIS and et.WP_LUGER or et.WP_COLT
end

local function knife(c)
	return vg.player.team(c) == vg.AXIS and et.WP_KNIFE or et.WP_KNIFE_KABAR
end

local function lives(c)
	return vg.store(c).lives or 0
end

-- Players of a team who still have lives.
local function still_in(team)
	local n = 0
	for _, c in ipairs(vg.player.list(team)) do
		if lives(c) > 0 then
			n = n + 1
		end
	end
	return n
end

-- Lives left of a whole team (for the timeout decision).
local function team_lives(team)
	local n = 0
	for _, c in ipairs(vg.player.list(team)) do
		n = n + lives(c)
	end
	return n
end

-- The player with the most kills this round (the round's MVP), or nil.
local function best_player()
	local best, most = nil, 0
	for _, c in ipairs(vg.player.list()) do
		local k = vg.store(c).kills or 0
		if k > most then
			best, most = c, k
		end
	end
	return best
end

-- HUD: line 1 per player (own lives, kills, bullets), line 2 for all.
local function hud(c)
	local s = vg.store(c)
	local _, clip = vg.player.ammo(c, pistol(c))
	vg.hud.set(1, vg.tr("Lives %d   Kills %d   Bullets %d", s.lives or 0, s.kills or 0, clip), c)
end

local function hud_all()
	for _, c in ipairs(vg.player.list()) do
		if in_game(c) then
			hud(c)
		end
	end
	vg.hud.set(2, vg.tr("Still in: Axis %d : %d Allies", still_in(vg.AXIS), still_in(vg.ALLIES)))
end

-- Fresh round state for a player.
local function reset_player(c)
	local s = vg.store(c)
	s.lives = math.max(1, vg.cvar.int(CV_LIVES))
	s.kills = 0
end

-- End the round when a team has nobody left.
local function check_end()
	local info = vg.round.info()
	if not info or info.phase ~= "play" then
		return
	end
	local ax, al = still_in(vg.AXIS), still_in(vg.ALLIES)
	if ax == 0 and al == 0 then
		vg.round.finish("draw")
	elseif ax == 0 then
		vg.round.finish("allies", best_player())
	elseif al == 0 then
		vg.round.finish("axis", best_player())
	end
end

local total_kills = 0
local next_hud = 0

-- ------------------------------------------------------------------
-- The mode
-- ------------------------------------------------------------------

vg.mode.register{
	-- "oitc" is the built-in free-for-all mode since v0.22.0: a Lua mode
	-- must pick a name of its own (vg.mode.register refuses a taken one).
	name        = "oitc-teams",
	title       = { en = "One in the Chamber (teams, Lua)", de = "Eine im Lauf (Teams, Lua)" },
	rounds      = 5,          -- vg_lua_oitc_teams_rounds
	round_time  = 240,        -- vg_lua_oitc_teams_roundtime (seconds)
	prep_time   = 8,          -- vg_lua_oitc_teams_preptime
	end_time    = 6,          -- vg_lua_oitc_teams_endtime
	min_players = 2,          -- vg_lua_oitc_teams_minplayers
	respawn     = "instant",  -- the dead come back at once (while they have lives)
	cvars       = {
		{ name = CV_LIVES, default = "3" },
		{ name = CV_XP,    default = "2" },
	},

	on_start = function()
		total_kills = 0
		vg.log("start", { lives = vg.cvar.int(CV_LIVES) })
	end,

	-- The countdown to a round starts: everybody gets his lives back.
	on_prep = function(round)
		for _, c in ipairs(vg.player.list()) do
			reset_player(c)
		end
	end,

	on_round_start = function(round)
		-- A player who joined in the last second of the countdown.
		for _, c in ipairs(vg.player.list()) do
			if vg.store(c).lives == nil then
				reset_player(c)
			end
		end
		vg.cp(vg.tr("One bullet, one kill. %d lives - a kill refills your bullet.", vg.cvar.int(CV_LIVES)))
		hud_all()
	end,

	-- During a round only players with lives may spawn; otherwise the
	-- mode's rule (respawn = "instant", everybody in the countdown).
	can_spawn = function(c)
		local info = vg.round.info()
		if info and info.phase == "play" then
			return lives(c) > 0
		end
		return nil
	end,

	-- The loadout: knife and pistol with one bullet, nothing else.
	on_loadout = function(c)
		vg.player.strip(c)
		vg.player.give(c, knife(c))
		vg.player.give(c, pistol(c), 0, 1, true)
		return true
	end,

	on_spawn = function(c, revived)
		if in_game(c) then
			hud(c)
		end
	end,

	-- No weapons from the floor.
	can_pickup = function(c)
		return false
	end,

	-- A pistol hit kills.
	on_damage = function(target, attacker, damage, mod)
		if attacker >= 0 and attacker ~= target and (mod == et.MOD_LUGER or mod == et.MOD_COLT) then
			return 500
		end
		return damage
	end,

	on_death = function(victim, attacker, mod)
		local info = vg.round.info()
		if not info or info.phase ~= "play" then
			return
		end
		local s = vg.store(victim)
		s.lives = math.max(0, (s.lives or 0) - 1)
		if s.lives == 0 then
			vg.cpm(vg.tr("%s^7 is out of lives", vg.player.name(victim)))
			vg.cp(vg.tr("You are out - wait for the next round"), victim)
		end
		if attacker >= 0 and attacker ~= victim and in_game(attacker) then
			local a = vg.store(attacker)
			a.kills = (a.kills or 0) + 1
			total_kills = total_kills + 1
			-- The reward: one bullet back into the chamber.
			local w = pistol(attacker)
			local ammo, clip = vg.player.ammo(attacker, w)
			vg.player.set_ammo(attacker, w, ammo, clip + 1)
			local xp = vg.cvar.int(CV_XP)
			if xp > 0 then
				vg.xp.add(attacker, xp, "One in the Chamber kill")
			end
			vg.log("kill", { killer = attacker, victim = victim, lives = s.lives })
			hud(attacker)
		end
		hud(victim)
		check_end()
	end,

	on_disconnect = function(c)
		check_end()
	end,

	-- Round clock over: the team with more lives left wins.
	on_round_timeout = function(round, reason)
		local ax, al = team_lives(vg.AXIS), team_lives(vg.ALLIES)
		if ax > al then
			return "axis"
		elseif al > ax then
			return "allies"
		end
		return "draw"
	end,

	-- Twice a second: no reserve ammo (field ops packs) and a fresh HUD.
	on_think = function(level_time)
		if level_time < next_hud then
			return
		end
		next_hud = level_time + 500
		for _, c in ipairs(vg.player.list()) do
			if in_game(c) and vg.player.alive(c) then
				local w = pistol(c)
				local ammo, clip = vg.player.ammo(c, w)
				if ammo > 0 then
					vg.player.set_ammo(c, w, 0, clip)
				end
			end
		end
		hud_all()
	end,

	on_end = function(reason)
		vg.hud.clear()
		vg.log("end", { reason = reason, kills = total_kills })
	end,

	-- Extra fields of the map's VG_Mode games.log line.
	stats = function()
		return "kills=" .. total_kills
	end,
}
