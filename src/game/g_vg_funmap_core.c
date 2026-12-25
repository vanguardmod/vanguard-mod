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
 * g_vg_funmap_core.c — whitelist, value check, table and sidecar parser
 * of the fun-mode map settings. SDK-free on purpose (only the C
 * standard library), see g_vg_funmap_core.h for the why and the rules.
 * Written as C90 because qagame is built that way and the unit test
 * (tests/funmap/) compiles it with -std=c90 -pedantic -Werror.
 */

#include <string.h>

#include "g_vg_funmap_core.h"

/*
 * The whitelist: every key a map may set. Exactly the vg_fun_* gameplay
 * sub-settings registered in vg_Fun_Init (g_vanguard.c), plus (v0.18.0)
 * the game-mode selector vg_mode, nothing else.
 *
 * Deliberately NOT here:
 *   vg_fun              the latched master switch: a map must never
 *                       turn a cup server into a fun server.
 *   vg_fun_mapsettings  the operator's switch to ignore map settings;
 *                       a map that could set it could lock the operator
 *                       out of his own decision.
 *   any other cvar      g_*, sv_*, rcon/passwords, vanguard_*, ... a map
 *                       is third-party content and gets no say there.
 *
 * Adding a new fun feature that mappers should be able to set means
 * adding its keys here AND registering them in vg_Fun_Init; the glue
 * warns at map start if a key here is not registered (catches typos).
 */
static const char *const s_whitelist[] =
{
	/* Fall damage (v0.7.1 / v0.7.3) */
	"vg_fun_falldmg_dmg_10",
	"vg_fun_falldmg_dmg_15",
	"vg_fun_falldmg_dmg_25",
	"vg_fun_falldmg_dmg_50",
	"vg_fun_falldmg_gib_health",
	"vg_fun_falldmg_delta_short",
	"vg_fun_falldmg_delta_10",
	"vg_fun_falldmg_delta_15",
	"vg_fun_falldmg_delta_25",
	"vg_fun_falldmg_delta_50",
	"vg_fun_falldmg_delta_die",
	"vg_fun_falldmg_kb_10",
	"vg_fun_falldmg_kb_15",
	"vg_fun_falldmg_kb_25",
	"vg_fun_falldmg_kb_50",
	/* Double jump, fast reload */
	"vg_fun_doublejump",
	"vg_fun_doublejump_height",
	"vg_fun_doublejump_classes",
	"vg_fun_doublejump_stamina",
	"vg_fun_fastreload_multiplier",
	/* Throwing knives */
	"vg_fun_throwknives",
	"vg_fun_throwknives_count",
	"vg_fun_throwknives_damage",
	"vg_fun_throwknives_speed",
	"vg_fun_throwknives_classes",
	"vg_fun_throwknives_lifetime",
	/* Feature pack (g_vg_funmods.c) */
	"vg_fun_shove",
	"vg_fun_shove_strength",
	"vg_fun_shove_cooldown",
	"vg_fun_goomba",
	"vg_fun_goomba_damage",
	"vg_fun_weaponwar",
	"vg_fun_weaponwar_ammo_regen",
	"vg_fun_weaponwar_damage",
	"vg_fun_weaponwar_reload",
	"vg_fun_weaponwar_charge",
	"vg_fun_weaponwar_pliers_damage",
	"vg_fun_weaponwar_pliers_rate",
	"vg_fun_weaponwar_smoke_damage",
	/* Cameras (v0.14.0): a map may switch them on/off for itself
	 * (e.g. a mortar-only map with the mortar cam). */
	"vg_fun_missilecam",
	"vg_fun_killercam",
	"vg_fun_killercam_time",
	"vg_fun_headshotonly",
	"vg_fun_instagib",
	"vg_fun_infinitesprint",
	"vg_fun_lowgrav",
	"vg_fun_gravity",
	"vg_fun_regen_health",
	"vg_fun_regen_health_delay",
	"vg_fun_regen_ammo",
	"vg_fun_knockback",
	"vg_fun_dragbodies",
	/* Movement options (g_vg_funmove.c): a map can give itself air
	 * control or slides (e.g. a movement/parkour fun map). */
	"vg_fun_aircontrol",
	"vg_fun_aircontrol_accel",
	"vg_fun_aircontrol_turn",
	"vg_fun_slide",
	"vg_fun_slide_boost",
	"vg_fun_slide_time",
	"vg_fun_slide_friction",
	"vg_fun_slide_cooldown",
	"vg_fun_slide_minspeed",
	/* Aim down sights (g_vg_ads.c, v0.25.0-dev3): a map can give itself
	 * iron sights or tune them (e.g. a long-range rifle map with more
	 * zoom), like the movement options above - a fun feature that only
	 * acts while vg_fun is 1, so the operator's vg_fun_mapsettings and
	 * the cup lock still decide whether the map's wish counts. */
	"vg_fun_ads",
	"vg_fun_ads_spread",
	"vg_fun_ads_speed",
	"vg_fun_ads_zoom",
	"vg_fun_ads_time",
	"vg_fun_ads_weapons",
	/* Fun group D (g_vg_fun_d.c): play dead, poison, dog tags, hurt speed */
	"vg_fun_playdead",
	"vg_fun_playdead_classes",
	"vg_fun_playdead_mintime",
	"vg_fun_playdead_maxtime",
	"vg_fun_playdead_cooldown",
	"vg_fun_playdead_getup",
	"vg_fun_playdead_objective",
	"vg_fun_playdead_bots",
	"vg_fun_poison",
	"vg_fun_poison_damage",
	"vg_fun_poison_interval",
	"vg_fun_poison_duration",
	"vg_fun_poison_lethal",
	"vg_fun_poison_cure",
	"vg_fun_poison_cooldown",
	"vg_fun_poison_ammo",
	"vg_fun_poison_range",
	"vg_fun_poison_effects",
	"vg_fun_poison_slow",
	"vg_fun_dogtags",
	"vg_fun_dogtags_lifetime",
	"vg_fun_dogtags_max",
	"vg_fun_dogtags_xp",
	"vg_fun_dogtags_deny",
	"vg_fun_dogtags_revive",
	"vg_fun_dogtags_announce",
	"vg_fun_dogtags_anydeath",
	"vg_fun_hurtspeed",
	"vg_fun_hurtspeed_start",
	"vg_fun_hurtspeed_floor",
	"vg_fun_hurtspeed_classes",
	/* Explosives & projectiles (g_vg_fun_explosives.c). The party-panzer
	 * pattern is allowed too; maps write its rows with '+' because '/'
	 * is not a legal map value character (see the value check). */
	"vg_fun_kick",
	"vg_fun_kick_force",
	"vg_fun_kick_lift",
	"vg_fun_kick_range",
	"vg_fun_kick_angle",
	"vg_fun_kick_cooldown",
	"vg_fun_kick_owner",
	"vg_fun_kick_classes",
	"vg_fun_kick_teams",
	"vg_fun_partypanzer",
	"vg_fun_partypanzer_pattern",
	"vg_fun_partypanzer_spread",
	"vg_fun_partypanzer_damage",
	"vg_fun_partypanzer_max",
	"vg_fun_partypanzer_maxlive",
	"vg_fun_partypanzer_cooldown",
	"vg_fun_partypanzer_teams",
	"vg_fun_panzer_suicides",
	"vg_fun_panzer_medpack_count",
	"vg_fun_panzer_medpack_speed",
	"vg_fun_rocket_speed",
	"vg_fun_rocket_gravity",
	"vg_fun_rocket_guided",
	"vg_fun_rocket_guided_speed",
	"vg_fun_rocket_turnrate",
	"vg_fun_rocket_steer_delay",
	"vg_fun_rocket_homing_range",
	"vg_fun_rocket_homing_angle",
	"vg_fun_rocket_homing_warn",
	"vg_fun_rocket_maxsteered",
	"vg_fun_vulnerable",
	"vg_fun_vulnerable_health",
	"vg_fun_vulnerable_size",
	"vg_fun_vulnerable_splash",
	"vg_fun_vulnerable_team",
	"vg_fun_vulnerable_credit",
	"vg_fun_vulnerable_delay",
	"vg_fun_dynamite_time",
	"vg_fun_dynamite_chain",
	"vg_fun_dynamite_chain_radius",
	"vg_fun_dynamite_chain_delay",
	"vg_fun_dynamite_chain_unarmed",
	"vg_fun_dynamite_chain_team",
	/* Group C, v0.13.0 (g_vg_fun_sprees.c, g_vg_fun_insanity.c). The
	 * vg_fun_sprees_sound_* paths are NOT here: a map value may not
	 * contain '/', and which sound files play on a server is the
	 * operator's choice, not a map's. */
	"vg_fun_sprees",
	"vg_fun_sprees_step",
	"vg_fun_sprees_ended_min",
	"vg_fun_sprees_multikill_ms",
	"vg_fun_sprees_revive_step",
	"vg_fun_sprees_death_step",
	"vg_fun_sprees_print",
	"vg_fun_sprees_sounds",
	"vg_fun_sprees_maxpersec",
	"vg_fun_killerhp",
	"vg_fun_killerhp_unitspermetre",
	"vg_fun_fear",
	"vg_fun_fear_announce",
	"vg_fun_fear_xp",
	"vg_fun_instantspawn",
	"vg_fun_instantspawn_delay",
	"vg_fun_instantspawn_teams",
	"vg_fun_infiniteammo",
	"vg_fun_infiniteammo_explosives",
	"vg_fun_nocharge",
	"vg_fun_nocharge_classes",
	"vg_fun_nocharge_reserve",
	/* v0.25.0-dev2: a map may set its own fire-support budget (a big
	 * open map with many field ops may want more, a small one less). */
	"vg_fun_nocharge_firesupport",
	"vg_fun_crazygravity",
	"vg_fun_crazygravity_min",
	"vg_fun_crazygravity_max",
	"vg_fun_crazygravity_interval",
	"vg_fun_crazygravity_warn",
	"vg_fun_crazygravity_announce",
	"vg_fun_crazygravity_mindelta",
	"vg_fun_crazyspeed",
	"vg_fun_crazyspeed_min",
	"vg_fun_crazyspeed_max",
	"vg_fun_crazyspeed_interval",
	"vg_fun_damagexp",
	"vg_fun_classmod_carry",
	/* The server's own numbers (g_vg_tuning.c): a map may tune them for
	 * itself, e.g. weaker artillery on a small map. */
	"vg_fun_dmg_knife",
	"vg_fun_dmg_sten",
	"vg_fun_dmg_fg42",
	"vg_fun_dmg_fg42scope",
	"vg_fun_dmg_pistol",
	"vg_fun_dmg_smg",
	"vg_fun_dmg_mg",
	"vg_fun_dmg_emplaced",
	"vg_fun_dmg_rifle",
	"vg_fun_dmg_sniper",
	"vg_fun_dmg_flamer",
	"vg_fun_dmg_grenade",
	"vg_fun_radius_grenade",
	"vg_fun_dmg_riflenade",
	"vg_fun_radius_riflenade",
	"vg_fun_dmg_ppsh",
	"vg_fun_dmg_landmine",
	"vg_fun_radius_landmine",
	"vg_fun_dmg_satchel",
	"vg_fun_radius_satchel",
	"vg_fun_dmg_panzer",
	"vg_fun_radius_panzer",
	"vg_fun_dmg_mortar",
	"vg_fun_radius_mortar",
	"vg_fun_dmg_dynamite",
	"vg_fun_radius_dynamite",
	"vg_fun_dmg_airstrike",
	"vg_fun_radius_airstrike",
	"vg_fun_dmg_artillery",
	"vg_fun_radius_artillery",
	"vg_fun_headshot_min",
	"vg_fun_adrenaline_damage",
	"vg_fun_medicregen",
	"vg_fun_medicregen_high",
	"vg_fun_medicregen_pause",
	"vg_fun_cabinet_health",
	"vg_fun_cabinet_ammo",
	"vg_fun_stamina",
	"vg_fun_reflect",
	"vg_fun_reflect_weapons",
	"vg_fun_hitvolume",
	/* PPSh, bundle grenade (g_vg_fun_arsenal.c) */
	"vg_fun_ppsh",
	"vg_fun_ppsh_classes",
	"vg_fun_ppsh_teams",
	"vg_fun_ppsh_clip",
	"vg_fun_ppsh_ammo",
	"vg_fun_ppsh_rate",
	"vg_fun_bundle",
	"vg_fun_bundle_classes",
	"vg_fun_bundle_engineer",
	"vg_fun_bundle_heavy",
	"vg_fun_bundle_count",
	"vg_fun_bundle_cooldown",
	"vg_fun_bundle_damage",
	"vg_fun_bundle_radius",
	"vg_fun_bundle_vehicledamage",
	"vg_fun_bundle_tankdamage",
	/* shotgun, Molotov cocktail (g_vg_fun_arsenal.c), kinds of mines and
	 * grenades, poisoned knives, cool guns (g_vg_fun_kinds.c) */
	"vg_fun_shotgun",
	"vg_fun_shotgun_classes",
	"vg_fun_shotgun_teams",
	"vg_fun_shotgun_pellets",
	"vg_fun_shotgun_damage",
	"vg_fun_shotgun_spread",
	"vg_fun_shotgun_clip",
	"vg_fun_shotgun_ammo",
	"vg_fun_shotgun_rate",
	"vg_fun_shotgun_reload",
	"vg_fun_molotov",
	"vg_fun_molotov_classes",
	"vg_fun_molotov_count",
	"vg_fun_molotov_cooldown",
	"vg_fun_molotov_damage",
	"vg_fun_molotov_radius",
	"vg_fun_molotov_duration",
	"vg_fun_bouncemine",
	"vg_fun_bouncemine_classes",
	"vg_fun_bouncemine_max",
	"vg_fun_bouncemine_damage",
	"vg_fun_bouncemine_radius",
	"vg_fun_bouncemine_height",
	"vg_fun_gasmine",
	"vg_fun_gasmine_classes",
	"vg_fun_gasmine_max",
	"vg_fun_gasmine_damage",
	"vg_fun_gasmine_radius",
	"vg_fun_gasmine_duration",
	"vg_fun_gasmine_linger",
	"vg_fun_gasnade",
	"vg_fun_gasnade_classes",
	"vg_fun_gasnade_damage",
	"vg_fun_gasnade_radius",
	"vg_fun_gasnade_duration",
	"vg_fun_gasnade_linger",
	"vg_fun_noheat",
	"vg_fun_throwknives_poison",
	"vg_fun_throwknives_poison_time",
	/* the small play rules (bg_vg_rules.c); tests/rules compares the lists */
	"vg_fun_ff_landmines",
	"vg_fun_ff_tripmines",
	"vg_fun_ff_boost",
	"vg_fun_selfdamage",
	"vg_fun_playerdamage",
	"vg_fun_instagib_damage",
	"vg_fun_knife_gib",
	"vg_fun_gib_damage",
	"vg_fun_landmine_team",
	"vg_fun_tripmine_team",
	"vg_fun_dynamite_defuse",
	"vg_fun_dynamite_timer",
	"vg_fun_minespot",
	"vg_fun_medic_ownpacks",
	"vg_fun_medic_fullrevive",
	"vg_fun_medic_akimbo",
	"vg_fun_medic_smg",
	"vg_fun_medic_adrenaline",
	"vg_fun_adrenaline_charge",
	"vg_fun_airstrike_refund",
	"vg_fun_airstrike_teamblock",
	"vg_fun_airstrike_skill",
	"vg_fun_airstrike_notice",
	"vg_fun_airstrike_xp",
	"vg_fun_ammopack_helmet",
	"vg_fun_soldier_pistol",
	"vg_fun_soldier_smg",
	"vg_fun_smg_choice",
	"vg_fun_smg_rate",
	"vg_fun_mortar_size",
	"vg_fun_weapon_dropammo",
	"vg_fun_weapon_ammohint",
	"vg_fun_covert_spread",
	"vg_fun_satchel_switch",
	"vg_fun_disguise_damage",
	"vg_fun_disguise_splash",
	"vg_fun_disguise_seen",
	"vg_fun_disguise_loud",
	"vg_fun_disguise_mg",
	"vg_fun_disguise_any",
	"vg_fun_smoke_xp",
	"vg_fun_kill_charge",
	"vg_fun_kill_poisoned",
	"vg_fun_kill_max",
	"vg_fun_spawnshield",
	"vg_fun_spawnshield_fire",
	"vg_fun_teamchange_free",
	"vg_fun_objective_drops",
	"vg_fun_jump_stamina",
	"vg_fun_deathpack_speed",
	"vg_fun_goomba_team",
	"vg_fun_goomba_self",
	"vg_fun_goomba_gib",
	"vg_fun_revive_notice",
	"vg_fun_hitsound_wounded",
	"vg_fun_hitsound_blast",
	"vg_fun_hitsound_team",
	"vg_fun_kill_health",
	"vg_fun_deathnade",
	"vg_fun_switch_speed",
	"vg_fun_breath",
	"vg_fun_revive_all",
	"vg_fun_revive_all_health",
	"vg_fun_cabinet_refill",
	"vg_fun_disguise_voice",
	"vg_fun_health_soldier",
	"vg_fun_health_medic",
	"vg_fun_health_engineer",
	"vg_fun_health_fieldops",
	"vg_fun_health_covertops",
	"vg_fun_tank_wait",
	"vg_fun_spawntime_players",
	"vg_fun_spawntime_min",
	"vg_fun_grenade_warn",
	"vg_fun_artillery_warn",
	"vg_fun_wounded_names",
	"vg_fun_ammo_view",
	/* danger zones (g_vg_fun_zones.c) */
	"vg_fun_dangerzones",
	"vg_fun_dangerzones_team",
	"vg_fun_dangerzones_time",
	"vg_fun_dangerzones_radius",
	"vg_fun_dangerzones_compost",
	/* Fun: items & classes (agent A, g_vg_fun_a.c): every gameplay
	 * value of the group; ranges are clamped where they are read. */
	"vg_fun_drop",
	"vg_fun_drop_weapons",
	"vg_fun_drop_cooldown",
	"vg_fun_drop_self_grace",
	"vg_fun_drop_teamonly",
	"vg_fun_drop_lifetime",
	"vg_fun_drop_nades",
	"vg_fun_drop_clips",
	"vg_fun_drop_max",
	"vg_fun_drop_perplayer",
	"vg_fun_bothsmg",
	"vg_fun_pickany",
	"vg_fun_pickany_classes",
	"vg_fun_pickany_weapons",
	"vg_fun_packthrow",
	"vg_fun_packthrow_pitch",
	"vg_fun_packthrow_up",
	"vg_fun_packthrow_packs",
	"vg_fun_adrenshare",
	"vg_fun_adrenshare_range",
	"vg_fun_adrenshare_duration",
	"vg_fun_adrenshare_self",
	"vg_fun_adrenshare_xp",
	"vg_fun_classsteal",
	"vg_fun_classsteal_ms",
	"vg_fun_classsteal_classes",
	"vg_fun_classsteal_ammo",
	"vg_fun_classsteal_keep",
	"vg_fun_classsteal_charge",
	"vg_fun_classsteal_limits",
	"vg_fun_livesteal",
	"vg_fun_livesteal_ms",
	"vg_fun_livesteal_range",
	"vg_fun_livesteal_cone",
	"vg_fun_livesteal_cooldown",
	"vg_fun_livesteal_notify",
	"vg_fun_livesteal_xp",
	/* Fun-mode Venom (v0.14.0, g_vg_fun_venom.c). A map may switch it
	 * on and tune it; it still only works when the server has the
	 * Venom assets (vg_fun_venom_available, deliberately not listed:
	 * it is the answer of a file check, not a setting). */
	"vg_fun_venom",
	"vg_fun_venom_spinup",
	"vg_fun_venom_spindown",
	"vg_fun_venom_firerate",
	"vg_fun_venom_damage",
	"vg_fun_venom_spread",
	"vg_fun_venom_clip",
	"vg_fun_venom_ammo",
	"vg_fun_venom_heat",
	"vg_fun_venom_heat_time",
	"vg_fun_venom_cooldown",
	"vg_fun_venom_heat_recovery",
	/* Fun-mode trip mine (v0.15.0, g_vg_fun_tripmine.c): every tunable,
	 * so a map can e.g. switch trip mines on for a corridor map or make
	 * the wire shorter; vg_fun_tripmines_assets (read-only) is no
	 * setting and deliberately not listed. */
	"vg_fun_tripmines",
	"vg_fun_tripmines_classes",
	"vg_fun_tripmines_arm",
	"vg_fun_tripmines_wire",
	"vg_fun_tripmines_damage",
	"vg_fun_tripmines_radius",
	"vg_fun_tripmines_delay",
	"vg_fun_tripmines_per_player",
	"vg_fun_tripmines_per_team",
	"vg_fun_tripmines_wire_visible",
	"vg_fun_tripmines_charge",
	"vg_fun_tripmines_pliers",
	/* Hide 'n Seek (v0.16.0, g_vg_fun_hns.c): every numeric setting and
	 * the two loadout words, so a map can be a Hide 'n Seek map
	 * ("vg_fun_hns 1", longer hide time for a big map, ...). Not the
	 * taunt sound: which sound file plays is the operator's choice,
	 * like the spree sounds. Kept in the order of bg_vg_hns.c's table
	 * (tests/funmap checks every table row is listed). */
	"vg_fun_hns",
	"vg_fun_hns_hidetime",
	"vg_fun_hns_seektime",
	"vg_fun_hns_endtime",
	"vg_fun_hns_maxrounds",
	"vg_fun_hns_minplayers",
	"vg_fun_hns_seekers",
	"vg_fun_hns_seekerteam",
	"vg_fun_hns_swap",
	"vg_fun_hns_infect",
	"vg_fun_hns_found_delay",
	"vg_fun_hns_seeker_respawn",
	"vg_fun_hns_blind",
	"vg_fun_hns_hider_speed",
	"vg_fun_hns_seeker_speed",
	"vg_fun_hns_hider_tools",
	"vg_fun_hns_taunt",
	"vg_fun_hns_taunt_interval",
	"vg_fun_hns_taunt_start",
	"vg_fun_hns_ping_time",
	"vg_fun_hns_xp_find",
	"vg_fun_hns_xp_survive",
	"vg_fun_hns_survive_interval",
	"vg_fun_hns_xp_round",
	"vg_fun_hns_xp_seekwin",
	"vg_fun_hns_bots",
	/* v0.17.1 hider cam: a map with long sight lines may want it off or
	 * mode 1 only, a maze map may allow mode 2 with longer looks. */
	"vg_fun_hns_hidecam",
	"vg_fun_hns_hidecam_cooldown",
	"vg_fun_hns_hidecam_time",
	/* v0.22.0 map clock (bg_vg_mode.h): a map built for Hide 'n Seek may
	 * want its own map time ("-1" keep, "0" none, N minutes); "-" and
	 * digits pass the value check below. Same for every mode below. */
	"vg_fun_hns_maptime",
	"vg_fun_hns_hider_weapon",
	"vg_fun_hns_seeker_weapon",
	/* v0.18.0 game-mode framework (g_vg_mode.c): a map can name the mode
	 * it was built for ("vg_mode hns") or insist on the normal game
	 * ("vg_mode none"). Not a vg_fun_* name, but a fun setting all the
	 * same: read through vg_Fun_GetString / vg_FunMap_Lookup, so cup
	 * servers never see it. Mode names use only [a-z0-9-], which the
	 * value check below allows. */
	"vg_mode",
	/* Gun Game (g_vg_mode_gungame.c): every setting of the mode, so a
	 * map built for it can bring its own rules (a short ladder for a
	 * small map, more kills per step, ...). The ladder must use '+'
	 * between the weapon words ("mp40+thompson+knife", at most 31
	 * characters): map values allow no blanks or commas (value check
	 * below), and the ladder parser accepts '+' for exactly this. */
	"vg_mode_gungame_ladder",
	"vg_mode_gungame_killsperstep",
	"vg_mode_gungame_knifesteal",
	"vg_mode_gungame_suicidedemote",
	"vg_mode_gungame_spawnprotect",
	"vg_mode_gungame_refill",
	"vg_mode_gungame_ammoregen",
	"vg_mode_gungame_freecharge",
	"vg_mode_gungame_classtools",
	"vg_mode_gungame_teamwin",
	"vg_mode_gungame_rounds",
	"vg_mode_gungame_respawn",
	"vg_mode_gungame_preptime",
	"vg_mode_gungame_endtime",
	"vg_mode_gungame_minplayers",
	"vg_mode_gungame_maptime",
	/* Zombie (g_vg_mode_zombie.c): every setting of the mode, so a map
	 * built for it brings its own balance (a short round on a small map,
	 * tougher zombies on a wide one). The human loadout is one word of
	 * the weapon-war list ("class", "smg", "pistol", ...), which the
	 * value check below allows. */
	"vg_mode_zombie_first",
	"vg_mode_zombie_firstpct",
	"vg_mode_zombie_team",
	"vg_mode_zombie_health",
	"vg_mode_zombie_speed",
	"vg_mode_zombie_jump",
	"vg_mode_zombie_damage",
	"vg_mode_zombie_respawn",
	"vg_mode_zombie_infectdelay",
	"vg_mode_zombie_roundtime",
	"vg_mode_zombie_rounds",
	"vg_mode_zombie_preptime",
	"vg_mode_zombie_endtime",
	"vg_mode_zombie_minplayers",
	"vg_mode_zombie_tint",
	"vg_mode_zombie_xp_survive",
	"vg_mode_zombie_xp_infect",
	"vg_mode_zombie_xp_zombiewin",
	"vg_mode_zombie_maptime",
	"vg_mode_zombie_humanweapon",
	/* Trickjump (g_vg_mode_trickjump.c): every setting, so a jump map
	 * brings its own rules (fall damage on for a "no falling" map, more
	 * save slots for a long course, a loadout word for rocket jumps).
	 * The zones are NOT map keys: they live in trickjump/<map>.vgtj. */
	"vg_mode_trickjump_falldamage",
	"vg_mode_trickjump_selfdamage",
	"vg_mode_trickjump_saveslots",
	"vg_mode_trickjump_savecooldown",
	"vg_mode_trickjump_loadcooldown",
	"vg_mode_trickjump_saveground",
	"vg_mode_trickjump_cporder",
	"vg_mode_trickjump_cprequired",
	"vg_mode_trickjump_markers",
	"vg_mode_trickjump_stamina",
	"vg_mode_trickjump_bots",
	"vg_mode_trickjump_zonesize",
	"vg_mode_trickjump_zoneheight",
	"vg_mode_trickjump_toplist",
	"vg_mode_trickjump_announce",
	"vg_mode_trickjump_maptime",
	"vg_mode_trickjump_ghost",
	"vg_mode_trickjump_loadout",
	/* Last Man Standing (g_vg_mode_lms.c): every setting, so a map
	 * built for it brings its own pace (a short hurry-up on a small map,
	 * the team variant on a map with two clear halves). The loadout is
	 * a weapon-war word, which the value check allows. */
	"vg_mode_lms_teams",
	"vg_mode_lms_lives",
	"vg_mode_lms_respawn",
	"vg_mode_lms_revivetime",
	"vg_mode_lms_roundtime",
	"vg_mode_lms_hurryup",
	"vg_mode_lms_hurrydamage",
	"vg_mode_lms_hurrytick",
	"vg_mode_lms_rounds",
	"vg_mode_lms_preptime",
	"vg_mode_lms_endtime",
	"vg_mode_lms_minplayers",
	"vg_mode_lms_xp_kill",
	"vg_mode_lms_xp_survive",
	"vg_mode_lms_xp_win",
	"vg_mode_lms_maptime",
	"vg_mode_lms_weapon",
	/* 1v1 Duel (g_vg_mode_duel.c): every setting. The two fixed spawn
	 * points are the reason a duel map has settings at all: a mapper
	 * places the duelists in his arena ("x+y+z+yaw" - map values allow
	 * no blanks, the parser takes '+' as a separator). */
	"vg_mode_duel_wins",
	"vg_mode_duel_rotation",
	"vg_mode_duel_countdown",
	"vg_mode_duel_roundtime",
	"vg_mode_duel_endtime",
	"vg_mode_duel_matchend",
	"vg_mode_duel_matches",
	"vg_mode_duel_spawndist",
	"vg_mode_duel_xp_round",
	"vg_mode_duel_xp_match",
	"vg_mode_duel_maptime",
	"vg_mode_duel_weapon",
	"vg_mode_duel_spawn1",
	"vg_mode_duel_spawn2",
	/* One in the Chamber (g_vg_mode_oitc.c, v0.22.0): every setting, so
	 * a map can tune lives, bullets and the clock for its size (a small
	 * arena wants fewer lives, a big map a longer round). */
	"vg_mode_oitc_lives",
	"vg_mode_oitc_respawn",
	"vg_mode_oitc_roundtime",
	"vg_mode_oitc_hurryup",
	"vg_mode_oitc_hurrydamage",
	"vg_mode_oitc_hurrytick",
	"vg_mode_oitc_rounds",
	"vg_mode_oitc_preptime",
	"vg_mode_oitc_endtime",
	"vg_mode_oitc_minplayers",
	"vg_mode_oitc_bullets",
	"vg_mode_oitc_refund",
	"vg_mode_oitc_knife",
	"vg_mode_oitc_headshot",
	"vg_mode_oitc_xp_kill",
	"vg_mode_oitc_xp_win",
	"vg_mode_oitc_maptime",
	"vg_mode_oitc_weapon",
	/* Juggernaut (g_vg_mode_juggernaut.c): every setting of the mode, so
	 * a map can tune the buffs, the scoring and the heavy weapon for its
	 * size (a cramped arena wants a slower, less tanky Juggernaut; a big
	 * open map a faster one and a higher win score). */
	/* Team Deathmatch (g_vg_mode_tdm.c) */
	"vg_mode_tdm_type",
	"vg_mode_tdm_score",
	"vg_mode_tdm_objective",
	"vg_mode_tdm_negative",
	"vg_mode_tdm_selfkill",
	"vg_mode_tdm_mapvote",
	"vg_mode_tdm_maptime",
	/* Deathmatch (g_vg_mode_dm.c) */
	"vg_mode_dm_score",
	"vg_mode_dm_negative",
	"vg_mode_dm_respawn",
	"vg_mode_dm_selfkill",
	"vg_mode_dm_mapvote",
	"vg_mode_dm_maptime",
	"vg_mode_jug_health",
	"vg_mode_jug_dmg_taken",
	"vg_mode_jug_dmg_dealt",
	"vg_mode_jug_speed",
	"vg_mode_jug_score_sec",
	"vg_mode_jug_score_kill",
	"vg_mode_jug_bounty",
	"vg_mode_jug_winscore",
	"vg_mode_jug_startdelay",
	"vg_mode_jug_minplayers",
	"vg_mode_jug_maptime",
	"vg_mode_jug_weapon",
	/* Freeze Tag (g_vg_mode_freezetag.c): every setting of the mode, so
	 * a map can tune the thaw (a big map wants a longer auto-thaw or the
	 * thaw spot at the spawn, a cramped one a shorter round clock), the
	 * loadout and the round limits for its size and layout. */
	"vg_mode_ft_rounds",
	"vg_mode_ft_wins",
	"vg_mode_ft_roundtime",
	"vg_mode_ft_suddendeath",
	"vg_mode_ft_timewin",
	"vg_mode_ft_preptime",
	"vg_mode_ft_endtime",
	"vg_mode_ft_minplayers",
	"vg_mode_ft_maptime",
	"vg_mode_ft_thawtime",
	"vg_mode_ft_thawradius",
	"vg_mode_ft_thawsight",
	"vg_mode_ft_thawstack",
	"vg_mode_ft_thawmax",
	"vg_mode_ft_thawdecay",
	"vg_mode_ft_autothaw",
	"vg_mode_ft_thawhealth",
	"vg_mode_ft_thawprotect",
	"vg_mode_ft_thawspot",
	"vg_mode_ft_syringe",
	"vg_mode_ft_syringeboost",
	"vg_mode_ft_hazard",
	"vg_mode_ft_hazarddelay",
	"vg_mode_ft_frozenview",
	"vg_mode_ft_latejoin",
	"vg_mode_ft_mines",
	"vg_mode_ft_airstrikes",
	"vg_mode_ft_teamdamage",
	"vg_mode_ft_cleanup",
	"vg_mode_ft_xp_thaw",
	"vg_mode_ft_xp_win",
	"vg_mode_ft_xp_survive",
	"vg_mode_ft_tint",
	"vg_mode_ft_markers",
	"vg_mode_ft_weapon",
	/* Blueprint (g_vg_mode_blueprint.c): every setting of the mode, so a
	 * map can tune the race for its size and routes (a long haul wants a
	 * shorter tick or a bigger carry, a small map a shorter race clock;
	 * the soak logs show per layout what to change). The layout itself
	 * (Foundry, sites, bases) is NOT here: coordinates need the
	 * blueprint/<map>.vgbp file (values here are < 32 characters of
	 * [A-Za-z0-9.+-], right for tuning, wrong for coordinates). The
	 * phase-2 cvars (_stopwatch, _swtime, _solid) are not registered yet,
	 * so they are not listed either. */
	"vg_mode_bp_rounds",
	"vg_mode_bp_wins",
	"vg_mode_bp_roundtime",
	"vg_mode_bp_overtime",
	"vg_mode_bp_preptime",
	"vg_mode_bp_endtime",
	"vg_mode_bp_minplayers",
	"vg_mode_bp_maptime",
	"vg_mode_bp_nosites",
	"vg_mode_bp_respawn",
	"vg_mode_bp_spawns",
	"vg_mode_bp_spawnradius",
	"vg_mode_bp_stages",
	"vg_mode_bp_cost",
	"vg_mode_bp_coststep",
	"vg_mode_bp_buildtime",
	"vg_mode_bp_buildstep",
	"vg_mode_bp_buildstack",
	"vg_mode_bp_buildmax",
	"vg_mode_bp_chargecost",
	"vg_mode_bp_builddecay",
	"vg_mode_bp_powerbuild",
	"vg_mode_bp_powertime",
	"vg_mode_bp_powercost",
	"vg_mode_bp_satchel",
	"vg_mode_bp_dynamite",
	"vg_mode_bp_knockdown",
	"vg_mode_bp_sabotagecd",
	"vg_mode_bp_sabotagefloor",
	"vg_mode_bp_sabotagemargin",
	"vg_mode_bp_tick",
	"vg_mode_bp_stockmax",
	"vg_mode_bp_capturetime",
	"vg_mode_bp_capturedecay",
	"vg_mode_bp_contestpause",
	"vg_mode_bp_carry",
	"vg_mode_bp_pickupms",
	"vg_mode_bp_killdrop",
	"vg_mode_bp_killdropprot",
	"vg_mode_bp_killdropmode",   /* appended setting: when a kill drops (0/1/2) */
	"vg_mode_bp_droplife",
	"vg_mode_bp_dropmax",
	"vg_mode_bp_carrytimeout",
	"vg_mode_bp_carryspeed",
	"vg_mode_bp_catchup",
	"vg_mode_bp_catchupmax",
	"vg_mode_bp_supplyboost",
	"vg_mode_bp_supplytime",
	"vg_mode_bp_supplycap",
	"vg_mode_bp_siteradius",
	"vg_mode_bp_foundryradius",
	"vg_mode_bp_zoneheight",
	"vg_mode_bp_mines",
	"vg_mode_bp_airstrikes",
	"vg_mode_bp_cleanup",
	"vg_mode_bp_xp_build",
	"vg_mode_bp_xp_haul",
	"vg_mode_bp_xp_sabotage",
	"vg_mode_bp_xp_capture",
	"vg_mode_bp_xp_save",
	"vg_mode_bp_xp_win",
	"vg_mode_bp_markers",
	"vg_mode_bp_carriervisible",
	"vg_mode_bp_victorycam",
	"vg_mode_bp_weapon"
};

#define VG_FUNMAP_WL_COUNT ((int)(sizeof(s_whitelist) / sizeof(s_whitelist[0])))

/**
 * @brief ASCII case-insensitive string compare (no locale, no SDK).
 *        Returns 0 when equal, like Q_stricmp.
 */
static int vg_FMC_Stricmp(const char *a, const char *b)
{
	int ca, cb;

	do
	{
		ca = (unsigned char)*a++;
		cb = (unsigned char)*b++;
		if (ca >= 'A' && ca <= 'Z')
		{
			ca += 'a' - 'A';
		}
		if (cb >= 'A' && cb <= 'Z')
		{
			cb += 'a' - 'A';
		}
		if (ca != cb)
		{
			return ca - cb;
		}
	}
	while (ca);

	return 0;
}

/** @brief Bounded copy that always terminates (strncpy does not). */
static void vg_FMC_Copy(char *dst, const char *src, int size)
{
	int n = (int)strlen(src);

	if (n > size - 1)
	{
		n = size - 1;
	}
	memcpy(dst, src, (size_t)n);
	dst[n] = '\0';
}

/**
 * @brief v0.21.0: the settings of game modes written in Lua. A Lua mode
 *        may only declare cvars named vg_lua_* (g_vg_lua.c,
 *        bg_vg_luamode.h), so the whole prefix can be map-settable
 *        without a list: whatever a map writes there can only reach
 *        cvars that exist for Lua scripts, never g_*, sv_* or rcon. The
 *        rest must be [a-z0-9_] (any case on input) and the key must fit
 *        the table; the canonical spelling is lower case (Lua cvar names
 *        are lower case). Returns a static copy (callers copy it at once),
 *        NULL when key is no such name.
 */
static const char *vg_FMC_LuaKey(const char *key)
{
	static char canon[VG_FUNMAP_KEY_MAX];
	static const char prefix[] = "vg_lua_";
	int         n;

	for (n = 0; key[n]; n++)
	{
		char c = key[n];

		if (c >= 'A' && c <= 'Z')
		{
			c = (char)(c + ('a' - 'A'));
		}
		if (n >= VG_FUNMAP_KEY_MAX - 1)
		{
			return NULL;   /* too long for the table */
		}
		if (n < (int)sizeof(prefix) - 1 ? c != prefix[n]
		    : !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return NULL;
		}
		canon[n] = c;
	}
	if (n <= (int)sizeof(prefix) - 1)
	{
		return NULL;   /* the bare prefix (or less) names nothing */
	}
	canon[n] = '\0';
	return canon;
}

const char *vg_FunMapCore_CanonicalKey(const char *key)
{
	int i;

	if (!key)
	{
		return NULL;
	}
	for (i = 0; i < VG_FUNMAP_WL_COUNT; i++)
	{
		if (vg_FMC_Stricmp(key, s_whitelist[i]) == 0)
		{
			return s_whitelist[i];
		}
	}
	return vg_FMC_LuaKey(key);
}

int vg_FunMapCore_WhitelistCount(void)
{
	return VG_FUNMAP_WL_COUNT;
}

const char *vg_FunMapCore_WhitelistName(int i)
{
	if (i < 0 || i >= VG_FUNMAP_WL_COUNT)
	{
		return NULL;
	}
	return s_whitelist[i];
}

int vg_FunMapCore_ValueOk(const char *value)
{
	int n = 0;

	if (!value || !value[0])
	{
		/* Empty is refused: a map turning a feature off should say so
		 * explicitly ("0", or "off" for vg_fun_weaponwar). An empty
		 * value would read as 0 for the numeric settings, which is a
		 * silent and often wrong meaning (e.g. gib_health 0). */
		return 0;
	}
	for (; *value; value++, n++)
	{
		char c = *value;

		if (n >= VG_FUNMAP_VALUE_MAX - 1)
		{
			return 0;   /* too long */
		}
		/* Numbers ("400", "-175", "38.75", "+1") and weapon-war words
		 * only. No '^' (colour codes in logs), no '\\' or '"' (info
		 * strings), no ';' or whitespace (console/log injection). */
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
		      || c == '.' || c == '-' || c == '+'))
		{
			return 0;
		}
	}
	return 1;
}

void vg_FunMapCore_Clear(vg_funmap_table_t *t)
{
	memset(t, 0, sizeof(*t));
}

const vg_funmap_entry_t *vg_FunMapCore_Find(const vg_funmap_table_t *t, const char *key)
{
	int i;

	for (i = 0; i < t->count; i++)
	{
		if (vg_FMC_Stricmp(t->entry[i].key, key) == 0)
		{
			return &t->entry[i];
		}
	}
	return NULL;
}

int vg_FunMapCore_Set(vg_funmap_table_t *t, const char *key, const char *value, int source)
{
	const char        *canon = vg_FunMapCore_CanonicalKey(key);
	vg_funmap_entry_t *e;
	int                i;

	if (!canon)
	{
		return VG_FUNMAP_BAD_KEY;
	}
	if (!vg_FunMapCore_ValueOk(value))
	{
		return VG_FUNMAP_BAD_VALUE;
	}

	/* Same key again (also from the other source): replace in place so
	 * the order of first appearance stays stable for the log line. */
	for (i = 0; i < t->count; i++)
	{
		e = &t->entry[i];
		if (strcmp(e->key, canon) == 0)
		{
			vg_FMC_Copy(e->value, value, sizeof(e->value));
			e->source = source;
			return VG_FUNMAP_REPLACED;
		}
	}

	if (t->count >= VG_FUNMAP_MAX_ENTRIES)
	{
		return VG_FUNMAP_FULL;
	}
	e = &t->entry[t->count++];
	vg_FMC_Copy(e->key, canon, sizeof(e->key));
	vg_FMC_Copy(e->value, value, sizeof(e->value));
	e->source = source;
	return VG_FUNMAP_OK;
}

/** @brief Space or tab (the only separators the sidecar knows). */
static int vg_FMC_IsBlank(char c)
{
	return c == ' ' || c == '\t';
}

/**
 * @brief Read one word from *p (up to blank / end of line) into out,
 *        or a "quoted" word. Returns 0 if the word does not fit or a
 *        quote is not closed on this line. *p is left after the word.
 */
static int vg_FMC_Word(const char **p, const char *end, char *out, int size)
{
	const char *s = *p;
	int         n = 0;
	int         quoted = 0;

	if (s < end && *s == '"')
	{
		quoted = 1;
		s++;
	}
	while (s < end)
	{
		if (quoted ? (*s == '"') : vg_FMC_IsBlank(*s))
		{
			break;
		}
		if (n >= size - 1)
		{
			return 0;
		}
		out[n++] = *s++;
	}
	out[n] = '\0';
	if (quoted)
	{
		if (s >= end || *s != '"')
		{
			return 0;   /* unterminated quote */
		}
		s++;
	}
	*p = s;
	return 1;
}

/** @brief Is the rest of the line empty or a '#' / '//' comment? */
static int vg_FMC_RestIsEmpty(const char *s, const char *end)
{
	while (s < end && vg_FMC_IsBlank(*s))
	{
		s++;
	}
	if (s >= end || *s == '#')
	{
		return 1;
	}
	return (end - s >= 2 && s[0] == '/' && s[1] == '/') ? 1 : 0;
}

int vg_FunMapCore_ParseText(vg_funmap_table_t *t, const char *text, int source,
                            vg_funmap_reject_fn reject, void *ctx)
{
	const char *line = text;
	int         lineNo = 0;
	int         accepted = 0;

	while (line && *line)
	{
		const char *end = line;
		const char *p;
		/* Words are read into buffers larger than the limits, so an
		 * over-long key/value is reported as BAD_KEY / BAD_VALUE by
		 * vg_FunMapCore_Set instead of being silently cut. */
		char key[VG_FUNMAP_KEY_MAX * 2];
		char value[VG_FUNMAP_VALUE_MAX * 2];
		int  result;

		lineNo++;
		while (*end && *end != '\n')
		{
			end++;
		}
		p = line;
		/* Next line starts after the '\n' (or at the final NUL). */
		line = *end ? end + 1 : end;
		/* Drop the CR of CR LF files. */
		if (end > p && end[-1] == '\r')
		{
			end--;
		}

		while (p < end && vg_FMC_IsBlank(*p))
		{
			p++;
		}
		if (vg_FMC_RestIsEmpty(p, end))
		{
			continue;   /* blank or comment line */
		}

		key[0]   = '\0';
		value[0] = '\0';
		if (!vg_FMC_Word(&p, end, key, sizeof(key)))
		{
			if (reject)
			{
				reject(ctx, lineNo, "", VG_FUNMAP_BAD_KEY);
			}
			continue;
		}
		while (p < end && vg_FMC_IsBlank(*p))
		{
			p++;
		}
		if (p >= end || !vg_FMC_Word(&p, end, value, sizeof(value))
		    || !vg_FMC_RestIsEmpty(p, end))
		{
			/* No value, broken quote or a third word: we do not guess
			 * what the author meant. */
			if (reject)
			{
				reject(ctx, lineNo, key, VG_FUNMAP_BAD_LINE);
			}
			continue;
		}

		result = vg_FunMapCore_Set(t, key, value, source);
		if (result == VG_FUNMAP_OK || result == VG_FUNMAP_REPLACED)
		{
			accepted++;
		}
		else if (reject)
		{
			reject(ctx, lineNo, key, result);
		}
	}
	return accepted;
}

const char *vg_FunMapCore_ResultName(int result)
{
	switch (result)
	{
	case VG_FUNMAP_OK:        return "ok";
	case VG_FUNMAP_REPLACED:  return "replaced";
	case VG_FUNMAP_BAD_KEY:   return "not a map-settable fun setting";
	case VG_FUNMAP_BAD_VALUE: return "bad value (1-31 chars of A-Z a-z 0-9 . + -)";
	case VG_FUNMAP_FULL:      return "too many settings";
	case VG_FUNMAP_BAD_LINE:  return "expected: key value";
	default:                  return "unknown";
	}
}
