-- SPDX-License-Identifier: GPL-3.0-or-later
-- SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
--
-- hello_mode.lua — the smallest useful VanguardMod Lua game mode: a
-- template to copy. Shipped in the VanguardMod pk3 as lua/modes/hello_mode.lua
-- (source: etmain/lua/modes/ in the vanguard repository).
--
--   server.cfg:  set lua_modules "lua/modes/hello_mode.lua"
--                set vg_fun 1
--                set vg_mode hello
--
-- Rules: three rounds of 60 seconds. Every kill scores a point for the
-- killer's team; when the round clock runs out, the team with more
-- points wins the round. Everything else (countdown, winner banner,
-- round limit, HUD line, games.log) comes from VanguardMod.
-- Reference: docs/LUA.md, manual chapter "Lua scripting".

-- German texts for vg.tr: the key is the English text (string.format
-- syntax), the value the German one with the same %-conversions in the
-- same order.
vg.i18n.add{
	["Round %d: most kills in 60 seconds wins!"] = "Runde %d: die meisten Abschüsse in 60 Sekunden gewinnen!",
	["Kills this round: Axis %d : %d Allies"]     = "Abschüsse dieser Runde: Achse %d : %d Alliierte",
}

-- Points of the running round, per team (1 = Axis, 2 = Allies).
local points = { 0, 0 }

-- The second HUD line under the shared mode line, for everybody.
local function show_points()
	vg.hud.set(1, vg.tr("Kills this round: Axis %d : %d Allies", points[1], points[2]))
end

vg.mode.register{
	name       = "hello",                                   -- vg_mode hello
	title      = { en = "Hello Mode", de = "Hallo-Modus" },
	rounds     = 3,                                         -- vg_lua_hello_rounds
	round_time = 60,                                        -- vg_lua_hello_roundtime
	min_players = 2,

	-- A round begins (everybody just got a fresh spawn).
	on_round_start = function(round)
		points = { 0, 0 }
		show_points()
		vg.cp(vg.tr("Round %d: most kills in 60 seconds wins!", round))
	end,

	-- A player died; attacker is -1 for the world.
	on_death = function(victim, attacker, mod)
		if attacker >= 0 and attacker ~= victim then
			local team = vg.player.team(attacker)
			if team == vg.AXIS or team == vg.ALLIES then
				points[team] = points[team] + 1
				show_points()
			end
		end
	end,

	-- The round clock ran out: name the winner ("axis", "allies", "draw").
	on_round_timeout = function(round, reason)
		if points[1] > points[2] then
			return "axis"
		elseif points[2] > points[1] then
			return "allies"
		end
		return "draw"
	end,
}
