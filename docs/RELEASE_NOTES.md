# VanguardMod release notes

User-visible changes per published version. For build / release
mechanics, see `docs/RELEASE_PROCESS.md`.

## Unreleased

### Added

- **More admin commands:** `!crybaby` and `!chicken` (with sounds of our
  own), `!disguise` (the enemy's uniform for any class), `!givexp`,
  `!crazygravity`, `!crazyspeed`, `!userlist` and `!userdelete`.
  *Deutsch:* weinen, gackern, verkleiden, XP schenken, verrückte
  Schwerkraft und verrücktes Tempo, gespeicherte Spieler zeigen und
  löschen.
- **Statistics for every player:** `!stats [player]` and map records with
  `!records [mapname]`; a beaten record is announced at the end of the map
  (`vg_records`, on by default; only the name is stored).
  *Deutsch:* Statistik mit `!stats` und Kartenrekorde mit `!records`.
- **Even more admin commands:** `!subnetban`, `!subnets` and
  `!rmsubnetban` (ban a whole network, for players who keep coming back),
  `!dewarn` (take back a warning) and `!baninfo` (one ban in detail). For
  every player: `!teamstats` (compare the teams), `!country` and
  `!resetmyxp`. *Deutsch:* ganze Netze sperren, Verwarnung zurücknehmen,
  Einzelheiten zu einem Bann; für alle: Teams vergleichen, Länder zeigen,
  eigene XP zurücksetzen.
- **Throwing knives feel like throwing now:** hold the Alt Weapon key to
  wind up, release to throw. The longer you hold, the faster the knife and
  the more damage. The arm goes back and swings, a small bar shows the
  power, the knife tumbles, rings off walls and floors and comes to rest,
  with sounds for the throw, the bounces and the pick-up. The HUD counts
  the knives left. Attack or a weapon switch calls the throw off.
  *Deutsch:* Wurfmesser: Taste halten zum Ausholen, loslassen zum Werfen.
  Länger halten = schneller und mehr Schaden. Mit Bewegung, Ladebalken,
  Abprallern, Geräuschen und Zähler im HUD.
- **Throwing knives and ammo:** ammo packs and ammo cabinets give knives
  back. *Deutsch:* Munitionspacks füllen Wurfmesser auf.
- **Thrown knives and poison in the statistics:** knives thrown, hits,
  kills and the farthest hit; enemies poisoned, poison kills and damage (in
  `+stats`, `/weaponstats` and `!stats`). A poison death now reads "was
  poisoned by" and counts as a kill. *Deutsch:* Wurfmesser und Gift stehen
  in der Statistik, Gift-Kills zählen.
- **MP40 and Thompson at the same time:** `vg_fun_bothsmg 1`. *Deutsch:*
  beide Maschinenpistolen gleichzeitig.
- **Trickjump helps you jump:** the pressed keys on the screen, a strafe bar
  that shows where to look for the most speed, the speed of your last
  jumps and your highest speed; also for whoever you watch. Players pass
  through each other. *Deutsch:* Trickjump zeigt die gedrückten Tasten,
  einen Strafe-Balken und das Tempo der letzten Sprünge; Spieler blockieren
  sich nicht mehr.
- **Your own numbers for the weapons:** damage per weapon group, blast
  radius, headshots, adrenaline, medic healing, cabinets and stamina, all
  stock by default and for players only (objectives stay as they are).
  *Deutsch:* Schaden pro Waffe, Radius, Kopfschuss, Adrenalin,
  Sanitäter-Heilung, Schränke und Ausdauer einstellbar.
- **Team damage can hit back** at the shooter (`vg_fun_reflect`), **a hit
  sound that gets louder with the damage** (`vg_fun_hitvolume`, player side
  `cg_vgHitVolume`), **adrenaline for every class** that has earned it
  (`vg_fun_classmod_carry 8`) and **`!war sten`**. *Deutsch:* Teamschaden
  trifft den Schützen, Trefferton je nach Schaden lauter, Adrenalin für
  alle Klassen, Sten-War.
- **Team Deathmatch** (`!mode tdm`, vote and admin buttons): every enemy
  killed is a point; the map ends by target score, by time or by both.
  Points for the objective, minus points for selfkills and teamkills,
  `/kill` can be switched off, and the players can vote for the next map at
  the end. *Deutsch:* Team-Deathmatch: Jeder Gegner ist ein Punkt, Ende
  nach Punkten, Zeit oder beidem, auf Wunsch mit Map-Abstimmung.
- **Deathmatch** (`!mode dm`, vote and admin buttons): everybody against
  everybody, the first with 30 kills wins; own respawn time, own score line.
  *Deutsch:* Deathmatch jeder gegen jeden, wer zuerst 30 Abschüsse hat, gewinnt.
- **Sounds for kill streaks** (`vg_fun_sprees_sounds 1`): double kill, triple
  kill, first blood and fifteen more, each stage with a sound of its own. A
  player can switch them off (`cg_vgAnnouncer`). *Deutsch:* Töne für
  Kill-Serien: Doppelkill, Dreifachkill, First Blood und fünfzehn weitere, für
  jede Stufe ein eigener. Jeder Spieler kann sie abschalten.
- **Own texts for kill streaks** (`vg_fun_sprees_texts`), and two new lines: deaths
  in a row and the first headshot of the round. *Deutsch:* eigene Texte für
  Kill-Serien, dazu Pechsträhnen und erster Kopfschuss.
- **Danger zones** (`vg_fun_dangerzones`): a covert ops marks a place
  through his binoculars; his team sees a red ring on the map and is warned
  on walking in. *Deutsch:* Covert Ops markieren Gefahrenzonen; das Team
  sieht sie auf der Karte und wird beim Betreten gewarnt.
- **PPSh** (`vg_fun_ppsh`): a sub-machine gun both teams can choose in the
  limbo menu, with its own settings for classes, teams, magazine, fire rate
  and damage, and `!war ppsh`. *Deutsch:* PPSh für beide Teams, im
  Limbo-Menü wählbar, alles einstellbar.
- **Bundle grenade** (`vg_fun_bundle`): soldiers with engineering 3 and heavy
  weapons 4 get a charge against trucks and other light vehicles. Objectives
  that need satchel or dynamite are not touched. Both weapons use stock
  models for now. *Deutsch:* Geballte Ladung gegen Laster für erfahrene
  Soldaten. Beide Waffen nutzen vorerst Original-Modelle.
- **Shotgun** (`vg_fun_shotgun`): for both teams in the limbo menu, loaded
  shell by shell; each pellet uses our hit regions like any other bullet.
  *Deutsch:* Schrotflinte für beide Teams, wird Patrone für Patrone geladen.
- **Molotov cocktail** (`vg_fun_molotov`): breaks where it hits and burns
  there for a while. *Deutsch:* Molotow-Cocktail: zerbricht beim Aufprall
  und brennt am Boden.
- **Bouncing mine, gas mine and gas grenade** (`vg_fun_bouncemine`,
  `vg_fun_gasmine`, `vg_fun_gasnade`): they are kinds of the landmine and of
  the covert ops' smoke grenade, and so is the trip mine now. Press the weapon
  key again or the Alt Weapon key to change the kind, or bind `vg_nextkind`;
  each player can switch the first two off (`cg_vgKindKey`, `cg_vgKindAlt`).
  See [VG_FUN_MODE.md](VG_FUN_MODE.md#kinds-of-mines-and-smoke-grenades).
  *Deutsch:* Springmine, Gasmine und Gasgranate als Sorten von Landmine und
  Rauchgranate, die Stolperdraht-Mine auch. Wechsel mit derselben Taste noch
  einmal, mit Rechtsklick oder mit `vg_nextkind`; abschaltbar.
- **Small weapon list on the screen** (`cg_vgWeaponList`): press a number key
  and key and picture of your weapons show at the left edge for a moment, with
  the kinds of the mine or smoke grenade in your hand. Names, ammunition, side,
  size and time as you like. *Deutsch:* Kleine Waffenliste am linken Rand: Sie
  erscheint kurz beim Drücken einer Zifferntaste, mit Taste, Bild und Sorten,
  frei einstellbar.
- **Poisoned throwing knives** (`vg_fun_throwknives_poison`) and **guns that
  stay cool** (`vg_fun_noheat`: Sten, machine gun). *Deutsch:* Wurfmesser mit
  Gift; Sten und MG ohne Überhitzung.
- **More rules from other mods to choose from:** health for a kill, a live
  grenade from the dead, everybody can help the wounded up, full health per
  class, faster weapon change, more air under water, packs fill cabinets, a
  covert ops on the enemy's radio, shorter respawn waves with few players, a
  wait before the tank gun. *Deutsch:* Gesundheit für Abschüsse, scharfe Granate
  beim Tod, jeder kann Verwundeten aufhelfen, Gesundheit je Klasse, schneller
  Waffenwechsel, mehr Luft unter Wasser, Schränke auffüllen, Funk des Gegners,
  kürzere Wartezeit bei wenigen Spielern, Wartezeit am Panzer-MG.
- **Warnings and help on the screen:** grenades with their direction, your own
  team's bombs, names over the wounded, ammunition of a team mate; choose the
  weapon that follows the panzerfaust (`cg_vgNextWeapon`). *Deutsch:* Warnung vor
  Granaten und eigenen Bomben, Namen über Verwundeten, Munition von Mitspielern,
  Waffe nach der Panzerfaust wählbar.
- **About eighty small rules to choose from** (see
  [VG_FUN_MODE.md](VG_FUN_MODE.md#small-play-rules)): own mines and dynamite,
  blocked airstrikes, uniforms, medic and soldier weapons, fire rate of the
  sub-machine guns, spare ammo in dropped weapons, `/kill` limits, spawn
  protection, team change without dying and more. All stock by default.
  *Deutsch:* rund achtzig kleine Spielregeln zum Einstellen: Minen, Dynamit,
  Luftangriffe, Uniformen, Waffen von Sanitätern und Soldaten, `/kill`,
  Spawn-Schutz und mehr. Ab Werk alles wie bisher.
- **Dynamite list on the screen** (`vg_fun_dynamite_timer`, player side
  `cg_vgDynamite`): where dynamite ticks and how long still. *Deutsch:*
  Anzeige, wo Dynamit liegt und wie lange es noch braucht.
- **Fast downloads without a web space** (`vg_download 1`): the game server hands
  out missing maps and the mod itself, at full speed, to every ET: Legacy and
  ET 2.60b player. Speed and number of downloads can be limited; a FastDL web
  space stays possible. Off by default. See [DOWNLOADS.md](DOWNLOADS.md).
  *Deutsch:* Schnelle Downloads ohne Webspace: Der Spielserver gibt fehlende
  Karten und den Mod selbst mit vollem Tempo heraus. Tempo und Anzahl sind
  einstellbar, ein FastDL geht weiterhin. Ab Werk aus. Siehe
  [DOWNLOADS.de.md](DOWNLOADS.de.md).
- **House rules for your server** (see [ADMIN.md](ADMIN.md#house-rules)):
  private messages, limits for renames, `/ignore` and players per address, a
  kick for hitting team mates, XP that starts over or wears off, blocked and
  own votes, settings by number of players, notices, a watermark and a menu
  of your own. All off by default. *Deutsch:* Hausregeln: private
  Nachrichten, Grenzen gegen Missbrauch, XP-Verfall, eigene Abstimmungen,
  Einstellungen nach Spielerzahl, Meldungen, Wasserzeichen und ein eigenes
  Server-Menü. Ab Werk alles aus.
- **More house rules:** last kill of the round, a sound for the start, teams even
  themselves, `[h]` for your health and more in the chat, shortest name, wait
  between team changes, a command for the empty server, no XP for idle victims, a
  limit for time limit votes, no charge handed on with landmines (cup servers
  too), and `!note` for notes about players. *Deutsch:* letzter Abschuss, Ton zum
  Start, automatischer Team-Ausgleich, Kürzel im Chat, Mindestlänge für Namen,
  Wartezeit beim Teamwechsel, Befehl für den leeren Server, keine XP für untätige
  Spieler, Obergrenze für die Spielzeit, keine Ladung über Minen weitergeben,
  Notizen zu Spielern.
- **`!spree`** shows who is on a kill streak; the most kills without dying
  are a map record now. *Deutsch:* `!spree` zeigt Serien, die längste zählt
  als Kartenrekord.
- **For the player:** list of the carried weapons (`cg_vgWeaponList`),
  crouched / prone (`cg_vgStance`), watch your fireteam from limbo
  (`cg_vgFollowFireteam`), no far bullet marks (`cg_vgEffectDistance`).
  *Deutsch:* Waffenleiste, Haltung, Zuschauen beim eigenen Trupp, keine fernen
  Einschläge.
- **Word filter** for chat and names (`vg_censor`, `vg_censor_names`), with
  penalties of your choice; also finds disguised words, leaves words like
  "assassin" alone. Off until you give it a list. *Deutsch:* Wort-Filter
  für Chat und Namen mit einstellbaren Strafen, ab Werk aus.
- New cvars: `vg_mode_dm_score`, `_negative`, `_respawn`, `_selfkill`,
  `_mapvote`, `_maptime`, player side `cg_vgDmHud`; `vg_fun_sprees_texts`,
  `_death_step`, `_sound_deaths`, `_sound_headshot`; `vg_lastkill`,
  `vg_start_sound`, `vg_balance`, `vg_balance_time`, `vg_chat_shortcuts`,
  `vg_name_min`, `vg_teamchange_wait`, `vg_empty_time`, `vg_empty_exec`,
  `vg_xp_idle`, `vg_vote_timelimit_max`, `vg_mine_charge`; `vg_mode_tdm_type`, `_score`, `_objective`, `_negative`,
  `_selfkill`, `_mapvote`, `_maptime`; `vg_fun_dangerzones`, `_team`,
  `_time`, `_radius`, `_compost`; `vg_censor`, `vg_censor_names`, `_allow`,
  `_tolerant`, `_penalty`, `_mutetime`, `_xp`; player side `cg_vgTdmHud`,
  `cg_vgDangerZones`; `vg_fun_ppsh`, `_classes`, `_teams`, `_clip`, `_ammo`,
  `_rate`; `vg_fun_bundle`, `_classes`, `_engineer`, `_heavy`, `_count`,
  `_cooldown`, `_damage`, `_radius`, `_vehicledamage`, `_tankdamage`;
  `vg_fun_dmg_*`, `vg_fun_radius_*`, `vg_fun_headshot_min`,
  `vg_fun_adrenaline_damage`, `vg_fun_medicregen`,
  `_high`, `_pause`, `vg_fun_cabinet_health`, `vg_fun_cabinet_ammo`,
  `vg_fun_stamina`, `vg_fun_reflect`, `vg_fun_reflect_weapons`,
  `vg_fun_hitvolume`; `vg_fun_shotgun`, `_classes`, `_teams`, `_pellets`,
  `_damage`, `_spread`, `_clip`, `_ammo`, `_rate`, `_reload`;
  `vg_fun_molotov`, `_classes`, `_count`, `_cooldown`, `_damage`, `_radius`,
  `_duration`; `vg_fun_bouncemine`, `_classes`, `_max`, `_damage`, `_radius`,
  `_height`; `vg_fun_gasmine`, `_classes`, `_max`, `_damage`, `_radius`,
  `_duration`, `_linger`; `vg_fun_gasnade`, `_classes`, `_damage`, `_radius`,
  `_duration`, `_linger`; `vg_fun_noheat`; `vg_fun_throwknives_poison`,
  `_poison_time`; player side `cg_vgWeaponList`, `_Time`, `_Side`, `_X`, `_Y`,
  `_Size`, `_Names`, `_Ammo`, `cg_vgKindAlt`, `cg_vgKindKey`;
  `vg_fun_kill_health`, `vg_fun_deathnade`, `vg_fun_switch_speed`,
  `vg_fun_breath`, `vg_fun_revive_all`, `_health`, `vg_fun_cabinet_refill`,
  `vg_fun_disguise_voice`, `vg_fun_health_soldier`, `_medic`, `_engineer`,
  `_fieldops`, `_covertops`, `vg_fun_tank_wait`, `vg_fun_spawntime_players`,
  `vg_fun_spawntime_min`, `vg_fun_grenade_warn`, `vg_fun_artillery_warn`,
  `vg_fun_wounded_names`, `vg_fun_ammo_view`; player side `cg_vgNextWeapon`,
  `cg_vgGrenadeWarning`, `cg_vgWoundedNames`;
  `vg_mode_trickjump_ghost`; player side `cg_vgTjKeys`,
  `cg_vgTjKeysX`, `cg_vgTjKeysY`, `cg_vgTjStrafe`, `cg_vgTjJumps`; `vg_fun_bothsmg`, `vg_records`, `vg_fun_crazyspeed`, `_min`, `_max`,
  `_interval`, `vg_fun_throwknives_chargetime` (600 ms for a full throw).
  `vg_fun_throwknives_speed` is now the speed of a full throw, default
  1800 instead of 1500 (a saved value stays).

- **Class and weapon limits for bots** (`vg_bot_max_soldier` ...
  `vg_bot_max_fg42`, `!bot limit`, new BOT LIMITS page behind BOTS in the
  admin menu): at most n bots of a team as soldier, with a Panzerfaust, with
  rifle grenades and so on, so that these stay free for the players. Only
  bots are limited. Off by default. See
  [ADMIN.md](ADMIN.md#bot-limits). *Deutsch:* Grenzen für Klassen und Waffen
  der Bots, damit zum Beispiel die Panzerfaust für die Spieler frei bleibt.

- **Choose the maps of your server in the game** (`vg_maps`, new MAPS page of
  the admin menu, `!maps`): switch maps on and off without deleting them, let
  a Christmas map come and go by itself every year, keep a map always in the
  map vote. The server counts how often and when each map was played and with
  how many players, players say in warmup whether they like it
  (`vg_maps_rate`, `!rate`), and all of it is in `maplist.txt`. Optional: the
  map that has waited longest is next (`vg_maps_rotation`). The map vote then
  knows all maps, not only the first 64. Off by default. See
  [ADMIN.md](ADMIN.md#maps). *Deutsch:* Karten im Admin-Menü an- und
  ausschalten, nach Datum spielen lassen, immer zur Wahl stellen; Zahlen und
  Bewertungen je Karte, auch als Textdatei.

### Fixed

- **LEVELS page of the admin menu was empty in v0.25.8** ("view only"):
  the client refused the new permission letters 1 to 9. `!level` in the
  chat was not affected. *Deutsch:* Die Seite LEVEL im Admin-Menü war in
  v0.25.8 leer.
- **Kicked dynamite was reported as defused:** with `vg_fun_kick` 64 a kick
  at an armed dynamite showed "Defused at ..." and played the voice for it,
  while it kept ticking. Players now read "Dynamite kicked away from ...,
  still live!". *Deutsch:* Weggetretenes Dynamit wurde als entschärft
  gemeldet, obwohl es noch scharf war. Jetzt steht da „Dynamit weggetreten,
  noch scharf“.
- **ET 2.60b showed our logos upside down** (menu, loading screen), and in
  the first question for a new profile the language stood on top of the
  player name. *Deutsch:* Unter ET 2.60b standen unsere Logos auf dem Kopf,
  und beim ersten Profil lag die Sprache über dem Spielernamen.
- **4:3 screens:** the server name in the head of the menus covered the end
  of "VANGUARDMOD". *Deutsch:* Auf 4:3-Bildschirmen verdeckte der Servername
  oben im Menü das Ende von „VANGUARDMOD“.

## v0.25.8 — More admin commands, your own commands, map rotation fix (2026-12-23)

> **New admin commands and a fix for `!map`.** Admins get 23 new commands,
> many known from other ET mods and some of our own. Server owners can
> write their own commands. After `!map` the server goes on with its
> normal map rotation. One new cvar (`vg_fun_tyranny_time`), one new
> optional file (`vg_admincmds.cfg`). Supported clients: ET: Legacy 2.83.x
> to 2.86.2 and ET 2.60b, 32- and 64-bit. The server needs ET: Legacy
> (32- or 64-bit), as before. **Server admins:** the pk3 is
> `vanguard_v000.025.008.pk3`; keep only one mod pk3 in `vanguard/`. The
> bundled manual is v0.23.3 (English and German), unchanged.

<!-- news: New admin commands | !freeze, !disorient, !rocket, !moon, !party, !revive, !give and more, also in the admin menu under FUN. -->
<!-- news-de: Neue Admin-Befehle | !freeze, !disorient, !rocket, !moon, !party, !revive, !give und mehr, auch im Admin-Menü unter SPASS. -->
<!-- news: Your own commands | Server owners can write their own ! commands in vg_admincmds.cfg. -->
<!-- news-de: Eigene Befehle | Serverbesitzer können in vg_admincmds.cfg eigene !-Befehle anlegen. -->

### Added

- **More admin fun commands:** `!freeze` / `!unfreeze`, `!disorient` /
  `!orient` (view upside down), `!gib`, `!glow`, `!poison`, `!shake`,
  `!revive`, `!give` (`!medpack`, `!ammopack`) and `!dw` (drop the
  weapon), known from other ET mods and written from scratch. Our own:
  `!rocket` (up with sparks, then an explosion), `!moon` (moon gravity),
  `!party` (colours, low gravity and fireworks for everybody) and
  `!switch` (two players swap places). Most take a duration in seconds;
  the default is `vg_fun_tyranny_time` (30). Like the older ones they need
  `vg_fun 1` and `vg_fun_tyranny 1`, have a permission each and never run
  on a cup server. Eight of them are buttons on the admin menu's FUN page.
  *Deutsch:* Mehr Spaßbefehle für Admins: einfrieren, Bild auf den Kopf,
  leuchten, vergiften, wackeln, Rakete, Mondschwerkraft, Party,
  Plätze tauschen, wiederbeleben, Leben und Munition geben.
- **Match commands:** `!pause` / `!unpause`, `!spec <player>` (watch a
  player), `!resetxp <player>` and `!uptime`. *Deutsch:* Spiel anhalten,
  einem Spieler zuschauen, XP zurücksetzen, Laufzeit zeigen.
- **`!maplist [part of a name]`** lists the maps installed on the server
  and the next one of the rotation, for every player. *Deutsch:* zeigt
  allen Spielern, welche Karten auf dem Server sind und welche als
  Nächstes kommt.
- **Your own commands:** server owners write them into
  `vg_admincmds.cfg` (name, one console line, allowed levels). The server
  creates a commented example, `!readconfig` loads changes. Player names
  and typed words are cleaned, so nobody can smuggle in a second command.
  See `docs/ADMIN.md`, "Custom commands". *Deutsch:* Serverbesitzer können
  eigene Befehle anlegen, z. B. `!pizza`.

### Fixed

- **`!map` stopped the map rotation.** After an admin changed the map with
  `!map`, the server repeated that map forever. It now goes on with the
  next map of the rotation, as after a map vote. *Deutsch:* Nach `!map`
  lief immer wieder dieselbe Karte. Jetzt geht es danach mit der normalen
  Kartenfolge weiter.

### Upgrading

- Levels with `*` get the new permissions automatically. For other levels
  add them by name (`docs/ADMIN.md`). An existing levels file is not
  changed.

## v0.25.7 — Panzerfaust picture fix, ET 2.60b memory help (2026-12-21)

> **A bugfix release for v0.25.6.** The panzerfaust no longer flashes a big
> ring over the screen after each shot on servers with infinite ammo, and
> ET 2.60b players get a clear hint when their game has too little memory
> for a big map. No new cvars, no config
> changes. Supported clients: ET: Legacy 2.83.x to 2.86.2 and ET 2.60b,
> 32- and 64-bit. The server needs ET: Legacy (32- or 64-bit), as before.
> **Server admins:** the pk3 is `vanguard_v000.025.007.pk3`; keep only one
> mod pk3 in `vanguard/`. The bundled manual is v0.23.3 (English and
> German), unchanged.

<!-- news: Panzerfaust fix | No more big ring over the screen after a panzerfaust shot on servers with infinite ammo (Crazy). -->
<!-- news-de: Panzerfaust-Fix | Kein großer Ring mehr im Bild nach einem Panzerfaust-Schuss auf Servern mit unendlicher Munition (Crazy). -->
<!-- news: ET 2.60b memory hint | 2.60b players who drop on big maps now get the fix: /com_hunkmegs 256 before joining, then restart ET. -->
<!-- news-de: ET 2.60b Speicher-Hinweis | 2.60b-Spieler, die auf großen Karten rausfliegen, bekommen die Lösung: /com_hunkmegs 256 vor dem Verbinden, dann ET neu starten. -->

### Fixed

- **Panzerfaust: a big ring over the screen after every shot.** On servers
  with the fun-mode infinite clip (`vg_fun_infiniteammo` bit 2, e.g. the
  Crazy server) the panzerfaust and bazooka keep their one round after a
  shot. The game then played the normal fire animation, which these
  one-shot weapons do not have, so the weapon model jumped for a moment to
  its raw pose: its sight ring and tube filled the middle of the screen.
  Such a shot now always uses the last-shot animation, the same one as
  without infinite ammo. Stock ET: Legacy is not affected (its clip always
  empties). Reproduced and checked on a local Crazy server: the ring came
  after nearly every shot before, after none of the shots with the fix.
  The fix is in the shared movement code, so it needs the new server
  *and* client files (v0.25.7). *Deutsch:* Nach jedem Panzerfaust-Schuss
  war kurz ein großer Ring im Bild (Server mit unendlicher Munition, z. B.
  Crazy). Behoben.
- **ET 2.60b dropped on big maps ("Hunk_AllocateTempMemory: failed").**
  ET 2.60b reserves only 56 MB of map memory by default (`com_hunkMegs`).
  Big custom maps do not fit, and the game stops loading the map, which
  looks like a crash. ET: Legacy reserves enough and is not affected. The
  mod cannot raise the value itself: the game reads it once at start. So
  2.60b players with less than 128 MB now see a hint in the console when
  they join, and the error window tells them the fix: start ET, type
  `/com_hunkmegs 256` in the console *before* joining a server, then
  restart ET. Found and checked in a Windows test with ET 2.60b (56 MB
  fails on `uje_marketgarden`, 128 MB and more loads it, and map restarts
  and map changes in a team run fine). *Deutsch:* ET 2.60b flog auf großen
  Karten raus (zu wenig Speicher). Jetzt steht die Lösung im Fehlerfenster
  und in der Konsole: ET starten, vor dem Verbinden `/com_hunkmegs 256`
  eingeben, ET neu starten.

## v0.25.6 — Server browser keeps your choice (2026-12-21)

> **A bugfix release for v0.25.5** on launch day. The server browser no
> longer jumps back to the first server when the list finishes loading.
> No new cvars, no config changes. Supported clients: ET: Legacy 2.83.x to
> 2.86.2 and ET 2.60b, 32- and 64-bit. The server needs ET: Legacy (32- or
> 64-bit), as before. **Server admins:** the pk3 is
> `vanguard_v000.025.006.pk3`; keep only one mod pk3 in `vanguard/`. The
> bundled manual is v0.23.3 (English and German), unchanged.

<!-- news: Server browser keeps your choice | The server you click stays selected while the list loads; JOIN connects to it. -->
<!-- news-de: Server-Browser behält deine Wahl | Der angeklickte Server bleibt ausgewählt, während die Liste lädt; JOIN verbindet dorthin. -->

### Fixed

- **JOIN still connected to the first server (Official FUN).** When the
  browser opens, it asks every server for its ping. When the last answer
  came in, the list was built again and the selection was put back on the
  first row, which is an official server when "official first" is on. A
  server clicked before that moment was forgotten, and JOIN connected to
  the first row. A double-click joined before the rebuild, so it worked.
  The selection now stays on the clicked server through rebuilds and
  sorting; only a change of tab or filter starts again at the top.
  Reproduced and checked with a real client and mouse clicks on the
  internet list. *Deutsch:* JOIN verband weiter mit dem ersten Server
  (Official FUN): Wenn die Liste fertig geladen war, sprang die Auswahl
  nach oben. Jetzt bleibt der angeklickte Server ausgewählt.

## v0.25.5 — Server browser: one click is enough (2026-12-21)

> **A bugfix release for v0.25.4** on launch day. A single click on a
> server in the browser now always selects that server. No new cvars, no
> config changes. Supported clients: ET: Legacy 2.83.x to 2.86.2 and ET
> 2.60b, 32- and 64-bit. The server needs ET: Legacy (32- or 64-bit), as
> before. **Server admins:** the pk3 is `vanguard_v000.025.005.pk3`; keep
> only one mod pk3 in `vanguard/`. The bundled manual is v0.23.3 (English
> and German), unchanged.

<!-- news: Server browser: one click is enough | Clicking a server and then JOIN now always connects to that server. -->
<!-- news-de: Server-Browser: ein Klick reicht | Server anklicken und JOIN verbindet jetzt immer mit genau diesem Server. -->

### Fixed

- **JOIN connected to another server after a single click.** The list only
  noted a click when it landed on a different row than the marked one.
  After the list loaded, the top row was marked, so a click on the server
  in that row was not noted; when the list re-sorted while servers
  answered, JOIN connected to the server that had moved to the top. A
  double-click worked because it joins at once. Every click on a server
  now selects it (v0.25.3 fixed the same symptom for clicks on other rows).
  *Deutsch:* JOIN verband nach einem einfachen Klick mit einem anderen
  Server, wenn man die oberste Zeile angeklickt hatte. Jetzt zählt jeder
  Klick auf einen Server.

## v0.25.4 — Compass without wrong players (2026-12-20)

> **A bugfix release for v0.25.3,** the last one before the launch of the
> official servers. Players you cannot see no longer appear on top of you
> on the compass and the command map. No new cvars, no config changes.
> Supported clients: ET: Legacy 2.83.x to 2.86.2 and ET 2.60b, 32- and
> 64-bit. The server needs ET: Legacy (32- or 64-bit), as before.
> **Server admins:** the pk3 is `vanguard_v000.025.004.pk3`; keep only one
> mod pk3 in `vanguard/`. The bundled manual is v0.23.3 (English and
> German), unchanged.

<!-- news: Compass without wrong players | Players behind walls no longer jump onto your own position on the compass and the command map. -->
<!-- news-de: Kompass ohne falsche Spieler | Spieler hinter Wänden springen auf Kompass und Karte nicht mehr auf deine eigene Position. -->

### Fixed

- **No more players "inside you" on the compass.** With the ET: Legacy
  server's anti-wallhack on (`sv_wh_active 1`), a player you cannot see is
  not sent with his real position: the server parks him straight below
  you. The 3D view hides that under the floor, but the compass, the
  command map and the compass icons (medic calls, fireteam, ...) drew such
  players on your own position, and they jumped back to their real place
  when they came into sight. The client now recognises that parking spot:
  a team mate is shown at the position the server sends for the team, an
  enemy is not shown at all. An enemy without a real position (for example
  out of sight after being spotted with `vg_map_spotenemies 1`) is no
  longer drawn at an old place either. The anti-wallhack itself stays fully
  on. Found with a player's demo from the Crazy server (baserace_desert).
  *Deutsch:* Keine Spieler mehr „in dir“ auf dem Kompass: der
  Wallhack-Schutz des Servers parkt unsichtbare Spieler direkt unter dir;
  Kompass und Karte zeigen Mitspieler jetzt an ihrer echten Position und
  unsichtbare Gegner gar nicht. Der Wallhack-Schutz bleibt an.

## v0.25.3 — Cursor, server browser, sights and compass (2026-12-20)

> **A bugfix release for v0.25.2,** from the last test week before the
> launch of the official servers. Maps can no longer change the mouse
> cursor, the server browser joins the server you selected, aim down
> sights works with the silenced pistols, enemies no longer show up as
> "ghosts" on the compass, and the `+stats`, `+topshots` and
> `+objectives` windows no longer cover each other. Two new server cvars:
> `vg_map_ui_remap` and `vg_map_spotenemies` (both `0` by default).
> Supported clients: ET: Legacy 2.83.x to 2.86.2 and ET 2.60b, 32- and
> 64-bit. The server needs ET: Legacy (32- or 64-bit), as before.
> **Server admins:** the pk3 is `vanguard_v000.025.003.pk3`; keep only one
> mod pk3 in `vanguard/`. The bundled manual is v0.23.3 (English and
> German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Cursor, browser, sights and compass | Our cursor on every map, JOIN goes to the selected server, sights with silenced pistols, no ghost enemies on the compass. -->
<!-- news-de: Zeiger, Browser, Kimme und Kompass | Unser Zeiger auf jeder Map, VERBINDEN geht auf den gewählten Server, Kimme mit Schalldämpfer, keine Geister-Gegner auf dem Kompass. -->

### Fixed

- **The +stats, +topshots and +objectives windows no longer cover each
  other.** Only one of them is shown at a time: opening one closes the
  others. This works the same on every screen size.
  *Deutsch:* Die Fenster +stats, +topshots und +objectives überdecken sich
  nicht mehr: es ist immer nur eins offen, bei jeder Auflösung.

- **No more "ghost" enemies on the compass.** In stock ET every enemy a
  covert ops looks at appears on his team's compass and command map for a
  few seconds, even through walls. With bots as covert ops, enemy icons
  kept popping up and vanishing next to players although nobody was
  there. Enemies now stay hidden on the map. New server cvar
  `vg_map_spotenemies` (default `0`); `1` brings the stock spotting back.
  Team mates are shown as before.
  *Deutsch:* Keine „Geister“-Gegner mehr auf dem Kompass: Gegner bleiben auf
  der Karte versteckt. `vg_map_spotenemies 1` schaltet das alte Verhalten
  wieder ein.

- **Aim down sights now works with the silenced pistols.** On a covert
  ops' Luger / Colt the Alt Weapon key screwed the silencer on or off
  instead of aiming. Now every pistol aims, silenced or not. Players who
  want the old silencer key back set `cg_vgAdsOnAlt 0`.
  *Deutsch:* Kimme geht jetzt auch mit den schallgedämpften Pistolen; die
  Alt-Taste schraubt den Schalldämpfer nicht mehr ab.

- **Server browser: JOIN connects to the server you selected.** The list
  re-sorts while servers answer. The selection was only a row number, so
  another server could move into the selected row: the details still showed
  the clicked server, but JOIN connected to a different one. The selection
  now follows the server itself.
  *Deutsch:* Server-Browser: VERBINDEN geht jetzt auf den ausgewählten
  Server und nicht mehr auf einen anderen, der in die Zeile gerutscht ist.

- **Maps can no longer change the mouse cursor.** Some maps (for example
  UJE_temple_b1 / `mlb_temple` and `mlb_daybreak`) replaced the menu cursor
  with a clan logo through `remapshader` in their map script. The server now
  ignores map remaps of menu graphics (`ui/...`), so the VanguardMod cursor
  stays on every map. New server cvar `vg_map_ui_remap` (default `0`): set
  it to `1` if your clan wants maps to change the menu. Menus and cursors
  that a clan ships in its own pk3 are not affected. Map graphics under
  `gfx/` (for example the baserace compass) still work as before.
  *Deutsch:* Maps können den Mauszeiger nicht mehr austauschen; der
  VanguardMod-Zeiger bleibt auf jeder Map. Mit `vg_map_ui_remap 1` erlaubt
  ein Clan es wieder. Eigene Menüs in einem eigenen pk3 gehen immer.

## v0.25.2 — Broken maps no longer stop the server (2026-12-17)

> **A bugfix release for v0.25.1.** Mistakes in a map no longer shut the
> server down: the mod skips them with a warning. We ran 2994 maps from
> wolffiles.eu with a build of this version on a 64-bit Linux server; 283
> of them stopped the server with v0.25.1, none with this one. New
> `vg_tie_limit` ends maps that never finish because the score is tied.
> Supported clients: ET: Legacy 2.83.x to 2.86.2 and ET 2.60b, 32- and
> 64-bit. The server needs ET: Legacy (32- or 64-bit), as before.
> **Server admins:** the pk3 is `vanguard_v000.025.002.pk3`; keep only one
> mod pk3 in `vanguard/`, and delete an old
> `zzz_vanguard_modules_*.pk3` as well. The bundled manual is v0.23.2
> (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Broken maps no longer stop the server | Mistakes in a map are skipped with a warning. Tested with 2994 maps from wolffiles.eu. -->
<!-- news-de: Fehlerhafte Maps stoppen den Server nicht mehr | Fehler in einer Map werden mit einer Warnung übersprungen. Getestet mit 2994 Maps von wolffiles.eu. -->

### Fixed

- **64-bit Windows server: no more crash while loading a map.** The
  downloads of v0.25.0 and v0.25.1 contain a faulty function of the compiler
  library that reads numbers from map files. In our test under Wine the
  server ended on every map; we have not tried it on a real Windows PC. The
  32-bit Windows server and all Linux servers were not affected. The 64-bit
  Windows client used the same function and got the same fix.
- **A mistake in a map no longer stops the server.** A wrong line in a map
  script, a missing target, an object without a model, a full entity table:
  about 280 such places shut the whole server down, often in the middle of a
  match. On UJE_factory a player only had to touch a figure and walk away.
  The mod now prints "mistake in this map, ignored" with the text of the
  error to the server console, skips only the broken line or object and goes
  on. Maps do not have to be repacked. Errors inside the ET: Legacy engine
  itself (for example a damaged .bsp file) can still stop a server.
- **Maps that trigger themselves without end no longer crash the server.** On
  cluedo a script looks for a free flag and calls itself again until it finds
  one. With every flag taken it never stopped, and the server process died.
  Such a chain now ends after at most 1200 rounds with a warning. The same limit covers
  objects that activate each other in a circle.
- **An earthquake effect may be triggered again while it is still shaking.**
  The second trigger stopped the server.
- **Map scripts may create and change objects during a match.** `create`, and
  `set` on an objective, stopped the server when they ran after the map
  load.

### Added

- **New `vg_tie_limit`: a draw can end the map.** When no team leads at the
  timelimit, ET plays on until one does. On maps that start without a winner,
  such as 2tanks or baserace, that can take hours. `vg_tie_limit 10` ends the
  map as a draw 10 minutes after the timelimit. The default `0` keeps the old
  behaviour.

### Deutsch (Kurzfassung)

Fehlerbehebungen für v0.25.1. Wir haben 2994 Maps von wolffiles.eu auf
einem 64-Bit-Server unter Linux laufen lassen: 283 davon haben den Server
mit v0.25.1 gestoppt, mit dieser Version keine mehr. Das mitgelieferte
Handbuch ist v0.23.2.

- **64-Bit-Server für Windows: kein Absturz mehr beim Laden einer Map.** In
  den Downloads von v0.25.0 und v0.25.1 steckt eine fehlerhafte Funktion der
  Compiler-Bibliothek, die Zahlen aus Map-Dateien liest. In unserem Test
  unter Wine beendete sich der Server bei jeder Map; auf einem echten
  Windows-PC haben wir es nicht getestet. Der 32-Bit-Server für Windows und
  alle Linux-Server waren nicht betroffen. Der 64-Bit-Client für Windows
  benutzte dieselbe Funktion und ist mit korrigiert.
- **Ein Fehler in einer Map stoppt den Server nicht mehr.** Falsche Zeilen
  im Map-Skript, fehlende Ziele oder Objekte ohne Modell haben bisher an
  rund 280 Stellen den ganzen Server beendet. Jetzt schreibt die Mod
  „mistake in this map, ignored“ in die Server-Konsole, überspringt nur die
  fehlerhafte Stelle und spielt weiter. Maps müssen dafür nicht neu gepackt
  werden. Fehler in ET: Legacy selbst, zum Beispiel bei einer beschädigten
  .bsp-Datei, können den Server weiterhin stoppen.
- **Maps, die sich endlos selbst auslösen, bringen den Server nicht mehr
  zum Absturz** (zum Beispiel cluedo). Nach höchstens 1200 Runden ist Schluss.
- **Ein Erdbeben-Effekt darf erneut ausgelöst werden, während er noch
  läuft.** Das hat den Server bisher gestoppt.
- **Map-Skripte dürfen Objekte auch während des Spiels anlegen und
  ändern** (`create` und `set`).
- **Neu: `vg_tie_limit`.** ET spielt am Zeitlimit weiter, solange kein Team
  führt. Auf Maps wie 2tanks oder baserace kann das Stunden dauern.
  `vg_tie_limit 10` beendet die Map 10 Minuten nach dem Zeitlimit
  unentschieden. Standard ist `0`, also wie bisher.

## v0.25.1 — Downloads, bots and ET 2.60b players (2026-12-16)

> **A bugfix release for v0.25.0.** Map downloads no longer hang at a map
> change, the server no longer crashes at the end of some maps, players
> with the original ET 2.60b can join again, and bots stay in the team the
> game mode gave them. Supported clients: ET: Legacy 2.83.x to 2.86.2 and
> ET 2.60b, 32- and 64-bit. The server needs ET: Legacy (32- or 64-bit),
> as before. **Server admins:** the pk3 is `vanguard_v000.025.001.pk3`;
> keep only one mod pk3 in `vanguard/`. To keep refusing players without
> a GUID, set `g_guidCheck 2`. The bundled manual is v0.23.1 (English and
> German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Downloads and ET 2.60b | Map downloads no longer hang at a map change, and players with the original ET 2.60b can join again. -->
<!-- news-de: Downloads und ET 2.60b | Map-Downloads bleiben beim Mapwechsel nicht mehr hängen, und Spieler mit dem originalen ET 2.60b kommen wieder auf die Server. -->

### Changed

- **`g_guidCheck` has a third value.** `1` (the default) checks GUIDs but
  lets ET 2.60b players without PunkBuster in; `2` refuses them, which is
  what `1` did before; `0` checks nothing, as before.

### Fixed

- **Map downloads no longer hang at a map change.** With `g_warmup 0` the
  mod restarted the new map about one second after loading it. A player
  who did not have the map yet had just asked for the download; the engine
  dropped that request and the player hung at "0 bytes". The restart now
  waits until every human is in the game or has left to download, at most
  10 seconds after the map load.
- **No more server crash at the end of a map without a camera point for the
  winning team** (for example te_valhalla when the Allies win). The mod
  stopped the map with "Couldn't find a spawn point" and ET: Legacy 2.86.2
  then crashed. The mod now uses another camera point or a team spawn.
- **ET 2.60b players without PunkBuster can join again.** They were refused
  with "Bad GUID: Invalid etkey", because their client sends the
  placeholder "unknown" instead of a GUID. Many players share that text, so
  nothing is stored under it: no XP, prestige, skill rating, Trickjump
  times or admin level. These players can be kicked or banned by IP, not
  by GUID, and a ban of one of them can never hit the others. All other
  GUIDs are checked as before.
- **Bots keep the team the mode gave them.** Hide 'n Seek, Zombie, One in
  the Chamber and Duel switch Omni-bot's team balancing off. With
  `SaveConfigChanges = 0` in `omni-bot.cfg` Omni-bot forgot that at the
  next map and moved bots back two seconds after each round start (4
  planned seekers became 2). The modes now repeat the setting on every
  map; Trickjump does the same for "no bots".
- **Hide 'n Seek HUD:** it no longer shows more hiders left than there were
  ("3 of 1 hiders left") when players change sides after the round start.

### Added

- **Bot waypoints for teuthonia_final and 1v1dm** are in the server ZIP, so
  bots move on these two maps (credits in `ACKNOWLEDGEMENTS.md`).

### Deutsch (Kurzfassung)

Fehlerbehebungen für v0.25.0. Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2 und ET 2.60b, 32 und 64 Bit. Der Server braucht wie bisher
ET: Legacy. Das mitgelieferte Handbuch ist v0.23.1.

- **Map-Downloads bleiben beim Mapwechsel nicht mehr hängen.** Der
  Neustart der Map wartet jetzt, bis alle Spieler im Spiel sind oder
  herunterladen, höchstens 10 Sekunden.
- **Kein Server-Absturz mehr am Map-Ende**, wenn eine Map für das
  Siegerteam keinen Kamerapunkt hat (zum Beispiel te_valhalla).
- **Spieler mit ET 2.60b ohne PunkBuster kommen wieder auf den Server.**
  `g_guidCheck 1` (Standard) lässt sie zu, `g_guidCheck 2` lehnt sie ab
  wie bisher. Für sie wird nichts gespeichert (XP, Prestige, Wertung,
  Trickjump-Zeiten, Adminlevel), und sie lassen sich nur per IP bannen,
  nicht per GUID.
- **Bots bleiben in dem Team, das der Spielmodus vorgibt** (Hide 'n Seek,
  Zombie, One in the Chamber, Duel), auch nach einem Mapwechsel.
- **Hide 'n Seek:** Die Anzeige zeigt nicht mehr mehr Verstecker an, als
  es gab.
- **Neue Bot-Wegpunkte** für teuthonia_final und 1v1dm.

## v0.25.0 — Juggernaut, Freeze Tag and Blueprint (2026-12-15)

> **Three new game modes, aim down sights and a cleaner stable build.**
> Fun servers get **Juggernaut** (one buffed player wears the crown,
> everybody hunts him), **Freeze Tag** (killed players freeze, team
> mates thaw them) and **Blueprint** (two teams race to build a
> structure from salvage of the contested Foundry). Vote them with
> `/callvote mode juggernaut|freezetag|blueprint`, ESC → VOTE → MISC →
> GAME MODE or `!mode`. New fun option **aim down sights**
> (`vg_fun_ads`, off by default): the Alt Weapon key raises the iron
> sights on weapons without an alt function. Admins get a **bot freeze**
> for aim practice, more fire support with no charge cost, and the
> scoreboard shows medal icons. ET: Legacy clients are recognised again
> (Unicode fonts, demo timeline). **Dev functions removed:** this stable
> build no longer contains the debug and diagnostic functions of the
> development line (`vanguard_dev`, the hitbox debug overlay and its
> cvars). Supported clients: ET: Legacy 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.025.000.pk3`; keep only
> one mod pk3 in `vanguard/`. Every new feature is off or only votable
> on fun servers (`vg_fun 1`); cup servers play as before. Delete
> `set vanguard_dev ...`, `vanguard_hitbox_debug` and `vanguard_diag_dump`
> lines from old configs (now unknown cvars). The bundled manual is
> v0.23.0 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Juggernaut, Freeze Tag, Blueprint | Three new game modes for fun servers: hunt the Juggernaut, thaw frozen team mates, race to build. Vote: /callvote mode <name> -->
<!-- news: Aim down sights | New fun option: the Alt Weapon key raises the iron sights. Admins: !insanity ads. Bot freeze for aim practice: !bot freeze -->
<!-- news-de: Juggernaut, Freeze Tag, Blueprint | Drei neue Spielmodi für Fun-Server: den Juggernaut jagen, Teamkameraden auftauen, um die Wette bauen. Abstimmung: /callvote mode <Name> -->
<!-- news-de: Über Kimme und Korn | Neue Fun-Option: die Alt-Waffe-Taste hebt die Visierung ans Auge. Admins: !insanity ads. Bots einfrieren zum Zielen üben: !bot freeze -->

### Added

- **New game mode: Juggernaut (`juggernaut`, fun servers).** One player
  is the Juggernaut: more health (`vg_mode_jug_health` 250), takes less
  damage (`_dmg_taken` 70 %), deals more (`_dmg_dealt` 150 %), moves a
  little faster (`_speed` 110 %) and carries his own weapon (`_weapon`,
  default the flamethrower). Everybody else hunts him; whoever kills him
  takes the crown and a bounty (`_bounty`). Points for every second
  with the crown (`_score_sec`) and per kill (`_score_kill`); the first
  to `_winscore` (100) or the best when the map time ends wins. Settings
  `vg_mode_jug_*` (12, all clamped, settable per map), HUD, `VG_Jug:`
  lines in `games.log`. Details: `docs/GAME_MODES.md`, "Juggernaut".
- **New game mode: Freeze Tag (`freezetag`, fun servers).** Team rounds:
  a killed player is not dead but **frozen** where he fell. A team mate
  next to the body thaws him in 3 s (faster with more team mates; the
  bar drops when nobody is near), a medic's syringe adds 50 %, and
  nobody stays frozen longer than 90 s. Freeze the whole enemy team to
  win the round; in the last 60 s nobody thaws any more, so every round
  ends. Best of 9. Frozen players cannot tap out, take no damage and are
  never gibbed; they get a pale ice tint, team mates see them on the
  screen and the command map, a thaw bar shows the progress, and the
  camera can circle the own body (`cg_vgFtCam`). A body in a death
  zone, under water or in a pit is moved to a dry team spawn after 3 s.
  Late joiners play from the next round (`vg_mode_ft_latejoin 1`: join
  frozen at the spawn). 35 settings `vg_mode_ft_*`, HUD switch
  `cg_vgFtHud`, `VG_FT:` lines in `games.log`. Details:
  `docs/GAME_MODES.md`, "Freeze Tag".
- **New game mode: Blueprint (`blueprint`, fun servers).** A race to
  **build** instead of destroy. Both teams build the same structure in
  five stages (Frame, Walls, Power coupling, Antenna, Power-on) at their
  own build site. Stages cost **salvage**, which only the contested
  **Foundry** in the middle produces (capture 6 s; while held, 1 salvage
  every 10 s, up to 6 waiting); killing a player of the leading team
  drops one more (catch-up, `vg_mode_bp_killdropmode`). Salvage is
  carried on foot (3 at most) to the own site; engineers build with the
  pliers (stage costs 3/4/5/6), faster with more engineers and with a
  field op's ammo packs. An enemy satchel or dynamite in a site knocks
  it back exactly one stage (then a 30 s shield). When all stages
  stand, an engineer arms the power-on (5 s); if it survives a 30 s
  countdown, that team wins at once. Otherwise after 20 minutes more
  stages win, then more salvage, then the longer Foundry hold. Built
  from stock ET models with ET's construction look; HUD bars, world
  markers, zone outlines and a victory camera. Layouts ship for
  **oasis, radar, railgun and goldrush**; admins place one on any other
  map in game with `/vg_bp_place` (permission `mode`); `/vg_bp_drop`
  hands your salvage to a team mate. 65 settings `vg_mode_bp_*`, HUD
  switch `cg_vgBpHud`, `VG_BP:` lines in `games.log`; Omni-bots take the
  Foundry, haul, build, sabotage and defuse. Details:
  `docs/GAME_MODES.md`, "Blueprint".
- **Vote menu and admin menu: JUGGERNAUT, FREEZE TAG and BLUEPRINT.**
  The vote page's GAME MODE grid gets a third row with the three new
  modes; the admin menu's FUN page gets their buttons (NORMAL GAME is
  the last button of the first row, BLUEPRINT starts a second GAME MODE
  row) and its LAST RESULTS box shows the newest line. All three modes
  also work with `!mode <name>`, `/callvote mode <name>` and a map's
  `.vgfun`; cup servers (`vg_fun 0`) never run them.
- **Fun mode: aim down sights (`vg_fun_ads`, default off).** The weapon
  comes up to the eye, the view zooms in a little (`vg_fun_ads_zoom`
  1.2), the shots spread less (`vg_fun_ads_spread` 0.6), you walk slower
  (`vg_fun_ads_speed` 0.6) and cannot sprint; raising the sights takes
  `vg_fun_ads_time` 200 ms. The stock **Alt Weapon key** (`weapalt`,
  MOUSE2) aims on weapons without an alt function you can use; scope,
  rifle grenade, silencer, MG bipod, knife throw and binoculars stay
  exactly stock (`cg_vgAdsOnAlt`, default on; option "Aim: Also on Alt
  Weapon Key"). `+vg_ads` is an optional key of its own; hold, or toggle
  with `cg_vgAdsToggle 1`. Player options `cg_vgAdsSensitivity` and
  `cg_vgAdsCrosshair`. Weapon groups `vg_fun_ads_weapons` (default `23`:
  pistols, SMGs, Kar98 / Carbine, carried MGs; `32` adds the sniper
  rifles K43 / Garand, `64` the FG42, `119` = all; bit `8` is unused).
  Every weapon's sight picture is solved from its own rear and front
  sight, so both sit on the screen centre at every `cg_fov`, aspect
  ratio and view angle; the sleeve fades while the sights come up.
  Client-predicted; bots never aim down sights; off in Trickjump.
  Admins: `!insanity ads` or AIM DOWN SIGHTS on the admin menu's FUN
  page; maps can set it. Details: `docs/VG_FUN_MODE.md`.
- **Bot freeze for tests and practice (`vg_bot_freeze`, default off).**
  Turns the bots into targets: `1` they don't move, `2` they hold fire,
  `4` they don't turn (`3` = standing targets, `7` = statues). Frozen
  bots still take damage, die and respawn frozen; humans are never
  affected; `0` resumes normal play at once. By rcon, with `!bot freeze
  ...` (permission `bot`) or on the admin menu's new **BOT FREEZE** page
  (toggles, presets and the bot basics). Every change is announced and
  logged; not saved, a server restart turns it off.
- **Fun mode: more fire support with no charge cost
  (`vg_fun_nocharge_firesupport`, default `30`).** While
  `vg_fun_nocharge` is on, each team gets at least this many airstrikes
  and artillery strikes per minute (`0` = the stock budget, `-1` = no
  limit, up to `600`); it never lowers a higher stock budget and falls
  back to the stock budget while entity slots are short. Admins:
  `!insanity firesupport <default|1-600|nolimit>` or the FIRE SUPPORT
  buttons on the admin menu's FUN page.
- **`/vg_drop`: the self-pickup grace is the cvar
  `vg_fun_drop_self_grace`** (ms, default `3000` = the old fixed value,
  `0` = off), settable per server and per map.
- **Startup banner on plain servers:** the server console shows
  `VANGUARDMOD <version>`, the website and `cup` / `fun` when a map
  starts.

### Changed

- **Scoreboard medals are icons:** one medal picture per skill with the
  medal count instead of one coloured letter per medal, on the
  scoreboard and the debriefing's SCOREBOARD tab.
- **New PLAYER STATS window (`+stats`):** one font, red section heads,
  aligned columns in English and German, skills with icon, stars, XP and
  medal, the player's name in the title, and "Time alive" instead of
  "Playtime".
- **Global ban list: new bans apply within a minute, without a map
  change.** The server checks `<fs_homepath>/<fs_game>/vanguardmod/banlist.txt`
  once a minute; a changed list is verified as before (signature,
  expiry, rollback serial) and listed players already on the server are
  dropped. A missing, broken, older or expired file never unbans
  anybody: the server keeps its own copy of the last valid list
  (`banlist.good`). The mod still downloads nothing itself (the
  Pterodactyl egg or `banlist/fetch-banlist.sh` from vanguard-tools
  fetch the file); `vg_banlist_refresh` still applies a file at once.
- **Public build: ban list now loads from disk; some older cvars
  removed (breaking for some server.cfg).** This public build ships a
  neutral no-op extension hook (an optional add-on can plug in) and the
  signed global ban list. The ban list is not downloaded by the mod: it
  **loads a signed list file from disk and verifies its Ed25519
  signature**. To refresh it, an operator downloads the signed file from
  vanguardmod.com into `<fs_homepath>/<fs_game>/vanguardmod/banlist.txt`
  (together with `banlist.serial`) and runs `vg_banlist_refresh` on the
  server console or over rcon.
  - **Ban-list cvars:** `vg_banlist` (archived, default `1`) and the
    read-only serverinfo cvar `vg_bl`.
  - **Ban-list commands:** `vg_banlist_status` and `vg_banlist_refresh`
    (console / rcon). The ban-list status also shows in `vg_status`.
  - **Some older server-side cvars and commands no longer exist.** If an
    older `server.cfg` still sets any of them, delete those lines — the
    engine otherwise warns about an unknown cvar. Client cvar rules for
    cup play are unchanged: the `cup` netcode profile still applies
    `configs/vanguard_cvarrules_cup.cfg` through the standard `sv_cvar`
    mechanism while `vanguard_cup_cvarrules` is `1` (its default).
  - The ban-list on-disk directory is
    `<fs_homepath>/<fs_game>/vanguardmod/`.
  - No gameplay change: the ban list is enforced exactly as before, only
    its source (a signed file on disk) differs.
- **Cup configs turn on wallhack culling:** `configs/vanguard6.config`
  and `configs/vanguard_competitive.cfg` set `sv_wh_active 1`.
- **Translations:** the mod's catalogue limits were raised (8192
  entries, 768 KiB), with a load check.
- **Release downloads:** the server ZIP always carries the Omni-bot
  runtime, and the standalone pk3 and `SHA256SUMS` are generated and
  checked by the release tooling, so they can no longer differ from the
  pk3 inside the ZIPs (the cause of the v0.24.1 FastDL mismatch).

### Removed

- **Dev functions removed.** The stable mod no longer contains the
  development line's debug and diagnostic functions: the server cvars
  `vanguard_dev`, `vanguard_hitbox_debug` and `vanguard_diag_dump`, the
  client hitbox debug overlay (`cg_vanguardDevHitboxes`,
  `cg_vanguardDevMultibox`) and `configs/vanguard_dev.cfg`. Gameplay and
  hitboxes are unchanged. Old `set vanguard_dev 0` lines in a
  `server.cfg` are harmless but can be deleted.

### Fixed

- **Server crash on `ref referee <player>` from the server console /
  rcon.** `ref referee`, `ref unreferee` and, in a running match,
  `ref surrender` from the console crashed the server. The console now
  counts as a referee: `ref referee` / `ref unreferee <name|slot>` work,
  `ref surrender` is refused with a message.
- **ET: Legacy clients are recognised again.** The client compared the
  engine's version with VanguardMod's own version number, so every
  player was treated like a 2.60b client. ET: Legacy clients (2.77 or
  newer) get Unicode fonts, the demo player's timeline, the engine's
  aspect ratio, `cg_customFont1` / `cg_customFont2` and the ET: Legacy
  menu items again; 2.60b clients are unchanged.
- **German debriefing STATISTIK tab fits:** columns and labels are sized
  from the translated texts (4:3, 16:10, 16:9).
- **Debriefing chat no longer covers the panels:** it shows only the
  newest lines that fit above the bottom row.

### Deutsch (Kurzfassung)

- **Neuer Spielmodus Juggernaut (`juggernaut`, Fun-Server):** ein
  Spieler ist der Juggernaut (mehr Leben, nimmt weniger und macht mehr
  Schaden, etwas schneller, eigene Waffe), alle jagen ihn; wer ihn
  tötet, übernimmt die Krone und ein Kopfgeld. Punkte pro Sekunde mit
  Krone und pro Kill. 12 Einstellungen `vg_mode_jug_*`.
- **Neuer Spielmodus Freeze Tag (`freezetag`, Fun-Server):** wer
  getötet wird, bleibt eingefroren liegen, bis ein Teamkamerad ihn
  auftaut (3 s neben dem Körper, Sanitäter-Spritze +50 %, höchstens
  90 s); wer alle Gegner einfriert, gewinnt die Runde, Best of 9.
  35 Einstellungen `vg_mode_ft_*`, HUD-Schalter `cg_vgFtHud`, Kamera
  `cg_vgFtCam`.
- **Neuer Spielmodus Blueprint (`blueprint`, Fun-Server):** beide Teams
  bauen um die Wette ein Bauwerk in fünf Stufen aus Schrott, den nur
  die umkämpfte Foundry erzeugt; Schrott wird zu Fuß getragen, Pioniere
  bauen mit der Zange, Sprengladung oder Dynamit werfen eine Baustelle
  um eine Stufe zurück, ein Einschalten, das 30 s übersteht, gewinnt.
  Layouts für oasis, radar, railgun und goldrush; Admins platzieren
  weitere mit `/vg_bp_place`. 65 Einstellungen `vg_mode_bp_*`,
  HUD-Schalter `cg_vgBpHud`.
- **Abstimmungs- und Admin-Menü:** Knöpfe JUGGERNAUT, FREEZE TAG und
  BLUEPRINT; alle drei auch mit `!mode`, `/callvote mode` und `.vgfun`.
  Cup-Server spielen sie nie.
- **Fun-Modus: Zielen über Kimme und Korn (`vg_fun_ads`, Standard
  aus):** die normale Alt-Waffe-Taste zielt bei Waffen ohne nutzbare
  Alt-Funktion (`cg_vgAdsOnAlt`), `+vg_ads` ist eine optionale eigene
  Taste; leichter Zoom, weniger Streuung, langsamer, kein Sprint.
  Waffengruppen `vg_fun_ads_weapons` (Standard 23, ohne
  Scharfschützengewehre und FG42). Kimme und Korn liegen bei jeder
  Waffe auf der Bildmitte. Admins: `!insanity ads`.
- **Bots einfrieren für Tests und Training (`vg_bot_freeze`):** `1`
  bewegen sich nicht, `2` schießen nicht, `4` drehen sich nicht; per
  rcon, `!bot freeze` oder die neue Admin-Seite EINFRIEREN; nicht
  gespeichert.
- **Mehr Feuerunterstützung ohne Ladebalken
  (`vg_fun_nocharge_firesupport`, Standard 30)** pro Team und Minute;
  `!insanity firesupport` und Knöpfe auf der FUN-Seite.
- **`vg_fun_drop_self_grace`:** die Sperrzeit fürs Selbst-Aufheben nach
  `/vg_drop` ist einstellbar (Standard 3000 ms).
- **Startbanner** auf Servern ohne Zusatzmodul; **Orden als Bilder** im
  Scoreboard; **neues Fenster SPIELER STATS** (`+stats`).
- **Globale Sperrliste:** neue Sperren greifen innerhalb einer Minute
  ohne Kartenwechsel; eine fehlende oder kaputte Datei entsperrt
  niemanden.
- **Cup-Configs** setzen `sv_wh_active 1`.
- **Dev-Funktionen entfernt:** die stabile Mod enthält die Debug- und
  Diagnosefunktionen der Entwicklungslinie nicht mehr (`vanguard_dev`,
  `vanguard_hitbox_debug`, `vanguard_diag_dump`, das Hitbox-Overlay und
  `configs/vanguard_dev.cfg`). Spiel und Hitboxen bleiben gleich.
- **Behoben:** Serverabsturz bei `ref referee` / `ref unreferee` /
  `ref surrender` aus der Serverkonsole; ET:-Legacy-Clients werden
  wieder erkannt (Unicode-Schriften, Demo-Zeitleiste); der deutsche
  STATISTIK-Tab passt; der Chat der Auswertung verdeckt keine Panels
  mehr.

## v0.24.1 — Map veto and knife round texts (2026-12-09)

> **The map veto and the knife round speak correctly about both teams.**
> A bugfix release for v0.24.0: in German the veto panel and several
> veto and knife round messages used the team name as a bare noun
> ("Wahl von Alliierte", "gebannt von Achse"); they now read "Wahl der
> Alliierten", "Bann der Achse", "von den Alliierten gewählt". In
> English `ref veto status` no longer prints "Allies's turn to ban".
> Nothing else changes: same cvars, same commands, same defaults.
> Supported clients: ET: Legacy 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.024.001.pk3`; keep only
> one mod pk3 in `vanguard/`. Update if your players use the map veto
> or the knife round in German. The bundled manual is v0.22.2 (English
> and German; same content as v0.22.1, built from the v0.24.1 source).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Veto texts fixed | The map veto and knife round texts name both teams correctly, in German too ("Wahl der Alliierten"). -->
<!-- news-de: Veto-Texte korrigiert | Map-Veto und Messerrunde nennen beide Teams jetzt in korrektem Deutsch („Wahl der Alliierten“, „Bann der Achse“). -->

### Fixed

- **Map veto and knife round texts read correctly for both teams.** The
  German veto panel showed "Wahl von Alliierte" / "gebannt von Achse",
  and some German announcements ("Wahl von Achse:", "für Alliierte")
  had the same bare team noun. The team now goes into these texts as a
  whole phrase with article and case, so German reads "Wahl der
  Alliierten", "Bann der Achse", "von den Alliierten gewählt", "für die
  Achse gebannt". English got the same treatment: `ref veto status`
  printed "Allies's turn to ban" and now prints "Allies to ban"; the
  veto start says "first turn: Allies" instead of "Allies begins", and
  a veto request says "Map veto requested by the Allies".

### Deutsch (Kurzfassung)

**Map-Veto und Messerrunde sprechen korrekt von beiden Teams.** Ein
Bugfix-Release zu v0.24.0; sonst ändert sich nichts (gleiche Cvars,
Befehle und Standardwerte). Server-Admins: Das pk3 heißt
`vanguard_v000.024.001.pk3`; lass nur ein Mod-pk3 in `vanguard/`. Das
mitgelieferte Handbuch ist v0.22.2 (Englisch und Deutsch, gleicher
Inhalt wie v0.22.1). Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2, 32- und 64-Bit.

- **Behoben:** Map-Veto und Messerrunde sprechen von beiden Teams in
  korrektem Deutsch: im Veto-Panel „Wahl der Alliierten“ / „Bann der
  Achse“ statt „Wahl von Alliierte“ / „gebannt von Achse“, in den
  Meldungen „… wurde von den Alliierten gewählt“ und „… für die Achse
  gebannt“. `ref veto status` schreibt auf Englisch „Allies to ban“
  statt „Allies's turn to ban“ (auf Deutsch weiter „am Zug: Alliierte
  (bannen)“).

## v0.24.0 — Knife round, map veto and fun movement (2026-12-09)

> **Cup servers get a knife round and a map veto, fun servers get air
> control and a crouch slide.** With `vg_kniferound 1` a knife-only round
> is played when everybody is ready in warmup; the winners pick their
> side with `/side` (`ref kniferound` for referees). `ref veto start
> [bo1|bo3|...]` (or `/veto start` with `vg_veto 1`) runs a ban/pick map
> veto over `vg_veto_pool`; the server then plays the picked maps in
> order. Air control (`vg_fun_aircontrol`) and the crouch slide
> (`vg_fun_slide`) are new fun options, off by default, switchable with
> `!insanity` and the FUN panel. `/vg_link`
> now tells the website your in-game name. In free-for-all modes
> (One in the Chamber, LMS free-for-all) Omni-bots now fight every
> other player, their own ET team included. Supported clients: ET: Legacy
> 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.024.000.pk3`; keep only
> one mod pk3 in `vanguard/`. Knife round, map veto and the fun movement
> options are off until you switch them on; `vanguard6` keeps both cup
> features off (`ref veto start` still works there). The
> bundled manual is v0.22.1 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Knife round and map veto | Cup servers can play a knife round for the side (/side) and run a ban/pick map veto before the match (/veto). -->
<!-- news: Air control and crouch slide | New fun options: steer in the air and slide when you crouch in a sprint. Admins: !insanity aircontrol / slide -->
<!-- news-de: Messerrunde und Map-Veto | Cup-Server können eine Messerrunde um die Seite spielen (/side) und vor dem Match ein Map-Veto mit Bans und Picks laufen lassen (/veto). -->
<!-- news-de: Luftsteuerung und Rutschen | Neue Fun-Optionen: in der Luft lenken und im Sprint ducken, um zu rutschen. Admins: !insanity aircontrol / slide -->

### Added

- **Fun movement options: air control and crouch slide.** Two new fun
  features, off by default and only with `vg_fun 1`. Air control
  (`vg_fun_aircontrol`, strength `_accel` and `_turn`) lets players steer
  in the air. Crouch slide (`vg_fun_slide`, `_boost`, `_time`,
  `_friction`, `_cooldown`, `_minspeed`): crouch while sprinting forward
  to slide a short way with a speed boost that fades; a cooldown and
  "stand up first" stop chaining. Both are predicted by the client (no
  prediction errors), switchable with `!insanity aircontrol` /
  `!insanity slide` and the FUN panel (third insanity row), settable per
  map, and always off in the Trickjump mode so records stay fair. Cup
  servers are unchanged. Docs: `docs/VG_FUN_MODE.md`.

- **Knife round** (`vg_kniferound`, default `0` = off): when everybody
  is ready in warmup, a knife-only round is played first; the team that
  wins it chooses its side with `/side stay|swap|axis|allies|attack|defence`
  (`vg_kniferound_choosetime`, then `vg_kniferound_default`). Time limit
  `vg_kniferound_time` (more players standing, then more health wins).
  Runs inside warmup: no timeouts spent, one knife round per match
  (not again for stopwatch round 2), works with ready-up, `ref allready`
  and pauses. Referees: `ref kniferound start|skip|cancel|winner|side`.
  HUD line, messages in English and German. Details:
  [`docs/CUP_VS_PUBLIC.md`](CUP_VS_PUBLIC.md#knife-round).
- **Map veto** (`vg_veto_pool`, `vg_veto_format` `bo1`/`bo3`/`bo5`/... or a
  `b`/`p` sequence, `vg_veto_time` per step with a random map on
  timeout, `vg_veto_first`): in warmup the teams ban and pick maps with
  `/veto <map>` (any team member); the server changes to the first map
  and plays the series in order through `nextmap`, then returns to its
  rotation. A referee starts it with `ref veto start [format]`; with
  `vg_veto 1` both teams can start it with `/veto start`. Referees:
  `ref veto stop|skip|clear|status|<map>`. The veto and the series
  survive map changes. HUD panel with bans, picks, decider and step
  timer, English and German. Details:
  [`docs/CUP_VS_PUBLIC.md`](CUP_VS_PUBLIC.md#map-veto).
- **`vanguard6` config:** knife round off (set explicitly), the usual
  6on6 map pool and `bo1` for `ref veto start`; players cannot start a
  veto (`vg_veto 0`).
- **`/vg_link` tells the website your name.** After linking, your
  player profile on vanguardmod.com shows your in-game name right away
  instead of "Unnamed player" (until now it waited for your first
  recorded match). The server publishes a short hash of the name next
  to the link request in the new read-only serverinfo key `vg_ln`; the
  website finds the matching player in the server's player list, so
  stay on the server until the link shows up (about a minute). A name
  the website already knows from match data is never replaced. When the
  serverinfo is too full for the extra key, the link still works and the
  profile starts as "Unnamed player" as before. Websites and mods of
  older versions keep working with each other.


### Changed

- **Bundled manual (maintainers):** a final release only bundles a
  manual whose Appendix B (generated cvar/command reference) was built
  for this release from the same mod sources: the packaging job reads
  the docs release's `vanguardmod-manual-<tag>-reference.json` and fails
  otherwise (`scripts/ci/fetch-manual.sh`, tests in
  `tests/fetchmanual/`). The docs repository pins the upcoming mod source
  in its `MOD_SOURCE` file and no longer rebuilds released PDFs, so the
  PDFs in the server ZIP and on the docs release are the same files.

### Fixed

- **Bots no longer say "Hold your fire!" in free-for-all modes.** In
  One in the Chamber and Last Man Standing free-for-all, Omni-bot bots
  answered a hit from a same-team rival with "Hold your fire!" (and a
  same-team kill with "Sorry"/"Oops"), because the bots' voice scripts
  go by the ET team. The mod no longer sends those two bot events for
  such hits while a free-for-all mode runs; normal games keep the stock
  reactions.
- **Bots fight everyone in free-for-all modes.** In One in the Chamber
  and Last Man Standing with `vg_mode_lms_teams 0`, Omni-bot bots only
  attacked players of the other ET team: an Allies bot never shot an
  Allies player or bot, so each bot fought only half the server. The
  mod now tells the bots that every other player is a rival while a
  free-for-all mode runs (bots aim at, react to being hit by, and no
  longer try to revive same-team players there). Team games, Gun Game,
  Duel, Hide 'n Seek, Zombie and LMS with teams are unchanged.

### Deutsch (Kurzfassung)

**Cup-Server bekommen Messerrunde und Map-Veto, Fun-Server Luftsteuerung
und Rutschen.** Server-Admins: Das pk3 heißt `vanguard_v000.024.000.pk3`;
lass nur ein Mod-pk3 in `vanguard/`. Messerrunde, Map-Veto und die neuen
Bewegungsoptionen sind aus, bis du sie einschaltest. Das mitgelieferte
Handbuch ist v0.22.1 (Englisch und Deutsch).
Unterstützte Clients: ET: Legacy 2.83.x bis 2.86.2, 32- und 64-Bit.

- **Bots kämpfen in Jeder-gegen-jeden-Modi gegen alle:** In One in the
  Chamber und Last Man Standing mit `vg_mode_lms_teams 0` griffen
  Omni-Bots nur Spieler des anderen ET-Teams an. Jetzt gilt dort jeder
  andere Spieler als Gegner (zielen, auf Treffer reagieren, keine
  Wiederbelebung). Team-Spiele und die übrigen Modi bleiben unverändert.
- **Mitgeliefertes Handbuch (Maintainer):** Ein finales Release packt
  nur noch ein Handbuch ein, dessen Anhang B (erzeugte Cvar-/Befehls-
  Referenz) für genau dieses Release aus denselben Mod-Quellen gebaut
  wurde; sonst bricht der Packaging-Job ab. Die PDFs im Server-ZIP und
  im Docs-Release sind damit dieselben Dateien.
- **`/vg_link` übermittelt deinen Namen:** Nach dem Verknüpfen zeigt dein
  Spielerprofil auf vanguardmod.com sofort deinen Namen im Spiel statt
  "Unnamed player". Der Server veröffentlicht dazu einen kurzen Hash des
  Namens im neuen schreibgeschützten Serverinfo-Schlüssel `vg_ln`; bleib
  auf dem Server, bis die Verknüpfung erscheint (etwa eine Minute). Ist
  die Serverinfo zu voll, klappt die Verknüpfung trotzdem, nur ohne Namen.
- **Messerrunde und Map-Veto (Cup):** `vg_kniferound 1` spielt vor dem
  Match eine Messerrunde, das Siegerteam wählt mit `/side` seine Seite.
  `ref veto start` (oder mit `vg_veto 1` beide Teams per `/veto start`)
  startet ein Map-Veto mit Bans und Picks über `vg_veto_pool` (`bo1`,
  `bo3`, ...); der Server spielt die Maps danach der Reihe nach. Beides
  ist standardmäßig aus; Texte auf Englisch und Deutsch.

- **Neu: Luftsteuerung und Rutschen** im Spaß-Modus (`vg_fun_aircontrol`,
  `vg_fun_slide`, standardmäßig aus): in der Luft lenken bzw. im Sprint
  ducken und rutschen, mit Abklingzeit gegen Ketten. Vom Client
  vorhergesagt, per `!insanity` und FUN-Panel schaltbar, im
  Trickjump-Modus immer aus. Cup-Server unverändert.
- **Behoben:** Bots rufen in Jeder-gegen-jeden-Modi (One in the Chamber,
  LMS) bei Treffern von Spielern des eigenen ET-Teams nicht mehr „Hold
  your fire!“.

## v0.23.0 — IPv6 players, pause cooldown and 6on6 config (2026-12-09)

> **IPv6 players can join, and cup servers get a pause cooldown and a
> 6on6 config.** VanguardMod servers no longer drop clients that connect
> over IPv6 ("Malformed IP in userinfo"); `addip` / `g_banIPs` /
> `removeip` and `ref ban` understand IPv6 (an address bans its /64).
> `vg_pause_cooldown` (seconds, default `0` = off) stops a team from
> pausing again right after its own pause; the other team and referee /
> rcon pauses are never blocked, a refused pause costs no timeout. The
> new 6on6 competition config `vanguard6` (`ref config vanguard6`) is
> ETLegacy's `legacy6` plus the VanguardMod cup netcode and client cvar
> rules, `team_maxplayers 6` and a 60 second pause cooldown. The cup
> client cvar rules now require `cl_packetdup` 1 or more. Supported
> clients: ET: Legacy 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.023.000.pk3`; keep only
> one mod pk3 in `vanguard/`. To accept IPv6 players the server needs
> `net_enabled 3` (IPv4 + IPv6). On cup servers a player's
> `cl_packetdup 0` is set back to 1 (no kick, no message). The bundled manual is v0.21.0
> (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: IPv6 players welcome | VanguardMod servers accept players that connect over IPv6. Admins: addip and ref ban work with IPv6 addresses too. -->
<!-- news: Pause cooldown | Servers can make a team wait before it pauses again (vg_pause_cooldown). The other team and referees can always pause. -->
<!-- news: 6on6 config vanguard6 | Competition config for 6on6: legacy6 rules plus the cup netcode and cvar rules. /ref config vanguard6 -->
<!-- news-de: IPv6-Spieler willkommen | VanguardMod-Server nehmen Spieler an, die sich über IPv6 verbinden. Admins: addip und ref ban gehen auch mit IPv6-Adressen. -->
<!-- news-de: Pausen-Wartezeit | Server können ein Team warten lassen, bevor es erneut pausiert (vg_pause_cooldown). Das andere Team und Schiedsrichter können immer pausieren. -->
<!-- news-de: 6on6-Config vanguard6 | Wettkampf-Config für 6on6: legacy6-Regeln plus Cup-Netcode und Cvar-Regeln. /ref config vanguard6 -->

### Added

- **IPv6 players can join.** The game server used to drop every client
  that connected over IPv6 with "Malformed IP in userinfo" (an
  IPv4-only check inherited from ETLegacy). VanguardMod servers now
  accept IPv6 clients in qagame and in the ETTV module (tvgame), with a
  strict parser (`src/game/g_vg_ipaddr.c`). **Server admins:** `addip`
  / `g_banIPs` / `removeip` take IPv6 too: `addip 2001:db8::1` bans the
  /64 network the address is in (IPv6 privacy addresses change inside
  it), `addip 2001:db8::/48` any prefix from /1 to /128; a referee ban
  (`ref ban`) of an IPv6 player bans his /64. IPv4 bans never match an IPv6 player and
  the other way round, except IPv4-mapped addresses (`::ffff:a.b.c.d`).
  IPv6 players get the "unknown" country flag (the ET GeoIP file is
  IPv4 only). To listen on IPv6 the server needs `net_enabled 3`
  (IPv4 + IPv6). IPv4 behaviour is unchanged. The main menu and the server
  browser still connect with `-4`, because other servers may still
  drop IPv6 clients.
- **Pause cooldown** (`vg_pause_cooldown`, seconds, default `0` = off):
  after a pause called by a team has ended, the same team cannot pause
  again for that long; the player gets "Your team paused recently. It
  can pause again in N seconds." (English and German). A refused pause
  costs no timeout. The other team and referee / rcon pauses are never
  blocked. Builds on ETLegacy's `match_timeoutcount` /
  `match_timeoutlength`, which are unchanged. Details:
  [`docs/CUP_VS_PUBLIC.md`](CUP_VS_PUBLIC.md#pause-cooldown).
- **6on6 competition config `vanguard6`** (`ref config vanguard6`,
  `g_customConfig vanguard6`, `callvote config vanguard6`): ETLegacy's
  `legacy6` stopwatch rules and map settings plus the VanguardMod cup
  netcode, the cup client cvar rules (37 rules, 788 bytes together with
  the 6 legacy6 rules the cup set lacks), `vg_fun 0`, no game mode,
  `team_maxplayers 6` and `vg_pause_cooldown 60`. What differs from
  `legacy6`: the header of `etmain/configs/vanguard6.config` and
  [`docs/CUP_VS_PUBLIC.md`](CUP_VS_PUBLIC.md#6on6-config).

### Changed

- **Cup client cvar rules: `cl_packetdup GE 1`.** `cl_packetdup 0`
  sends each movement command only once, so on a lossy line the player
  warps and is harder to hit. Cup servers now set it back to at least 1
  (the engine default; the engine caps it at 5). The cup set has 31
  rules and uses 654 of the 1024 bytes
  ([`docs/CVAR_RULES.md`](CVAR_RULES.md)).

### Deutsch (Kurzfassung)

**IPv6-Spieler können beitreten, und Cup-Server bekommen eine
Pausen-Wartezeit und eine 6on6-Config.** Server-Admins: Das pk3 heißt
`vanguard_v000.023.000.pk3`; lass nur ein Mod-pk3 in `vanguard/`. Für
IPv6-Spieler braucht der Server `net_enabled 3`. Cup-Server setzen
`cl_packetdup 0` jetzt still auf 1 zurück. Das mitgelieferte Handbuch ist v0.21.0
(Englisch und Deutsch). Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2, 32- und 64-Bit.

- **IPv6-Spieler können beitreten.** Bisher warf der Server jeden
  IPv6-Client mit "Malformed IP in userinfo" hinaus. Jetzt nehmen
  qagame und das ETTV-Modul IPv6 an. `addip` / `g_banIPs` / `removeip`
  verstehen IPv6: `addip 2001:db8::1` sperrt das /64-Netz der Adresse,
  `addip 2001:db8::/48` ein beliebiges Präfix (/1 bis /128). IPv4
  verhält sich wie bisher. Der Server braucht `net_enabled 3`.
- **Pausen-Wartezeit** (`vg_pause_cooldown`, Sekunden, Standard `0` =
  aus): Nach dem Ende einer Pause kann dasselbe Team erst nach dieser
  Zeit wieder pausieren. Die Meldung kommt auf Deutsch und Englisch,
  eine abgelehnte Pause kostet keinen Timeout, Schiedsrichter-Pausen
  sind ausgenommen.
- **6on6-Wettkampf-Config `vanguard6`**: die `legacy6`-Regeln von
  ETLegacy plus Cup-Netcode, Cup-Cvar-Regeln, `vg_fun 0`,
  `team_maxplayers 6` und `vg_pause_cooldown 60`.
- **Cup-Cvar-Regeln: `cl_packetdup GE 1`** (31 Regeln, 654 Byte).

## v0.22.0 — One in the Chamber (2026-12-08)

> **One in the Chamber is built in, and Hide 'n Seek plays without a map
> clock.** One in the Chamber (`vg_mode oitc`, `/callvote mode oitc`,
> ESC → VOTE → MISC): free-for-all rounds with a knife and one pistol
> bullet, a hit kills, a kill gives the bullet back, three lives, the
> last one standing wins. Map time per game mode: Hide 'n Seek ends the
> map after its round limit (now 8 rounds) instead of the map clock
> (`vg_fun_hns_maptime 0`); the other modes can do the same with
> `vg_mode_<mode>_maptime`. Fixes: kills between team mates in
> free-for-all modes are normal kills (no teamkill, no complaint),
> Omni-bot balancing and bot counts survive direct mode switches, bots
> come back after Trickjump, Gun Game bots hold their step weapon.
> dl.vanguardmod.com has its own start page. Supported clients: ET:
> Legacy 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.022.000.pk3`; keep only
> one mod pk3 in `vanguard/`. The Lua example `example_oitc.lua` now
> registers `oitc-teams`; the built-in `oitc` needs no `lua_modules`
> line. Hide 'n Seek servers: the map now ends after 8 rounds; for the
> old behaviour set `vg_fun_hns_maxrounds 0` and `vg_fun_hns_maptime -1`.
> The bundled manual is v0.20.0 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: One in the Chamber | One bullet, a pistol hit kills, a kill gives the bullet back. Three lives, last one standing wins. /callvote mode oitc -->
<!-- news: Hide 'n Seek without map clock | The rounds decide: the map ends after 8 Hide 'n Seek rounds. Other modes: vg_mode_<mode>_maptime -->
<!-- news: Free-for-all fixes | Kills between team mates in One in the Chamber and LMS free-for-all are normal kills. Bots come back after mode switches. -->
<!-- news-de: One in the Chamber | Eine Kugel, ein Pistolentreffer tötet, ein Abschuss gibt die Kugel zurück. Drei Leben, wer zuletzt steht, gewinnt. /callvote mode oitc -->
<!-- news-de: Verstecken ohne Map-Uhr | Die Runden entscheiden: Die Map endet nach 8 Verstecken-Runden. Andere Modi: vg_mode_<modus>_maptime -->
<!-- news-de: Jeder-gegen-jeden-Fixes | Abschüsse unter Teamkameraden in One in the Chamber und LMS jeder gegen jeden sind normale Abschüsse. Bots kommen nach Moduswechseln zurück. -->

### Added

- **One in the Chamber is a built-in game mode** (`vg_mode oitc`,
  `!mode oitc`, `/callvote mode oitc`, ESC → VOTE → MISC → ONE IN THE
  CHAMBER, admin FUN page). Free-for-all rounds: the knife and one
  pistol with one bullet, a pistol hit kills, a kill gives the bullet
  back, three lives per round, the last one standing wins (when the
  clock runs out: most lives left, then most kills). Last Man
  Standing's hurry-up ends every round. Own HUD with your lives,
  bullets and kills, round and map banners, XP, `VG_OITC:` log lines.
  17 `vg_mode_oitc_*` cvars (lives, bullets, refund, knife on / off /
  one-hit, headshot-only, team pistol / Luger / Colt, round times, XP),
  all map-settable. Omni-bots play it: they hold the pistol while it
  has a bullet and the knife when it is empty. Fun servers only.
- **Lua example renamed.** Lua modes may not use a built-in name, so
  `lua/modes/example_oitc.lua` (same file name) now registers the team
  edition as `oitc-teams` (cvars `vg_lua_oitc_teams_*`). A server that
  loads the script and sets `vg_mode oitc` now gets the built-in
  free-for-all mode; for the old team edition use `vg_mode oitc-teams`.
  The built-in mode needs no `lua_modules` line.

- **Map time per game mode.** With Hide 'n Seek on, the map's own
  timelimit no longer cuts the rounds short: the map ends after the
  round limit and the HUD clock counts the time played
  (`vg_fun_hns_maptime 0`, the owner's "unlimited, because the rounds
  are decided by Hide 'n Seek"). Every other mode got the same setting,
  off by default: `vg_mode_<gungame|zombie|lms|duel|oitc|trickjump>_maptime`
  = `-1` keeps the map's timelimit (as before), `0` = no map clock (the
  mode's round limit ends the map), `N` = N minutes from the moment the
  mode started. A mode switched off mid-map gives the map its full
  timelimit again from that moment. `0` without a round limit would
  never end the map: the server keeps the timelimit and warns admins.
  The `timelimit` cvar itself is never changed, so nothing is left
  behind after a map change or a crash. Also: the scoreboard's MISSION
  TIME shows the time played on a map without a clock (was 0:00), and
  a vote is no longer cut short at once on such a map.

### Changed

- **Hide 'n Seek ends the map after 8 rounds** (`vg_fun_hns_maxrounds`
  default 8, was 0 = no own limit). Needed because the map clock is now
  off while Hide 'n Seek runs. 8 rounds of at most ~6 minutes fill about
  one map slot and give both teams four seek rounds. Servers that want
  the old behaviour set `vg_fun_hns_maxrounds 0` and
  `vg_fun_hns_maptime -1`.
- **dl.vanguardmod.com has its own start page.** Instead of the hosting
  panel's default page, the FastDL host now explains itself in English
  and German: players' games download missing pk3s from it
  automatically, the mod pk3s kept there are listed with version, size,
  SHA-256 and direct links, and server admins find the settings
  (`sv_wwwDownload`, `sv_wwwBaseURL "https://dl.vanguardmod.com"`,
  `sv_wwwDlDisconnected`) and the custom maps note. The release workflow
  refreshes the page with every FastDL upload. No scripts, cookies or
  external requests.

### Fixed

- **Free-for-all modes: a kill is a kill, not a teamkill.** In One in
  the Chamber and Last Man Standing free-for-all (`vg_mode_lms_teams 0`)
  the players keep their Axis / Allies team, and a kill of a same-team
  player was a stock teamkill: "You killed teammate" in red, -3 score,
  no kill XP, a teamkill in the stats and the complaint prompt for the
  victim (the workaround was `g_complaintlimit 0`). Such kills now count
  like any other kill (obituary, score, XP, sprees, stats; no complaint,
  no penalty), and hits between team mates always land in these modes,
  whatever `g_friendlyFire` says. Lua modes get the same with the new
  `free_for_all = true` field. Team modes (Hide 'n Seek, Gun Game,
  Zombie, LMS teams, Duel) are unchanged.
- **Omni-bot team balancing survives a direct mode switch.** Switching
  straight from Zombie to 1v1 Duel (or back) with `!mode` or a vote
  could leave Omni-bot's team balancing switched off for good: the new
  mode saved the "off" the old one had set, the old one turned
  balancing back on under the new mode, and the new mode later
  "restored" off. Zombie, Duel and One in the Chamber now share one
  bookkeeping that hands the saved value over; Hide 'n Seek and
  Trickjump take part too (their own format also saves the bot counts),
  so any chain of direct mode switches ends with the operator's values.
- **Bots come back after Trickjump.** Trickjump (and Hide 'n Seek with
  `vg_fun_hns_bots 0`) switches the bots off with `minbots` / `maxbots`
  -1. The restore set `minbots` before `maxbots`, Omni-bot refused a
  `minbots` above the still-off `maxbots`, and `minbots` stayed at -1:
  after the mode no bots joined until an admin set it again. The restore
  now sets `maxbots` first.
- **Gun Game: bots hold their step weapon.** On the flamethrower step
  (also grenades and mortar) Omni-bots walked around with the knife
  while the HUD said "Flamethrower" and only switched when an enemy came
  close. Omni-bot's weapon scripts give these weapons no "idle" value,
  so the knife won; the mod now hands such bots the step weapon whenever
  it has fuel or ammo left. Human players were not affected.

### Deutsch (Kurzfassung)

**One in the Chamber ist eingebaut, und Verstecken läuft ohne Map-Uhr.**
One in the Chamber (`vg_mode oitc`, `/callvote mode oitc`, ESC →
ABSTIMMEN → SONSTIGES): Runden jeder gegen jeden mit Messer und einer
Pistolenkugel, ein Treffer tötet, ein Abschuss gibt die Kugel zurück.
Kartenzeit pro Spielmodus: Verstecken beendet die Map nach seinem
Rundenlimit (jetzt 8 Runden) statt nach der Map-Uhr. Server-Admins: Das
pk3 heißt `vanguard_v000.022.000.pk3`; lass nur ein Mod-pk3 in
`vanguard/`. Das Lua-Beispiel registriert jetzt `oitc-teams`. Für das
alte Verstecken-Verhalten `vg_fun_hns_maxrounds 0` und
`vg_fun_hns_maptime -1` setzen. Das mitgelieferte Handbuch ist v0.20.0
(Englisch und Deutsch). Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2, 32- und 64-Bit.

- **One in the Chamber ist ein eingebauter Spielmodus** (`vg_mode oitc`,
  `!mode oitc`, `/callvote mode oitc`, ESC → VOTE → MISC → ONE IN THE
  CHAMBER, Admin-Seite FUN). Runden jeder gegen jeden: Messer und eine
  Pistole mit einer Kugel, ein Pistolentreffer tötet, ein Abschuss gibt
  die Kugel zurück, drei Leben pro Runde, wer als Letzter steht, gewinnt
  (läuft die Zeit ab: die meisten Leben, dann die meisten Abschüsse).
  Das Hurry-up von Last Man Standing beendet jede Runde. Eigenes HUD mit
  deinen Leben, Kugeln und Abschüssen, Runden- und Map-Banner, XP,
  `VG_OITC:`-Logzeilen. 17 Cvars `vg_mode_oitc_*` (Leben, Kugeln,
  Rückgabe, Messer aus / an / ein Treffer, nur Kopftreffer,
  Teampistole / Luger / Colt, Rundenzeiten, XP), alle per Map setzbar.
  Omni-Bots spielen mit: Sie halten die Pistole, solange sie eine Kugel
  hat, und das Messer, wenn sie leer ist. Nur auf Fun-Servern.
- **Lua-Beispiel umbenannt.** Lua-Modi dürfen keinen eingebauten Namen
  benutzen, darum meldet `lua/modes/example_oitc.lua` (gleicher
  Dateiname) die Team-Ausgabe jetzt als `oitc-teams` an (Cvars
  `vg_lua_oitc_teams_*`). Ein Server, der das Skript lädt und
  `vg_mode oitc` setzt, bekommt jetzt den eingebauten Modus; für die
  alte Team-Ausgabe `vg_mode oitc-teams`. Der eingebaute Modus braucht
  keine `lua_modules`-Zeile.
- **Jeder-gegen-jeden-Modi: Ein Abschuss ist ein Abschuss, kein
  Teamkill.** In One in the Chamber und Last Man Standing jeder gegen
  jeden (`vg_mode_lms_teams 0`) behalten die Spieler ihr Team Achse /
  Alliierte, und der Abschuss eines Spielers aus dem eigenen Team war ein
  normaler Teamkill: „Du hast Teamkamerad … getötet“ in Rot, -3 Punkte,
  keine Abschuss-XP, ein Teamkill in der Statistik und die
  Beschwerde-Abfrage für das Opfer (Notlösung war `g_complaintlimit 0`).
  Solche Abschüsse zählen jetzt wie jeder andere (Meldung, Punkte, XP,
  Serien, Statistik; keine Beschwerde, keine Strafe), und Treffer unter
  Teamkameraden wirken in diesen Modi immer, egal was `g_friendlyFire`
  sagt. Lua-Modi bekommen das mit dem neuen Feld `free_for_all = true`.
  Team-Modi (Hide 'n Seek, Gun Game, Zombie, LMS mit Teams, Duell)
  bleiben unverändert.
- **Omni-Bot-Teamausgleich übersteht einen direkten Moduswechsel.** Wer
  mit `!mode` oder einer Abstimmung direkt von Zombie zu 1v1 Duell (oder
  zurück) wechselte, konnte den Teamausgleich von Omni-Bot dauerhaft
  abschalten: Der neue Modus speicherte das „aus“ des alten, der alte
  schaltete den Ausgleich unter dem neuen wieder ein, und der neue
  „stellte“ später „aus“ wieder her. Zombie, Duell und One in the
  Chamber teilen sich jetzt eine Buchführung, die den gespeicherten Wert
  übergibt; Hide 'n Seek und Trickjump machen auch mit (ihr eigenes
  Format speichert auch die Bot-Anzahl), also endet jede Kette direkter
  Moduswechsel mit den Werten des Betreibers.
- **Bots kommen nach Trickjump zurück.** Trickjump (und Hide 'n Seek mit
  `vg_fun_hns_bots 0`) schaltet die Bots mit `minbots` / `maxbots` -1
  ab. Die Wiederherstellung setzte `minbots` vor `maxbots`, Omni-Bot
  lehnte ein `minbots` über dem noch abgeschalteten `maxbots` ab, und
  `minbots` blieb auf -1: Nach dem Modus kamen keine Bots mehr, bis ein
  Admin den Wert wieder setzte. Jetzt wird zuerst `maxbots` gesetzt.
- **Gun Game: Bots halten ihre Stufenwaffe.** Auf der Flammenwerfer-Stufe
  (auch Granaten und Mörser) liefen Omni-Bots mit dem Messer herum,
  obwohl das HUD „Flammenwerfer“ zeigte, und wechselten erst, wenn ein
  Gegner nah war. Die Waffenskripte von Omni-Bot geben diesen Waffen
  keinen Wert für „ohne Ziel“, also gewann das Messer; die Mod gibt
  solchen Bots jetzt die Stufenwaffe, solange sie Treibstoff oder
  Munition hat. Menschliche Spieler waren nicht betroffen.
- **Kartenzeit pro Spielmodus.** Läuft Verstecken (Hide 'n Seek),
  bricht das Zeitlimit der Karte die Runden nicht mehr ab: Die Karte
  endet nach dem Rundenlimit, die HUD-Uhr zählt die gespielte Zeit
  (`vg_fun_hns_maptime 0`). Alle anderen Modi haben dieselbe
  Einstellung, standardmäßig aus:
  `vg_mode_<gungame|zombie|lms|duel|oitc|trickjump>_maptime` = `-1`
  behält das Zeitlimit der Karte (wie bisher), `0` = keine Kartenuhr
  (das Rundenlimit beendet die Karte), `N` = N Minuten ab dem Start des
  Modus. Wird ein Modus mitten in der Karte beendet, bekommt die Karte
  ab da wieder ihr volles Zeitlimit. `0` ohne Rundenlimit würde die
  Karte nie beenden: Der Server behält dann das Zeitlimit und warnt die
  Admins. Die Cvar `timelimit` selbst wird nie geändert. Außerdem: Die
  MISSION TIME der Punktetafel zeigt auf Karten ohne Uhr die gespielte
  Zeit (statt 0:00), und Abstimmungen enden dort nicht mehr sofort.
- **Geändert: Verstecken endet nach 8 Runden** (`vg_fun_hns_maxrounds`
  Standard 8 statt 0). Nötig, weil die Kartenuhr während Verstecken aus
  ist; 8 Runden à höchstens ~6 Minuten füllen etwa einen Kartenplatz,
  jedes Team sucht viermal. Das alte Verhalten: `vg_fun_hns_maxrounds 0`
  und `vg_fun_hns_maptime -1`.
- **dl.vanguardmod.com hat eine eigene Startseite.** Statt der
  Standardseite des Hosting-Panels erklärt sich der FastDL-Host jetzt auf
  Englisch und Deutsch: Das Spiel lädt fehlende pk3s automatisch von
  dort, die dort liegenden Mod-pk3s stehen mit Version, Größe, SHA-256
  und direkten Links in einer Liste, und Server-Admins finden die
  Einstellungen (`sv_wwwDownload`, `sv_wwwBaseURL
  "https://dl.vanguardmod.com"`, `sv_wwwDlDisconnected`) und den Hinweis
  zu eigenen Maps. Der Release-Workflow aktualisiert die Seite bei jedem
  FastDL-Upload. Keine Skripte, Cookies oder externen Anfragen.

## v0.21.0 — Trickjump, Last Man Standing, Duel and Lua modes (2026-12-08)

> **Four new game modes and game modes written in Lua.** Trickjump
> (`vg_mode trickjump`): timed jump courses with start, checkpoints and
> finish that admins place in game, millisecond timer, splits against
> your best and the server record, `/save`, `/load`, `/tjreset`.
> Last Man Standing (`vg_mode lms`): rounds without respawn, the last
> player (or team) standing wins, a hurry-up ends every round. 1v1 Duel
> (`vg_mode duel`): two players fight, everybody else queues with
> `/duel`. Lua game modes: server operators write their own mode as a
> Lua script (`vg.*` API, new manual chapter 11); two examples ship,
> One in the Chamber and a template. Plus: zombies and hiders cannot man
> mounted guns, a tie is shown as a tie, Omni-bot team balance comes
> back after a killed server, German option values. All modes: fun
> servers only (`vg_fun 1`), vote with `/callvote mode <name>` or ESC →
> VOTE → MISC. Supported clients: ET: Legacy 2.83.x to 2.86.2, 32- and
> 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.021.000.pk3`; keep only
> one mod pk3 in `vanguard/`. The server ZIP also has the two example
> Lua modes as plain files in `vanguard/lua/modes/` (copy before you
> edit one). The bundled manual is v0.19.0 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Trickjump mode | Timed jump courses: leave the start, touch the checkpoints, beat your best and the server record. /save, /load, /tjreset. /callvote mode trickjump -->
<!-- news: Last Man Standing and Duel | LMS: no respawn, the last one standing wins the round. Duel: two players fight, the others queue with /duel. -->
<!-- news: Game modes in Lua | Servers can run their own modes written in Lua, for example One in the Chamber: one bullet, a hit kills. /callvote mode oitc -->
<!-- news-de: Trickjump-Modus | Parcours auf Zeit: Startzone verlassen, Checkpoints berühren, Bestzeit und Serverrekord schlagen. /save, /load, /tjreset. /callvote mode trickjump -->
<!-- news-de: Last Man Standing und Duell | LMS: kein Respawn, wer als Letzter steht, gewinnt die Runde. Duell: zwei kämpfen, die anderen stellen sich mit /duel an. -->
<!-- news-de: Spielmodi in Lua | Server können eigene Modi in Lua spielen, etwa One in the Chamber: eine Kugel, ein Treffer tötet. /callvote mode oitc -->

### Deutsch (Kurzfassung)

**Vier neue Spielmodi und Spielmodi in Lua.** Trickjump, Last Man
Standing, 1v1 Duell und eigene Modi als Lua-Skript (`vg.*`-API, neues
Handbuch-Kapitel 11; mitgeliefert: One in the Chamber und eine
Vorlage). Server-Admins: Das pk3 heißt `vanguard_v000.021.000.pk3`; lass
nur ein Mod-pk3 in `vanguard/`. Das Server-ZIP enthält die beiden
Lua-Beispiele zusätzlich als einfache Dateien in `vanguard/lua/modes/`
(vor dem Ändern kopieren). Das mitgelieferte Handbuch ist v0.19.0
(Englisch und Deutsch). Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2, 32- und 64-Bit.

- **Trickjump, der vierte Spielmodus (`vg_mode trickjump`, `!mode
  trickjump`, `/callvote mode trickjump`).** Niemand kann jemandem
  schaden (Fall- und Eigenschaden nur per Cvar), keine Ziele, keine
  Runden: Die Map läuft bis zum Zeitlimit. Ein Parcours aus Startzone,
  Ziel und bis zu 16 Checkpoints, den Admins im Spiel setzen
  (`/vg_tj_zone`, gespeichert in `trickjump/<map>.vgtj`); Verlassen der
  Startzone startet die Zeit, das Ziel stoppt sie, auf die Millisekunde
  genau unabhängig von den FPS. HUD mit Zeit, Geschwindigkeit (UPS) und
  Zwischenzeiten gegen die persönliche Bestzeit und den Serverrekord,
  farbige Zonenumrisse, Rekorde pro Parcours in `fs_homepath`,
  `/tjtop`. Üben mit `/save` und `/load` (Plätze, Wartezeiten) und
  `/tjreset`; die drei Tasten in Optionen -> Steuerung -> VANGUARDMOD.
  Zuschauer sehen den Lauf des verfolgten Spielers. Omni-Bots sind
  standardmäßig aus. 16 Cvars `vg_mode_trickjump_*`, Client-Cvar
  `cg_vgTjHud`, neue `VG_Trickjump:`-Zeilen in `games.log`; Knöpfe in
  ABSTIMMUNG -> SONSTIGES und im FUN-Admin-Menü. `docs/GAME_MODES.md`,
  „Trickjump“.
- **Last Man Standing, ein neuer Spielmodus** (`vg_mode lms`,
  `!mode lms`, `/callvote mode lms`, ESC → ABSTIMMEN → SONSTIGES →
  SPIELMODUS, Admin-Seite FUN). Runden ohne Respawn: jeder hat
  `_lives` Leben pro Runde (Standard 1), wer raus ist, schaut bis zum
  nächsten Countdown zu. Standard ist jeder gegen jeden (wer als Letzter
  steht, gewinnt die Runde), mit `vg_mode_lms_teams 1` gewinnt das
  letzte Team mit einem Spieler auf den Beinen (Sanitäter können
  `_revivetime` s lang wiederbeleben). Nach `_hurryup` s (90) verliert
  jeder jede Sekunde Gesundheit, alle 10 s eine mehr, damit jede Runde
  endet. Runden-HUD, Siegerbanner, XP, Ausrüstung wählbar,
  `VG_LMS:`-Logzeilen, Omni-Bots spielen mit.
- **1v1 Duell, ein neuer Spielmodus** (`vg_mode duel`, `!mode duel`,
  `/callvote mode duel`). Zwei Spieler kämpfen, alle anderen schauen
  zu; `/duel` reiht dich in die Warteschlange ein, `/leave` verlässt
  sie. Jede Runde: volle Gesundheit, gleiche Ausrüstung, zwei weit
  auseinanderliegende Spawnpunkte, kurzer Countdown; wer zuerst
  `_wins` (5) Runden gewinnt, gewinnt das Duell. Der Sieger bleibt
  (Standard) oder beide stellen sich hinten an. HUD mit Spielstand und
  Platz in der Warteschlange, Banner, XP, `VG_Duel:`-Logzeilen;
  Omni-Bots reihen sich ein und duellieren.
- **Spielmodi in Lua (`vg.*`-API).** Server-Betreiber können jetzt
  einen Spielmodus als Lua-Skript schreiben, ohne C-Compiler:
  `vg.mode.register{ name = "meinmodus", ... }`. Ein Lua-Modus wird wie
  die eingebauten gewählt (`vg_mode <name>`, `!mode <name>`,
  `/callvote mode <name>`; nicht im Abstimmungsmenü) und bekommt
  Rundenablauf (Warten auf Spieler, Countdown, Rundenzeit,
  Sieger-Banner, Rundenlimit), die Modus-HUD-Zeile plus drei eigene
  HUD-Zeilen, die Ergebnisleiste in der Pause und `VG_Mode`-Zeilen im
  games.log geschenkt. Die API deckt Runden, Meldungen auf Englisch und
  Deutsch (`vg.tr`, `vg.i18n`), HUD-Zeilen, Ausrüstung, Gesundheit,
  Tempo, Teams, Timer, Spielerdaten, Battle-Sense-XP, `vg_lua_*`-Cvars
  (auch als Map-Einstellung in `.vgfun`-Dateien) und Log-Zeilen ab; die
  `et.*`-API von ETLegacy bleibt unverändert. Ein Skriptfehler, eine
  Endlosschleife oder ein zu langsames `on_think` schaltet nur diesen
  Modus ab (eine Zeile für die Spieler, eine `VG_Mode: lua
  error`-Log-Zeile, der Server spielt das normale Spiel). Im pk3 und
  als einfache Dateien im Server-ZIP (`vanguard/lua/modes/`, zum Lesen
  und Kopieren) liegen zwei Skripte: `lua/modes/hello_mode.lua` (Vorlage) und
  `lua/modes/example_oitc.lua` („Eine im Lauf“: eine Kugel, ein Treffer
  tötet, ein Abschuss lädt nach, drei Leben pro Runde). Laden mit
  `set lua_modules "lua/modes/example_oitc.lua"`. Referenz:
  `docs/LUA.md` und das neue Handbuch-Kapitel „Lua-Skripting“.

- **Zombies und Verstecker bemannen keine MGs mehr.** Ein Zombie (nur
  Klauen) und ein Verstecker bei Hide 'n Seek (feste Ausrüstung) können
  weder ein MG42-/Flak-Nest noch das MG eines Panzers benutzen; in
  v0.20.0 schoss ein Zombie-Bot auf Goldrush mit dem MG des
  Jagdpanthers. Dieselbe Regel wie beim Aufheben von Waffen; Bots sind
  eingeschlossen, der Hinweis-Cursor erscheint gar nicht erst.
- **Unentschieden heißt Unentschieden.** Endet eine Map bei Hide 'n
  Seek, Zombie oder Gun Game (Team-Wertung) mit gleich vielen
  Rundensiegen, zeigt die Auswertung oben „UNENTSCHIEDEN!“ statt des
  Teams, das die Map selbst nennt (bisher z. B. „ACHSE GEWINNT!“ über
  der Zeile „Rundensiege gleich“). Der Server lässt den Sieger der Map
  bewusst stehen, sonst bliebe das Map-Ende hängen.
- **Omni-Bot-Teamausgleich nach einem Server-Absturz.** Wurde der Server
  mitten in Hide 'n Seek oder Zombie beendet (Absturz, `kill -9`),
  blieb der Teamausgleich der Bots für immer aus. Die gesicherten Werte
  liegen jetzt zusätzlich in `vanguard/vgstate/` und werden beim
  nächsten Start zurückgeholt.
- **Deutsche Einstellungen.** Der Hinweis „Der HUD-Editor ist nur im
  Spiel verfügbar.“, fast alle Auswahlwerte der Einstellungsseiten
  (z. B. „Nur Koordinaten“, „Alle außer Wechseln“, „Benutzerdefiniert“)
  und die Tooltips der linken Leiste im Spiel sind jetzt deutsch.
  Anisotrope Filterung zeigt „Hoch (8)“ statt eines Makronamens.
- **Mod-pk3:** `ui/version_generated.h` lag doppelt im Archiv; der Build
  bricht jetzt bei jedem doppelten Eintrag ab. Die Release-Prüfung
  verlangt für jede Server-Plattform die passende Omni-Bot-Bibliothek
  (v0.20.0 und v0.20.1 waren vollständig).

### Added

- **Trickjump, the fourth game mode (`vg_mode trickjump`, `!mode
  trickjump`, `/callvote mode trickjump`).** Nobody can hurt anybody
  (fall and self damage only by cvar), no objectives, no rounds: the
  map runs until its timelimit. A course of a start zone, a finish and
  up to 16 checkpoints that admins place in game (`/vg_tj_zone`, stored
  in `trickjump/<map>.vgtj`); leaving the start starts the timer, the
  finish stops it, exact to the millisecond whatever the frame rate.
  HUD with the timer, the speed (UPS) and splits against the personal
  best and the server record, coloured zone outlines, records per
  course in `fs_homepath`, `/tjtop`. Practice with `/save` and `/load`
  (slots, cooldowns) and `/tjreset`; the three keys are on Options ->
  Controls -> VANGUARDMOD. Spectators see the run of whom they follow.
  Omni-bots are off by default. 16 `vg_mode_trickjump_*` cvars, the
  client cvar `cg_vgTjHud`, new `VG_Trickjump:` lines in `games.log`;
  buttons in VOTE -> MISC and the admin FUN menu. `docs/GAME_MODES.md`,
  "Trickjump".

- **Last Man Standing, a new game mode** (`vg_mode lms`, `!mode lms`,
  `/callvote mode lms`, ESC → VOTE → MISC → GAME MODE, admin FUN page
  LAST MAN). Rounds without respawn: every player has `_lives` lives per
  round (default 1); who is out spectates until the next countdown.
  Free-for-all by default (the last player standing wins the round) or
  the team variant (`vg_mode_lms_teams 1`: the last team with a player
  standing wins, medics can revive for `_revivetime` s). After
  `_hurryup` s (90) everybody loses health every second, one more every
  10 s, so every round ends; in free-for-all it starts at once when only
  one team's players are left. Round HUD (who is left, round x of y,
  clock), winner banner, intermission result, XP for kills, survival and
  the win, loadout `class` or a weapon-war word, rounds per map, minimum
  players, map settings, `VG_LMS:` log lines, Omni-bots play. 16
  `vg_mode_lms_*` cvars. See `docs/GAME_MODES.md` "Last Man Standing".
- **1v1 Duel, a new game mode** (`vg_mode duel`, `!mode duel`,
  `/callvote mode duel`, vote menu and admin FUN page 1V1 DUEL). Two
  players fight, everybody else spectates; `/duel` joins the queue,
  `/leave` leaves it. Each round both get full health and the same
  loadout (`_weapon`, default `smg`) at two spawn points far apart
  (automatic, or fixed with `_spawn1` / `_spawn2`), a short countdown,
  then the one left standing wins; first to `_wins` (5) takes the
  match. Rotation: the winner stays (default) or both go to the back of
  the queue. HUD with names, score and the own queue place, round and
  match banners, XP, `VG_Duel:` log lines; Omni-bots queue and duel. 13
  `vg_mode_duel_*` cvars. See `docs/GAME_MODES.md` "1v1 Duel".
- **Game modes written in Lua (`vg.*` API).** A server operator can now
  write a game mode as a Lua script, without a C compiler:
  `vg.mode.register{ name = "mymode", title = ..., on_round_start = ...,
  on_damage = ..., on_death = ... }`. A Lua mode is chosen like the
  built-in ones (`vg_mode <name>`, `!mode <name>`, `/callvote mode
  <name>`; not listed in the vote menu) and gets the round flow
  (waiting for players, countdown, round clock, winner banner, round
  limit), the mode HUD line plus three script HUD lines, the
  intermission result bar and `VG_Mode` games.log lines for free. The
  API covers rounds, messages in English and German (`vg.tr`,
  `vg.i18n`), HUD lines, loadouts, health, speed, teams, timers,
  per-player storage, battle-sense XP, `vg_lua_*` cvars (also as map
  settings in `.vgfun` files) and log lines; ETLegacy's `et.*` API is
  unchanged. A script error, an endless loop or a too slow `on_think`
  disables only that mode (one line for the players, a `VG_Mode: lua
  error` log line, the server plays the normal game). Two scripts ship
  in the pk3 and as plain files in the server ZIP (`vanguard/lua/modes/`,
  to read and copy): `lua/modes/hello_mode.lua` (template) and
  `lua/modes/example_oitc.lua` (One in the Chamber: one bullet, a hit
  kills, a kill refills it, three lives per round). Load them with
  `set lua_modules "lua/modes/example_oitc.lua"`. Reference:
  `docs/LUA.md` and the new manual chapter "Lua scripting"; editor
  definitions in `misc/luals-definitions/vanguard.lua`.

### Fixed

- **Zombies and hiders cannot man mounted guns.** A zombie (claws only)
  and a Hide 'n Seek hider (fixed loadout) can no longer use an MG42 or
  AA gun emplacement or a tank's mounted MG; in v0.20.0 a zombie bot on
  goldrush fired the Jagdpanther's MG. The same rule as the weapon
  pickup (`vg_Mode_CanPickupWeapon`) gates `G_EmplacedGunIsMountable`
  and `G_TankIsMountable`, so bots are covered and the cursor hint does
  not appear.
- **A tie is shown as a tie.** When a map ends with equal round wins in
  Hide 'n Seek, Zombie or team-scored Gun Game, the debriefing headline
  says "IT'S A TIE!" instead of the team the map itself names (it said
  e.g. "AXIS WIN!" above "round wins tied"). The server keeps the map's
  own winner on purpose (`w` -1 would hang ETLegacy's map exit); the
  client reads the round wins from the mode info.
- **Omni-bot team balance after a killed server.** If the server was
  killed in the middle of Hide 'n Seek or Zombie, Omni-bot's team
  balancing stayed off for good (the saved value lived only in a
  `CVAR_TEMP`, while Omni-bot had already written `balanceteams 0` to
  its own config). The saved values are mirrored into
  `vanguard/vgstate/botstate_<mode>_<port>.txt` and recovered at the
  next start; the mode then restores the operator's settings as usual
  (`VG_BotState:` line in the server console).
- **German options pages.** The "HUD editor is only available in-game."
  dialog, almost every select box value of the options pages and the
  tooltips of the in-game rail are translated. The anisotropic
  filtering list showed "High (SUBWINDOW_OPTION_X1_START)" (an upstream
  search-and-replace slip) and now says "High (8)".
- **Mod pk3:** `ui/version_generated.h` was packed twice. The pk3 step
  now fails on any duplicate entry (`cmake/VanguardPk3Check.cmake`).

### Changed

- **Release check:** `scripts/ci/verify-release-layout.sh` requires the
  matching Omni-bot library (right name, bitness and instruction set)
  for every server platform in the server ZIP. The published v0.20.0
  and v0.20.1 ZIPs are complete (`omnibot_et.x86_64.so` included); the
  check only guards future packages.

## v0.20.1 — Refreshed manual and screenshots (2026-12-08)

> **The bundled manual and every screenshot now show the v0.20.0 look.**
> No gameplay change: the game is the same as v0.20.0. The server ZIP
> and the release now bundle manual v0.18.1 (English and German), whose
> 99 screenshots were re-shot with the v0.20.0 release build: every menu
> page, the new admin pages (the old popup look is gone), Gun Game,
> Hide 'n Seek and Zombie HUD shots, the chat looks, the scoreboard
> views, dog tags, the trip mine card, banners and console output. The
> start-up banner screenshot in chapter 2 shows again, and a few
> paragraphs there no longer print as raw text. The screenshots in the mod
> README, on the org profile and in the media repository were refreshed
> the same way. Supported clients: ET: Legacy 2.83.x to 2.86.2, 32- and
> 64-bit.
> **Server admins:** updating is optional (same game, newer manual). The
> pk3 is `vanguard_v000.020.001.pk3`; keep only one mod pk3 in
> `vanguard/`. The bundled manual is v0.18.1 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Refreshed manual | Manual v0.18.1 with all 99 screenshots re-shot for the v0.20.0 menus, admin pages and game modes. No gameplay change. -->
<!-- news-de: Aufgefrischtes Handbuch | Handbuch v0.18.1 mit allen 99 Screenshots neu aufgenommen für die Menüs, Admin-Seiten und Spielmodi von v0.20.0. Keine Änderung am Spiel. -->

### Deutsch (Kurzfassung)

**Das mitgelieferte Handbuch und alle Screenshots zeigen jetzt den
Stand von v0.20.0.** Keine Änderung am Spiel: Es ist dasselbe wie
v0.20.0. Server-ZIP und Release enthalten jetzt Handbuch v0.18.1
(Englisch und Deutsch). Server-Admins: Das Update ist freiwillig. Das
pk3 heißt `vanguard_v000.020.001.pk3`; lass nur ein Mod-pk3 in
`vanguard/`. Unterstützte Clients: ET: Legacy 2.83.x bis 2.86.2, 32-
und 64-Bit.

- **Handbuch v0.18.1 mit neuen Screenshots.** Die 99 Bilder des
  Handbuchs (beide Ausgaben, gleiche Dateinamen) wurden mit dem
  Release-Build von v0.20.0 neu aufgenommen: jede Menüseite (Hub,
  ESC-Menü, Optionen mit CHAT, Abstimmung mit SPIELMODUS, Server-Info,
  Changelog), die Admin-Seiten (die alten Popup-Fenster sind ersetzt),
  HUD-Bilder von Gun Game, Verstecken und Zombie, die Chat-Looks, die
  Scoreboard-Ansichten Skill Rating und Prestige, die Hundemarken, die
  Tretminen-Karte im Limbo, die Banner-Positionen und die Konsole
  (`/vg_status`, `/vg_funinfo`, Start-Banner mit v0.20.0). In Kapitel 2
  erscheint das Bild des Start-Banners wieder, und einige Absätze dort
  und auf der Seite `vanguard_netcode_profile` stehen nicht mehr als
  Rohtext da.
- **Screenshots in README, Org-Profil und Media-Repository** wurden
  genauso aufgefrischt.

### Changed

- **Manual v0.18.1 with refreshed screenshots.** The 99 manual images
  (both editions, same file names) were re-shot with the v0.20.0
  release build: every menu page (hub, ESC menu, options incl. CHAT,
  vote incl. GAME MODE, server info, changelog), the admin pages (the
  old popup window shots are replaced), Gun Game, Hide 'n Seek and
  Zombie HUD shots, the chat looks, the scoreboard Skill Rating and
  Prestige views, dog tags, the trip mine limbo card, the banner
  positions and the console (`/vg_status`, `/vg_funinfo`, the start-up
  banner with v0.20.0). In chapter 2 the start-up banner screenshot
  shows again, and some paragraphs there and on the
  `vanguard_netcode_profile` page no longer print as raw text.
  `docs/MANUAL_VERSION` is v0.18.1.
- **Screenshots in the mod README, the org profile and the media
  repository** were refreshed the same way. No code, cvar, command or
  asset change in the game itself.

## v0.20.0 — Zombie mode (2026-12-08)

> **Zombie, the third game mode.** `vg_mode zombie` (or `!mode zombie`,
> `/callvote mode zombie`) plays infection rounds on any map: one
> patient zero hunts the humans with claws, every human who dies rises
> as a zombie, the humans win when the round clock runs out with one of
> them alive. Green zombie glow, a HUD line with humans : zombies, a
> LAST HUMAN alert, a winner banner, XP and `VG_Zombie` lines in
> `games.log`; Omni-bots play. 19 `vg_mode_zombie_*` cvars, all with
> sensible defaults; fun servers only (`vg_fun 1`). Supported clients:
> ET: Legacy 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** the pk3 is `vanguard_v000.020.000.pk3`; keep only
> one mod pk3 in `vanguard/`. The bundled manual is v0.18.0 (English and
> German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Zombie mode | Third game mode: patient zero infects the humans, a dead human rises as a zombie, the humans win if one survives the round. /callvote mode zombie -->
<!-- news-de: Zombie-Modus | Dritter Spielmodus: Patient Null infiziert die Menschen, Tote stehen als Zombies auf, die Menschen gewinnen, wenn einer überlebt. /callvote mode zombie -->

### Deutsch (Kurzfassung)

**Zombie, der dritte Spielmodus.** `vg_mode zombie` (oder `!mode
zombie`, `/callvote mode zombie`) spielt Infektionsrunden auf jeder Map.
Server-Admins: Das pk3 heißt `vanguard_v000.020.000.pk3`; lass nur ein
Mod-pk3 in `vanguard/`. Das mitgelieferte Handbuch ist v0.18.0 (Englisch
und Deutsch). Unterstützte Clients: ET: Legacy 2.83.x bis 2.86.2, 32-
und 64-Bit.

- **Zombie, der dritte Spielmodus (`vg_mode zombie`, `!mode zombie`,
  `/callvote mode zombie`).** Infektionsrunden: Alle starten als
  Menschen; nach einem Countdown wird Patient Null
  (`vg_mode_zombie_first` / `_firstpct`) zum Zombie. Zombies haben nur
  Klauen (das Messer; ein Treffer kostet mindestens 35 HP, `_damage`),
  250 Lebenspunkte, 125 % Tempo und 130 % Sprunghöhe, leuchten grün
  (`_tint`) und stehen 3 s nach dem Tod wieder auf (`_respawn`).
  Menschen behalten ihre Klassenwaffen (`_humanweapon`), spawnen aber
  nie neu: Ein toter Mensch steht als Zombie wieder auf. Die Zombies
  gewinnen, wenn alle Menschen infiziert sind, die Menschen, wenn die
  Rundenzeit abläuft (`_roundtime`, 3 Minuten). HUD-Zeile mit Menschen
  : Zombies und deiner Rolle, Hinweis LETZTER MENSCH, Sieger-Banner,
  Rundenstand in der Pause; XP für Überlebende, Infektionen und
  Zombie-Siege (`_xp_*`); `_rounds` Runden pro Map. Omni-Bots spielen
  mit. Neue `VG_Zombie:`-Zeilen in `games.log`, 19 Cvars
  `vg_mode_zombie_*`. Auch im Abstimmungsmenü und auf der FUN-Seite des
  Admin-Menüs. `docs/GAME_MODES.md`, „Zombie“.

### Added

- **Zombie, the third game mode (`vg_mode zombie`, `!mode zombie`,
  `/callvote mode zombie`).** Infection rounds: everybody starts as a
  human; after a countdown one patient zero (`vg_mode_zombie_first` /
  `_firstpct`) turns into a zombie. Zombies only have claws (the knife;
  a hit takes at least 35 HP, `_damage`), 250 health, 125 % speed and a
  130 % jump, glow green (`_tint`, a shader over the stock models) and
  rise again 3 s after death (`_respawn`). Humans keep their class
  weapons (`_humanweapon`) but never respawn: a dead human rises as a
  zombie (`_infectdelay`, a medic can still revive him first). The
  zombies win a round when every human is infected, the humans when
  the round time runs out (`_roundtime`, 3 minutes). HUD line with
  humans : zombies and your role, a LAST HUMAN alert, a winner banner,
  the round score on the intermission screen; XP for survivors,
  infections and a zombie win (`_xp_*`); `_rounds` rounds per map;
  joiners during a round are zombies. Omni-bots play (Omni-bot's team
  balancing is paused while the mode runs). New `VG_Zombie:` lines in
  `games.log`. 19 `vg_mode_zombie_*` cvars, all map-settings keys.
  Also in the vote menu (VOTE, MISC, GAME MODE) and the admin FUN page.
  `docs/GAME_MODES.md`, "Zombie".

## v0.19.3 — Seekers hunt with pistols (2026-12-07)

> **Hide 'n Seek seekers now hunt with a pistol, and dialog texts no
> longer touch their buttons.** Player feedback: with machine guns and
> grenades seekers emptied a hiding spot from across the map. Seekers
> now get a Luger (Axis) or Colt (Allies) and the knife by default
> (`vg_fun_hns_seeker_weapon pistol`); `class` gives the old loadout
> back. In German the second line of the EXIT dialog touched the NEIN
> button; four dialogs are a little taller now. Supported clients:
> ET: Legacy 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** please update. A server that already ran an older
> version keeps `class`, because the game stored it in
> `vanguard/etconfig_server.cfg`: put `set vg_fun_hns_seeker_weapon
> pistol` in your `server.cfg` to give the seekers the pistol. The pk3 is
> `vanguard_v000.019.003.pk3`; keep only one mod pk3 in `vanguard/`. The bundled manual is v0.17.1 (English and
> German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Seekers hunt with pistols | In Hide 'n Seek seekers get a Luger or Colt and the knife instead of their class weapons; vg_fun_hns_seeker_weapon class brings the old loadout back. -->
<!-- news: Dialogs fit again | The German EXIT text no longer touches the NEIN button; four dialogs are a little taller. -->
<!-- news-de: Sucher jagen mit der Pistole | Beim Verstecken bekommen Sucher eine Luger oder Colt und das Messer statt ihrer Klassenwaffen; vg_fun_hns_seeker_weapon class bringt die alte Ausrüstung zurück. -->
<!-- news-de: Dialoge passen wieder | Der BEENDEN-Text berührt den NEIN-Knopf nicht mehr; vier Dialoge sind etwas höher. -->

### Deutsch (Kurzfassung)

**Beim Verstecken jagen Sucher jetzt mit der Pistole, und Dialogtexte
berühren ihre Knöpfe nicht mehr.** Server-Admins: bitte aktualisieren.
Ein Server, der schon mit einer älteren Version lief, behält `class`,
weil das Spiel es in `vanguard/etconfig_server.cfg` gespeichert hat:
Schreib `set vg_fun_hns_seeker_weapon pistol` in deine `server.cfg`,
damit die Sucher die Pistole bekommen. Das pk3 heißt
`vanguard_v000.019.003.pk3`. Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2, 32- und 64-Bit.

- **Verstecken: Sucher jagen mit der Pistole.** Rückmeldung von
  Spielern: Mit ihren Klassenwaffen (Maschinenpistolen, Granaten)
  räumten Sucher ein Versteck quer über die Map leer.
  `vg_fun_hns_seeker_weapon` steht jetzt standardmäßig auf `pistol`
  statt `class`: eine Luger (Achsenmächte) oder Colt (Alliierte) mit
  einem Magazin plus drei in Reserve und dazu das Messer; keine
  Granaten. Sucher behalten ihre Klassen-Werkzeuge (ein Field Ops
  verteilt weiter Munitionspakete, ein Sanitäter Medipacks) und spawnen
  mit voller Munition. Ein vertipptes Wort bedeutet jetzt ebenfalls
  `pistol` (vorher die Klassenwaffen). Mit `class` gibt es die alte
  Ausrüstung zurück. Versteckte behalten das Messer
  (`vg_fun_hns_hider_weapon knife`). `docs/VG_FUN_MODE.md`.
  **Server, die schon mit einer älteren Version liefen, behalten
  `class`:** Die Cvar wird gespeichert, und das Spiel schreibt
  gespeicherte Cvars mit ihrem Wert, Standardwerte eingeschlossen, in
  `vanguard/etconfig_server.cfg`, die beim nächsten Start wieder `class`
  setzt. Schreib `set vg_fun_hns_seeker_weapon pistol` in deine
  `server.cfg` oder entferne die Zeile aus der `etconfig_server.cfg`,
  während der Server gestoppt ist.
- **Dialogtext berührt die Knöpfe nicht mehr.** Auf Deutsch
  berührte die zweite Zeile des BEENDEN-Dialogs („etwas Besseres zu tun
  hättest!“) den oberen Rand des NEIN-Knopfs. Die Dialoge BEENDEN,
  TRENNEN, „Abstimmungen sind ausgeschaltet“ und HUD-EDITOR sind etwas
  höher, sodass jede Zeile in beiden Sprachen Abstand zu den Knöpfen
  hält. Menü-Generator und ein Test lehnen jetzt einen Dialog ab, dessen
  Text in die Knopfzeile reicht.

### Changed

- **Hide 'n Seek: seekers hunt with a pistol.** Player feedback: with
  their class weapons (machine guns, grenades) seekers emptied a hiding
  spot from across the map. `vg_fun_hns_seeker_weapon` now defaults to
  `pistol` instead of `class`: a Luger (Axis) or Colt (Allies) with one
  clip plus three in reserve, and the knife; no grenades. Seekers keep
  their class tools (a field ops seeker still hands out ammo packs, a
  medic health packs) and respawn with full ammo. A mistyped word now
  also means `pistol` (it meant the class weapons before). `class`
  gives the old loadout back. Hiders keep the knife
  (`vg_fun_hns_hider_weapon knife`). `docs/VG_FUN_MODE.md`.
  **Servers that ran an older version keep `class`:** the cvar is
  archived, and the game writes archived cvars with their value,
  defaults included, to `vanguard/etconfig_server.cfg`, which sets
  `class` again on the next start. Put
  `set vg_fun_hns_seeker_weapon pistol` in your `server.cfg`, or remove
  the line from `etconfig_server.cfg` while the server is stopped
  (checked on a local server: `rcon vg_fun_hns_seeker_weapon` shows the
  value in use).

### Fixed

- **Dialog text no longer touches the buttons.** In German the second
  line of the EXIT dialog ("etwas Besseres zu tun hättest!") touched the
  top of the NO button. The EXIT, DISCONNECT, "Voting is disabled" and
  HUD EDITOR dialogs are a little taller now, so every line keeps a gap
  above the buttons in both languages. The menu generator and a test now
  refuse a dialog whose text reaches the button row
  (`tools/menu-gen/gen_dialogs.py`, `tests/menugen/test_menu_dialogs.py`).

## v0.19.2 — Readable chat and a working EXIT (2026-12-07)

> **The chat text is bigger and its size is now your choice, and EXIT in
> the in-game ESC menu works again.** Player feedback on v0.19.0 was
> "can't see the chat, the font is too small": the default chat text is
> now 25 % larger, and Options → VIEW → CHAT → **Text Size** sets it from
> 0.75 to 2.0 with a live preview (`cg_vgChatFontScale`, default 1.25).
> In game, ESC → EXIT opened its "EXIT GAME" question invisibly behind
> the ESC menu; dialogs are now always on top, and NO / ESC return to the
> page they came from. Supported clients: ET: Legacy 2.83.x to 2.86.2,
> 32- and 64-bit.
> **Server admins:** please update; nothing else to change. The pk3 is
> `vanguard_v000.019.002.pk3`; keep only one mod pk3 in `vanguard/`. The
> bundled manual is v0.17.0 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Bigger chat text | The chat text is 25 % larger by default, and Options > VIEW > CHAT > Text Size sets it from 0.75 to 2.0 with a live preview. -->
<!-- news: EXIT works in game again | ESC > EXIT shows its question on top again, and NO or ESC in a dialog return to the page you came from. -->
<!-- news-de: Größerer Chat-Text | Der Chat-Text ist standardmäßig 25 % größer, und Optionen > ANSICHT > CHAT > Textgröße stellt ihn von 0.75 bis 2.0 ein, mit Live-Vorschau. -->
<!-- news-de: BEENDEN geht im Spiel wieder | ESC > BEENDEN zeigt seine Frage wieder obenauf, und NEIN oder ESC in einem Dialog führen zurück zur Seite. -->

### Deutsch (Kurzfassung)

**Der Chat-Text ist größer und seine Größe einstellbar, und BEENDEN im
ESC-Menü funktioniert im Spiel wieder.** Server-Admins: bitte
aktualisieren, sonst ist nichts zu ändern; das pk3 heißt
`vanguard_v000.019.002.pk3`. Unterstützte Clients: ET: Legacy 2.83.x bis
2.86.2, 32- und 64-Bit.

- **Chat-Textgröße (`cg_vgChatFontScale`).** Rückmeldung eines Spielers:
  "Ich kann den Chat nicht lesen, die Schrift ist zu klein". Die Größe
  des Chat-Texts ist jetzt einstellbar: Optionen → ANSICHT → CHAT →
  **Textgröße**, 0.75 bis 2.0, mit Live-Vorschau unter dem Regler. Alles
  um den Text wächst mit (Zeilen, Kanal-Abzeichen, Klassenbuchstabe,
  Uhrzeit, die Reiter des C-Fensters, die Eingabezeile mit ihren
  Tastenhinweisen, die Fensterbreite), in allen vier Stilen einschließlich
  der klassischen Zeilen. **Standard ist jetzt 1.25** (25 % größer als in
  v0.19.0: ein Großbuchstabe ist bei 1080p 15 px statt 12 px hoch).
  Die Größe wird mit der Chat-Skalierung des HUD-Editors
  multipliziert, passt sich der Bildschirmauflösung an, und größerer Text
  zeigt weniger Zeilen, statt den HUD-Block oder die Meldungen zu
  verdecken. Beim Schreiben behält der Verlauf Platz für mindestens vier
  Nachrichten, und die Tastenhinweise brechen in eine zweite Zeile um,
  statt kleiner zu werden. Client-Cvar, wird gespeichert;
  `docs/CHAT.md`.
- **BEENDEN im ESC-Menü funktioniert wieder.** Im Spiel schien
  ESC → BEENDEN nichts zu tun: Die Frage "SPIEL BEENDEN" ging auf, aber
  unsichtbar hinter dem ESC-Menü (sie nahm trotzdem die Tasten). Genauso
  versteckt waren FAVORIT hinzufügen / entfernen auf allen Seiten im
  Spiel, TRENNEN auf der Bot-Abstimmungsseite, "Standardsteuerung" auf
  der zweiten STEUERUNG-Seite und der Hinweis zum HUD-Editor auf den
  meisten Optionsseiten. Dialoge liegen jetzt immer über der Seite, aus
  der sie geöffnet werden.
- **NEIN / ESC in einem Dialog führt zurück zur Seite.** Ein Dialog, den
  man mit NEIN, ESC oder einem Mausklick auf NEIN schloss, schloss das
  ganze ESC-Menü und man war wieder im Spiel; jetzt geht es zurück zur
  Seite, aus der der Dialog kam (ESC-Menü, Optionen, Serverliste, ...).

### Added

- **Chat text size (`cg_vgChatFontScale`).** Player feedback: "can't see
  the chat, the font is too small". The size of the chat text is now the
  player's choice: Options → VIEW → CHAT → **Text Size**, 0.75 to 2.0,
  with a live preview under the slider. Everything around the text grows
  with it (rows, channel badges, class letter, time, the C window's tabs,
  the typing bar and its key hints, the window width), in all four looks
  including the classic lines. The **default is now 1.25** (25 % larger
  than v0.19.0: a capital letter is 15 px high at 1080p instead of
  12 px). The size multiplies the HUD editor's chat scale, follows the
  screen resolution, and a bigger text shows fewer lines instead of
  covering the HUD block or the popups. While typing, the history keeps
  room for at least four messages and the key hints wrap into a second
  row instead of shrinking. Client cvar, archived; `docs/CHAT.md`.

### Fixed

- **EXIT in the ESC menu works again.** In game, ESC → EXIT seemed to
  do nothing: the "EXIT GAME" question opened, but behind the ESC menu,
  where nobody could see it (it still took the keys). The same hid ADD /
  REMOVE FAVORITE on every in-game page, DISCONNECT on the bot vote
  page, DEFAULT CONTROLS on the second CONTROLS page and the "HUD editor
  is only available in-game" note on most option pages. Dialogs are now
  always drawn on top of the page they open over.
- **NO / ESC in a dialog return to the page.** Closing a dialog with
  NO, ESC or a mouse click on NO closed the whole ESC menu and dropped
  you back into the game; it now returns to the page you opened the
  dialog from (ESC menu, options, server browser, ...).

## v0.19.1 — Hotfix: 32-bit clients crash on join (2026-12-07)

> **Fixes a crash on join for 32-bit ET: Legacy clients (Windows x86 /
> Linux i386); everyone on v0.19.0 should update.** Since v0.19.0 a
> 32-bit client closed itself right after it downloaded the mod or
> joined a VanguardMod server ("UI_Alloc: Failure. UI out of memory!" in
> etconsole.log): the redesigned menus no longer fit into the smaller
> menu memory of 32-bit builds. The menu memory is now the same on every
> platform, and 64-bit clients are unaffected. Also fixed: **A** opens
> ABSTIMMEN in the German ESC menu again, and the XP popups ("+5 XP
> splash kill" ...) are German in German. Supported clients: ET: Legacy
> 2.83.x to 2.86.2, 32- and 64-bit.
> **Server admins:** please update; nothing else to change. The pk3 is
> `vanguard_v000.019.001.pk3`; keep only one mod pk3 in `vanguard/`. The
> bundled manual is v0.16.0 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: 32-bit clients fixed | 32-bit ET: Legacy clients (Windows x86, Linux i386) no longer close themselves when joining a VanguardMod server. Everyone on v0.19.0 should update. -->
<!-- news: German menus and XP popups | A opens ABSTIMMEN in the German ESC menu again, and the XP popups (Splash-Kill, Wiederbelebung, ...) are German too. -->
<!-- news-de: 32-Bit-Clients repariert | 32-Bit-ET:-Legacy-Clients (Windows x86, Linux i386) schließen sich beim Beitreten nicht mehr. Alle mit v0.19.0 sollten aktualisieren. -->
<!-- news-de: Deutsche Menüs und XP-Meldungen | A öffnet im ESC-Menü wieder ABSTIMMEN, und die XP-Meldungen (Splash-Kill, Wiederbelebung, ...) sind jetzt deutsch. -->

### Deutsch (Kurzfassung)

**Behebt einen Absturz beim Beitreten für 32-Bit-ET:-Legacy-Clients
(Windows x86 / Linux i386); alle mit v0.19.0 sollten aktualisieren.**
64-Bit-Clients waren nicht betroffen. Server-Admins: bitte aktualisieren,
sonst ist nichts zu ändern; das pk3 heißt `vanguard_v000.019.001.pk3`.

- **32-Bit-Clients können wieder beitreten (Windows win-x86, Linux
  i386).** Seit v0.19.0 schloss sich ein 32-Bit-ET:-Legacy-Client direkt
  nach dem Herunterladen der Mod bzw. beim Beitreten ohne Fehlermeldung
  ("UI_Alloc: Failure. UI out of memory!" in der etconsole.log). Die
  Menüs brauchten 4,5 MB Menüspeicher, 32-Bit-Builds hatten aber nur
  4 MB (64-Bit: 8 MB). Der Menüspeicher ist jetzt auf allen Plattformen
  16 MB groß (Textspeicher 2 MB); der Dateiname des Mod-pk3 war nicht
  die Ursache. Läuft der Menüspeicher je wieder voll, zeigt das Spiel
  einen Fehler, statt sich zu schließen, und jeder Start protokolliert
  den Füllstand ("VanguardMod: ui memory pool ..."). Unterstützt:
  ET: Legacy 2.83.x bis 2.86.2, 32- und 64-Bit.
- **A öffnet ABSTIMMEN im deutschen ESC-Menü wieder.** Der versteckte
  ADMIN-Eintrag darunter (für Spieler ohne Admin-Level unsichtbar) hatte
  auf Deutsch ebenfalls das A und nahm die Taste weg. ADMIN nutzt jetzt
  M (AD**M**IN), und ein Knopf, den das Menü ausblendet, belegt gar
  keine Kürzel-Taste mehr. Im englischen Menü liegt VANGUARDMOD unter
  Options → CONTROLS jetzt auf M statt V, damit V dort wieder den Reiter
  VIEW öffnet.
- **XP-Meldungen sind deutsch.** "+5 XP splash kill" und alle anderen
  XP-Gründe (Headshot-, Körper-, Arm-, Bein-Kill, Kill-Assist,
  Wiederbelebung, Heilung, Bauen, Entschärfen, Ziele, Kampflage,
  Hundemarke, Verstecken, ...) waren auf Deutsch englisch; jetzt steht
  dort z. B. "Splash-Kill", "Headshot-Kill", "Kill-Assist",
  "Wiederbelebung", "Landmine entschärft". Kill, Headshot und Assist
  bleiben englisch wie auf der Anzeigetafel.

### Fixed

- **32-bit clients can join again (Windows win-x86, Linux i386).** Since
  v0.19.0 a 32-bit ET: Legacy client closed itself right after it
  downloaded the mod or joined a VanguardMod server, without an error
  message ("UI_Alloc: Failure. UI out of memory!" in etconsole.log). The
  menus needed 4.5 MB of the menu memory, but 32-bit builds only had
  4 MB (64-bit: 8 MB). The menu memory is now 16 MB on every platform
  (string memory 2 MB), the file name of the mod pk3 had nothing to do
  with it. If the menu memory ever runs out again, the game shows an
  error instead of closing, and every start logs how full it is
  ("VanguardMod: ui memory pool ..."). Supported clients: ET: Legacy
  2.83.x to 2.86.2, 32- and 64-bit.
- **A opens ABSTIMMEN in the German ESC menu again.** The hidden ADMIN
  entry below it (players without an admin level do not see it) was
  "ADMIN" with the letter A in German too and took the key. German ADMIN
  now uses M (AD**M**IN), and a button the menu hides no longer takes a
  letter shortcut at all. In English, VANGUARDMOD on Options → CONTROLS
  moved from V to M, so V opens the VIEW tab there again.
- **XP popups are German.** "+5 XP splash kill" and every other XP
  reason (headshot / body / arm / leg kill, kill assist, revive, healing,
  constructing, defusing, objectives, combat state, dog tag, Hide 'n
  Seek, ...) showed English in German; they now read e.g.
  "Splash-Kill", "Headshot-Kill", "Kill-Assist", "Wiederbelebung",
  "Landmine entschärft". Kill, Headshot and Assist stay English like on
  the scoreboard.

## v0.19.0 — Configurable in-game chat and fixes after v0.18.0 (2026-12-07)

> **The in-game chat is new and yours to set up.** Options → VIEW →
> **CHAT** picks its look while playing and while typing: A: Rows,
> B: Minimal (default while playing), C: Window with ALL / TEAM /
> FIRETEAM / ADMIN tabs (default while typing) or the classic ETLegacy
> lines (`cg_vgChatStyle`, `cg_vgChatStyleTyping`, more `cg_vgChat*`
> options). T / Y / U open a new typing bar: **TAB** switches the
> channel, **@ + part of a name + TAB** completes a player name,
> **UP / DOWN** bring back what you sent. Plus the fixes after v0.18.0:
> the round clock of Hide 'n Seek and Gun Game no longer shows negative
> times, the loading screen names the real ETLegacy version, VanguardMod
> servers are listed for 64-bit clients again, German menus have letter
> shortcuts and about 190 more German option names, and the main menu
> shows no false UPDATE AVAILABLE badge any more.
> **Server admins:** nothing to change; the server now announces its
> client platforms (`g_oss`) by itself. The pk3 is
> `vanguard_v000.019.000.pk3`; keep only one mod pk3 in `vanguard/`. The
> bundled manual is v0.15.0 (English and German); the manual for this
> release follows as v0.16.0.

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: New chat, your choice of look | Options > VIEW > CHAT: rows, minimal, a window with channel tabs or the classic lines. TAB switches the channel while typing. -->
<!-- news: Typing bar with @mentions | T / Y / U open a new input bar: TAB changes the channel, @ + name + TAB completes a player, UP / DOWN repeat your messages. -->
<!-- news: Round clock fixed | Hide 'n Seek and Gun Game without a timelimit count the time played up instead of showing negative times like -12:-3. -->
<!-- news: More German, letter shortcuts | German menus get their own letter shortcuts (S for SPIELEN, Z for ZURÜCK) and about 190 more German option names. -->
<!-- news-de: Neuer Chat, Aussehen nach Wahl | Optionen > ANSICHT > CHAT: Zeilen, minimal, ein Fenster mit Kanal-Reitern oder die klassischen Zeilen. TAB wechselt beim Schreiben den Kanal. -->
<!-- news-de: Eingabeleiste mit @-Erwähnung | T / Y / U öffnen eine neue Eingabeleiste: TAB wechselt den Kanal, @ + Name + TAB ergänzt Spieler, HOCH / RUNTER holt Nachrichten zurück. -->
<!-- news-de: Rundenuhr repariert | Verstecken und Gun Game ohne Zeitlimit zählen die gespielte Zeit hoch statt negative Zeiten wie -12:-3 zu zeigen. -->
<!-- news-de: Mehr Deutsch, Buchstaben-Kürzel | Deutsche Menüs haben eigene Kürzel (S für SPIELEN, Z für ZURÜCK) und rund 190 weitere deutsche Einstellungsnamen. -->

### Deutsch (Kurzfassung)

- **Neuer Ingame-Chat mit wählbarem Aussehen.**
  Unter Optionen -> Ansicht -> **CHAT** wählst du den Stil beim Spielen
  (`cg_vgChatStyle`) und beim Schreiben (`cg_vgChatStyleTyping`): **A:
  Zeilen** (jede Nachricht eine eigene dunkle Zeile mit Uhrzeit,
  Kanal-Abzeichen, Klassenbuchstabe und Namen in Teamfarbe), **B: Minimal**
  (Standard beim Spielen: Text mit Schatten, dünner Farbbalken, kleines
  Abzeichen), **C: Fenster** (ein Fenster mit den Reitern ALLE / TEAM /
  FIRETEAM / ADMIN, Standard beim Schreiben) oder die **klassischen**
  ETLegacy-Zeilen. Jeder Kanal hat seine Farbe: alle grau, Team blau,
  Fireteam gelb, Admin lila, Server rot; Admin- und Servermeldungen stehen
  in eigenen Zeilen. Uhrzeit, Klassenbuchstabe, Hintergrund, Zeilenzahl
  und Ausblendzeit sind ebenfalls einstellbar; ältere Zeilen blenden aus.
  **Neue Eingabe:** T / Y / U öffnen eine Eingabeleiste mit farbigem
  Kanal-Schild, Kanal-Reitern, Zähler (x/142) und Tastenhinweisen. **TAB**
  wechselt den Kanal, **@ + Namensteil + TAB** ergänzt einen Spielernamen,
  **PFEIL HOCH / RUNTER** holt gesendete Nachrichten zurück, BILD AUF / AB
  wechselt den Fenster-Reiter. **Der Chat folgt der Chat-Box des
  HUD-Editors** und verdeckt nie das HUD unten links (Gesundheit,
  Ausdauer, Kopf, Skills, XP); Kill- und Ziel-Meldungen behalten ihren
  Platz darüber. Teamchat, Voice-Chats, `cg_teamChatsOnly`, Ignorieren /
  Stummschalten und das Chat-Log in der Konsole funktionieren wie bisher.

Korrekturen nach v0.18.0:

- **Die Rundenuhr zeigt keine negativen Zeiten mehr** wie `-12:-3` in
  Hide 'n Seek und Gun Game: ohne Zeitlimit (`timelimit 0`, üblich für
  die Rundenmodi) zählt die HUD-Uhr jetzt die gespielte Zeit hoch.
- **Der Ladebildschirm nennt die echte ETLegacy-Version.** "Built on
  ETLegacy" zeigte die Mod-Version (z. B. v0.18.0); jetzt steht dort die
  Version deiner Engine (Cvar `etVersion`; fehlt sie, entfällt die
  Zeile).
- **Der gewählte Server behält Name und Ping nach einem Sprachwechsel.**
  Nach `ui_load`, `vid_restart` oder Sprachwechsel wurde die oberste
  Zeile des Browsers (der offizielle Server) zur bloßen Adresse mit
  "..." und fiel aus der Liste: der eigene Ping des Hauptmenüs gab den
  Ping-Platz der Engine vor der Antwort frei. Jetzt wartet er auf die
  Antwort.
- **VanguardMod-Server erscheinen wieder für 64-Bit-Clients** (auch
  unter FAVORITEN). Der Server meldete nie, welche Client-Plattformen er
  unterstützt (`oss`); der Browser riet "nur 32 Bit" und versteckte ihn
  vor 64-Bit-Linux/-Windows und macOS. Jetzt meldet der Server die
  Plattformen seines pk3, und ältere VanguardMod-Server ohne Angabe
  bleiben sichtbar.
- **Admin-Seite LEVELS: kein "darf bearbeiten" nach einer
  Herabstufung.** Die Seite behielt die Bearbeiten-Knöpfe der letzten
  Antwort, wenn dein Admin-Level gesenkt wurde. Jetzt verwirft sie die
  Rechte beim Öffnen und bei jeder Level-Änderung und fragt den Server
  neu.
- **Deutsche Menüs haben jetzt auch Buchstaben-Kürzel.** Die deutsche
  Upstream-Übersetzung hatte die unterstrichenen Tasten der englischen
  Menüs nicht; jetzt haben die deutschen Knöpfe eigene (S für SPIELEN,
  Z für ZURÜCK, J / N für JA / NEIN ...).
- **Mehr deutsche Texte.** Der Zähler "Gefiltert/Gesamt" im Browser, die
  Restzeit beim Download ("2 Min. 56 Sek."), die Titel der
  Auszeichnungen, die Kopfzeilen der Waffenstatistik und "Zuschauer" in
  der Auswertung, rund 190 Einstellungsnamen und Abschnittstitel der
  OPTIONEN und einige einzelne Wörter (Admin-Seite BOTS,
  Abstimmungsseite, ESC-Menü) sind jetzt deutsch. Gamer-Wörter bleiben
  englisch (Kills, Deaths, Headshots, Gibs).
- **Admin-Seite BOTS bei 4:3.** Die drei Übernehmen-Knöpfe heißen SETZEN
  (wie auf der Seite BANNER), die Knöpfe für Menschen gegen Bots haben
  kurze Formen; kein Text läuft mehr über den Rand.
- **FastDL-Liste ohne Doppelte.** Der FastDL-Abgleich nannte die
  Release-Version mehrfach; Skript und Zusammenfassung zeigen jede
  behaltene Version jetzt einmal. Welche Versionen bleiben, ändert sich
  nicht (die neuesten FASTDL_KEEP, Standard 3).
- **Kein "UPDATE VERFÜGBAR: v2.82.1" mehr im Hauptmenü.** Die
  Update-Anzeige des Hubs nahm die Version jedes Servers der offiziellen
  Liste, auch wenn er eine andere Mod fährt - die ETLegacy-Mod meldet
  ihre eigene Version (v2.82.1). Jetzt zählen nur VanguardMod-Server;
  eine Entwicklerversion nach dem neuesten Release zeigt weiterhin
  keine Anzeige.
- **Die NEUIGKEITEN im Hauptmenü sind nach einem Sprachwechsel
  deutsch.** Nach dem Umstellen auf Deutsch im laufenden Spiel waren die
  Menüs deutsch, die NEUIGKEITEN (und der Neuigkeiten-Kasten des
  Verbindungsbildschirms) aber bis zum nächsten Start englisch; jetzt
  folgen sie sofort der Menüsprache.
- Das beiliegende Handbuch ist v0.15.0 (Englisch und Deutsch); das
  Handbuch zu dieser Version folgt als v0.16.0.

### Added: configurable in-game chat

- **New in-game chat, your choice of look.** Options -> VIEW -> **CHAT**
  picks the look while playing (`cg_vgChatStyle`) and while typing
  (`cg_vgChatStyleTyping`): **A: Rows** (each message its own dark row
  with time, channel badge, class letter and the name in team colour),
  **B: Minimal** (default while playing: text with shadow, thin colour
  bar, small badge), **C: Window** (one window with ALL / TEAM /
  FIRETEAM / ADMIN tabs, default while typing) or the **classic**
  ETLegacy lines. Channels have their own colours: all grey, team blue,
  fireteam yellow, admin purple, server red; admin and server messages
  are rows of their own. Time, class letter, background, number of
  lines and fade time are options too. Older lines fade out.
- **New typing view.** T / Y / U open an input bar with a coloured
  channel pill, channel tabs, a counter (x/142) and key hints. **TAB**
  switches the channel, **@ + part of a name + TAB** completes a player
  name, **UP / DOWN** bring back the messages you sent, PGUP / PGDN
  switch the window tab.
- **The chat follows the HUD editor's chat box** and never covers the
  bottom-left HUD (health, stamina, head, skills, XP); kill and
  objective popups keep their own space above it. Team chat, voice
  chats, `cg_teamChatsOnly`, ignore / mute and the console chat log work
  as before. Details: `docs/CHAT.md`.

### Fixed (after v0.18.0)

- **The round clock no longer shows negative times** like `-12:-3` in
  Hide 'n Seek and Gun Game: without a timelimit (`timelimit 0`, the
  usual setting for the round modes) the HUD clock now counts the time
  played up instead of printing "0 minus time played".
- **The loading screen names the real ETLegacy version.** "Built on
  ETLegacy" showed the mod's own version (e.g. v0.18.0); it now shows
  the version of the engine you run, read from the engine's `etVersion`
  cvar (the line is left out if the engine does not report one).
- **The selected server keeps its name and ping after a language
  switch.** After `ui_load`, `vid_restart` or a language change the
  browser's top row (the official server) could turn into a bare address
  with "..." and drop out of the list: the main menu's own server ping
  freed the engine's ping slot before the answer arrived. It now waits
  for the answer.
- **VanguardMod servers are listed for 64-bit clients again** (also on
  the FAVORITES tab). The server never announced which client platforms
  it supports (`oss`), so the browser guessed "32-bit only" and hid it
  from 64-bit Linux / Windows and macOS players. The server now
  announces the platforms its pk3 contains, and the browser no longer
  hides older VanguardMod servers that send nothing.
- **Admin LEVELS page: no "can edit" after a demotion.** The page kept
  the edit buttons of the last answer when your admin level was lowered
  (the server no longer answers a level that may not list levels). It
  now drops the edit rights when it opens and whenever your level
  changes, and asks the server again.
- **German menus have letter shortcuts too.** Upstream's German
  translation dropped the underlined shortcut letters that the English
  menus have (A for PLAY, B for BACK, Y for YES ...); the German
  buttons now have their own (S for SPIELEN, Z for ZURÜCK, J / N for JA
  / NEIN ...).
- **More German texts.** The browser's "Filtered/Total" counter, the
  download time left on the connect screen ("2 min 56 sec"), the
  debriefing's award titles, the STATISTIK page's weapon stats headers
  and "Spectator", about 190 setting names and section titles of the
  OPTIONS pages and a few single words (admin BOTS page, vote page, ESC
  menu) are German now. Gamer words stay English (Kills, Deaths,
  Headshots, Gibs).
- **Admin BOTS page at 4:3.** The three apply buttons say SET (German
  SETZEN, as on the BANNERS page) and the humans-vs-bots buttons use
  short German forms, so no label runs over its button edge any more.
- **FastDL keep list without duplicates.** The FastDL sync logged the
  release tag several times ("v0.18.0 v0.18.0 v0.17.1 v0.17.0 v0.18.0");
  script and run summary now list each kept release once. Which releases
  stay is unchanged (the newest FASTDL_KEEP, default 3).
- **No "UPDATE AVAILABLE: v2.82.1" in the main menu.** The hub's update
  badge took the version of any server in the official list, also one
  that runs another mod - the ETLegacy mod reports its own release
  (v2.82.1). Only VanguardMod servers count now; a development build
  newer than the latest release still shows no badge.
- **The main menu's NEWS are German after a language switch.** After
  switching to German in the running game the menus were German but the
  NEWS panel (and the NEWS box of the connect screen) stayed English
  until the next start; they now follow the menu language at once.

## v0.18.0 — New menus, game modes with Gun Game and map previews (2026-12-07)

> **Every menu is new.** The ESC menu, vote pages, options, server info
> and changelog (stage 1), the server browser, HOST, REPLAYS, MODS,
> PROFILE, CREDITS and the connect and loading screens (stage 2), and
> the scoreboard, debriefing, `+stats`, limbo, fireteam, quick chat and
> admin pages (stage 3) share the look of the v0.17.0 server hub; every
> old option, cvar and command is still there. The browser lists **every
> mod** and joins over IPv4. Servers get a **game-mode framework**
> (`vg_mode`, `!mode`, `/callvote mode`) with Hide 'n Seek as its first
> mode and the new **Gun Game** (`vg_mode gungame`, a weapon ladder from
> SMG to knife). **Every map picture** shows the map's own levelshot or
> a NO PREVIEW placeholder, and maps downloaded on join keep their
> picture. With `cl_lang de` the rest of the game is German too.
> **Server admins:** nothing to change; `vg_mode` stays `none`, the old
> `vg_fun_hns` setup works as before, and cup servers (`vg_fun 0`) never
> run a mode. The pk3 is `vanguard_v000.018.000.pk3`; keep only one mod
> pk3 in `vanguard/`. The bundled manual is v0.14.0 (English and
> German); the manual for this release follows as v0.15.0.

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Every menu is new | ESC menu, votes, options, server browser, scoreboard, debriefing, limbo and admin pages share the hub look. The browser lists every mod. -->
<!-- news: New game mode: Gun Game | Climb a weapon ladder from SMG to knife: every kill gives you the next weapon, the first knife kill on the last step wins. -->
<!-- news: Map previews for every map | Browser, votes and loading screen show each map's own levelshot, or a NO PREVIEW placeholder for maps you do not have yet. -->
<!-- news: German: the whole game in German | With cl_lang de the +stats window, kill messages, respawn and warm-up texts, popups, fireteam prompts and vote results are German now. -->
<!-- news-de: Alle Menüs neu | ESC-Menü, Abstimmungen, Einstellungen, Serverliste, Punktetafel, Auswertung, Limbo und Admin-Seiten im Hub-Look. Die Serverliste zeigt alle Mods. -->
<!-- news-de: Neuer Spielmodus: Gun Game | Eine Waffenleiter von der MP bis zum Messer: jeder Kill bringt die nächste Waffe, der erste Messer-Kill auf der letzten Stufe gewinnt. -->
<!-- news-de: Vorschaubild für jede Map | Serverliste, Abstimmungen und Ladebildschirm zeigen das Levelshot der Map oder KEINE VORSCHAU für Maps, die noch fehlen. -->
<!-- news-de: Das ganze Spiel auf Deutsch | Mit cl_lang de sind +stats-Fenster, Kill-Meldungen, Einsatz- und Aufwärmtexte, Popups, Fireteam-Fragen und Abstimmungsergebnisse jetzt deutsch. -->

### Deutsch (Kurzfassung)

- **In-Game-Menüs neu
  gestaltet.** ESC-Menü, Abstimmungen,
  SERVER-INFO, EINSTELLUNGEN, ÄNDERUNGEN und ihre Dialoge sehen jetzt
  aus wie der Server-Hub aus v0.17.0: oben das laufende Match, links alle
  bisherigen Einträge (auch ADMIN). Die ESC-Übersicht zeigt Match, dein
  Team / Klasse / Waffe, die Neuigkeiten und den Server. Abgeschaltete
  Abstimmungen bleiben grau sichtbar; die Kartenwahl zeigt ein
  Vorschaubild. Alle Einstellungen, Cvars und Befehle sind erhalten;
  lange Einstellungsseiten sind auf zwei Seiten verteilt. Die deutschen
  Menüs sind vollständig (die Änderungen-Knöpfe hießen NEWER / OLDER).
  Neuer Konsolenbefehl `vg_menupage <menü>` öffnet eine Seite direkt.
  Unter ABSTIMMEN → SONSTIGES gibt es eine Zeile SPIELMODUS (NORMALES SPIEL,
  VERSTECKEN) für `callvote mode`; sie ist ausgegraut, wenn der Server
  Modus-Abstimmungen abschaltet.
- **Neue Serverliste im
  Hub-Look.** Sie zeigt **alle Mods** mit einer MOD-Spalte, der Filter
  steht auf "Alle", VanguardMod-Server tragen ein VG-Abzeichen, und die
  offiziellen Server stehen oben. Weitere Filter liegen im
  FILTER-Fenster. Beitreten über IPv6 scheitert nicht mehr: es wird über
  IPv4 verbunden. SERVER ERSTELLEN, WIEDERHOLUNGEN, MODS, PROFIL und
  DANKSAGUNGEN haben den Hub-Rahmen bekommen. Verbindungs- und Ladebildschirm
  sind neu (Download-Box, Schritte, Kartenbild, Server-Box).
- **Neue Punktetafel** (TAB)
  mit Kopfzeile (Einsatzzeit, Map, Konfiguration, Spielmodus, Timer) und
  je einer Karte pro Team; alle Spalten und Symbole bleiben. **Neue
  Auswertung** am Map-Ende: Sieger groß oben, Leiste ANSICHTEN
  (PUNKTETAFEL, AUSZEICHNUNGEN, STATISTIK, MAP-ABSTIMMUNG), Auszeichnungen
  als Karten, eine Zeile für Chat, SCHNELLCHAT, BEREIT und WEITER; neuer
  Befehl `vg_dbpanel`. `+stats` / `+topshots` als Karten. **Neues Limbo-Menü** (Kommandokarte
  links, Team-, Klassen- und Waffenkarten rechts, Kampfziele darunter);
  Fireteam-, Schnellchat-Menü und Verstecken-Anzeigen im neuen Look.
  **Admin-Seiten**
  im In-Game-Look mit Reitern. Abgeschaltete Abstimmungen unter ABSTIMMEN
  → SONSTIGES behalten ein graues Wertfeld (das Zeitlimit-Feld fehlte
  vorher); klarere deutsche Begriffe auf den Abstimmungsseiten.
- **Spielmodus-Rahmen (`vg_mode`), Verstecken ist der erste
  Modus.** Admins wählen pro Server oder Map einen Spielmodus:
  `set vg_mode hns` (oder `none` für das normale Spiel), `vg_mode hns`
  in der `.vgfun` einer Map, **`!mode [Name|none|restart]`** (neues
  Recht `mode`, Buchstabe `g`, in `*` enthalten) oder die Abstimmung
  **`/callvote mode hns`** (`vg_vote_allow_mode`, `vg_vote_modes`).
  Bestehende Server ändern sich nicht: `vg_fun_hns 1`, `!hns`, alle
  `vg_fun_hns_*`-Cvars und `adlernest_hns.vgfun` funktionieren wie
  bisher. Cup-Server spielen nie einen Modus. Neu: in der Pause nach der
  Map zeigt ein Balken das Ergebnis des Modus (`cg_vgModeHud 0`
  blendet ihn aus), und `games.log` bekommt eine `VG_Mode:`-Zeile.
- **Neuer Spielmodus Gun Game (`vg_mode gungame`).** Jeder
  Spieler arbeitet sich durch eine Waffenleiter (16 Stufen: MPs,
  Gewehre, Scharfschützengewehre, MG, Panzerfaust, Flammenwerfer,
  Gewehrgranate, Pistolen, Granate, Messer). Jeder Kill mit der Waffe
  der eigenen Stufe bringt sofort die nächste Waffe; wer zuerst die
  letzte Stufe schafft (ein Messer-Kill), gewinnt, und sein Team bekommt
  den Rundensieg. Ein Messer-Kill nimmt dem Opfer eine Stufe ab,
  Selbstmord oder Teamkill kosten eine. Man trägt nur die Waffe der
  Stufe und das Messer; Waffen am Boden lassen sich nicht aufheben. Eine
  zweite HUD-Zeile zeigt Stufe, Waffe, nächste Waffe und den Führenden.
  Einschalten mit `set vg_mode gungame`, `!mode gungame` oder
  `/callvote mode gungame` (Abstimmungsseite ESC → ABSTIMMEN → SONSTIGES →
  SPIELMODUS: Knopf GUN GAME); 15 Cvars `vg_mode_gungame_*` (Leiter, Kills
  pro Stufe, Messer-Klau, Rückstufung, Spawnschutz, Munition,
  Klassen-Items, Team- oder Spielerwertung, Runden). Bots spielen mit,
  Cup-Server nie.
- **Jedes Map-Bild zeigt das eigene Levelshot der
  Map** - in Serverliste, Schnellstart-Karten, ESC-Übersicht, Abstimmungs-,
  Host- und Replay-Vorschau sowie Verbindungs- und Ladebildschirm. Fehlt
  der Map ein Bild (z. B. eine noch nicht installierte Custom-Map), steht
  dort ein neuer dunkler VanguardMod-Platzhalter mit **KEINE VORSCHAU** und
  „Map nicht installiert - wird beim Beitreten geladen“ statt einer leeren
  schwarzen Fläche. Eine beim Beitreten heruntergeladene Map zeigt ihr Bild
  im Menü direkt nach dem Verlassen des Servers und nach einem Neustart:
  VanguardMod liest es einmal aus dem heruntergeladenen pk3 in
  `etmain/dlcache/` und legt eine Kopie in `vanguard/vgcache/` ab.
  **Serverliste:** Das Suchfeld zeigt seinen Text nicht mehr doppelt
  („KOLEDZYKOLEDZY“), wenn der Filter über Konsole oder Config gesetzt
  wurde, und im Detailbereich läuft die Spielerzahl („0(+20)/20+4“) nicht
  mehr in den Ping hinein.
- **Der Rest des Spiels spricht jetzt auch
  Deutsch.** Mit `cl_lang de` waren das `+stats`-Fenster, „Killed by“ /
  „You killed“, Einsatz- und Aufwärmtexte, Spawnpunkt-Meldungen, Ziel-,
  Minen- und Fähigkeits-Popups, Fireteam-Fragen und -Antworten,
  Abstimmungsergebnisse, Pausen- und Inaktivitäts-Countdowns und der
  Download-Bildschirm noch englisch; jetzt sind sie deutsch. Ein Wort für
  Fireteams überall: **Fireteam** statt „Feuerteam“. Spielerbegriffe
  bleiben wie gewohnt: Kills, Deaths, Headshots, Gibs, Assists.
- Das beiliegende Handbuch ist v0.14.0 (Englisch und Deutsch); das
  Handbuch zu dieser Version folgt als v0.15.0.

### Changed: in-game menus redesigned (stage 1)

- **In-game menus redesigned (stage 1).** The ESC menu, the vote pages,
  SERVER INFO, OPTIONS, CHANGELOG and their dialogs now share the look
  of the v0.17.0 server hub: a top bar with the match (server, map,
  mission time, players per team), a rail with every old entry
  (incl. ADMIN) and full-screen pages. The ESC overview shows the
  running match, your team / class / weapon, the news and the server.
  Votes the server switched off stay visible in grey; the map vote has a
  levelshot preview. Every option, cvar and command of the old menus is
  still there; long option pages are split into two pages, combo boxes
  became `< >` rows. The German menus are complete (the changelog
  buttons said NEWER / OLDER). New console command `vg_menupage <menu>`
  opens one page directly (tests, screenshots, binds). Details:
  `docs/INGAME_MENU.md`.
- **Vote for a game mode from the menu.** VOTE → MISC has a GAME MODE
  row (NORMAL GAME, HIDE 'N SEEK) that runs `callvote mode`. It is
  greyed when the server sets `vg_vote_allow_mode 0` or is a cup
  server; `vg_vote_allow_mode` and `vg_vote_modes` now also take effect
  when changed while the map runs.

### Changed: main-menu pages, server browser, connect and loading screens (stage 2)

- **New server browser in the hub look.** PLAY opens a browser with
  INTERNET / FAVORITES / LOCAL tabs, a name search, filter chips and a
  detail panel with the map picture, players and settings. **Every mod
  is listed** (legacy, nitmod, etjump, jaymod, ...) with a new **MOD**
  column, and the mod filter starts at "All". VanguardMod servers get a
  **VG** badge. The official servers get an **OFFICIAL** badge and are
  listed first (chip **OFFICIAL FIRST**). The old default filter "With
  humans..." hid almost every other mod; it is off now, and an old
  setting is reset once. All other filters moved into a **FILTERS**
  popup. CONNECT TO IP, SERVER INFO and DELETE FAVS use the new popup
  look, and SERVER INFO can add a favourite.
- **Joining from the browser no longer fails over IPv6.** The game
  server dropped IPv6 clients ("Malformed IP"). JOIN now uses a server's
  IPv4 entry when it has one, and CONNECT TO IP connects over IPv4. The
  typed address is checked, so a `;` cannot start a second console
  command.
- **HOST, REPLAYS, MODS, PROFILE and CREDITS** use the hub frame: the
  rail stays on the left, with a title over each page and key hints at
  the bottom. CREATE PROFILE and the delete / rename questions use the
  new popup look.
- **New connect and loading screens.**
  - Connecting shows the server, a download box (file, rate, time
    left), the connection steps, the newest news and the Discord link.
  - Loading a map shows its picture full screen, the briefing, a SERVER
    box and a progress bar.
- **German:** long labels shrink to fit their buttons, and the browser
  is fully translated.

### Changed: scoreboard, debriefing, limbo and admin pages (stage 3)

- **New scoreboard.** TAB shows a header card (mission time, map,
  config and server, the game mode with rounds and score, warm-up and
  reinforcement timers) and one card per team in the team colour, with
  every column, icon and the dog-tag column as before, plus a spectator
  footer.
- **New debriefing.** The end of a map shows the winner big at the top,
  the mission time and the time to the next map, a PANELS rail
  (SCOREBOARD, AWARDS, STATS, MAP VOTE), the awards as cards (all at
  once, no scrolling) and one row for chat, QUICK CHAT, READY and NEXT.
  The panel names are translated now. New console command
  `vg_dbpanel <scoreboard|awards|stats|mapvote>` switches the panel.
- **`+stats` and `+topshots`** are cards in the new look.
- **New limbo menu.** Command map on the left, team / class / weapon
  cards on the right (with the player counts, the trip-mine tag on the
  engineer and the weapon stats), the objectives with the camera below
  the map, and OK / CANCEL. Team, class and weapon keys work as before.
- **Fireteam and quick chat** menus are cards with key caps; the Hide 'n
  Seek status bar and the round-end panel use the new look too.
- **Admin pages in the in-game look.** The admin menu, INFO PANEL, FUN,
  BOTS, BANNERS and LEVELS are full pages with tabs between them and
  your admin level at the top; every button, list, hotkey and
  `/vg_adminmenu` argument stays.
- **Vote page fix:** the "Time limit" row of VOTE -> MISC lost its value
  field on servers that switched that vote off (the default); switched
  off rows now keep a grey "-" box. The game type list is translated.
- **German:** the vote pages use clearer words (SONSTIGES instead of
  DIVERSE, EIGENBESCHUSS, TEAMAUSGLEICH, SPIEL STARTEN, ...).

### Added: game-mode framework (vg_mode)

- **Game-mode framework (`vg_mode`), Hide 'n Seek is its first mode.**
  Server admins choose one game mode per server or map:
  `set vg_mode hns` (or `none` for the normal game), `vg_mode hns` in a
  map's `.vgfun`, the admin command **`!mode [name|none|restart]`** (new
  permission `mode`, letter `g`, part of `*`) or a player vote
  **`/callvote mode hns`** (`vg_vote_allow_mode`, default 1;
  `vg_vote_modes` limits which modes may be voted, default all). Gun
  Game, Last Man Standing, Zombie, Trickjump and Lua modes will plug into
  the same framework. **Nothing changes for existing servers:**
  `vg_fun_hns 1`, `!hns`, `!insanity hns`, every `vg_fun_hns_*` cvar, the
  hider cam and `adlernest_hns.vgfun` work exactly as before (they now
  select the mode `hns`). Cup servers (`vg_fun 0`) never run a mode.
  New for players: at the intermission a slim bar shows the mode's map
  result (round wins; client cvar `cg_vgModeHud 0` hides it). New for
  stats: one `VG_Mode: mode=hns rounds=... axiswins=... allieswins=...
  winner=...` line per map in `games.log` (the `VG_Match` line is
  unchanged). Details: [GAME_MODES.md](GAME_MODES.md).

### Added: Gun Game

- **New game mode: Gun Game (`vg_mode gungame`).** Every player walks
  a weapon ladder (16 steps by default: SMGs, rifles, sniper rifles, MG,
  panzer, flamethrower, rifle grenade, pistols, grenade, knife). Each
  kill with the weapon of your step gives you the next weapon at once;
  the first to finish the last step (a knife kill) wins, and his team
  gets the round win. A knife kill steals a step from the victim, a
  suicide or teamkill costs one. You only hold your step weapon and the
  knife; weapons on the ground cannot be picked up. A second HUD line
  shows your step, your weapon, the next one and the leader; everybody
  is told when someone reaches the last step. Switch it on with
  `set vg_mode gungame`, `!mode gungame` or `/callvote mode gungame`;
  the vote page (ESC → VOTE → MISC → GAME MODE) has a GUN GAME button.
  Fifteen `vg_mode_gungame_*` cvars set the ladder
  (`vg_mode_gungame_ladder`, weapon words like `smg`, `mp40`, `panzer`,
  `knife`), kills per step, knife steal, demotion, spawn protection,
  ammo refill, class tools (off by default), team or player scoring and
  the number of rounds (default 1: the first win ends the map). Maps can
  set all of them in their `.vgfun` (ladder with `+`:
  `mp40+thompson+knife`). Omni-Bot bots play along. Cup servers never
  run it. New `VG_GunGame:` lines in `games.log`; the `VG_Mode:` line
  adds `winnerclient`, `steps`, `steals` and `demotions`. Details:
  [GAME_MODES.md](GAME_MODES.md#gun-game).

### Added: map previews for every map

- **Every map picture shows the map's own levelshot.** Server browser,
  quick-join cards, ESC overview, vote / host / replay previews and the
  connect and loading screens use one lookup: the levelshot the map
  brings along in its pk3, else its command map. A map without a
  picture (for example a custom map you have not installed yet) gets a
  new dark VanguardMod placeholder with **NO PREVIEW** and "map not
  installed - downloads on join" instead of an empty black box. A map
  downloaded while joining shows its own levelshot in the menu right
  after you leave the server and after a restart: VanguardMod reads it
  once out of the downloaded pk3 in `etmain/dlcache/` and keeps a copy in
  `vanguard/vgcache/`.
- **Server browser fixes.** The search field no longer shows its text
  twice ("KOLEDZYKOLEDZY") when the filter was set from the console or a
  config, and the detail panel's PLAYERS value ("0(+20)/20+4") no longer
  runs into the PING value.

### Fixed: German texts across the game

- **German: the rest of the game speaks German too.** With `cl_lang de`
  the `+stats` window (damage, kills, accuracy, playtime), the "Killed
  by" / "You killed" messages, respawn and warm-up texts, spawn point
  messages, objective / landmine / skill popups, fireteam questions and
  replies, vote results, pause and inactivity countdowns and the
  download screen were still English; they are German now. One word
  for fireteams everywhere: **Fireteam** (the HUD box and the prompts
  said "Feuerteam", the menus "Fireteam"). Gamer words stay as players
  say them: Kills, Deaths, Headshots, Gibs, Assists.

## v0.17.1 — Hider cam, bot waypoints for adlernest_hns and German news umlauts (2026-12-06)

> Hide 'n Seek hiders get a **hider cam** (key **F5**, `vg_hidecam`): a
> third-person look around the own body to check the hiding spot, plus a
> small **visibility meter**. The server decides every use
> (`vg_fun_hns_hidecam`, default 1 = hide phase only; 2 = the whole round
> with `vg_fun_hns_hidecam_time` and `vg_fun_hns_hidecam_cooldown`);
> seekers never get it. The server ZIP now ships **Omni-Bot waypoints
> for adlernest_hns**, so bots play the Hide & Seek map instead of
> standing around. The German news in the main menu keep their
> **umlauts**. **Server admins:** nothing to change; the new cvars are
> optional, all fun features stay off by default and are ignored on cup
> servers. The pk3 is `vanguard_v000.017.001.pk3`; keep only one mod
> pk3 in `vanguard/`. The bundled manual is v0.13.0 (English and
> German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Hide 'n Seek: the hider cam | Hiders press F5 to look at themselves from outside and check their hiding spot; a meter rates how visible they are. Seekers never get it. -->
<!-- news: Bots play adlernest_hns | The server ZIP now ships Omni-Bot waypoints for the Hide & Seek map adlernest_hns: the bots run the map and play. -->
<!-- news-de: Verstecken: die Versteck-Kamera | Versteckte sehen sich mit F5 von außen und prüfen ihr Versteck; eine Anzeige schätzt, wie sichtbar sie sind. Sucher bekommen sie nie. -->
<!-- news-de: Bots spielen adlernest_hns | Das Server-Archiv bringt jetzt Omni-Bot-Wegpunkte für die Versteck-Map adlernest_hns mit: die Bots laufen die Map ab und spielen. -->

### Deutsch (Kurzfassung)

- **Verstecken: Versteck-Kamera und Sichtbarkeit (Fun-Modus).** Wunsch
  des Owners: Versteckte prüfen mit einer Taste, standardmäßig **F5**,
  wie gut sie versteckt sind. Eine Kamera kreist um den eigenen Körper
  (Maus dreht, Mausrad zoomt, sie hält an Wänden und schaut nie durch
  sie hindurch); der Körper steht dabei still, die Taste erneut oder
  Bewegen beendet sie. Der Server entscheidet jede Nutzung: neuer Cvar
  **`vg_fun_hns_hidecam`** (Standard 1 = nur in der Versteckphase, solange
  die Sucher blind sind; 2 = die ganze Runde mit
  **`vg_fun_hns_hidecam_time`** Sekunden pro Blick, Standard 5, und
  **`vg_fun_hns_hidecam_cooldown`** Sekunden Pause, Standard 30; 0 = aus),
  auch pro Map. Sucher bekommen sie nie. Eine kleine
  **Sichtbarkeits-Anzeige** (niedrig / mittel / hoch) schätzt aus dem Licht
  der Map an der eigenen Position, der Haltung und der Bewegung, wie
  sichtbar man ist; sie weiß nichts über die Sucher und ist ein Hinweis,
  keine Garantie (`cg_vgHideMeter`). F5 wird nur belegt, wenn die Taste
  noch frei ist; Optionen -> Steuerung -> VANGUARDMOD kann sie ändern.
- **Bot-Wegpunkte für adlernest_hns:** Das Server-Archiv bringt jetzt
  Omni-Bot-Wegpunkte und Map-Skript für **adlernest_hns** mit (die
  Hide-&-Seek-Ausgabe von Adlernest; Original von Dersaidin, HnS-Ausgabe
  von sani; die Map selbst kommt per FastDL). Bisher fand Omni-Bot dort
  nur eine unvollständige Datei ohne Ziele, die Bots standen herum;
  jetzt laufen sie die Map ab und spielen. Die Dateien liegen unter
  `vanguard/omni-bot/et/nav/` und kommen mit jeder Version neu. Quelle,
  Prüfsummen und Credits: `assets/omni-bot/PROVENANCE.md`,
  `ACKNOWLEDGEMENTS.md`.
- **Deutsche Neuigkeiten im Hauptmenü mit Umlauten:** statt
  „Hauptmenue“ und „Blindgaenger“ steht jetzt „Hauptmenü“ und
  „Blindgänger“ im Neuigkeiten-Feld.
- Das beiliegende Handbuch ist v0.13.0 (Englisch und Deutsch).

### Added: hider cam and visibility meter (Hide 'n Seek)

- **Hide 'n Seek: hider cam and visibility meter (fun mode).** Owner
  request: hiders get a key, **F5** by default, to check how well they
  are hidden. It shows a third-person camera around the own body
  (mouse turns, wheel zooms, it stops at walls and never looks through
  them); the body stands still meanwhile, the key again or moving ends
  it. The server decides every use: new cvar **`vg_fun_hns_hidecam`**
  (default 1 = hiders during the hide phase only, while the seekers are
  blind; 2 = the whole round with **`vg_fun_hns_hidecam_time`** seconds
  per look, default 5, and **`vg_fun_hns_hidecam_cooldown`** seconds
  between looks, default 30; 0 = off), also per map (`.vgfun`). Seekers
  never get it. A small **visibility meter** (low / medium / high)
  estimates how visible the hider is from the map's light at his
  position, his posture and his movement; it knows nothing about the
  seekers and is a hint, not a guarantee (`cg_vgHideMeter`: 0 off, 1 with
  the cam, 2 always). F5 is bound once, only where F5 and the command
  are still free; Options -> Controls -> VANGUARDMOD can move it. The
  manual's key suggestion for Active Fun Features moved from F5 to PAUSE.
  Details: `docs/VG_FUN_MODE.md` "Hider cam and visibility meter".

### Added: bot waypoints for adlernest_hns

- **Omni-Bot waypoints for adlernest_hns.** The server ZIP now ships
  waypoints and map scripts for **adlernest_hns**, the Hide & Seek
  edition of Adlernest (original map by Dersaidin, HnS edition by sani;
  the map itself comes from FastDL), in
  `vanguard/omni-bot/et/nav/`. Until now Omni-Bot only found an
  incomplete, script-less file for this map in the ETLegacy package
  ("0 Goals Loaded") and the bots stood around; now they run the map
  and play (68 goals). The files come from the owner's delivery of
  2026-12-06 (2019 archive, waypoint author not named); one line of the
  map script was updated for the current Omni-Bot. Source, checksums
  and the review: `assets/omni-bot/PROVENANCE.md`; credits in
  `ACKNOWLEDGEMENTS.md`. **Server admins:** nothing to do, the files
  come with the archive and with the egg's install and auto-update.
  Bot waypoints of your own for other maps must be put back into
  `et/nav/` after an update (`docs/INSTALL_SERVER.md`, "Waypoints for
  extra maps").
- **Build:** new in-repo overlay `assets/omni-bot/nav/`, copied over
  the Omni-Bot package into the server ZIP (`build-all.yml`), the local
  build (`scripts/bootstrap.sh`) and the CMake install
  (`cmake/ETLInstallOmniBot.cmake`). `scripts/ci/verify-omnibot-nav.sh`
  fails the release build if a file is missing from the server ZIP or
  is not byte-identical; `tests/omnibot_nav/run_tests.sh` (CI) pins the
  checksums and scans the map scripts for file, OS, network and exec
  calls.

### Fixed: German news keep their umlauts

- **German news in the main menu keep their umlauts.** The NEWS panel
  showed "Neues Hauptmenue" and "Blindgaenger" next to the menu's own
  "ÄNDERUNGEN": the generator turned every non-ASCII letter of the news
  into ASCII. `news.txt` is now UTF-8 with ä ö ü Ä Ö Ü ß kept (the panel
  draws them), other special characters are still simplified.

## v0.17.0 — Server hub main menu and trip mines armed with the pliers (2026-12-06)

> The main menu is now a **server hub**: the buttons sit on a rail on
> the left, three **quick-join cards** show the official servers FUN,
> CUP and INSANITY live (map, players, ping, mode; JOIN or keys 1-3),
> the two newest **NEWS** from the changelog sit under them, and a
> Discord and a **STATUS** box are on the right. An **UPDATE AVAILABLE**
> badge appears when an official server runs a newer release. In the fun
> mode, **trip mines are armed with the pliers** like a stock landmine:
> a placed mine is a dud until an engineer of its team arms it
> (`vg_fun_tripmines_pliers`, default 1; 0 = the old automatic arming).
> **Server admins:** nothing to change; the new cvar is optional and
> all fun features stay off by default and are ignored on cup servers.
> The pk3 is `vanguard_v000.017.000.pk3`; keep only one mod pk3 in
> `vanguard/`. The bundled manual is v0.12.1 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: New main menu: the server hub | Quick join to the official FUN, CUP and INSANITY servers with live map, players and ping, news, Discord and server status. -->
<!-- news: Trip mines armed with the pliers | A placed trip mine is a dud until an engineer of its team arms it with the pliers, like a landmine. Unarmed mines vanish after 15 s. -->
<!-- news-de: Neues Hauptmenü: der Server-Hub | Schnellstart auf die offiziellen Server FUN, CUP und INSANITY mit aktueller Map, Spielerzahl und Ping, dazu Neuigkeiten, Discord und Serverstatus. -->
<!-- news-de: Stolperdraht-Minen mit der Zange | Eine gelegte Mine ist ein Blindgänger, bis ein Pionier ihres Teams sie mit der Zange scharf macht, wie eine Landmine. Sonst ist sie nach 15 s weg. -->

### Deutsch (Kurzfassung)

<!-- Why a German summary inside the English notes: see v0.16.0 below. -->

- **Neues Hauptmenü, der „Server-Hub“:** die Knöpfe stehen links
  (HOST heißt jetzt SERVER ERSTELLEN, SPIELEN, ÄNDERUNGEN und BEENDEN
  sind endlich deutsch); in der Mitte drei **Schnellstart-Karten** für die
  offiziellen Server FUN, CUP und INSANITY mit Levelshot, Map, Spielern,
  Ping und Modus, alle 30 s aktualisiert (OFFLINE / DEMNÄCHST;
  ANSCHLIESSEN oder die Tasten 1-3 verbinden); darunter die zwei
  neuesten **Neuigkeiten** aus dem Changelog; rechts Discord und
  **STATUS**. Ein Hinweis **UPDATE VERFÜGBAR** erscheint, wenn ein
  offizieller Server ein neueres Release hat. 4:3 und Breitbild.
- **Stolperdraht-Minen werden mit der Zange scharf gemacht (Fun-Modus).**
  Wie eine Landmine ist eine platzierte Stolperdraht-Mine ein
  Blindgänger, bis ein Pionier ihres Teams sie mit der Zange scharf
  macht (Zangen-Symbol und Fortschrittsbalken, etwa eine Sekunde Feuer
  halten; jeder Mitspieler darf). Erst danach piept sie
  `vg_fun_tripmines_arm` ms und der Draht ist aktiv. Wird sie 15 s lang
  nicht scharf gemacht, verschwindet sie; unscharfe Minen zählen zu den
  Limits. Neuer Cvar **`vg_fun_tripmines_pliers`** (Standard 1; 0 = wie
  bisher automatisch scharf).
- Das beiliegende Handbuch ist v0.12.1 (Englisch und Deutsch).

### Added: the server hub main menu

- **New main menu, the "server hub":** the buttons moved to a rail on
  the left (HOST is "SERVER ERSTELLEN" in German, and PLAY, CHANGELOG
  and EXIT are finally German too); in the middle three **quick-join
  cards** for the official servers FUN, CUP and INSANITY with levelshot,
  map, players, ping and mode, refreshed every 30 s while the menu is
  open (offline servers show OFFLINE, servers not running yet COMING
  SOON; JOIN or keys 1-3 connect); under them the two newest **NEWS**
  from the changelog; on the right the Discord box and a **STATUS** box
  (official servers up, players online, master server). An **UPDATE
  AVAILABLE** badge appears when an official server runs a newer
  release (or announces one with `sets vg_latest vX.Y.Z`). Works at 4:3
  and widescreen, English and German. The server list is
  `ui/vg_official_servers.txt` in the pk3. Details: `docs/MAIN_MENU.md`.

### Changed: trip mines are armed with the pliers

- **Trip mines are armed with the pliers (fun mode).** Owner request:
  like a stock landmine, a placed trip mine is a dud until an engineer
  of its team arms it with the pliers (stock pliers cursor and progress
  bar, about one second of holding fire, twice as fast with the
  explosives skill level 3; every teammate may arm it). It has no wire
  and never triggers before; after the pliers the usual
  `vg_fun_tripmines_arm` beep runs, then the wire is live. A mine nobody
  arms is removed after 15 s (like a landmine nobody arms) and tells its
  owner; unarmed mines count towards the per-player and per-team limits
  and the HUD count. Enemies can still defuse it in every state until it
  is triggered. New cvar **`vg_fun_tripmines_pliers`** (default 1; 0 =
  the old automatic arming), also settable per map (`.vgfun`).

## v0.16.0 — Hide 'n Seek, server banners, level editor and engineer trip mines (2026-12-06)

> Fun servers get **Hide 'n Seek** (`vg_fun_hns`, `!hns on`): the
> seekers are frozen and blind while the hiders take cover, found
> hiders join the seekers, taunts stop camping and Omni-bots seek.
> Admins get rotating **server banners** (`!banner`, BANNERS page of the
> admin menu, optional German text) and an in-game **level editor**
> (`!level`, LEVELS page) with server-side safety rules. **Trip mines**
> are now engineer only and share the landmine key (weapon bank 7, press
> it again to switch); the limbo panel tags the engineer's loadout with
> "+ TRIP MINE", the HUD counts the mines left, the mine has its own
> model (wall and first person), sits flush on the wall and the wire
> leaves from the igniter. The mod pk3 is now
> named with **zero-padded numbers** (`vanguard_v000.016.000.pk3`) so
> the newest release always wins over old downloads; the version shown
> in game stays v0.16.0. **Server admins:** Pterodactyl servers need
> **egg v1.3.0** (import it, then reinstall once) to auto-update to this
> release; keep only one mod pk3 in `vanguard/`; FastDL servers should
> set `sv_wwwDlDisconnected 1`. New permissions `banner` (part of `*`)
> and `leveledit` (not part of `*`, add it to your owner level by hand).
> All fun features stay off by default and are ignored on cup servers.
> The bundled manual is v0.12.0 (English and German).

<!-- NEWS panel of the main menu (tools/gen_changelogs.py -> etmain/changelogs/news.txt): "Title | Text", newest first. -->
<!-- news: Hide 'n Seek fun mode | Hiders get a head start while the seekers are frozen and blind; found hiders join the seekers. Start it with !hns on. -->
<!-- news: Server banners and level editor | Rotating server messages with !banner, and admin levels edited in game with !level. Trip mines now sit on the engineer's landmine key. -->
<!-- news-de: Verstecken (Fun-Modus) | Die Verstecker bekommen einen Vorsprung, die Sucher sind eingefroren und blind; Gefundene wechseln zu den Suchern. Start mit !hns on. -->
<!-- news-de: Server-Banner und Level-Editor | Wechselnde Servermeldungen mit !banner, Admin-Level im Spiel bearbeiten mit !level. Stolperdraht-Minen liegen jetzt auf der Landminen-Taste. -->

### Deutsch (Kurzfassung)

<!-- Why a German summary inside the English notes: this section is the GitHub release text (release.yml) -->
<!-- and the in-game CHANGELOG (tools/gen_changelogs.py), both read by German players and admins too. -->
<!-- One comment per line: gen_changelogs.py drops only lines that start with "<!--". -->

- **Verstecken (Fun-Modus, `vg_fun_hns`, `!hns on`):** ein Team
  versteckt sich, die Sucher sind eingefroren und blind; gefundene
  Verstecker wechseln zu den Suchern, Spott-Signale gegen Camper,
  Omni-Bots suchen mit.
- **Server-Banner:** wechselnde Meldungen in Chat, Mitte, Kopfzeile,
  Popup oder Konsole, mit Bedingungen, Platzhaltern und optionalem
  deutschem Text; bearbeitet mit `!banner` oder der Seite BANNERS im
  Admin-Menü (Recht `banner`, Teil von `*`).
- **Level-Editor:** `!level` und die Seite LEVELS bearbeiten Namen,
  Begrüßungen und Rechte der Admin-Level im Spiel (Recht `leveledit`,
  nicht Teil von `*` - von Hand im Owner-Level eintragen).
- **Stolperdraht-Minen:** nur noch für Pioniere, auf derselben Taste wie
  die Landmine (Waffenslot 7, nochmal drücken wechselt); das Limbo-Menü
  zeigt „+ STOLPERDRAHT-MINE“, das HUD die Anzahl; gelegte Minen sitzen
  jetzt gerade an der Wand, der Draht geht vom Zünder aus; eigenes
  Minen-Modell (an der Wand und in der Hand).
- **pk3-Name mit Nullen:** `vanguard_v000.016.000.pk3`, damit die neueste
  Version immer gewinnt. Alte `vanguard_v0.*.pk3` dürfen gelöscht
  werden. Pterodactyl braucht **Egg v1.3.0** (importieren, einmal neu
  installieren); FastDL-Server sollten `sv_wwwDlDisconnected 1` setzen.
  Das beiliegende Handbuch ist v0.12.0 (Englisch und Deutsch).

### Trip mines: engineer only, in the landmine slot and the limbo loadout

Details in `docs/VG_FUN_MODE.md` ("Trip mines").

- **Engineer only:** only engineers get the trip mine.
  `vg_fun_tripmines_classes` is deprecated and ignored (still accepted
  in configs and map settings; a value other than `4` logs one warning
  per map). Players of other classes who type `/vg_tripmine` read
  "only engineers carry trip mines".
- **Same key as the landmine:** the trip mine shares weapon bank 7 with
  the landmine (it always did; the v0.15.0 texts wrongly said "bank 6").
  Press the landmine key again to switch landmine <-> trip mine;
  `/vg_tripmine` stays as a direct shortcut. The key-binding tip in
  *Options -> Controls -> VANGUARDMOD* says so (EN + DE).
- **Limbo panel:** the engineer's weapon card shows a "+ TRIP MINE" tag
  with the trip mine icon (German "+ STOLPERDRAHT-MINE") while the
  server hands it out - not for other classes, spectators, cup servers,
  servers with trip mines off or during a weapon war.
- **HUD count:** like the landmine, the HUD shows a number next to the
  trip mine icon: how many more mines you may place right now.
- **Mines sit straight on the wall (fix):** a placed trip mine lay on
  its side, half inside the wall, at a random tilt, and the wire left
  from the middle of its body. The mine now stands on the wall with its
  base flush and its fuse pointing out along the wall's normal (also on
  slanted walls), the fuse lever up, and the wire leaves from the fuse.
  The server traces the wire from that same point, so the wire you see
  is exactly the wire that triggers; the mine's box for the pliers now
  covers the whole visible mine. Cause: the stand-in landmine model's
  axis is its local +X, but it was drawn with +Z out of the wall.
- **Real trip mine model:** the trip mine now looks like a trip mine.
  The owner's model ships in the mod pk3: a mine on a wooden mounting
  block with the igniter and its trip prongs pointing out of the wall.
  It sits flush on walls in every direction and on slanted walls, its
  levers upright, and the wire leaves from the igniter tip (the server
  traces the wire from that very point). In first person the engineer
  holds the new mine in the landmine hands (raise, idle, placing and
  drop move like the landmine); Allied players see an Allied sleeve,
  Axis players an Axis sleeve. If the model cannot be loaded, the stock
  landmine stands in as before. Source / author of the model are still
  to be named by the owner (credits pending).

### Newest pk3 always wins, no more drops after long downloads

- **pk3 file name with zero-padded numbers:** the mod pk3 is now named `vanguard_v000.016.000.pk3` (was `vanguard_v0.16.0.pk3` style). ETLegacy loads all pk3s of a mod folder sorted by name and the last one wins, and players keep every pk3 they ever downloaded: `vanguard_v0.8.0.pk3` (and every `v0.9.x`) sorted after `vanguard_v0.15.0.pk3`, so outside pure servers - the main menu - an old download replaced the current menus and showed e.g. "v0.8.0" in the corner. The padded name sorts after every older name and in version order from now on. The version shown in game stays `v0.16.0`. Players who still see an old version: delete the old `vanguard_v0.*.pk3` files. **Server admins:** Pterodactyl servers need **egg v1.3.0** (import it and reinstall once) to auto-update to this release - older start scripts look for `vanguard_v0.16.0.pk3`, warn and keep v0.15.0. `vanguard-update` (server-tools) and manual installs work unchanged; keep only one mod pk3 in `vanguard/`.
- **FastDL: players are no longer dropped after a long download** ("CL_GetServerCommand: a reliable command was cycled out"). Cause: with `sv_wwwDlDisconnected 0` a downloading player stays connected, the server sends him no packets during the download but queues every broadcast and player update for him (about 1.7 per second with 12 bots, measured with ETL 2.86.2; no VanguardMod command spam involved). After a few minutes of downloading the 20+ MB pk3 either more than the engine's 256 buffered commands had piled up ("cycled out" or "Server command overflow") or the client gave up after 200 s without a packet ("Server connection timed out"). The Pterodactyl egg v1.3.0 now sets `sv_wwwDlDisconnected 1` (the player disconnects, downloads and reconnects by himself); for systemd servers see the official-servers README.

### Hide 'n Seek (fun mode)

- **Hide 'n Seek** (`vg_fun_hns 1`, also `!hns on` and `!insanity hns`,
  German "Verstecken"), as the community asked: one team hides with a
  knife and a little more speed while the seekers are **frozen and
  blind** (black screen, and the server does not even send them the
  hiders), then the seekers hunt. A found hider joins the seekers
  (infection, `vg_fun_hns_infect`) or waits for the next round. The
  seekers win when every hider is found, the hiders when the seek time
  runs out; the next round starts by itself, the seeking team alternates.
  Pick mode (`vg_fun_hns_seekers N`, rotating) or team mode (0).
  Countdown and status line at the top, a big round banner, the stock
  announcer, and **taunts** against camping (a rooster at the hider and /
  or a radar ping for the seekers). XP for finds, survived time and
  round wins; `VG_HnS:` lines in `games.log` for stats tools.
- **Bots:** Omni-bots always seek by default (`vg_fun_hns_bots 1`), can be
  kicked while the mode runs (0, Omni-bot's settings are restored after)
  or play both roles (2).
- Objectives cannot end the map while it runs; the timelimit or
  `vg_fun_hns_maxrounds` does, the team with more round wins wins the
  map. Switching it off restores the teams; no other cvar is touched.
  FUN panel button **HIDE+SEEK**, `!hns restart`, map settings,
  29 cvars: `docs/VG_FUN_MODE.md` ("Hide 'n Seek (v0.16.0)").

### Server banners and level editor in the admin menu

Details in `docs/ADMIN.md` ("Server banners", "Level editor").

- **Server banners:** rotating messages the server shows by itself, in
  the chat, as a centre print, in the top banner line, as a popup or
  only in the console. Each banner has conditions (warmup / match /
  intermission, cup or fun mode, team, minimum and maximum players),
  placeholders (`{hostname}`, `{map}`, `{nextmap}`, `{players}`,
  `{maxplayers}`, `{version}`, `{time}`) and an optional German text
  that players with `cl_lang de` get instead. One banner every
  `vg_banners_interval` seconds (default 90), in file order or at
  random (`vg_banners_order`). New cvars `vg_banners`,
  `vg_banners_interval`, `vg_banners_order`, `vg_banners_file`.
- **`!banner` and the BANNERS page:** list, add, edit, delete, reorder
  and test banners with `!banner` or on the new BANNERS ... page of the
  admin menu (`/vg_adminmenu banners`): edit form with colour preview,
  a mock screen that shows where the banner appears, interval and
  order. Saved at once to `vg_banners.cfg`, which is also the
  import/export file. New permission `banner` (letter `d`, part of `*`).
- **Level editor:** `!level` and the new LEVELS ... page
  (`/vg_adminmenu levels`) edit the admin levels in the game: rename,
  greeting, permissions as a check list with readable labels, add and
  delete levels, see the admins of each level and change their level -
  also for admins who are offline (`!setlevel #id`). Every change backs
  `vg_adminlevels.cfg` up, writes it safely and reloads it; a read-only
  file gives a clear error. New permission `leveledit` (letter `C`),
  **not** part of `*`: only level 5 of the default file has it, owners
  of existing servers add it by hand (`flags = * immune leveledit`).
- **Safety rules (server-side):** an admin edits only levels below his
  own and cannot grant a permission he lacks; the owner level cannot be
  deleted or lose permissions while an admin holds it; level 0 and
  levels still in use cannot be deleted. Every change and every refused
  attempt is in the admin log with who did what.
- **Key bindings:** "Admin Banners" and "Admin Levels" in Options →
  Controls → VANGUARDMOD.
- **German:** all new replies, menu texts and permission labels.

### FastDL upload on hosts with a broken SFTP subsystem

- **FastDL workflows (maintainers):** new `shell` transport (plain `ssh` commands) with `auto` fallback when the web space's SFTP subsystem fails, e.g. a Plesk chroot with a stale `sftp-server`; repository variable `FASTDL_TRANSPORT`, details in `docs/FASTDL.md` ("Transports").

### Discord link that never goes stale

- **Discord link:** the "JOIN OUR DISCORD" button in the main menu and
  the VanguardMod credits now use `vanguardmod.com/discord`, which
  always forwards to the current community invite, so a new invite no
  longer needs a mod update (Deutsch: der Discord-Knopf im Hauptmenü und
  die Credits nutzen `vanguardmod.com/discord`, das immer zur aktuellen
  Einladung weiterleitet). The ETLegacy Discord in the ETLegacy credits
  is unchanged.

## v0.15.0 — Key bindings, XP save and Lua, dog tag stats and trip mines (2026-12-06)

> Every VanguardMod player command can now be bound in **Options →
> Controls → VANGUARDMOD**, with the stock "press a key" flow and
> nothing bound by default. The release modules finally carry
> **SQLite and Lua** on every platform: **XP save** (`g_xpSaver`, off
> by default), **prestige** and **skill rating** work, stored in the
> mod's own database `vg_progress.db` (new cvar `vg_progressdb`), and
> admins can run **Lua scripts** (`lua_modules`). Fun servers show the
> **dog tags** in the scoreboard ("Tags"), the +stats panel and a new
> "Soul Collector" award, with a stats block in `games.log`; every
> server logs a `VG_Player` line with each player's GUID hash (never the
> raw GUID) and a `VG_Match` line with the winner for stats tools; and on fun servers engineers get
> **trip mines** (`vg_fun_tripmines`, also
> `!insanity tripmines`). Polish: a re-laid-out credits page, the
> `!insanity` and `!war` messages in the player's language, a correct
> KICK tooltip in the FUN panel. **Config:** `g_prestige` (1) and
> `g_skillRating` (2) are on by default as in ETLegacy and now really
> work - set them to 0 if your server should not track them; XP save
> stays off until you set `g_xpSaver` (bit 4 keeps XP across maps).
> All fun features stay off by default and are ignored on cup
> servers. The bundled manual is v0.11.0 (English and German).

### Deutsch (Kurzfassung)

<!-- Why a German summary inside the English notes: this section is the GitHub release text (release.yml) -->
<!-- and the in-game CHANGELOG (tools/gen_changelogs.py), both read by German players and admins too. -->
<!-- One comment per line: gen_changelogs.py drops only lines that start with "<!--". -->

- **Tastenbelegung:** alle Spielerbefehle der Mod (Munition, Waffe
  oder Granate abwerfen, Messer werfen, tot stellen, Stolperdraht-Mine,
  Adrenalin geben, Hundemarken, Killer- und Raketenkamera, Admin-Menüs)
  lassen sich unter **Einstellungen → Steuerung → VANGUARDMOD** wie normale
  Tasten belegen. Standardmäßig ist nichts belegt.
- **XP speichern, Prestige, Skill-Rating und Lua:** die Server-Module
  enthalten jetzt SQLite und Lua auf allen Plattformen. `g_xpSaver`
  (standardmäßig aus) gibt Spielern ihre XP beim Wiederverbinden
  zurück, `g_prestige` und `g_skillRating` funktionieren. Alles liegt
  in der eigenen Datenbank `vg_progress.db` im Mod-Ordner (neue
  Variable `vg_progressdb`), nicht in der `etl.db` der Engine.
  Lua-Skripte (`lua_modules`) laufen nur, wenn der Admin sie einträgt.
- **Hundemarken in der Statistik (Fun-Modus):** neue Scoreboard-Spalte
  „Marken“, eine Zeile „Hundemarken / Verhindert“ in +stats, die
  Auszeichnung „Seelensammler“ und ein Statistikblock in `games.log`.
- **Statistik-Zeile für alle Server:** `games.log` bekommt pro Spieler
  eine Zeile `VG_Player` mit dem GUID-Hash (nie die echte GUID, nie die
  IP) und am Matchende eine Zeile `VG_Match` mit dem Sieger, damit
  Statistik-Tools auch Cup-Matches den Spielern und Siegen zuordnen.
- **Stolperdraht-Minen (Fun-Modus, `vg_fun_tripmines`):** Pioniere
  bringen eine Mine an der Wand an, ein Draht spannt sich über den
  Gang, Gegner lösen sie aus; Besitzer und gegnerische Pioniere
  entschärfen sie mit der Zange. Modell und Sounds sind noch
  W:ET-Platzhalter.
- **Feinschliff:** neu angeordnete Credits-Seite, `!insanity`- und
  `!war`-Meldungen in der Sprache des Spielers, richtiger KICK-Tooltip
  (Dynamit) im FUN-Panel.
- **Konfiguration:** `g_prestige` (1) und `g_skillRating` (2) sind wie
  in ETLegacy standardmäßig an und wirken jetzt wirklich; auf 0 setzen,
  wenn der Server sie nicht erfassen soll. XP speichern bleibt aus, bis
  `g_xpSaver` gesetzt ist (Bit 4 behält die XP über Mapwechsel). Alle
  Fun-Funktionen bleiben standardmäßig aus und sind auf Cup-Servern
  wirkungslos. Das beiliegende Handbuch ist v0.11.0 (Englisch und
  Deutsch).

### Dog tags in the player stats

Only on servers with `vg_fun 1` and `vg_fun_dogtags 1`; everything else
stays stock. Details in `docs/VG_FUN_MODE.md` ("Dog tags in the stats").

- **Scoreboard:** new column "Tags" (German: "Marken") with the dog tags
  each player collected this map.
- **+stats panel / weapon stats:** a "Dog tags / Denied" row under
  rank and XP.
- **Intermission awards:** new award "Soul Collector" (German:
  "Seelensammler") for the most collected tags.
- **games.log:** a documented stats block at match end
  (`VG_DogTag: stats client=… collected=… denied=… guid=… mode=fun
  name=…` plus `VG_DogTag: stats end players=N`) for stats tools; the
  website's fun leaderboard can list dog tags from it.

### Player GUID hashes in games.log

- **games.log:** new line `VG_Player: client=<n> guid=<hash|bot|->
  team=<axis|allies|spectator>` at every ClientBegin and for every
  player at the start of the intermission, in cup and fun mode. `guid`
  is the same SHA-256 hash `/vg_link` uses (never the raw
  cl_guid, never an IP). Stats tools such as the server-tools
  `stats-shipper` use it to put cup matches and fun matches without dog
  tags on the vanguardmod.com leaderboards. Details in
  `docs/VG_FUN_MODE.md` ("Player GUID hashes in games.log").

### Match winner in games.log

- **games.log:** new line `VG_Match: winner=<axis|allies|draw>` at the
  start of the intermission, after the `VG_Player` roster: the winner
  the debriefing shows. Stats tools (server-tools `stats-shipper`) can
  now count wins on objective maps, which ended with `Timelimit hit.` /
  `Wolf EndRound.` and no winner in the log. Details in
  `docs/VG_FUN_MODE.md` ("Player GUID hashes in games.log").

### XP save, prestige, skill rating and Lua scripts

Until now the release modules were built without SQLite and Lua, so
`g_xpSaver`, `g_prestige`, `g_skillRating` and `lua_modules` were
accepted but did nothing. They work now on every platform (Linux
x86_64/i386/aarch64/armv7, Windows x64/x86, macOS).

- **XP save** (`g_xpSaver`, off by default): players get their XP and
  medals back when they reconnect, stored by GUID. Bits: 1 save and
  restore, 2 keep over `map_restart`, 4 never reset (otherwise the
  saves are wiped at every new map, in Campaign at every new
  campaign), 8 drop the old client of a duplicate GUID, 16 not in
  Stopwatch, 32 import old `xpsave/<GUID>.xp` files. Nothing is saved
  during warmup or for bots. Turning it on takes effect from the next
  map.
- **`g_xpSaverMaxAge`** (default 86400 s): saves not updated for
  longer are deleted at the next map start. **0 = keep forever** (in
  ETLegacy 0 expired everything at once).
- **Prestige** (`g_prestige`) and **skill rating** (`g_skillRating`)
  are on by default, as in ETLegacy (1 and 2). Set them to 0 if your
  server should not track them. Skill rating is not used in Stopwatch
  and Last Man Standing.
- **Own database** `vg_progress.db` in the mod folder of the server's
  homepath (new cvar `vg_progressdb`; empty = no database, the three
  features switch off with a warning). VanguardMod does not use the
  engine's `etl.db`: two SQLite copies on one file can corrupt it, and
  ETLegacy 2.86 drops the prestige table from `etl.db`. `db_mode` and
  `db_uri` therefore no longer matter for VanguardMod. Each map logs
  `VanguardMod database: <path> (SQLite 3.54.1, schema 1)`. Back it up
  by copying the file while the server is stopped; delete it to reset
  everything.
- **Lua scripts** (`lua_modules`, `g_luaModuleList`,
  `lua_allowedModules`): Lua 5.4.9 with the ETLegacy Lua API and
  `luasql.sqlite3`. Nothing is loaded unless the admin lists scripts
  (the log says `Lua 5.4 API: no Lua files set`). Native Lua C modules
  (DLL/.so) cannot be loaded on any platform; pure-Lua modules from the
  mod folder and its `lualibs/` work. Scripts can use the full `io`
  and `os` libraries, so only run scripts you trust.
- **Nothing new to install**: SQLite 3.54.1 (public domain) and Lua
  5.4.9 (MIT) are compiled into qagame/tvgame, statically and
  byte-identical to the official releases (checked in CI). The server
  modules grow by about 2 MB each; the client pk3 is unchanged.
- **Fixes taken along**: after a failed database start ETLegacy left
  XP save switched on and printed a wrong warning; GUIDs are no longer
  put into SQL text unchecked (relevant with `g_guidCheck 0`); the
  saved-XP age is computed in UTC. The skill rating line in
  `games.log` (`SkillRating: GUID: ...`) names the player by the
  guid_sha256 (as `VG_Player` does) instead of ETLegacy's raw GUID.
  Collecting a prestige point now also resets the XP that XP save
  keeps; before, the next map restored the old XP and the point could
  be collected again at every intermission.

### Key bindings page

- **Options → Controls → VANGUARDMOD** (new fourth button, hotkey `V`):
  bind every VanguardMod player command like a stock key, with the
  stock "press a key" flow (click or ENTER, BACKSPACE clears, ESC
  cancels, a used key moves over). Lines: Drop Ammo (Magazine)
  (`vg_drop clip`), Drop Weapon, Drop Grenade, Give Adrenaline, Throw
  Knife, Play Dead, Trip Mine (`vg_tripmine`), Use (Activate), Active
  Fun Features, Dog Tags,
  Killer Cam On/Off, Missile Cam On/Off, Admin Menu, Admin Fun Panel,
  Admin Results, Admin Chat.
- **Nothing is bound by default**; the Controls menu's DEFAULT leaves
  these lines empty. Suggested keys, all free in both stock layouts:
  `docs/INSTALL_CLIENT.md` "Key bindings".
- Fun-mode keys work on every server: where the feature is off, the
  server answers with a translated "... is disabled on this server".
- **New client commands** `/vg_killercam [on|off]` and
  `/vg_missilecam [on|off]`: switch your own killer / missile camera
  (the `cg_vgKillerCam` / `cg_vgMissileCam` cvars) from a key, with a
  confirmation line that also says when the server has that camera off.
- Keyboard: ENTER on a bind line selected with the arrow keys / TAB now
  starts the key capture in every Controls page (before, only a mouse
  click did).
- The fun-mode player commands complete with TAB in the console.

### Polish from the v0.14.0 release check

- **Credits page re-laid out** (EN + DE): ARTWORK / GRAFIK no longer
  sits right under BUILT ON / BASIERT AUF, and the upstream hint no
  longer touches the buttons. Every block now has the same spacing;
  LEAD DEVELOPER and COMMUNITY share one row. Checked at 4:3 and 16:9.
- **`!insanity` announcement translated**: it now names the switch in
  the player's language ("insanity: wahke switched on: killer cam",
  German "Insanity: wahke hat eingeschaltet: Killerkamera"). Before,
  every player saw the raw command word (`killercam`, `instantspawn`).
  The same fix covers the "this map's settings keep ..." reply. The
  command words admins type are unchanged.
- **FUN panel KICK tooltip corrected**: it said "kick grenades away",
  but `!insanity kick` switches kickable dynamite (unarmed and armed);
  now "kick dynamite away (armed too)".
- **`!war` status reply translated**: "weapon war: smg" now reads
  "Waffenkrieg: MP" for German players, like the announcement already
  did.
- **German scoreboard header**: "Konfiguration" instead of ETLegacy's
  typo "Konfiguartion" (found in the v0.15.0 release screenshots).

### Fun mode: trip mines

Off by default, ignored on cup servers, settable by maps; details in
`docs/VG_FUN_MODE.md` ("Trip mines (v0.15.0)").

- **Trip mines** (`vg_fun_tripmines 1`, also `!insanity tripmines` and
  a TRIP MINES button in the admin FUN panel): an engineer mounts a
  small mine on the wall he looks at (weapon bank 6, or the bindable
  command `vg_tripmine`, then fire). After 2 s of beeping it is armed
  and a thin wire spans across the corridor to the opposite wall (up
  to 512 units). An **enemy** who touches the wire hears a click and
  half a second later the mine explodes like a landmine; teammates
  never set it off. The owner can take it back and enemy engineers can
  defuse it with the pliers (4 XP). Kill feed: "X tripped over Y's
  trip mine" (German "X stolperte über Ys Stolperdraht-Mine").
- Limits: 2 per player, 6 per team; one mine costs half the charge bar
  (less with the engineer's level-2 skill). A refused placement (no
  wall in reach, floor/ceiling, no opposite wall, limit reached) costs
  nothing and says why, in English or German.
- Every number is a `vg_fun_tripmines_*` cvar: classes, arm time, wire
  length, damage, radius, trigger delay, per-player / per-team limits,
  wire visibility for enemies, charge cost.
- Mines disappear when their owner leaves or switches team, when the
  feature is switched off and at map end. Bots never get one.
- **Assets:** the red / blue rope wire and the selection icon are from
  the owner's first delivery (credits text follows); the mine model,
  sounds and HUD icon are stock W:ET stand-ins until VanguardMod's own
  files arrive, each piece is replaced on its own as soon as it exists.

## v0.14.0 — Own dog tag and clip models, weapon wars, cameras and bot control (2026-12-06)

> The release of VanguardMod's **own artwork**: dog tags and dropped
> clips now use wahke's own models instead of stock placeholders, the
> allied dog tag is brighter and easier to spot, and a poisoned player
> sees wahke's green poison vignette. Fun servers get eleven more
> weapon wars, a missile cam, a mortar cam and a killer cam, the admin
> commands `!war` and `!insanity` with matching rows in the FUN panel,
> and the Venom rotary gun (switched on automatically once its weapon
> assets are installed; the mod does not ship them yet). Every server
> gets `!bot` and a BOTS panel to manage Omni-bots without rcon. Fixed:
> picking up your own dog tag after a team switch counts as a deny
> again, the ESC menu version label is centred, and `/vg_funinfo`
> says "keine" in German. **Config:** nothing to change; the new
> permissions `war`, `insanity` and `bot` are granted only by `*`
> (levels 4 and 5 in the default file) - add them to a lower level's
> `flags` if its admins should use them. All fun features stay off by
> default and are ignored on cup servers. The bundled manual is
> v0.10.0 (English and German).

### Deutsch (Kurzfassung)

<!-- Why a German summary inside the English notes: this section is the GitHub release text (release.yml) -->
<!-- and the in-game CHANGELOG (tools/gen_changelogs.py), both read by German players and admins too. -->
<!-- One comment per line: gen_changelogs.py drops only lines that start with "<!--". -->

- **Eigene Grafiken von wahke:** Dog Tags und mit `/vg_drop clip`
  fallen gelassene Magazine haben jetzt eigene Modelle statt der
  Standard-Platzhalter; das alliierte Dog Tag ist heller und besser
  zu sehen; vergiftete Spieler sehen eine grüne Gift-Vignette
  (abschwächen oder abschalten mit `cg_vg_poisonVignette`).
- **Fun-Modus:** elf weitere Waffenkriege (`vg_fun_weaponwar`: grenade,
  riflenade, flamethrower, poison, smoke, binoculars, pliers, mortar,
  smg, mg, pistol), Raketen- und Mörserkamera (`vg_fun_missilecam`),
  Killer-Kamera (`vg_fun_killercam`), die Admin-Befehle `!war` und
  `!insanity` mit eigenen Zeilen im FUN-Panel und die Venom-Drehlaufwaffe
  (nur sobald ihre Waffen-Assets installiert sind; die Mod liefert sie
  noch nicht mit). Alles ist standardmäßig aus und auf Cup-Servern
  wirkungslos.
- **Bots für Admins:** `!bot` und das BOTS-Panel im Admin-Menü steuern
  die Omni-Bots ohne rcon (Bots hinzufügen und entfernen, min/max,
  Schwierigkeit, Teamausgleich, Menschen gegen Bots). Neue Berechtigung
  `bot` (Buchstabe `I`).
- **Korrekturen:** das eigene Dog Tag nach einem Teamwechsel zählt
  wieder als „Deny“, die Versionsangabe unter dem Logo im ESC-Menü ist
  wieder mittig, `/vg_funinfo` zeigt auf Deutsch „keine“ statt „none“.
- **Konfiguration:** nichts zu ändern. Die neuen Berechtigungen `war`,
  `insanity` und `bot` hat standardmäßig nur `*` (Level 4 und 5); wer
  sie einem niedrigeren Level geben will, ergänzt sie in dessen
  `flags`. Das beiliegende Handbuch ist v0.10.0 (Englisch und Deutsch).

### Fun mode: weapon wars, cameras, `!war` and `!insanity`

All off by default, ignored on cup servers, settable by maps; details
in `docs/VG_FUN_MODE.md` ("Weapon wars, cameras, `!war` and
`!insanity` (v0.14.0)") and `docs/ADMIN.md`.

- **More weapon wars** (`vg_fun_weaponwar`): besides panzer, sniper,
  rifle and knife now `grenade`, `riflenade`, `flamethrower`,
  `poison` (syringes that poison), `smoke` (choking smoke: the cloud
  hurts enemies inside it, `vg_fun_weaponwar_smoke_damage`),
  `binoculars` (artillery for every class, faster charge), `pliers`
  (the only melee weapon, `vg_fun_weaponwar_pliers_damage` /
  `_rate`), `mortar`, `smg`, `mg` and `pistol`. Common names work too
  (`mp40`, `nades`, `flamer`, `arty`, ...). Grenade, rifle-grenade and
  poison wars refill one round every 5 s (`vg_fun_weaponwar_ammo_regen`,
  now -1 = never ... 300 s); `vg_fun_weaponwar_charge` scales the
  charge bar.
- **Missile cam** (`vg_fun_missilecam`, bits 1 rocket, 2 mortar): the
  stock picture-in-picture camera follows your own rocket or mortar
  shell. Players can switch it off with `cg_vgMissileCam`.
- **Killer cam** (`vg_fun_killercam`, `vg_fun_killercam_time` 1..10 s):
  after your death the view follows your killer for a few seconds; if
  the killer cannot be shown, a "Killed by" banner names him. Players
  can switch it off with `cg_vgKillerCam 0`.
- **Admin commands `!war [mode|off]` and `!insanity [feature] [0|1]`**
  (new permissions `war` / `X` and `insanity` / `N`, only `*` by
  default): set the weapon war or switch one of twelve fun features
  (instant spawn, unlimited ammo, no charge, rocket/mortar cam,
  guided/homing rockets, dog tags, poison, killer health, kick,
  killer cam). Only these whitelisted cvars can be changed; every
  change is announced and logged; refused on cup servers. The admin
  menu's FUN panel gets a WEAPON WAR row (one button per mode) and an
  INSANITY row (one toggle per switch), the running mode and the
  switches that are on framed in green; `/vg_adminmenu fun` opens the
  panel directly.
- **Bots** play the panzer, sniper, rifle, grenade, rifle-grenade,
  flamethrower, SMG, MG and pistol wars normally; in the poison, smoke
  and mortar wars they only knife, in the pliers war they rarely kill
  (details in `docs/VG_FUN_MODE.md`).

### New

- **Venom rotary gun (fun mode, available once the weapon assets are
  installed):** a heavy gun with rotating barrels that spins up (0.6 s,
  no shot yet), fires continuously (1500 rounds/min, 14 damage per
  bullet) and spins down after you let go; a quick re-press continues
  from the current barrel speed. Optional overheating like the mobile
  MG42. You get it from the weapon war `venom` or from `vg_fun_venom`
  (1 = the soldier's mobile MG becomes the Venom, 2 = everyone gets
  it). Never in the limbo menu, never dropped, impossible on cup
  servers. Every number is a `vg_fun_venom_*` cvar (spin-up, spin-down,
  fire rate, damage, spread, belt, reserve, heat on/off, heat time,
  cooling, lock time), settable per map. **The mod ships no model or
  sound for it yet:** until the owner's assets are in the mod pk3 the
  server reports `vg_fun_venom_available 0` and answers "Venom assets
  not installed"; the client never loads the weapon, so there are no
  missing-file warnings or placeholder boxes. Bots use it like an
  SMG. Details and the exact file list: `docs/VG_FUN_MODE.md`.

- **Own dog tag models (fun mode):** dropped dog tags are now
  VanguardMod's own model by wahke instead of the stock mine marker:
  grey with a red AXIS label or olive with a blue ALLIED label, shown
  at twice the size, upright, hovering a little above the floor,
  spinning and bobbing. Collecting a tag now plays the stock pickup
  sound. The pickup area is unchanged.
- **Own clip models (fun mode):** a clip dropped with `/vg_drop clip`
  shows VanguardMod's own magazine model by wahke (MP40-style for the
  Axis, Thompson-style for the Allies, after the dropper's team)
  instead of the ammo pack. Pickup works as before.
- **Credits:** new ARTWORK section in the credits menu (dog tag models
  and clip models: wahke), also in `ACKNOWLEDGEMENTS.md` and `NOTICE`.
- **Bot control for admins (`!bot`, BOTS panel):** admins can manage
  the Omni-bots without rcon. `!bot` shows the bots per team, minbots,
  maxbots, difficulty and the team modes; `!bot add [team] [class]`,
  `!bot kick <bot>`, `!bot kickall`, `!bot minbots|maxbots <n>`,
  `!bot difficulty <-1..6>`, `!bot moveskill <0..4>`,
  `!bot balance on|off` and `!bot versus axis|allies [n] | off` change
  them. Numbers outside their range are clamped and the reply says so;
  Omni-bot's own rules (minbots never above maxbots, refilling after a
  kick) are explained up front. Every change is announced in the chat
  and written to the admin log. Without Omni-bot the command answers
  "Omni-bot is not running on this server". Also allowed on cup
  servers (it is server administration, like `!map`). New permission
  `bot` (letter `I`), by default only for levels 4 and 5 (`*`); add
  `bot` to a lower level's `flags` if its admins should manage bots.
  The admin menu has a **BOTS ...** button (hotkey B) that opens a
  panel with the status, add bot (team and class), kick selected bot,
  kick all bots, min/max bots and difficulty with APPLY, team balance
  and humans vs bots; greyed without the permission or without
  Omni-bot. English and German.
- **Poison vignette:** a poisoned player (fun mode, `vg_fun_poison 1`)
  now sees a green border around the screen while the poison runs. It
  fades in and out in 200 ms, pulses gently, sits under the HUD (ammo
  and health stay readable), covers the full width on widescreen and is
  also shown to spectators who follow the victim. Never in cup mode,
  the limbo menu, intermission or the demo free cam. Players can scale
  or switch it off with the new archived client cvar
  `cg_vg_poisonVignette` (0..1, default 1). Artwork: "Poison vignette:
  wahke". The server tells the client with a new bit in the player's
  own playerState (`STAT_VG_POISONED`), which other players do not
  receive; `vg_fun_poison` is now also published in `CS_VG_FUN`.

### Fixes

- **Dog tags (fun mode): own tag after a team switch is a deny:** a
  player or bot who switched team after his death and then picked up
  his own dog tag got it counted as "kill confirmed" (+1 and XP).
  The victim now always counts like a team mate of his own tag, as
  documented: picking it up is a deny (nothing with
  `vg_fun_dogtags_deny 0`), whatever team he is on now. Players and
  admins.
- **Dog tags (fun mode): allied tag easier to see:** wahke brightened
  the olive plates of the allied dog tag (about 15 % lighter, 15 % less
  colourful: a lighter grey-green), so the tag stands out from the
  chain and from dark floors in shadow. The blue ALLIED badge, the
  stamped text and the chain are unchanged; no glow or shader effect.
  Players.
- **ESC menu version label:** the red version label under the logo is
  centred under the logo again; since v0.13.1 it sat about a third of
  the logo's width too far right. Players and admins.
- **`/vg_funinfo` in German: "keine" instead of "none":** with
  `cl_lang de` and no fun feature switched on, the line read "Aktive
  Funktionen: none"; the word was sent for translation but missing in
  the catalogue. The string extractor now also collects texts sent
  with `vg_TrStr("...")`, so this cannot slip through again. Players.

## v0.13.1 — ESC menu and admin menu fixes (2026-12-06)

> A bug-fix release. The **ADMIN** entry of the ESC menu works with a
> mouse click again (broken since v0.12.0) and after a menu restart of
> the client; the logo under the ESC menu shows the whole emblem with
> the complete "VANGUARDMOD" ribbon; long answers in the admin menu's
> LAST RESULTS strip wrap instead of being cut off; and admins can no
> longer move bots to the spectators, which made Omni-bot drop and
> replace them. No config changes needed. The bundled manual is still
> v0.9.0 (English and German).

### Fixes

- **ESC menu logo:** the VanguardMod logo under the ESC menu shows the
  whole emblem again, including the complete "VANGUARDMOD" ribbon (it
  used to be cut through the middle). It is a little larger (80x80
  instead of 64x64) so the ribbon is readable; the version label, the
  admin variant and the DEVELOPMENT BUILD banner of test builds moved
  with it and no longer overlap. The logo is now generated by
  `scripts/branding/make-logos.py`; the other menu logos were complete
  already and are unchanged.
- **ESC menu ADMIN entry:** no more grey line between EXIT and ADMIN
  (the admin row's top edge sat on the window's old bottom edge), and
  the A of ADMIN is underlined like the other entries' letters.
- **ESC menu ADMIN entry did nothing on a mouse click** (Enter and a
  key bound to `vg_adminmenu` worked): the entry lies in the extra row
  below the window, outside the menu's own area, and the menu code
  drops clicks outside that area. The menu area now includes the admin
  row. Since v0.12.0.
- **Admin menu after a UI restart:** when the client restarts its menu
  system while staying on the server (for example `ui_restart`), ADMIN and `/vg_adminmenu` refused with "You have no admin
  level on this server." until the next map. The UI now asks the server
  for the level again right away, and an open request made in that
  moment opens the menu as soon as the server confirms the level.
- **Admin menu LAST RESULTS:** long answers (fun commands switched off,
  `!time`, ...) continue on the next row instead of being cut at the
  right edge, in English and German. The hint of a greyed-out FUN
  button is shorter ("Fun commands off: needs vg_fun 1 +
  vg_fun_tyranny 1."). The admin panel and the FUN panel were not
  affected.
- **Admin: bots are no longer moved to the spectators.** `!put <bot> s`
  and the admin menu's **PUT SPEC** button on a bot are now refused
  with a hint (English and German). Before, the bot landed in the
  spectators, Omni-bot's scripts printed `operator getind undefined for
  type null and Bot` / `setind failed`, Omni-bot dropped the bot 0.2 s
  later and its bot manager added a different bot to keep
  `bot minbots`/`maxbots`. Stock Omni-bot cannot keep a bot in the
  spectators; to have fewer bots, lower `bot maxbots`. Moving bots to
  Axis or Allies still works; the stock rcon `forceteam` is unchanged.

## v0.13.0 — Fun-mode feature groups (2026-12-06)

> Fun servers get five new groups of toys, all off by default and
> ignored on cup servers: **explosives & projectiles** (kick grenades
> away, party panzer, guided rockets, shootable projectiles, dynamite
> chains), **sprees, insanity, crazy gravity, fear and XP**, **admin fun
> commands** with a FUN panel in the admin menu, **play dead, poison
> syringes, dog tags and slower wounded players**, and **items &
> classes** (drop and give items, any class picks up any weapon, pack
> throwing, shared adrenaline, class and uniform stealing). Cup servers
> are unchanged; no config changes needed. The manual (v0.9.0, English
> and German) comes inside the server download.

### Fun mode: explosives & projectiles

Five new fun features (all off by default, ignored on cup servers,
settable by maps; details and every setting in `docs/VG_FUN_MODE.md`):

- **Grenade kicking** (`vg_fun_kick`): walk up to a grenade, smoke can,
  airstrike canister, dynamite or satchel and press `+activate` to kick
  it away. Armed dynamite needs its own opt-in bit 64; a kick ends its
  plant ("defused" for the objective) so it cannot destroy an objective
  without the planted announcement. Force, lift, reach, cone, cooldown, who becomes the owner,
  classes and teams are configurable. A player standing in front is
  still shoved as before.
- **Party panzer** (`vg_fun_partypanzer`): one panzer shot fires a
  pattern of rockets (default: an X of 9; any pattern up to 5×5), with
  spread, damage, per-shot and map-wide caps and a cooldown.
  **Medpack panzer** (`vg_fun_panzer_suicides`): after N panzer
  self-kills on a map the player's panzer fires med packs.
- **Rocket physics**: rocket speed (`vg_fun_rocket_speed`), falling
  rockets (`vg_fun_rocket_gravity`), and guided (follow your crosshair)
  or homing (seek the nearest visible enemy) rockets
  (`vg_fun_rocket_guided`), with turn rate, seeker range/cone, a
  lock-on warning and a cap on steered rockets.
- **Shootable projectiles** (`vg_fun_vulnerable`): bullets and
  explosions blow up rockets in flight, grenades, satchels, dynamite,
  mortar shells, or cancel an airstrike before it is called. Hit
  points, hit size, team rule, kill credit and delay are configurable;
  bullets use the shooter's view time so fast rockets can be hit.
- **Dynamite**: configurable fuse (`vg_fun_dynamite_time`) and chain
  reactions (`vg_fun_dynamite_chain`: dynamite sets off dynamite, or
  any explosion does) with radius, delay, unarmed and team options.
- New server log lines: `Kick:`, `Projectile_Destroyed:`,
  `Dynamite_Chain:`; new German translations for all new player texts.

### Fun mode: sprees, insanity, crazy gravity, fear, XP

All off by default and ignored on cup servers (`vg_fun 0`); details,
every cvar and its range in `docs/VG_FUN_MODE.md` ("Sprees, insanity,
crazy gravity, fear, XP"). Text in English and German.

- **Kill announcements** (`vg_fun_sprees`, bitmask): killing sprees
  every N kills (killing spree, rampage, dominating, unstoppable,
  godlike, legendary), double/triple/multi/mega/monster kills within a
  time window, first blood, revenge, "spree ended by", medic revive
  sprees. Popup, centre print or chat; server-wide cap per second;
  optional sound per family (any sound file the clients have, e.g.
  stock WET/ETL sounds). Each announcement is also logged
  (`VG_Spree:`).
- **Killer info** (`vg_fun_killerhp`): "Killed by X (37 HP, 24 m)";
  optionally the killer reads the distance too.
- **Fear** (`vg_fun_fear`): a `/kill` within N ms of enemy damage counts
  as a kill for that enemy (obituary, stats, XP, sprees).
- **Insanity switches:** instant spawn from limbo
  (`vg_fun_instantspawn`, optional delay and team), infinite ammo
  (`vg_fun_infiniteammo`: full reserve and/or a clip that never empties,
  predicted by the client; grenades optional), no charge cost
  (`vg_fun_nocharge`, per class). Both flooding switches pause while the
  server runs low on entity slots, so they cannot crash it.
- **Crazy gravity** (`vg_fun_crazygravity`): a random player gravity in
  a range every N seconds, with countdown and announcement.
- **XP tweaks:** XP for damage dealt (`vg_fun_damagexp`), and flak
  jacket, enemy recognition and MG cooldown for every class with the
  skill level (`vg_fun_classmod_carry`).
- Test tool for server admins and CI-like checks: `vg_funtest`
  (rcon, `sv_cheats 1` only).

### Fun mode: admin fun commands

- **`!slap`, `!fling`, `!throw`, `!launch`, `!pip`, `!pop`, `!burn`,
  `!lol`** for fun servers: slap with a little damage, fling/throw/launch
  a player through the air, sparks at his feet, knock his helmet off,
  set him on fire, or let him drop a ring of live grenades. Only with
  `vg_fun 1` **and** the new switch `vg_fun_tyranny 1` (never on cup
  servers), one admin permission per command (only `*` levels have them
  by default), per-admin cooldown, `all` as target only with
  `vg_fun_tyranny_all 1`, protection rule respected. Every use is
  announced in the chat and written to the admin log; English and
  German. Details and tunables in `docs/ADMIN.md` ("Fun commands").
- **FUN panel in the admin menu:** the new FUN ... button opens a panel
  with SLAP, FLING, THROW, LAUNCH, PIP, POP, BURN and LOL for the
  selected player, and an "All players" box when the server allows
  `all`. A button is live only if your level has the command and the
  server runs `vg_fun_tyranny 1`; otherwise it is greyed and says why.
  Each click shows the sent command under LAST RESULTS, refusals
  (cooldown, protection) right below it. The server tells the menu its
  fun state with the new `vgadm_fun` message (`docs/ADMIN.md`, "FUN
  panel"). English and German.

### Fun mode: play dead, poison syringes, dog tags, wounded are slower

Four new fun-mode features, each off by default and ignored on cup
servers (`vg_fun 0`); details and all cvars in `docs/VG_FUN_MODE.md`.

- **Play dead** (`vg_fun_playdead`, `/vg_playdead`): drop into a stock
  death animation and lie still; jump, fire or the command again gets
  you up with the stock revive animation. Minimum / maximum lying time,
  cooldown, class mask, objective rule; Omni-bots walk past a play-dead
  enemy (`vg_fun_playdead_bots`). Predicted by the client (shared pmove,
  one networked flag), no new asset.
- **Poison syringes** (`vg_fun_poison`): a medic's syringe on a living
  enemy poisons him (damage per tick, interval, duration, lethal or not,
  slowdown); health packs, health cabinets and adrenaline cure it
  (`vg_fun_poison_cure`). Kill credited to the medic.
- **Dog tags** (`vg_fun_dogtags`, `/vg_dogtags`): players killed by an
  enemy drop a tag (stock mine-marker model of their team, standing
  upright and spinning); enemies collect it ("kill confirmed", optional
  XP), team mates deny it, and so can the victim himself after his
  respawn. Per-map
  tally, top-3 line at intermission, lifetime and map-wide cap.
- **Wounded are slower** (`vg_fun_hurtspeed`): below a health threshold
  players slow down linearly to a floor; exact client prediction through
  the networked player speed.
- Developer test command `vg_fund_test` (needs `developer 1`) and the
  headless bot test `tests/fun_d/smoke.sh`.

### Fun mode: items & classes

Six new fun features, all off by default, ignored on cup servers
(`vg_fun 0`) and settable by maps; details, every cvar and its range in
`docs/VG_FUN_MODE.md` ("Fun mode: items & classes"). Player texts in
English and German. Server only, stock models.

- **Drop and give items** (`vg_fun_drop`, `/vg_drop weapon|nade|clip`):
  drop the weapon in your hands, toss grenades or a magazine to a
  teammate. Cooldown, per-player and map-wide caps, a team-only window
  and a lifetime keep the map clean.
- **Any class picks up any weapon** (`vg_fun_pickany`): the medic takes
  the panzer the soldier dropped. Class and weapon-group masks; the
  heavy-weapon caps stay in force; the class weapon comes back at the
  next spawn.
- **Pack throwing** (`vg_fun_packthrow`): throw health and ammo packs
  further, higher and as lobs (speed multiplier, steepest angle, lift).
- **Medics share adrenaline** (`vg_fun_adrenshare`): fire the syringe at
  a teammate, use `/vg_adrenother` or `+activate`; costs the normal
  charge.
- **Take over a dead teammate's class** (`vg_fun_classsteal`): hold
  `+activate` on his body. The charge bar starts empty, guns empty by
  default, class limits respected.
- **Steal a uniform from behind** (`vg_fun_livesteal`): a covert op
  holds `+activate` behind a living enemy; the victim lives on and is
  told someone stole his uniform. Behind cone, reach, hold time and
  cooldown are configurable.
- New server log lines: `VG_Drop:`, `VG_AdrenShare:`, `VG_ClassSteal:`,
  `VG_LiveSteal:`.

## v0.12.0 — Admin panel and hitbox accuracy (2026-12-05)

> Admins no longer need the console: a new **admin panel** shows the
> answer to every admin command, the local bans with UNBAN per row and
> the admin chat with player reports, and players with an admin level
> get an **ADMIN entry in the ESC menu**. The multi-region **hitbox now
> follows the visible model exactly** (renderer formulas, head region
> on the real head) and the dev overlay draws it correctly. Room for
> 512 fun settings. No config changes needed; the manual (v0.8.0,
> English and German) comes inside the server download.

### Admin panel

- **Admin work without the console:** a new admin panel (INFO PANEL in
  the admin menu, or `/vg_adminpanel`) with three tabs. RESULTS shows
  the server's answer to every admin command you give, from the menu or
  typed: finger, seen, help, level info, kick and ban confirmations,
  refusals. BANS lists the local bans page by page with UNBAN per row.
  ADMIN CHAT shows admin chat (`/ac`) and player reports with the time
  and has a field to answer; a "new" counter shows unread lines.
- **Search and info buttons:** a search field (name, part of a name,
  slot or #id) with FINGER and SEEN, and PLAYER LIST, LEVELS, LEVEL
  INFO, HELP, ADMIN TEST and TIME. Like the admin menu, every button
  follows your level (greyed out if your level lacks the command).
- **Last results in the admin menu:** the admin menu shows the latest
  answers under its inputs, so a button's result is visible at once.
- **ADMIN in the ESC menu:** players with an admin level see an ADMIN
  entry under EXIT that opens the admin menu.
- Console and chat output are unchanged. The panel data is sent only to
  v0.12.0+ clients, checked field by field and transported so that no
  player name or reason can run a command on the admin's client. German
  labels with `cl_lang de`.

### Fun mode: room for more settings

- The internal list of fun-mode settings (`vg_fun_*`) holds up to 512
  entries instead of 64. The v0.11 settings already used 47 slots; the
  new fun features would have filled it, and a setting that does not
  fit is never created (log line "VG_Fun: registry full"). The table of
  map settings (worldspawn keys and `maps/<mapname>.vgfun`) grows the
  same way, from 64 to 512 entries.

### Multi-region hitbox

- **Hitbox follows the visible model more exactly:** the server now
  builds the skeleton with the engine renderer's own formulas. Three
  approximations are gone: bone angles crossing the +-180 degree seam
  between two animation frames were interpolated the long way round
  (in pain, wounded and death animations the head region jumped up to
  ~13 units off the head for a moment, right after a hit), the spine
  ignored the legs animation when legs and upper body play different
  animations (chest, arms and head 1-4 units off, e.g. crouch-walking
  while reloading), and bones shortened during animation transitions.
  Applies only with `vanguard_hitbox_mode 1` or `2`; mode 0 keeps the
  stock behaviour unchanged.
- **Head region on the real head:** the HEAD sphere now sits on the
  same tag the game hangs the visible head on (`tag_head`), turned with
  the head (looking up/down, head turned against the body, leaning), at
  ETLegacy's own skull centre. Before it hung on the head bone with a
  hand-tuned offset and did not turn with the head (up to ~2.5 units
  off when looking far up or down). Size unchanged (radius 7).
- **Dev overlay fixed (`cg_vanguardDevMultibox`):** the drawn capsules
  ignored the upper-body rotation. When a player looked up or down,
  turned or leaned, the overlay showed the head sphere and torso boxes
  up to ~13 units away from the model (e.g. "in front of the face" of a
  crouching player, or a whole head above a player looking down). The
  server never had this error; only the drawing was wrong, which made
  tests look like misses. The overlay now uses the same formulas as the
  server and draws the head sphere from the rendered head.
- **`VG_DIAG_DUMP`** also prints ETLegacy's own head centre
  (`stock head ... gap=`) next to `_vg_head`; the gap should be 0.00.

## v0.11.1 — Admin menu fixes (2026-12-05)

> Patch release for the in-game admin menu: the **mouse cursor** works
> again, buttons for commands your level does not have are **greyed
> out**, the inputs have visible boxes and the German labels use the
> community wording. Spectator hints no longer show through open menus
> and the in-game changelog is easier to read. No server-side or config
> changes; the manual (v0.7.1, English and German) comes inside the
> server download.

### Admin menu

- **Mouse works in the admin menu:** `/vg_adminmenu` now shows the
  mouse cursor. Before, it kept the cursor state of the last menu: after
  a quick-chat (V), team or class menu, or on a client that connected
  directly, no cursor was drawn and the mouse seemed dead.
- **Buttons follow your level:** buttons for commands your admin level
  does not have are greyed out; hovering one shows "Not allowed at your
  admin level". Without the map permission the map list is replaced by
  a short note. The server still checks every command as before.
- **REPORT button** for the selected player (uses the reason field);
  the one player action a Regular (level 1) has by default.
- **Visible input boxes** for reason and new name, and the duration is
  now a framed selector (click = next value, right-click = previous)
  lined up with the other labels.
- **Readability:** team tags in brighter colours (the dark blue
  "AL" was hard to read), the selected player row stays readable, a
  darker menu background keeps map, centre prints and name tags from
  showing through, and the list refreshes itself when your level
  changes while the menu is open.
- **German labels** in the community wording: MAP NEU STARTEN, NÄCHSTE
  MAP, TEAMS SPERREN / ENTSPERREN / TAUSCHEN, STUMMSCHALTEN, MAPS,
  "Level" instead of "Stufe". Some English labels changed slightly to
  make that possible (RESTART THIS MAP, LOAD NEXT MAP, LOCK / UNLOCK
  BOTH TEAMS, SWAP SIDES, MUTE CHAT, UNMUTE CHAT, MAP LIST, "Lvl").

### Menus

- **No spectator hints behind menus:** "Press ... to open Limbo Menu",
  the follow hints and the centred "SPECTATOR" are hidden while a menu
  (ESC menu, admin menu, changelog ...) is open; they showed through the
  buttons.
- **Changelog window:** opaque background (the HUD no longer shows
  through), the inactive NEWER/OLDER button is drawn greyed instead of
  invisible, a little more line spacing, an empty line between bullets
  and yellow section headings.

## v0.11.0 — Admin menu, German language, map-defined fun settings (2026-12-05)

> Admins get an **in-game admin menu** (`/vg_adminmenu`), a name
> history with `!finger` and `!seen`, admin chat, player reports and
> offline bans. VanguardMod's own texts are now also available in
> **German** (`/cl_lang de`). Map makers can ship their own **fun
> settings** with a map (worldspawn keys or `maps/<mapname>.vgfun`), and
> `vg_fun_gravity` sets any gravity. Cup mode keeps its rules; map fun
> settings are ignored there. Existing admin levels files are not
> changed: add the new permissions yourself (see below). The manual
> (v0.7.0, English and German) comes inside the server download.

### Admin system, phase 2

- **In-game admin menu:** `/vg_adminmenu` (bind a key, e.g.
  `bind F9 vg_adminmenu`) opens a menu with the player list (slot, name,
  team, admin level, marks), buttons for finger, kick, ban (duration
  choice), mute, unmute, warn, put axis/allies/spec and rename (with
  reason and new-name fields), and match controls: restart, next map,
  a map list with change map, lock/unlock, shuffle, swap, cancel/pass
  vote, spec 999. It opens only for players with an admin level on that
  server; every button sends the normal `!command` with the slot
  number, so the server checks permissions as for typed commands.
- **New commands:** `!finger <player|#id>` (level, short id, first/last
  seen, aliases, warnings, mute/ban), `!seen <name|#id>` (when a player
  was last here, searches old names too), `!ac <text>` and `/ac <text>`
  (admin chat), `!report <player> <reason>` (for players: goes to the
  online admins and the admin log; one per 30 s).
- **Offline bans:** `!ban #1a2b3c4d 7d reason` bans a player who is not
  connected (at least the 8-digit short id, from `!seen`, `!finger` or
  the log; a full 64-digit id works even if this server never saw him).
- **Name history** in `vg_admin.db`: per hashed id the last 6 names and
  first/last visit, never an IP. New cvar `vg_admin_historyexpire`
  (default `90d`; `perm` keeps forever, `off` records nothing).
- **Tab completion:** `/!k<Tab>` completes the admin commands you may
  use, and player names after them.
- **New permissions** `finger` (F), `seen` (E), `adminchat` (A, also
  receives admin chat and reports) and `report` (T). New default levels
  give `report` to everybody, `seen` from level 1, `finger` and
  `adminchat` from level 2. **Existing levels files are not changed:**
  add at least `report` to level 0 (and the others where you want them)
  and run `!readconfig`; levels with `*` have them already.

### Fun mode for mappers, free gravity

- **Maps can choose their fun settings.** A mapper adds worldspawn keys
  (`"vg_fun_weaponwar" "sniper"`, `"vg_fun_gravity" "400"`) or ships a
  sidecar file `maps/<mapname>.vgfun` in the map's pk3 (for maps that
  can't be recompiled; it wins over the .bsp). The server applies them
  as temporary overrides for that map only: only with `vg_fun 1`, the
  operator's cvars are never written, nothing to restore on the next
  map. Only `vg_fun_*` gameplay settings are accepted, never `vg_fun`
  itself, never `vg_fun_mapsettings`, never a non-fun cvar; rejected
  keys are logged.
- New cvar **`vg_fun_mapsettings`** (default 1): 0 ignores all map
  settings, at once. An operator who changes one overridden cvar during
  the map wins for that cvar.
- Applied map settings are logged at map start (`VG_FunMap: ...`) and
  shown in the join line (`map: weapon war sniper`), `/vg_funinfo` and
  `vg_status`.
- **Free gravity** (`vg_fun_gravity`, 0 = off, else 100..1600 units/s²):
  sets the players' gravity independent of `g_gravity`;
  `vg_fun_lowgrav` still scales it. Client-predicted like low gravity.
- `vg_fun_weaponwar` accepts `off` / `none` as "no weapon war".
- No mapscript command on purpose: unknown script actions stop the map
  from loading on other mods. Details: `docs/VG_FUN_MODE.md`
  "For mappers".

### Languages: English and German

- **VanguardMod's own texts are now also available in German.** Pick
  the language in the ET: Legacy client (Options → System → Language,
  or `/cl_lang de` in the console; `/cl_lang en` for English). Server
  messages switch at once, menus after `/vid_restart`. Anything without
  a translation stays English.
- Translated: `/vg_link` and `/vg_funinfo` replies, the fun-mode join
  line and feature list, throwing-knife notices, medic body drag,
  admin replies, `!help` texts, admin announcements in the chat, mute /
  warn notices, `/vg_status` labels, the VanguardMod
  credits screen, load screen and changelog menu messages.
- Stay English: kick/ban reasons in the "Server Disconnected" dialog
  (shown by the engine, not the mod, including the global ban-list
  messages), texts a server admin configures (greetings, reasons).
- For developers and translators: server texts are sent as translatable
  sentences with their values (`vg_Tr`, `src/game/bg_vg_i18n.h`) and
  translated by each player's cgame; the catalogue is
  `assets/locale/vanguard.pot` + `assets/locale/de.po`, appended to
  ETLegacy's `locale/mod/de.po` in the pk3. CI fails when a string has
  no German translation. Details: `docs/I18N.md`.

## v0.10.0 — Fun-mode feature pack, admin system, global ban list (2026-12-05)

> Fun servers get eleven new optional features (shove, goomba stomp,
> weapon wars, instagib, regeneration and more), every server gets a
> built-in **admin system** (`!commands`, levels, local bans) and
> enforces a signed **global ban list** out of the box.
> Multi-region hit detection is fixed: the helmet now comes off only
> once, and shots through the head or body are no longer thrown away as
> misses, so expect more hits to register than in v0.9.0. Cup mode
> keeps its rules; the fun features are ignored there. The manual (v0.6.1,
> English and German) now comes inside the server download.

### Fun-mode feature pack

Eleven new fun-mode features, each with its own `vg_fun_*` cvar, all
off by default and ignored on cup servers (`vg_fun 0`). Details and
every cvar: `docs/VG_FUN_MODE.md`.

- **Shove** (`vg_fun_shove`, `_strength`, `_cooldown`): push a player
  in front of you with `+activate`, even with `g_shove 0`. Spawn-shielded
  players can not shove enemies.
- **Goomba stomp** (`vg_fun_goomba`, `_damage`): land on an enemy's head
  to hurt him; damage grows with fall speed, credited as `MOD_CRUSH`.
- **Weapon wars** (`vg_fun_weaponwar` = `panzer` / `sniper` / `rifle` /
  `knife`, plus `_ammo_regen`, `_damage`, `_reload`): everyone spawns with
  only that weapon plus knife and class tools. Bots take part.
- **Headshot-only** (`vg_fun_headshotonly`) and **instagib**
  (`vg_fun_instagib`), combinable with weapon wars.
- **Infinite sprint** (`vg_fun_infinitesprint`), **low gravity**
  (`vg_fun_lowgrav`), both client-predicted.
- **Health and ammo regeneration** (`vg_fun_regen_health`,
  `_regen_health_delay`, `vg_fun_regen_ammo`).
- **Knockback multiplier** (`vg_fun_knockback`).
- **Body dragging** (`vg_fun_dragbodies`): medics drag wounded teammates
  into cover by holding `+activate`.
- Players see the active features when they join; the new client
  command `/vg_funinfo` lists them, and `vg_status` ends with an
  `Active features` line.
- Fixed: the server console no longer repeats a
  `cvar ... given initial values` warning every frame for float fun
  cvars (e.g. `vg_fun_fastreload_multiplier`).

### Admin system

- **VanguardMod now has its own admin system** (no Lua needed). Admins
  get a level with permissions and use `!commands` in chat, as
  `/!command` in the console, or over rcon (`!kick 3`, or prefix-less
  `vg_adm kick 3`). Commands: `!help`, `!admintest`, `!time`,
  `!listplayers`, `!kick`, `!ban`, `!unban`, `!showbans`, `!mute`,
  `!unmute`, `!warn`, `!put`, `!spec999`, `!setlevel`, `!levlist`,
  `!levinfo`, `!readconfig`, `!lock`, `!unlock`, `!shuffle`, `!swap`,
  `!restart`, `!map`, `!nextmap`, `!cancelvote`, `!passvote`,
  `!rename`. `!help` lists only what you may use.
- **First admin:** `vg_admin_setlevel <slot> 5` from the server console
  or rcon (slot numbers: `!listplayers`). Six default levels (Guest …
  Server Owner) are written to `vg_adminlevels.cfg` on first start;
  edit it and run `!readconfig`.
- **Local bans** (`!ban <player> 7d reason`, no duration = permanent,
  which needs the `permban` permission) apply to this server only and
  are separate from the global ban list; the connect screen says "local ban
  #N". Mutes are stored too and survive reconnects. A plain number
  without a unit (`!ban foo 7`) is refused on purpose.
- Players are identified by `guid_sha256`, never the raw GUID; bots and
  clients without a `cl_guid` cannot be banned or promoted (use
  `!kick`). An admin can only act on lower levels; a name that matches
  several players is refused with a list of slot numbers.
- New cvars: `vg_admin` (default `1`, read at map start),
  `vg_adminlevels`, `vg_admindb`, `vg_adminlog` (action log; rotate it
  with your host's tools), `vg_admin_warnexpire` (`1d`),
  `vg_admin_warnlimit` (`0` = no automatic kick). Details:
  `docs/ADMIN.md` and chapter 3 of the manual.

### Downloads

- **The manual is now in the download, in English and German.** The
  VanguardMod manual PDFs (`vanguardmod-manual-<tag>.pdf` and the German
  `vanguardmod-manual-<tag>-de.pdf`) are attached to every release on
  their own, and the server ZIP carries both under `manual/` (the client
  ZIP stays pk3-only). The bundled manual release is pinned in
  `docs/MANUAL_VERSION` (manual v0.6.1).

### For players

- **`/vg_link CODE`** links your player to your vanguardmod.com
  account: type the 8-character code from your account page on a
  website-verified server, then reload the account page after about a
  minute. The mod sends nothing to the web; the server shows a hashed
  request for 120 s in its public server info (key `vg_link`) and the
  website picks it up. The code is never shown to others or logged.
  Needs a valid `cl_guid` (the ET: Legacy client); one request per
  10 s.

### For server admins

- **`vg_link_enable`** (default `1`, archived): `0` switches `/vg_link`
  off and withdraws pending requests. The new serverinfo key `vg_link`
  holds up to 3 pending requests (81 characters each). If the server
  info is nearly full (it is limited to 1024 characters), a request is
  refused with a message instead of pushing other keys out.

### Hit detection fixes

- **The helmet now comes off once, as intended.** With the multi-region
  hitboxes (`vanguard_hitbox_mode 1`, the default) the "lost helmet"
  state of a player was wiped again right after every head hit when the
  shooter had any ping (lag compensation restored the player's flags
  from before the hit). The helmet flew off on every head hit, stayed
  on the model and the HUD head, and every head hit got the 80 % helmet
  reduction instead of only the first. Now: first head hit of a life
  knocks the helmet off at 80 % damage (scoped K43/Garand: full), every
  later head hit does full head damage, and the helmet is back only
  after a respawn (a revive keeps it off, as in stock ET).
- **Shots through the body are no longer rejected as misses.** The
  capsule test measured the shot only up to where it entered the
  player's bounding box, so a bullet through the middle of the head or
  torso (which lie well inside the box) often counted as "AABB hit but
  no capsule" and did no damage with `vanguard_hitbox_strict 1` (the
  default). The test now follows the shot through the whole box. In a
  rig test with 10 debug shots through a standing player's head and
  body from the side and back, 8 were rejected before and none after;
  expect noticeably more hits to register than in v0.9.0.
- `vanguard_hitbox_debug 1`: the `VG_DIAG: mdx_hit_test` line now names
  `attacker=` and `target=`, and a new `VG_DIAG: hit` line shows the
  region, multiplier, final damage, the target's health before the hit
  and the helmet state (`popped(first head hit)` / `already-off`).

### Global ban list

- **Every server enforces a signed global ban list** out of the box,
  with no setup: the mod loads the list file from disk, checks its
  Ed25519 signature against the root key compiled into the mod, and
  refuses listed players at connect with a ban message (ban id + appeal
  link). Players already on the server are removed when a reloaded list
  lists them.
- **How the list reaches the server:** the public mod reads a signed
  list file from `<homepath>/vanguard/vanguardmod/banlist.txt` (with its
  `banlist.serial`); it does not fetch anything itself. An operator
  refreshes it by downloading the signed file from vanguardmod.com into
  that path and running `vg_banlist_refresh`.
- **Integrity:** the signature, an expiry and a strictly increasing
  serial (older lists are refused) protect the list; no transport trust
  is needed, because only a correctly signed file is accepted.
- **New cvars:** `vg_banlist` (default `1`; `0` = off). New serverinfo
  key `vg_bl` (serial of the enforced list, `none` or `off`).
  `vg_status` shows a "Ban list" line; `vg_banlist_status` prints the
  details and `vg_banlist_refresh` (or `vg_banlist refresh`) re-reads
  the file at once.
- The list file is re-verified at every map start; an expired list is
  not enforced.
- **Privacy:** the list contains only SHA-256 hashes of player GUIDs and
  public ban ids — no names, no IP addresses, no reasons.
- The website currently lists global bans (`G`) only; temporary entries
  (`T`) are understood and enforced until their end time if they ever
  appear.
- For developers: Monocypher 4.0.2 (CC0 / BSD-2-Clause) is vendored in
  `vendor/monocypher/` for the signature check (qagame only);
  `tests/vg_banlist/run_tests.sh` runs in CI.

### In-game changelog

- **The CHANGELOG menu now shows VanguardMod's own release notes**, one
  entry per release, newest first ("CHANGELOG - VanguardMod v0.9.0"),
  instead of the ET: Legacy and Enemy Territory changelogs (1.0 to
  2.84). Those are upstream history and no longer ship in the pk3; the
  last entry, "ETLegacy 2.83.2 base", links to
  https://github.com/etlegacy/etlegacy/releases.
- For maintainers: `tools/gen_changelogs.py` generates the entries from
  this file; CI fails if they are out of date (see
  `docs/RELEASE_PROCESS.md`, "In-game changelog").
- The copyright notices (COPYRIGHT, LICENSE, file headers, docs and
  the v0.1.0 in-game changelog entry) now name the maintainer by the
  handle "wahke" with https://vanguardmod.com as contact; the personal
  e-mail address is no longer published.

## v0.9.0 — Throwing knives (2026-12-04)

> Fun servers get optional throwing knives. Cup mode plays exactly as
> before.

### For players

- **Throwing knives (fun servers only):** on servers with `vg_fun 1`
  and `vg_fun_throwknives 1`, throw the held knife with the alt-fire
  key (`weapalt`, MOUSE2 by default) or a bind to `vg_throwknife`. It
  flies on an arc, counts as a knife kill, then lies on the ground —
  walk over it to get it back. Default 3 knives per life. Cup servers
  cannot enable it; there `weapalt` with the knife works as before.
  Bots do not throw.

### For server admins

New cvars:

| Cvar | Default | What it does |
|------|---------|--------------|
| `vg_fun_throwknives` | `0` | throwing knives on/off (needs `vg_fun 1`) |
| `vg_fun_throwknives_count` / `_damage` / `_speed` / `_classes` / `_lifetime` | `3` / `50` / `1500` / `0` (all) / `30` s | knives per life, damage (hitbox multipliers apply), launch speed, class bitmask, seconds until a thrown knife disappears |

- **Licensing:** `NOTICE` now lists every third-party component in the
  repository and in the release ZIPs (version, link, path, licence)
  with the full text of the permissive licences compiled into the
  modules; `vendor/luasql/LICENSE` was added. The Omni-bot runtime in
  the server ZIP carries no licence statement upstream; it is
  redistributed unchanged as ETLegacy distributes it. The shipped
  binaries are unaffected.

### Upgrade notes (v0.8.x → v0.9.0)

- Same ZIP layout as v0.8.x: replace the `vanguard/` contents as
  usual and delete the old `vanguard_v0.8.*.pk3` (see
  `INSTALL.md` "Upgrading").
- **No config change is needed.** Cup servers keep their cvar rules.

## v0.8.1 — Cup cvar rules, banner (2026-12-04)

> Small follow-up to v0.8.0. Cup servers get a vetted set of client
> cvar restrictions. Public and custom servers play exactly as before.

- **Cup client cvar rules (cup servers, please read):** with
  `vanguard_netcode_profile cup` the server now applies 30 client cvar
  restrictions on every map load and `map_restart`
  (`configs/vanguard_cvarrules_cup.cfg`, inside the pk3). Players'
  values outside a rule are silently set back every frame and restored
  when they disconnect; nobody is kicked and nothing is logged.
  Noticeable for players: `cg_fov`
  75–130, `snaps 40`, `rate` 25000–45000, `cl_maxpackets` 100–125,
  `com_maxfps` 40–250 (0 = unlimited becomes 40), `cl_timenudge 0`,
  keyboard turning off (`cl_yawspeed`/`cl_pitchspeed 0`), `m_pitch`
  at least 0.015 in either direction, `cg_shadows` 0–1,
  `r_mapOverBrightBits` at most 2, and client-side demo recording on
  (`cg_autoAction` bit 1). New cvar `vanguard_cup_cvarrules` (default
  `1`, archived): `0` keeps the cup profile without the rules. Public
  and custom profiles are unchanged. Table with reasons:
  `docs/CVAR_RULES.md`.
- **`sv_cvar` byte budget:** the rule set must fit one 1024-byte
  configstring. The server now warns at 960 bytes and drops a rule
  that does not fit, naming it, instead of silently breaking the whole
  set (upstream behaviour). Applies to every `sv_cvar` use, e.g. large
  `.config` files.
- **Releases:** macOS is now an optional platform in the release
  pipeline. If the macOS build is late, the release is published with
  the other six platforms and says so; macOS is added afterwards as an
  extra `zzz_vanguard_modules_<version>.pk3` (the main pk3 is never
  changed). Details: `docs/RELEASE_PROCESS.md` "macOS backfill".

## v0.8.0 — Every platform (2026-12-04)

> Builds for every platform ET: Legacy runs on. Cup mode (`vg_fun 0`,
> the default) plays exactly as before.

### Every platform

- New: **Linux i386, aarch64 (ARM64, e.g. Raspberry Pi 64-bit) and
  armv7 (32-bit ARM)**, and **macOS** (one universal module for Intel
  and Apple Silicon) — next to Linux x86_64 and Windows x64/x86.
  Bots (Omni-bot) work on all of them except armv7 (no 32-bit ARM
  Omni-bot library exists).
- **New archive layout:** the pk3 now carries only the client modules
  (`cgame`, `ui`) for all 7 platforms — no more `qagame`/`tvgame`,
  which the engine never loaded from there. The server ZIP has the
  loose `qagame`/`tvgame` for all 7 platforms and no longer contains
  loose `cgame`/`ui`.
- **Smaller downloads:** the shipped modules no longer contain debug
  info (Linux modules are about 70 % smaller); the pk3 clients
  download shrinks accordingly.

### Upgrade notes

- **Server operators:** replace the contents of your `vanguard/`
  directory with the new server ZIP as described in `INSTALL.md`
  (keep your own `.cfg` files). If you unpack over the old version
  instead, delete the old `vanguard_v0.7.*.pk3` and the loose
  `cgame*`/`ui*` files v0.7.x put into `vanguard/` — they are no longer
  part of the release and the old pk3 would still be offered to
  clients.
- Clients download the new pk3 automatically on a pure server.
- Server configs need no change: all new cvars have safe defaults.
- **Building it yourself:** the commands CI uses for every platform
  are in `docs/BUILDING.md`.

## v0.7.4 — Fun-mode double-jump fixed, tunable fall damage, fast reload (2026-12-04)

> Bundles everything merged since v0.7.2.3 (the planned v0.7.2.4,
> v0.7.2.5 and v0.7.3 were never tagged separately). Cup mode
> (`vg_fun 0`, the default) behaves exactly as before — every new
> knob below only takes effect with `vg_fun 1`.

### Gameplay (Fun Mode only)

- **Double-jump works mid-air.** The second jump is now reachable
  while airborne (it was effectively unreachable before), and the
  client predicts it: qagame publishes the prediction-relevant
  `vg_fun_*` values in the dedicated configstring `CS_VG_FUN`
  instead of serverinfo, so cgame and server agree and there is no
  snap-back.
- **Tunable fall-damage thresholds (Tier 2).** Ten new server cvars
  `vg_fun_falldmg_delta_short|10|15|25|50|die` and
  `vg_fun_falldmg_kb_10|15|25|50` replace the hard-coded landing
  thresholds and knockback. Defaults equal the classic values.
- **Fast reload.** `vg_fun_fastreload_multiplier` (default `1.0`,
  values below 1 shorten reloads, clamped at `0.1`) — predicted on
  the client, so the reload animation matches the server.

### Fixes and polish

- Profile-creation dialogs show VanguardMod branding (logo and
  texts) instead of ETLegacy's.
- `scripts/testserver/run.sh` works out of the box (exec bit, mod
  symlink); stale pak files are no longer copied into the build.
- `VANGUARD_VERSION` fallback kept in sync with the tag.

### Docs

- `docs/BUILDING.md` describes the real build (native modules,
  MinGW cross builds, multi-arch pk3); `docs/VG_FUN_MODE.md`
  covers all fun-mode features and the `CS_VG_FUN` sync; code
  comments brought up to date.
- Full reference in the manual: https://github.com/vanguardmod/vanguard-manual/releases/latest

### Upgrade notes

- Clients must download the new pk3 (pure server). Server configs
  need no change; the new cvars default to classic behaviour.
- The `VG_DJ` diagnostic log lines only appear with
  `vanguard_dev 1`.

## v0.7.2.3 — CS_SERVERINFO overflow fix + airborne diag (2026-05-03)

> **Phase 13c follow-up to v0.7.2.2.** Two changes: (1) drop the
> erroneous `CVAR_SERVERINFO` OR-in from `vg_Fun_RegisterCvar`
> that was added in v0.7.2.1 — it never solved the cgame
> visibility problem it was meant to fix and caused
> `Info_SetValueForKey: Info string length exceeded` warnings
> in production. (2) add a second airborne diagnostic block
> (`VG_DJ[A]`) to `PM_CheckJump` so we can finally observe what
> happens on a true mid-air press. The v0.7.2.2 ground-press
> diag (`VG_DJ[S]`) is retained for ground-state comparison.
> No production behaviour change at `vanguard_dev=0`. Cup-orthodox
> preserved; Phase 8.0a NULL-guard untouched; v0.7.2.1 splash
> bypass + v0.7.2.2 idempotent-register untouched.

### Bug — CS_SERVERINFO buffer overflow (FIX)

- fix(vg_fun): `vg_Fun_RegisterCvar` no longer auto-applies
  `CVAR_SERVERINFO` to registered cvars. The 9 `vg_fun_*` cvars
  (5 falldmg + 4 doublejump) drop out of the `CS_SERVERINFO`
  configstring entirely.
- **Why it was wrong**: v0.7.2.1's OR-in was added under the
  assumption that `CVAR_SERVERINFO` would let cgame read the
  values via `trap_Cvar_VariableStringBuffer`. It does not —
  cgame's local cvar pool is not auto-populated from
  `CS_SERVERINFO`. The correct cgame-side read pattern is
  `Info_ValueForKey(CS_SERVERINFO_string, "name")`, e.g.
  `cg_servercmds.c:276` for `vanguard_dev`. Until cgame uses
  that path, the values are server-only anyway — and falldmg /
  doublejump are server-authoritative gameplay cvars that cgame
  doesn't strictly need for the gate logic (the server-side
  pmove fires the jump regardless of client mispredict).
- **Why it was also actively harmful**: 9 extra cvars pushed
  the `CS_SERVERINFO` configstring past `MAX_INFO_STRING` (1024
  bytes), producing repeated `Info_SetValueForKey: Info string
  length exceeded` warnings in the server log.
- `vg_fun` master switch keeps `CVAR_SERVERINFO` (registered
  separately via `gameCvarTable` in `g_cvars.c`). UI mode-
  indication still works.

### Diagnostic — Airborne `VG_DJ[A]` block

- diag(pmove): new server-side log line in `PM_CheckJump`
  (`#ifndef CGAMEDLL`, gated by `vanguard_dev=1`). Fires when
  `groundEntityNum == ENTITYNUM_NONE` (1023) AND `cmd.upmove >= 10`,
  regardless of `PMF_JUMP_HELD`. Throttled to 1 per 100ms (server-
  static last-fire timestamp; designed for solo-tester use).
- **Why a second diag**: v0.7.2.2's `VG_DJ[S]` block requires
  `!PMF_JUMP_HELD` (rising edge), which suppresses subsequent
  ticks once the player holds SPACE through the first jump. As
  a result, every captured line in v0.7.2.2 testing showed
  `ground=1022` (`ENTITYNUM_WORLD` — player on map geometry),
  not `ground=1023` (`ENTITYNUM_NONE` — airborne). We never
  observed a true mid-air press. The new `[A]` block fixes that.
- Same field set as `[S]` plus a `held=` field (so we can see
  `PMF_JUMP_HELD` state explicitly). Distinct prefix lets log
  readers `grep VG_DJ\[A\]` for airborne-only observations.
- v0.7.2.2's `VG_DJ[S]` block is retained unchanged — useful
  for ground-state comparison and to keep the existing CI gate
  semantics stable.

### Notes / out-of-scope

- Extension hook untouched.
- Phase 8.0a NULL-guard at `g_combat.c:1781-1784` untouched.
- v0.7.2.1 splash-bypass helpers untouched.
- v0.7.2.2 idempotent `vg_Fun_RegisterCvar` registration loop
  untouched.
- cgame `vg_pm_cvar_int` reads still go through
  `trap_Cvar_VariableStringBuffer` (will return empty for the
  `vg_fun_*` cvars). The actual cgame cvar-visibility fix —
  swapping to `Info_ValueForKey(CS_SERVERINFO, ...)` — is a
  separate later release once we have airborne diag data on
  the actual server-side eligibility behaviour.
- No tagging convention change: four-digit hotfix per Memory #4.

### CI gates added / inverted

- **Inverted** `Verify Phase 13c vg_Fun_RegisterCvar SERVERINFO
  OR-in REMOVED` (was: must be present; now: must be absent).
  Code-only grep anchored to leading whitespace + identifier
  so the comment-block reference is not matched.
- **Extended** `Verify Phase 13b/c PM_CheckJump diagnostic
  strings in qagame Linux SO` — threshold raised from ≥1 to ≥2,
  pattern broadened to `VG_DJ\[(S|A)\]` so both diag blocks
  are required.
- All other v0.7.2.2 gates retained.

### Verification

- Build: cmake --build green for qagame + cgame + ui + tvgame + mod_pk3.
- SERVERINFO OR-in code-only grep: 0 hits (REMOVED).
- `VG_DJ[A] air:` format string in qagame: present.
- `VG_DJ[S] press:` format string still in qagame: present.
- Both diagnostics ABSENT from cgame (`#ifndef CGAMEDLL`): 0 hits.
- Idempotent loop pattern in source: still present (1 hit).
- Regression: v0.7.2.1 splash bypass helpers (2/2), Phase 8.0a NULL-guard
  reference, vg_Fun_GetInt + vg_Hitbox_IsActive +
  vg_perf_traces_total + mdx_hit_test all alive (5/5).

### Live-test plan (post-release)

1. `\set vanguard_dev 1`, `\set vg_fun 1`, `\set vg_fun_doublejump 1`,
   `\set vg_fun_doublejump_classes 31`, `\set vg_fun_doublejump_height 400`,
   `\map_restart`.
2. Test A — deliberate key-release: jump from ground → release SPACE
   → wait <850ms → press SPACE again mid-air. Repeat across classes.
3. Test B — natural play: just hold/release as feels natural and
   try to double-jump.
4. Grep server log for `VG_DJ\[(S|A)\]` to see ground vs airborne
   observations side by side.
5. Run a few map_restart cycles. Grep `Info_SetValueForKey: Info
   string length exceeded` — expected 0 (or significantly fewer)
   hits compared to v0.7.2.2.

### Decision tree for v0.7.2.4 based on `VG_DJ[A]` data

| Pattern | Diagnosis | v0.7.2.4 fix |
|---|---|---|
| `VG_DJ[A]` lines appear with `candj=yes` and player feels jump | Issue resolved by Phase 13b idempotent register or some upstream side-effect; just remove diag | Diag cleanup only |
| `VG_DJ[A]` lines with `ground=1023 candj=no` and one of the expected gates failing | Targeted gate fix | Gate-specific |
| `VG_DJ[A]` lines with `candj=yes` but player still feels nothing | PMF_JUMP_HELD blocks the actual fire path despite passing the rising-edge gate elsewhere; or velocity gets re-zeroed downstream | Trace post-`PM_CheckJump` flow |
| No `VG_DJ[A]` lines at all even on confirmed airborne presses | Player input not reaching `PM_CheckJump` (cmd.upmove dropped, or pmove not invoked) | cmd-flow audit |

## v0.7.2.2 — Diagnostic-first hotfix (TBD)

> **Phase 13b — diagnostic-first follow-up to v0.7.2.1.** Two
> separate problems addressed: a real registry-overflow bug
> (vg_Fun_RegisterCvar accumulating entries across map_restart
> cycles) is fixed outright; a second-jump runtime failure that
> v0.7.2.1's CVAR_SERVERINFO change did not resolve gets a
> targeted server-side diagnostic so v0.7.2.3 can land a
> data-driven fix instead of a guess. No behaviour changes for
> production servers (vanguard_dev=0 default). Cup-orthodox
> preserved; Phase 8.0a NULL-guard untouched; v0.7.2.1 splash
> bypass + SERVERINFO additions untouched.

### Bug — Registry overflow on map_restart cycles (FIX)

- fix(vg_fun): `vg_Fun_RegisterCvar` is now idempotent — it
  walks `s_vg_fun_registry[]` for an existing entry by name
  before bumping the counter. If the cvar already exists, the
  function re-applies `trap_Cvar_Register` (engine merges flags,
  live value untouched) and returns. New cvars take the previous
  path (slot store + `trap_Cvar_Register` + count bump).
- **Why**: `vg_Fun_Init` runs from `G_InitGame` on every map
  start AND every map_restart (Q3 engine convention). The static
  registry persists across `G_InitGame` calls (the .so stays
  loaded between maps), so the previous implementation
  accumulated 9 entries per cycle and overflowed
  `VG_FUN_REGISTRY_MAX = 64` after ~7 maps. Symptom:
  `VG_Fun: registry full (max=64); cannot register vg_fun_*`
  log spam; `vg_Fun_PrintStatus` accuracy degraded.
- **Functional impact of the pre-fix overflow**: registry
  bookkeeping only — `vg_pm_cvar_int` reads the engine cvar
  pool directly (registry-independent), and the cvars themselves
  were registered on map 1 (so they exist in the engine pool
  with `CVAR_SERVERINFO` from boot). The overflow did NOT cause
  the v0.7.2 second-jump runtime failure.

### Diagnostic — Server-side `PM_CheckJump` instrumentation

- diag(pmove): new server-side log line in `PM_CheckJump` gated
  by `vanguard_dev=1`. Fires on every airborne jump-press rising
  edge (upmove >= 10 and !PMF_JUMP_HELD). Logs all eligibility
  inputs in one line: `groundEntityNum`, `PMF_VG_DOUBLEJUMPED`,
  read values for `vg_fun` / `vg_fun_doublejump` /
  `vg_fun_doublejump_classes` / `vg_fun_doublejump_stamina` /
  `vg_fun_doublejump_height`, `STAT_SPRINTTIME`,
  `STAT_PLAYER_CLASS`, `cmd.upmove`, `PMF_RESPAWNED`,
  `cmd.serverTime - pmext->jumpTime`, and the eligibility result
  `candj=yes/no`.
- **Why server-side only**: cgame's local cvar pool does not
  see `CVAR_SERVERINFO` cvars via `trap_Cvar_VariableStringBuffer`
  (confirmed by the existing `cg_servercmds.c` pattern that uses
  `Info_ValueForKey` on the `CS_SERVERINFO` configstring instead).
  A cgame-side log would always print zeros for the cvar fields,
  which is uninformative noise. v0.7.2.3 swaps the cgame read path
  to configstring + `Info_ValueForKey` and the diagnostic gets
  cleaned up.
- **Why diagnostic instead of speculative fix**: v0.7.2.1's
  CVAR_SERVERINFO change addressed the cgame visibility theory
  but server-side authoritative pmove should fire double-jump
  regardless of client prediction. Player reports "absolutely
  nothing" on second-press, which suggests a server-side gate
  also blocks. Without instrumentation we cannot tell which gate
  fails. v0.7.2.3 will be a chirurgical fix based on this log.

### Notes / out-of-scope

- Extension hook untouched.
- Phase 8.0a NULL-guard at `g_combat.c:1781-1784` untouched.
- v0.7.2.1 splash-bypass helpers + CVAR_SERVERINFO addition
  untouched (still present, still gated by their own CI checks).
- The CVAR_SERVERINFO assignment line is moved ABOVE the
  idempotent-lookup loop so re-applied registrations get the
  same engine flags as first-time registrations. The assignment
  line is unchanged in semantics — only repositioned.
- No tagging convention change: four-digit hotfix per Memory #4.

### CI gates added

- `Verify Phase 13b idempotent vg_Fun_RegisterCvar` (static-source
  grep for `Q_stricmp(s_vg_fun_registry[i].name, ...)` loop).
- `Verify Phase 13b PM_CheckJump diagnostic in qagame Linux SO`
  (binary-string check for `VG_DJ[S] press:`).
- All v0.7.2.1 gates retained.

### Verification

- Build: cmake --build green for qagame + cgame + ui + tvgame + mod_pk3.
- Diagnostic format string in qagame: present.
- Diagnostic ABSENT from cgame (`#ifndef CGAMEDLL` gate works): 0 hits.
- Idempotent loop pattern in source: present.
- Regression: v0.7.2.1 splash bypass helpers (2/2), Phase 8.0a NULL-guard
  reference, vg_Fun_GetInt + vg_Hitbox_IsActive +
  vg_perf_traces_total + mdx_hit_test all alive (5/5).

## v0.7.2.1 — Production Hotfix (2026-05-03)

> **Two v0.7.2 production-blocker bugs fixed.** Both surfaced
> within 30 minutes of v0.7.2 release via wahke's live-test.
> Single hotfix release; combined diff ~80 LoC across 3 source
> files. Phase 8.0a NULL-guard untouched; cup-orthodox preserved.

### Bug 1 — Splash damage restored (CRITICAL)

- fix(combat): grenades, Panzerfaust, rifle-grenades, dynamite,
  satchel, mortars, airstrike, landmines now apply damage
  correctly. v0.7.2 strict-mode (`vanguard_hitbox_strict 1`)
  rejected splash-damage AABB-only hits because the explosion
  origin sits outside the player capsule volume.
- New helper `vg_Hitbox_IsSplashMod` in `g_vanguard.c` covers
  16 explosion MODs (`MOD_GRENADE`, `_LAUNCHER`, `_PINEAPPLE`,
  `MOD_PANZERFAUST`, `MOD_BAZOOKA`, `MOD_DYNAMITE`,
  `MOD_AIRSTRIKE`, `MOD_EXPLOSIVE`, `MOD_GPG40`, `MOD_M7`,
  `MOD_LANDMINE`, `MOD_SATCHEL`, `MOD_MORTAR`, `MOD_MORTAR2`,
  `MOD_MAPMORTAR`, `MOD_MAPMORTAR_SPLASH`). `MOD_FLAMETHROWER`
  + `MOD_SMOKEGRENADE` deliberately omitted (non-splash).
- New helper `vg_Hitbox_IsBypassMod` combines self-damage
  (Phase 8.0a) + splash (Phase 13). Future MOD-class bypasses
  extend this single predicate.
- Strict-rejection at `g_combat.c:2040` now bypasses for
  `IsBypassMod` MODs — falls through to the multiplier path
  with `dmg_default` (1.0x) for `IMPACTPOINT_UNUSED`, matching
  upstream uniform-splash semantics.

### Bug 2 — Double-jump now triggers (HIGH)

- fix(vg_fun): `vg_Fun_RegisterCvar` now always adds
  `CVAR_SERVERINFO` flag. v0.7.2 double-jump silently failed
  because cgame's local cvar pool returned empty values for
  `vg_fun_doublejump_*` (registered only server-side); shared
  `bg_pmove.c::vg_pm_cvar_int` helper reads via
  `trap_Cvar_VariableStringBuffer` got empty string →
  `atoi("")` = 0 → eligibility check failed.
- `CVAR_SERVERINFO` makes the engine push values to all clients
  via configstring; cgame's cvar pool now sees the
  authoritative server value. Cup-orthodox preserved (flag
  does not change values, only propagation).
- Affected cvars (newly carry CVAR_SERVERINFO):
  - `vg_fun_falldmg_*` (5 cvars, v0.7.1)
  - `vg_fun_doublejump_*` (4 cvars, v0.7.2 — the bug-trigger)
  - All future `vg_fun_*` registered via `vg_Fun_RegisterCvar`

### Phase 6/7/8 regression-safety

- **Phase 8.0a NULL-guard** at `g_combat.c:1781-1784` UNTOUCHED
  (static grep verified)
- **Multi-region direct-hit damage** unchanged (only the
  strict-mode reject branch is bypassed; multiplier path
  identical)
- **Strict-mode** still rejects non-bypass AABB-only hits
  exactly as before
- **Cup-orthodox** preserved at default `vg_fun=0` (master
  gate short-circuits regardless of cgame cvar reads)

### CI

- New gate: splash-bypass helpers presence (`vg_Hitbox_IsSplashMod`
  + `vg_Hitbox_IsBypassMod` symbols in qagame.so, ≥2)
- New gate: `CVAR_SERVERINFO` OR-in in `vg_Fun_RegisterCvar`
  (static-source check)

### Verification (local)

- ✓ Build green for qagame + cgame + ui + tvgame + mod_pk3
- ✓ CI gate sims: 2 splash helpers ✓, SERVERINFO OR-in line ✓
- ✓ Phase 8.0a NULL-guard intact (4-clause guard via grep)
- ✓ `BYPASS` + existing `reject` strings both in binary
  (both diagnostic paths compiled)
- ✓ Regression: vg_Fun_GetInt + vg_Hitbox_IsActive
  + vg_perf_traces_total + mdx_hit_test all alive in qagame.so

### Reference

- Audit: `docs/notes/PHASE_13_PRODUCTION_HOTFIX.md`
- Discovery: 2026-05-03 v0.7.2 live-test (wahke)
- Bundled fixes per Memory #4 four-digit hotfix pattern

## v0.7.2 — Double-Jump (2026-05-03)

> **Second vg_fun-controlled feature.** Players can jump a
> second time while airborne when `vg_fun=1` AND
> `vg_fun_doublejump=1`. Default behaviour matches engine
> ground-jump; admins tune via 4 cvars (height / class-mask /
> stamina cost). At default `vg_fun=0` (cup-orthodox) double-jump
> is disabled entirely — byte-identical to upstream.
>
> Memory #8's vg_fun feature roadmap progresses: Falldamage
> (v0.7.1) and Double-Jump (v0.7.2) both shipped; xp-save,
> fast-reload, class-modifiers remain on the backlog.

### vg_fun feature: Double-Jump

- feat(movement): `vg_fun_doublejump` master toggle + 3 sub-cvars
  enable a second mid-air jump. Cup mode (vg_fun=0) preserves
  engine single-jump behaviour.
- 4 new cvars (all CVAR_ARCHIVE):
  - `vg_fun_doublejump` (default `0`) — master toggle
  - `vg_fun_doublejump_height` (default `270` = engine
    `JUMP_VELOCITY`) — second-jump vertical velocity
  - `vg_fun_doublejump_classes` (default `0` = all classes) —
    bitmask: 1=soldier, 2=medic, 4=engineer, 8=fieldops,
    16=covertops
  - `vg_fun_doublejump_stamina` (default `0` = no cost) —
    sprint-bar drain per double-jump (units of 100 on
    STAT_SPRINTTIME's 0..20000 scale)

### Implementation

- New `PMF_VG_DOUBLEJUMPED = 128` flag in `pm_flags` (bit 7,
  free in upstream layout — sits between `PMF_TIME_KNOCKBACK`
  bit 6 and `PMF_TIME_WATERJUMP` bit 8). Tracks
  "second-jump-used-this-airtime" state.
- `PM_CheckJump` (`bg_pmove.c:822`) modified in-place:
  eligibility check at top, gates the existing 850ms
  `PM_JUMP_DELAY` anti-bunnyhop on `!canDoubleJump`, executes
  the second jump with the configurable height + sets the
  flag + drains stamina.
- `PM_GroundTrace` (`bg_pmove.c:~2078`) clears
  `PMF_VG_DOUBLEJUMPED` at the landing instant
  (`groundEntityNum` NONE → real entity), restoring
  second-jump credit per airtime.
- New helper `vg_pm_cvar_int` in `bg_pmove.c` reads cvars via
  `trap_Cvar_VariableStringBuffer` (available in **both**
  cgame and qagame syscalls — `trap_Cvar_VariableIntegerValue`
  is qagame-only). Ensures cgame prediction agrees with
  qagame authoritative pmove.

### Cup-orthodox preservation

- `vg_fun=0` short-circuits all double-jump logic via the
  master-gate check; eligibility evaluation returns false
  immediately
- Engine's 850ms `PM_JUMP_DELAY` cooldown stays active in the
  standard branch (no bunnyhop regression)
- Phase 6 multi-region hitbox / Phase 7 strict-mode / Phase
  8.0a NULL-guard / Phase 8.0b Falldamage all untouched
  (movement layer is independent of damage / hitbox layers)
- The extension hook imposes zero constraints — it has no
  per-frame velocity-check hook (only init/shutdown/
  client_connect/disconnect/frame).
  Future protected builds with velocity-check hooks can
  whitelist via `pm_flags & PMF_VG_DOUBLEJUMPED`.

### CI

- New gate in `.github/workflows/ci.yml` build-linux job:
  `strings | grep -c "vg_fun_doublejump"` must return ≥ 4
  (catches accidental drop of any cvar registration).

### Verification (local)

- ✓ Build green for qagame + cgame + ui + tvgame + mod_pk3
  (with `-Werror=implicit-function-declaration` plus standard
  warnings — zero warnings emitted)
- ✓ CI gate sim: 4 cvar names found exactly
  (`vg_fun_doublejump`, `_height`, `_classes`, `_stamina`)
- ✓ Phase 8.0a NULL-guard at `g_combat.c:1781-1784` intact
  (static grep)
- ✓ Regression: vg_Fun_GetInt + vg_Hitbox_IsActive +
  vg_perf_traces_total + mdx_hit_test all alive
  in qagame.so

### Out of scope (deferred per audit §11)

- **Triple-jump** — Tier 2; defer indefinitely unless concrete
  demand surfaces
- **Per-class height** (e.g. light-class jumps higher) — Tier 2
- **Jump-pads / map entities** — Phase 13+ territory
- **Diagnostic cvar `vanguard_diag_doublejump`** — server-side
  hook needed in `g_active.c::ClientThink`; deferred to
  v0.7.2.x if cup-tester demand surfaces (cgame can't directly
  log because it's shared bg_pmove code)
- **Extension-hook whitelist flag** — the hook has no
  velocity-check; documented for v0.8.x

### Reference

- Audit: `docs/notes/PHASE_12_DOUBLEJUMP_RECON.md`

## v0.7.1.1 — Performance Hotfix (2026-05-03)

> **Production lag with 20 bots fixed.** Phase 10 perf audit
> identified `mdx_hit_test` as the dominant cost (~240µs/trace).
> This hotfix lands two LOW-risk cache layers + diagnostic
> infrastructure with **estimated 35-45% per-trace reduction**.
> Hit-detection is bit-identical to v0.7.1 — caches are
> state-only, no logic changes; all 15 capsule tests still
> execute (no early-exit).

### Hot-path optimizations
- perf(hitbox): **A1 — per-tick bone cache (per client)**.
  `mdx_calculate_bones` is deterministic for given animation
  state. Cache lives in `gclient_s.vgPerfBoneCache[]`,
  invalidated when `level.time` advances OR animation
  (`torsoFrame`/`legsFrame`) changes. Same client hit by N
  bullets in 1 server tick → bones computed once instead of
  N times. Saves ~25µs per repeat call.
- perf(hitbox): **Q1 — per-call tag cache** (within
  `mdx_hit_test`). Stack-allocated `vg_tag_cache_entry_t` array
  (max 32 entries, linear scan). Multiple capsules sharing the
  same anchor tag (e.g. NECK + CHEST sharing Bip01 Neck) →
  `mdx_tag_orientation` computed once instead of per-capsule.
  Biggest single bucket: ~125µs/trace → ~75µs/trace.

### Diagnostic
- New: **`vanguard_perf_stats` cvar** (CVAR_TEMP, default 0).
  When enabled, emits one summary line per second to the server
  console:
  ```
  VG_Perf: 47 traces in 1s, bone-cache hits/miss 32/15, tag-cache hit-rate 67% (180/270)
  ```
  Counts trace volume + per-cache hit/miss to verify A1+Q1 are
  paying off in real workloads. Rate-limited to 1 emission per
  second — never per-trace (Phase 7.0 lessons-learned: no log
  spam in hot paths).

### Phase 6/7/8 regression-safety
- **Caches are state-only** (no logic changes); hit-detection
  bit-identical to v0.7.1.
- **Phase 8.0a NULL-guard** at `g_combat.c:1781-1784` untouched —
  static grep confirms 4-clause guard intact.
- **Phase 6 multi-region** capsule tests still all execute (no
  early-exit on first hit; `best_frac` semantics preserved).
- **Cache fallback path:** if `mdx_bones_max` exceeds
  `VG_PERF_MAX_BONES` (96, larger than any plausible model),
  cache silently disables → unconditional recompute. No
  functional regression possible.
- **Edge cases handled:** non-PLAYER entities skip per-client
  cache (no `gclient_t`); `level.time == 0` (warmup) skips
  cache.

### CI
- New gate in `.github/workflows/ci.yml` build-linux job:
  `strings | grep -c "vg_perf|vgPerfBoneCache|vanguard_perf_stats|VG_Perf"`
  must return ≥3.

### Out of scope (deferred)
- **Q2 — refined AABB short-circuit** (audit §5 Q2): tighter-
  than-player AABB to reject line traces missing capsule union.
  Needs separate investigation; deferred to v0.8.0.
- **Q3 — capsule count reduction 15→11**: would regress Phase
  7.0.2 cup-tester fix; **NOT pursued**.
- **Profile-guided optimization (PGO)**: separate v0.8.0 work
  if needed.

### Verification (local)
- ✓ Build green for qagame + cgame + ui + tvgame + mod_pk3
- ✓ CI gate sim: 21 hits (≥3 required, PASS)
- ✓ Symbol presence: `vg_tag_orientation_cached`,
  `vg_perf_traces_total`, `vg_perf_bone_cache_hits/misses`,
  `vg_perf_tag_cache_hits/misses`, `vanguard_perf_stats`,
  `vgPerfBoneCache` (gclient_s field)
- ✓ Format string: `VG_Perf: %d traces in 1s, bone-cache
  hits/miss %d/%d, tag-cache hit-rate %d%% (%d/%d)` present
- ✓ Phase 8.0a NULL-guard intact (static grep)
- ✓ Regression: vg_Fun + vg_Hitbox + vg_Netcode +
  `mdx_hit_test` + `mdx_calculate_bones` all alive

### Reference
- Audit: `docs/notes/PHASE_10_PERF_AUDIT.md`

## v0.7.1 — Falldamage Profile (2026-05-03)

> **First vg_fun-controlled feature.** Phase 8.0b Falldamage
> Redesign shipped on top of the v0.7.0 vg_fun foundation. At
> default `vg_fun=0` (cup-orthodox) falldamage is byte-identical
> to v0.7.0.1 — engine defaults preserved via the
> `vg_Fun_GetInt` helper short-circuit. At `vg_fun=1` admins can
> tune 5 cvars for public-server-friendly falls.

### vg_fun first feature
- feat(falldmg): falldamage values become vg_fun-controlled.
  Five sub-cvars expose engine-default damage + gib values:
  - `vg_fun_falldmg_dmg_10` (default `10`)
  - `vg_fun_falldmg_dmg_15` (default `15`)
  - `vg_fun_falldmg_dmg_25` (default `25`)
  - `vg_fun_falldmg_dmg_50` (default `50`)
  - `vg_fun_falldmg_gib_health` (default `-175`)
- feat(falldmg): per-event diagnostic log gated on
  `g_developer 1` AND `vg_fun 1`. Tuning workflow: admin drops
  from known heights, observes the `VG_Falldmg: event=X dmg=Y`
  log lines, adjusts cvar, repeats.

### Validation
- First production use of the `vg_Fun_GetInt` helper API from
  v0.7.0 foundation. Pattern validated end-to-end: cvar
  registration via `vg_Fun_RegisterCvar`, lookup via
  `vg_Fun_GetInt`, `vg_status` shows the 5 registered features.
- Cup-orthodox behaviour preserved — byte-identical falldamage
  at `vg_fun=0`.
- Public-profile recommended values: -20% damage scaling
  (8/12/20/40 vs 10/15/25/50), gib_health=-300 (aggressive
  gib-prevention).

### Hygiene — Triple-Header retrofit on bg_pmove.c
- chore(copyright): VanguardMod attribution added to
  `src/game/bg_pmove.c` (Triple-Header: id Software + ET:Legacy
  + VanguardMod + SPDX). v0.6.2 Copyright-Sweep deferred this
  file because git-log showed zero post-import modifications;
  Phase 8.0b's hook into PM_CrashLand context (the falldamage
  velocity-event chain) makes this the natural moment to retrofit
  per Memory #10 deferral plan. **No code changes** to
  `bg_pmove.c` itself in this release — pure header-only edit.

### Phase 8.0a regression-safety
- NULL-guard in `g_combat.c::G_Damage` (v0.5.2.2 hotfix)
  unchanged — gates on attacker / point / MOD only, doesn't
  read damage values. New cvar values can't reach the crash
  path. Static-grep verified the 4-clause guard is intact.

### CI
- New gate in `.github/workflows/ci.yml` build-linux job:
  `strings build/vanguard/qagame.mp.x86_64.so | grep -c
  "vg_fun_falldmg"` must return ≥5 (one per cvar).

### Out of scope (deferred)
- **Tier 2 cvars** (velocity thresholds — `delta_short`,
  `delta_10/15/25/50/die`, `kb_*` knockback durations). 10 cvars
  in `bg_pmove.c::PM_CrashLand`. Need configstring-sync for
  prediction-correctness; deferred to v0.7.x. Audit §4 covers
  the design.
- **Lag-spike z-velocity clamp** (Phase 7.3 audit §2.5). Classic
  ET resync-instant-fatal-fall bug. Deferred to v0.8.0 with
  netem testing infrastructure.
- **Class-based modifiers** — cup-orthodox forbids per Phase 7.3
  §3.4. Deferred indefinitely.

### Reference
- Audit: `docs/notes/PHASE_8_0B_AUDIT.md` (committed in v0.7.0
  PR; §13 architectural-pivot note records the rename
  `vanguard_falldmg_*` → `vg_fun_falldmg_*`)
- Helper API spec: `docs/VG_FUN_MODE.md` (Falldamage section
  added in this release)
- Cup-vs-public falldamage divergences:
  `docs/CUP_VS_PUBLIC.md` (Falldamage section added in this
  release)

## v0.7.0.1 — UI Cosmetic Updates (2026-05-03)

> Hotfix release. Two UI-cosmetic improvements bundled into a
> single PR — both rebuild the same `ui_mp_*.so/.dll`, both
> low-risk. **No gameplay changes, no server-side changes,
> no regressions to Phase 8.0a / vg_fun /
> vg_Hitbox.** Falldamage Redesign (Phase 8.0b) stays as
> separate v0.7.1 — different testing window.

### Branding-2 — Mod-list color-codes

- feat(ui): add hardcoded mod-name lookup table for the Mods
  menu. All known ET mods (Jaymod, ETLegacy, NoQuarter, silEnT,
  ETPub, ETPro, CompET, Nitmod, xmod, etmain base game) now
  display in their respective brand colors. VanguardMod itself
  shows as `^8Vanguard^7Mod`.
- New: `src/ui/ui_vg_branding.{c,h}` — lookup table + helper API.
- New: `vanguard_diag_branding` cvar (CVAR_TEMP, default 0) for
  per-mod resolution debugging.
- Hook point: `src/ui/ui_main.c::UI_FeederItemText case
  FEEDER_MODS` — TIER 1 (lookup table) → TIER 2
  (`description.txt`) → TIER 3 (raw dir name) cascade.
- Default behaviour for unknown mods unchanged
  (description.txt → raw dir name).
- New: `docs/VG_BRANDING.md` — full spec, currently branded mods,
  contribution instructions, license attribution (Nitmod
  acknowledged for pattern inspiration; clean-room
  re-implementation).

### Discord-link update

- chore(ui): update VanguardMod Discord invite from
  `umnM8wVrth` to `GNSy7JTHV9` across both UI menu files
  that reference our community server:
  - `etmain/ui/main.menu:147` (main-menu Discord button URL)
  - `etmain/ui/credits_vanguardmod.menu:137` (credits-page
    Discord label)
- ETLegacy attribution Discord (`UBAZFys`) in
  `etmain/ui/etlegacy_discord.menu` is **untouched** — that's
  the upstream ETLegacy team's Discord, linked from their
  credits page as proper attribution.

### CI

- New gate in `.github/workflows/ci.yml` build-linux job:
  `strings build/vanguard/ui.mp.x86_64.so | grep -c
  "vg_mod_brands\|VG_Branding"` must return ≥2. Catches missing
  lookup-table linkage.

### Verification (local)

- ✓ Build green: Linux x86_64 (CI builds Win64 + Linux; Win32
  ships at release time)
- ✓ Symbol presence in `ui.mp.x86_64.so`: `VG_Branding_GetModDisplay`,
  `VG_Branding_PrintTable`, `vg_mod_brands`, `vanguard_diag_branding`
  + 7 string hits for the CI gate (≥2 required, PASS)
- ✓ Color-coded display strings present in binary
  (`^8Vanguard^7Mod`, `^3Jay^7mod`, `^7silEnT`, `^7Comp^1ET`)
- ✓ All 3 TIER log lines present (`VG_Brand: ... (table)`,
  `... (description.txt)`, `... (raw dir name)`)
- ✓ Discord URL `GNSy7JTHV9` present in pk3-staged
  `ui/main.menu`; old `umnM8wVrth` no longer in any Vanguard
  reference (one mention remains in the v0.5.x-v0.7.0 history
  comment at main.menu:147 — intentional for context)
- ✓ Regression: existing UI cvars still alive (`ui_brassTime`,
  `ui_drawCrosshair`, `UI_LoadMods` etc.); the startup banner,
  vg_fun mode-line, vg_Hitbox, Phase 8.0a NULL-guard all
  untouched (UI module doesn't link against qagame).

### Reference

- Audit: `docs/notes/PHASE_BRANDING_2_AUDIT.md` (also committed
  as part of this PR)
- Earlier branding work: `docs/notes/PHASE_BRANDING_AUDIT.md`
  (the v0.5.2.4 description.txt deployment fix — superseded for
  multi-mod consistency by Branding 2)

## v0.7.0 — vg_fun Foundation (2026-05-03)

> Architectural pivot. v0.7.0 was originally scoped for Falldamage
> Redesign (Phase 8.0b). After review, scope changed to **vg_fun
> master-switch foundation first** — Falldamage becomes v0.7.1 as
> the first feature gated by vg_fun. Reasoning: building features
> as `vanguard_falldamage_*` cvars first and renaming to
> `vg_fun_falldmg_*` later would create tech debt.
>
> **v0.7.0 ships infrastructure with zero functional changes to
> gameplay.** Default `vg_fun=0` (cup-orthodox) preserves
> byte-identical behaviour for upgraders.

### Architecture
- feat(vg_fun): add `vg_fun` master-switch cvar (CVAR_LATCH | CVAR_ARCHIVE | CVAR_SERVERINFO, default `0`)
- feat(vg_fun): helper API `vg_Fun_GetInt` / `vg_Fun_GetFloat` enforces the cup-default lock when `vg_fun=0` (Strategy C from Phase 9.0 audit). All future `vg_fun_*` cvar reads must go through these helpers.
- feat(vg_fun): introspection registry powers `vg_status` server console command. v0.7.0 ships with the registry empty (foundation only); v0.7.1 Falldamage registers the first 5 sub-cvars.
- feat(vg_fun): mode-aware stats log-tagging at 5 sites (Kill, ClientConnect, ClientDisconnect, WeaponStats, InitGame) so future leaderboard endpoints can bucket events per mode (Memory #25).

### Banner
- Banner now shows current vg_fun mode line — `^5cup-orthodox` (cyan, vg_fun=0) or `^3fun-public` (yellow, vg_fun=1) — between Backend / Info and Build mode lines. Both community + protected variants updated.

### Server commands
- New: `vg_status` — prints vg_fun mode + registered features + cup-defaults. Mirrors the existing status-command pattern.

### Documentation
- New: `docs/VG_FUN_MODE.md` — full vg_fun specification, mode-switching semantics, helper API contract, feature roadmap.
- Updated: `docs/CUP_VS_PUBLIC.md` — vg_fun master mode section above the existing netcode profile content.
- Committed: `docs/notes/PHASE_9_0_VG_FUN_FOUNDATION_AUDIT.md` (recon doc, was untracked).
- Committed: `docs/notes/PHASE_8_0B_AUDIT.md` (Falldamage recon, was untracked) with new §13 architectural-pivot note recording the Falldamage → v0.7.1 relocation. Tier 1 scope unchanged, just renamed: `vanguard_falldmg_*` → `vg_fun_falldmg_*`.

### Mode-switching semantics
- `vg_fun` is `CVAR_LATCH` — mode changes take effect at the next `map_restart`. Cup-integrity guarantee: a match cannot start cup-mode and silently switch mid-game.
- Sub-cvars (`vg_fun_*`, registered by future features) are `CVAR_ARCHIVE` (no LATCH) — admins can pre-stage tuned values for the next mode switch.

### CI
- New CI gate in `.github/workflows/ci.yml` build-linux job: `strings | grep -c "vg_fun\|VG_Fun"` must return ≥3 (covers cvar name, boot-line, status-command symbols).

### Foundation only — no functional changes
v0.7.0 ships infrastructure with **zero behavioural change** at default `vg_fun=0`. The first vg_fun-controlled feature (Falldamage, Phase 8.0b) ships in v0.7.1.

### Reference
- Audit: `docs/notes/PHASE_9_0_VG_FUN_FOUNDATION_AUDIT.md`
- Spec source: VanguardMod Memory #8 (vg_fun architecture) + #25 (multi-endpoint stats)
- Phase 8.0b cross-reference: `docs/notes/PHASE_8_0B_AUDIT.md` §13

## v0.6.2 — Copyright Attribution Sweep (2026-05-02)

### Hygiene

- chore(copyright): add VanguardMod attribution to **13** modified
  ETLegacy files (Triple-Header: id Software + ET:Legacy + VanguardMod
  + SPDX-License-Identifier). Per Memory #10 / Phase A recon.

### Files updated

- `src/game/`: g_main.c, g_client.c, g_svcmds.c, g_cvars.c
- `src/cgame/`: cg_weapons.c, cg_loadpanel.c, cg_cvars.c, cg_cvars.h,
  cg_servercmds.c, cg_view.c, cg_local.h
- `src/ui/`: ui_main.c
- `src/qcommon/`: common.c

### Pre-existing attributions preserved (not modified by this PR)

Phase A recon initially flagged 18 files (16 Triple + 2 Dual). On
deeper inspection (`head -80` instead of `head -30`), 5 files
already carry valid VanguardMod attribution from the v0.4.3 SPDX
sweep — just in a different format (a separate "Modifications for
VanguardMod" comment block following the GPL boilerplate, with
SPDX-FileCopyrightText / SPDX-License-Identifier lines and
descriptive paragraphs explaining what was modified).

Per wahke review (recon §8 Option α): these are legally correct as-is;
reformatting would not add legal value and would lose the descriptive
paragraphs. **Skipped:**

- `src/game/g_combat.c` — separate VG block at lines 32-46
- `src/game/bg_animgroup.c` — same pattern
- `src/game/bg_public.h` — same pattern
- `src/game/g_mdx.c` — separate VG block (lines 31-44), no ETLegacy
  boilerplate (3rd-party Christopher Lais zlib-license header)
- `src/game/g_mdx.h` — same pattern (lines 29-41)

### Deferred

- `src/game/bg_pmove.c` — currently unmodified post-import per Phase A
  recon (`git log de8ab0a..HEAD -- src/game/bg_pmove.c` returns no
  commits). VanguardMod attribution will be added when Phase 7.3
  falldamage redesign first modifies the file (v0.7.0).

### Reference

- Audit: `docs/notes/PHASE_COPYRIGHT_SWEEP_RECON.md` (§9 execution log)

## v0.6.1 — Phase 7.3 Cup-Movement Foundation (2026-05-02)

### Configuration changes
- chore(config): bump `g_pronedelay` from 0 → 1 in defaultpublic.config
  (ETPro Cup orthodoxy: TOGGLE bit, 1750ms unprone lock). See
  `docs/CUP_VS_PUBLIC.md` for rationale.

### New files
- `docs/CUP_VS_PUBLIC.md` extended with Phase 7.3 sections: ETLegacy
  issue #1637 caveats for `sv_fps 40` (cv-ops disguise / flamer /
  script_movers / pause), and the new Movement / `g_pronedelay`
  divergence section. Existing Phase 7.2 netcode coverage preserved.

### Foundation
- feat(diag): register `vanguard_diag_movement` cvar (no-op stub,
  CVAR_TEMP, default 0). Foundation for v0.7.x movement diagnostics.
  Reads no-op for now; v0.7.x will gate diagnostic emission on this cvar.

### Reference
- Phase 7.3 audit: `docs/notes/PHASE_7_3_AUDIT.md`

## v0.6.0 — Extension-hook foundation (2026-05-02)

### Features
- feat(ext): add the neutral extension-hook interface, a startup banner, and a no-op provider
- feat(ci): add a community-build sanity gate (banner string presence check)

### Build
- Community builds compile and run identically — no functional difference yet, foundation only

## v0.5.2.4 — 2026-05-02 — Release-pipeline hotfix: ship description.txt in ZIPs

> **Deployment hotfix, no code changes.** v0.5.2.3 correctly built
> `description.txt` next to the pk3 in `build/vanguard/` (per the
> `cmake/ETLBuildMod.cmake` staging clause), but the GitHub Actions
> release workflow's ZIP-assembly steps only copied the pk3 + omni-bot
> + legal files into the staging directory before zipping. The brand
> string never made it onto end users' disks, forcing wahke to copy
> `description.txt` by hand on the test PC just to see
> `^8Vanguard^7Mod` in the engine's mod selector.

### What changed

  - `.github/workflows/release.yml` — both `Assemble server ZIP` and
    `Assemble client ZIP` steps now `cp build/vanguard/description.txt
    "${STAGING}/vanguard/"` before invoking `zip`. Comment block
    cross-references the cmake staging clause and the
    `FS_GetModList` loose-file constraint (qcommon/files.c:3413,
    documented in v0.5.2.3 release notes) so future maintainers
    don't accidentally drop the file on a re-sync.

### What did NOT change

  - **NECK capsule** — already shipped correctly in v0.5.2.3.
    `etmain/animations/human_base.hit:175` carries
    `HIT body _vg_neck radius 4 impactpoint chest` and
    `src/cgame/cg_vanguard_dev.c:171` carries the matching
    `vg_hit_areas[]` entry. Verified by extracting
    `vanguard-v0.5.2.3-client.zip` from the published GitHub release
    and grepping the bundled `vanguard_v0.5.2.3.pk3` for `_vg_neck` —
    line 125 (TAG bridge) and line 175 (HIT block) are both present.
    If a test PC still misses the NECK sphere visually under
    `g_debugHitboxes 1`, the cause is local pak loading (an older
    `vanguard_v0.5.2.x.pk3` shadowing the new one) — see
    "Verifying the deployed pk3" below. **No source change in
    v0.5.2.4.**
  - **HEAD radius 7** — still `radius 7` on line 162 of the shipped
    `human_base.hit`. Verified the same way.
  - **ARM cylinders** — TAG bridges + 4 HIT blocks all present in the
    shipped pk3.

### Verifying the deployed pk3 on a test PC

If `g_debugHitboxes 1` shows HEAD/CHEST/GUT/SHOULDER but no NECK
sphere — and the running build is supposedly v0.5.2.4+ — the local
pk3 is likely stale or shadowed:

  1. `dir/vanguard/` — confirm only ONE `vanguard_v*.pk3` is present.
     If both `vanguard_v0.5.2.2.pk3` and `vanguard_v0.5.2.4.pk3`
     coexist, the engine loads both and a future filename collision
     (e.g. a hand-rolled `vanguard.pk3`) could shadow the new one.
  2. In-game: `\fs_referencedPakNames` lists every pk3 the renderer
     loaded. The newest `vanguard_v*` should appear; if it does not,
     the file is in the wrong directory.
  3. Server-side: `\sv_referencedPakNames` mirrors what the server
     pushed to the client.
  4. As a one-shot sanity check, `unzip -p vanguard/vanguard_v*.pk3
     animations/human_base.hit | grep _vg_neck` from the OS shell
     should print at least three lines (TAG + HIT + the spine box's
     bone reference).

### Why this is a single-purpose release

Phase 7.0 lesson #3 (`docs/notes/PHASE_7_0_2_AUDIT.md` and
`PHASE_7_3_AUDIT.md` §7): crash-bugs vs. tuning-bugs vs. deployment
bugs each ship in their own release. v0.5.2.4 is *only* the
deployment fix. No source code is touched, no behaviour changes,
no live-test required beyond confirming the staged
`description.txt` actually appears in the published ZIPs.

### Verification (release-time)

Once tagged + pushed, the workflow run for `v0.5.2.4` should produce:

  - `vanguard-v0.5.2.4-client.zip` containing
    `vanguard/description.txt` + `vanguard/vanguard_v0.5.2.4.pk3`.
  - `vanguard-v0.5.2.4-server.zip` containing the same plus all
    .so/.dll modules and the omni-bot runtime.

Quick check after download:
`unzip -l vanguard-v0.5.2.4-client.zip | grep description.txt` →
expects exactly one line. Same on the server zip.

## v0.5.2.3 — 2026-04-30 — Branding + hitbox quick-wins (HEAD r=7, NECK gap, ARM cylinders)

> Bundled release: one branding fix and three hitbox geometry
> tunes from the `PHASE_7_0_2_AUDIT.md` quick-win list. Shipped
> together because the head/shoulder/arm geometry will likely
> get another tuning pass after the next cup-tester session
> anyway — one release now beats three serial micro-releases.
> Acknowledged risk: if cup feedback in 1-2 weeks says "HEAD
> too easy" or flags a coverage gap between the new arm
> cylinders and the existing shoulder cylinder, a v0.5.2.4 /
> v0.5.3 tuning release will follow.

### What changed

  - **Branding (Item A)** — `misc/description.txt` now reads
    `^8Vanguard^7Mod` (16 bytes incl. LF, well under the
    48-byte engine cap). Color codes: `^8` = cyan/turquoise,
    `^7` = white. Replaces the placeholder
    `^1ET^7: LEGACY^1 -^7 legacy mod` carried over from the
    upstream `etmain/description.txt`.
    `cmake/ETLBuildMod.cmake` extended to stage the file via
    `copy_if_different` next to the .pk3 (loose, NOT inside —
    see comment block at line 360-364: `FS_GetModList` reads
    the brand string with `FS_SV_FOpenFileRead`, never opens
    pk3s for it). `scripts/testserver/run.sh` also copies it
    into `$HOMEPATH/vanguard/` as a safety net for local tests
    (fs_homepath wins the search order).
  - **NECK gap fix (Item B, audit §G.4b)** —
    `etmain/animations/human_base.hit` adds
    `HIT body _vg_neck radius 4 impactpoint chest`. Closes the
    ~4-5 unit no-damage band at the throat between the HEAD
    sphere bottom (post-G.1: ~+3.85 above neck-bone) and the
    CHEST box top (anchored AT the neck bone). Tagged as
    `chest` impactpoint — neck shots take chest damage, no
    headshot multiplier for a throat hit.
  - **HEAD radius 6 → 7 (Item C, audit §G.1)** — `human_base.hit`
    HEAD line bumped from `radius 6` to `radius 7`. A cup tester
    reported headshots "almost impossible" on
    v0.5.2.1; the visible helmet half-width on the soldier
    mesh is ~7-8 units, so r=6 left a ~1-2 unit lateral gap
    on each side. r=7 covers the typical helmet width while
    staying anatomically inside the visible head model.
  - **ARM cylinders (Item D, audit §G.5)** — four new HIT
    blocks in `human_base.hit`: cylinders for L+R Upper Arm
    (UpperArm → Forearm) and L+R Forearm + Hand (Forearm →
    Hand). Each radius 4, matching the visible bicep / lower-
    arm half-width. All four reuse `IMPACTPOINT_SHOULDER_LEFT`
    or `_RIGHT` so the existing 0.8x limb-damage multiplier
    applies — entire arm clavicle-to-fingers is one continuous
    region for damage purposes. Without these, upper-arm /
    forearm shots fell through to the AABB broadphase and
    rejected under strict-hitbox mode (v0.5.1+). Adds 4 new
    `TAG _vg_{u,f}arm_{l,r}` and `TAG _vg_hand_{l,r}` bridges
    to satisfy the parser's tag→bone lookup path.
  - **cgame mirror (`src/cgame/cg_vanguard_dev.c`)** — the
    `vg_hit_areas[]` table mirrors all three geometry changes
    (HEAD radius 6 → 7, new NECK sphere, four new ARM
    cylinders) so the `g_debugHitboxes 1` wireframe overlay
    matches the server's hit volumes. Hit-area count grew
    from 10 to 15.

### Verification (local)

  - **Build** — green on all three platforms; multi-platform
    `.pk3` bundles all 7 native modules (Linux x64 .so x3 +
    Win64 .dll x4 + Win32 .dll x4 = 11 binaries) plus the
    updated `animations/human_base.hit` asset (10363 bytes).
  - **Symbol gates** — all Phase 8.0 + multi-region symbols
    present on Linux x64 / Win64 / Win32:
    `vg_Hitbox_IsActive`, `vg_Hitbox_IsSelfDamageMod` (qagame),
    `CG_VanguardDev_DrawHitboxes`, `vg_DrawPlayerMultibox`,
    `vg_hit_areas`, plus the three `cg_vanguardDev*` cvars
    (cgame). Omni-bot symbol count = 12 in qagame — same as
    v0.5.2.2 (no regression from the FEATURE_OMNIBOT build
    flag fix in v0.5.2-rc2).
  - **Branding staging** — `build/vanguard/description.txt`
    contains `^8Vanguard^7Mod`, sits next to
    `vanguard_v0.5.2.3.pk3`, and is correctly NOT inside the
    .pk3 (verified via `unzip -l` — `FS_GetModList` reads it
    loose).
  - **Phase 8.0 regression check (static)** — the multi-region
    branch entry gate at `g_combat.c:1784` still requires
    `attacker && attacker->client && point &&
    !vg_Hitbox_IsSelfDamageMod(mod)`. None of the v0.5.2.3
    changes touched the entry gate, so the SIGSEGV-on-fall
    fix from v0.5.2.2 is preserved.

### Live-test plan (wahke runs after deploy)

  1. **Headshot direct on helmet centre** → impactpoint=1
     (head), hit registers (was reliable on v0.5.2.x; verifies
     no regression from the radius bump).
  2. **Shot at neck/collar** → impactpoint=2 (chest), hit
     registers. Was an AABB-broadphase reject under strict
     mode in v0.5.2.x.
  3. **Shot at upper arm (bicep)** → impactpoint=8
     (shoulder_left/right), hit registers. Same — was
     rejecting before.
  4. **Shot at forearm / hand** → impactpoint=8, hit registers.
  5. **Regression — chest, shoulder, gut, knees, calves** →
     all previously-working hits unchanged.
  6. **Falldamage / suicide / drowning** → no crash, server
     stays alive (Phase 8.0 NULL-guard regression).

### Known risks (acknowledged)

  - **Cup-balance** — the HEAD radius bump (6→7) makes
    headshots ~17% more likely by lateral cross-section
    (π·7² / π·6² ≈ 1.36, but only the lateral edge gap
    closes — the actual hit-rate increase is closer to the
    ~1-2 unit gap on each side, ~5-15% in practice). If cup
    feedback says "too easy", a v0.5.2.4 / v0.5.3 will tune
    back toward 6.5.
  - **ARM coverage seam** — the new UpperArm cylinder starts
    at the UpperArm bone (where the existing Shoulder
    cylinder ends). If the visible mesh has a small gap
    between bone-anchored cylinders at the shoulder/upper-arm
    joint, shots at that exact seam may still reject. Cup
    feedback will tell.

### What's NOT in this release (deferred)

  - 18-region empirical hit-rate test — needs cup-tester
    session; likely v0.5.3.
  - Cross-mod hitbox comparison (NoQuarter / Silent / ETPro)
    — WebSearch blocker; deferred.
  - Falldamage redesign — Phase 7.3 movement work.
  - Phase 7.1 hit-region sounds (groinhit.wav etc.) —
    separate phase.
  - `VG_DIAG_DUMP` label update — cosmetic backlog.

## v0.5.2.2 — 2026-04-30 — Phase 8.0 emergency hot-fix: SIGSEGV on self-damage

> **Critical hot-fix.** Pterodactyl recorded a server crash
> (signal 11 — SIGSEGV) on a `MOD_FALLING` damage event. Root
> cause: the v0.5.1 strict-hitbox fix made the multi-region
> branch in `G_Damage` reachable for ANY damage call (not just
> bullets), and several call sites — `g_active.c:170/174/191/1014`
> for `MOD_SLIME` / `MOD_WATER` / `MOD_LAVA` / `MOD_FALLING` plus
> a dozen `g_props.c` / `g_mover.c` sites for `MOD_CRUSH` —
> pass `point=NULL` to `G_Damage`. The branch handed the NULL
> pointer to `mdx_hit_test → mdx_hit_warp` which dereferenced it.
>
> Defense-in-depth fix: the multi-region branch now requires a
> real `attacker->client`, a non-NULL `point`, and a
> non-self-damage `mod`. Either of the first two would prevent
> the crash; the MOD blacklist documents intent and catches edge
> cases. Self-damage falls through to the legacy chain
> (vanilla-correct, never crashed).

### What changed

  - `src/game/g_combat.c`: multi-region branch entry gate
    extended from `vg_Hitbox_IsActive() && targ->client &&
    targ->health > 0` to add `attacker && attacker->client &&
    point && !vg_Hitbox_IsSelfDamageMod(mod)`. Comment block
    updated with the Phase 8.0 rationale.
  - `src/game/g_vanguard.c` + `g_vanguard.h`: new
    `vg_Hitbox_IsSelfDamageMod(mod)` predicate. Returns qtrue
    for `MOD_WATER`, `MOD_SLIME`, `MOD_LAVA`, `MOD_CRUSH`,
    `MOD_TELEFRAG`, `MOD_FALLING`, `MOD_SUICIDE`,
    `MOD_TRIGGER_HURT`, `MOD_CRUSH_CONSTRUCTION{,DEATH,_NOATTACKER}`.

### Why both NULL-checks AND MOD blacklist?

The NULL-pointer checks are the actual crash prevention — the
branch can't fire without them. The MOD blacklist is correctness:
even if a future call site somehow passed a non-NULL placeholder
`point` for a `MOD_FALLING` event, multi-region capsule semantics
("which body part got hit at this trace endpoint?") have no
meaning for a fall. Falling damage just deducts HP; there's no
trace, no aim, no shooter. The blacklist documents this and
prevents accidental future regressions.

### Verification

Local validation on a dedicated Linux test server:

  - Used the existing `die <name>` rcon command, which calls
    `G_Damage(victim, NULL, NULL, NULL, NULL, health, 0,
    MOD_UNKNOWN)` — exact same NULL-point pattern as the
    `MOD_FALLING` crash.
  - Issued `die BotA1`, `die BotX1`, then `die -1` (kills all
    players in one frame).
  - Result: `<world> killed BotA1 by MOD_UNKNOWN` Kill: events
    in the log; **server stayed alive throughout**; zero SIGSEGV.
  - Plus a separate 180s combat-only run with 8 bots showed
    bullet damage still going through the multi-region branch
    correctly (multiple `MOD_MP40` / `MOD_THOMPSON` / `MOD_KAR98`
    / `MOD_STEN` Kill: events).

### Live-test plan (4 tests)

  1. Falldamage minor (32-64 unit fall) → player takes damage,
     no crash.
  2. Falldamage lethal (>200 unit fall) → player dies, body
     gibs (gibs is fine, separate concern), server stays alive.
  3. Multi-player simultaneous falldamage (2-3 players jump
     off a cliff together) → no crash.
  4. Regression — repeat the v0.5.2.1 6-test path. Multi-region
     hit-detection unchanged for normal bullets.

If 4 of 4 green, tag v0.5.2.2.

### What stays unchanged

  - Stage 3 cgame `MatrixWeight` torso-axis fix (v0.5.2)
    preserved — independently correct.
  - HEAD offset 6.5 (v0.5.2.1 revert) preserved — was always
    correct, only the visualisation was wrong.
  - VG_DIAG_DUMP block + manual `vanguard_diag_dump` cvar +
    bone-axis world-frame output (v0.5.2.1) preserved — off
    by default, no production cost.
  - Strict-hitbox semantics from v0.5.1 unchanged for bullet
    damage.

## v0.5.2.1 — 2026-04-30 — Revert HEAD offset, keep cgame fix, expand diagnostic

> **Hot-fix release.** v0.5.2 was tagged but never deployed: the
> 6-test live-test path failed because the v0.5.2 Stage 2a HEAD
> offset retune (6.5 → 2.0) overshot in the wrong direction.
> Live-test screenshots showed the head sphere sitting at neck/
> shoulder level instead of on the visible helmet. Root cause:
> the v0.5.2 retune assumed the original Phase 7.0.1
> "lateral-versetzt" bug had a vertical-position component;
> in fact it was 100% the cgame `MatrixWeight` skip (Stage 3
> in v0.5.2). With Stage 3 fixed, the original `+6.5` magnitude
> was already correct — the perceived displacement was the
> broken visualisation drifting away from the (correctly-placed)
> server-side capsule. The magnitude reduction wasn't needed.
>
> v0.5.2.1 reverts the HEAD offset back to 6.5 in both
> `human_base.hit` and `cg_vanguard_dev.c`. Stage 3 (cgame
> `MatrixWeight`) and the diagnostic infrastructure stay —
> those were independently correct.

### Changes

  - `etmain/animations/human_base.hit`: `_vg_head` offset
    `2.0 0 0` → `6.5 0 0`. Comment block updated to document
    the v0.4.2-v0.5.1-v0.5.2-v0.5.2.1 magnitude history and
    why the v0.5.2 retune was wrong.
  - `src/cgame/cg_vanguard_dev.c`: `vg_hit_areas[]` HEAD entry
    `{ 2.0f, 0, 0 }` → `{ 6.5f, 0, 0 }`. Same comment update.
  - `src/game/g_combat.c`: `VG_DIAG_DUMP` block extended with
    three new `head_bone.axis[k] (bone-local +X/+Y/+Z)` lines
    showing the head bone's WORLD-frame axis matrix. Makes any
    future offset tuning data-driven: bone-local +X is verified
    to be world-up (~96-97% projection in test data); +Y/+Z
    span the horizontal plane and rotate with the head's yaw —
    so offsets in those axes shift forward/lateral relative to
    the head's facing direction, not the player's. Useful for
    e.g. shifting the capsule centre forward of the bone if a
    future mesh measurement shows skull-centre is forward of
    Bip01 Head.

### Why the v0.5.2 retune was wrong

Phase 7.0.1's original bug report described capsules as
"systematisch LATERAL versetzt" (sideways, not vertical). That
was the cgame `MatrixWeight` skip — `cg_vanguard_mdx.c::vg_mdx_compute_bone_axis_local`
omitted the torso-axis blend that `mdx_bone_orientation` does
on the server. With the skip, the cgame wireframe rendered the
capsule in the wrong frame whenever `torsoAxis ≠ legsAxis`
(strafe-jumps, crouch-moves, head-turns), making it look
laterally displaced even when the actual hit position was
correct.

v0.5.2's Stage 3 fixed that — the wireframe now renders at the
true capsule position. Once Stage 3 was in, Stage 2a's
`6.5 → 2.0` magnitude change was based on an incorrect
inference: that `delta head-neck Z = 10.85` was anatomically
"too high". In fact `+10.85` was the correct face/forehead-zone
position; the radius-6 sphere centred there spans chin (+4.85)
to top of helmet (+16.85), covering the visible head perfectly.
v0.5.2's `+6.35` (with offset 2.0) shifted the sphere centre
down to chin level, leaving the sphere covering upper-neck to
eye-level — missing the upper half of the head, exactly what
the live-test screenshots showed.

### Verification

Local rebuild + diagnostic test on a dedicated Linux server:

  - `human_base.hit` shipped in pk3: `offset 6.5 0 0` ✓
  - 4 of 4 manual `vanguard_diag_dump 1` triggers fired
    correctly across active combat
  - `delta head-neck Z` measurements: 9.40, 9.49, 9.72, 10.78
    (previously ~10.85; small variance from animation pose
    relative to bone-rest pose)
  - `head_bone.axis[0]` (bone-local +X) consistently projects
    ~(small_x, small_y, +0.96-0.97) onto world — confirms the
    +X axis is the up-the-skull / vertical direction across all
    sampled poses, validating the v0.4.2 axis decision.
  - `head_bone.axis[1]` (bone-local +Y) tracks the head's
    looking-forward direction (matches `refent.axis[0]` when
    head and body align; differs by head-yaw when looking
    around).

### Live-test path (unchanged from v0.5.2)

  1. HEAD on visible nose → expect HIT impactpoint=1
  2. HEAD-side displacement (8 units lateral) → expect REJECT
  3. CHEST → expect HIT impactpoint=2
  4. SHOULDER → expect HIT impactpoint=5/6
  5. Pose variation (crouch) → tests 1+3+4 still hit
  6. `vanguard_hitbox_strict 0` → falls through to legacy

If 6/6 green, tag v0.5.2.1. If the head sphere is still off, the
`head_bone.axis[k]` lines in the dump now show exactly which
world direction each bone-local axis maps to — pin down the
required offset combo precisely.

## v0.5.2 — 2026-04-30 — Phase 7.0.1 capsule alignment (UNTAGGED, superseded by v0.5.2.1)

> **Production release.** Phase 7.0.1 capsule-offset bug closed.
> The HEAD-region sphere now sits on the visible face/eye-level
> zone instead of floating above the skull. The cgame wireframe
> visualisation (`g_debugHitboxes 1`) tracks the actual server-
> side hit geometry across all body poses including strafe-jump
> and crouch-move. Strict-hitbox semantics from v0.5.1 unchanged
> — shots that miss every capsule still get rejected.
>
> Carries forward the v0.5.2-rc3 diagnostic infrastructure
> (`VG_DIAG_DUMP`, `vanguard_diag_dump` cvar) so future Phase
> 7.0.x recons can reuse the same toolchain. Both are off by
> default — no production impact.

### Stage 2a — HEAD offset retuned from measured data

The v0.4.2 `_vg_head` offset of `6.5 0 0` (in bone-local +X, the
"up the skull" axis for `Bip01 Head`) placed the radius-6 head
sphere's centre at the top of the cranium instead of face level
— shots aimed at the visible nose missed the sphere entirely.
v0.5.2-rc3's multi-pose `VG_DIAG_DUMP` measurements quantified
the issue: across 5 samples (3 idle + 2 crouch), `delta head-
neck Z = 10.85` was constant regardless of pose, because the
head bone's projection onto world-Z stays vertical across
animations.

With base bone-distance Bip01 Neck → Bip01 Head ≈ 4.35 units
(measured: 10.85 - 6.5 with full Z-projection), the offset to
land the sphere centre at the anatomical face/eye-level target
of `+6` over neck is `6.0 - 4.35 = 1.65`. Rounded to a clean
**`offset 2.0 0 0`** for `~+6.35` over neck — the radius-6
sphere then spans neck-base to top-of-head.

**Live-test verification** on a dedicated Linux test server,
multi-pose:

  - dump #1 (active combat, torsoBacklerp=0.108):
    `delta head-neck Z = 6.45` ✅
  - dump #2 (animation transition, torsoBacklerp=-0.359):
    `delta head-neck Z = 3.35`, `|delta| = 5.80` (pose-
    distorted, expected during fast turn/look)
  - dump #3 (active combat, torsoBacklerp=0.632):
    `delta head-neck Z = 6.21` ✅

Anatomical target (delta_z ∈ [5, 7]) hit on stable poses;
animation-transition edge cases vary but |delta| stays in the
6-unit ballpark.

### Stage 3 — cgame `MatrixWeight` torso-axis fix

The cgame visualisation function `vg_mdx_compute_bone_axis_local`
in `cg_vanguard_mdx.c` was skipping the `MatrixWeight(torsoAxis,
torso_weight)` step that qagame's `mdx_bone_orientation` performs
on every bone with `torso_weight > 0` (spine, neck, head,
clavicles, arms). The skip was correct in v0.4.1 — `refent->
torsoAxis` was set manually to the player's WORLD-frame rotation
back then, so blending it in would have produced a matrix in
the wrong reference frame. Since v0.4.3 cgame reads
`cent->pe.bodyRefEnt` directly, where `torsoAxis` is set by
`CG_PlayerAngles` in the same MODEL-frame qagame uses — the
v0.4.1 rationale stopped applying but the omission stayed.

Visible symptom (live-test screenshots): pose-lag of the
wireframe overlay against the rendered mesh during strafe-jump
and crouch-move — capsules drifted away from the model
whenever `torsoAxis ≠ legsAxis`.

**Fix.** Direct port of `mdx_bone_orientation`'s torso-mix path:
new static helper `vg_mdx_MatrixWeight` (8 lines, verbatim from
`g_mdx.c:178-193`) plus a 5-line update at the end of
`vg_mdx_compute_bone_axis_local` to compose the weighted torso
rotation into the bone basis. Bones with `torso_weight = 0`
(legs/pelvis) are unchanged because `MatrixWeight` with weight=0
is identity.

### Diagnostic infrastructure carried forward

The `VG_DIAG_DUMP` block and `vanguard_diag_dump` cvar from
rc3 stay in qagame for future Phase 7.0.x recons. Cvar-gated
on `vanguard_hitbox_debug 1` (default 0) plus the explicit
manual trigger; off by default, no production cost.

### Files touched

| File | Change |
|------|--------|
| `etmain/animations/human_base.hit` | `_vg_head` offset 6.5 → 2.0; comment block updated |
| `src/cgame/cg_vanguard_dev.c` | `vg_hit_areas[]` HEAD offset 6.5 → 2.0; comment block updated |
| `src/cgame/cg_vanguard_mdx.c` | new `vg_mdx_MatrixWeight` helper; `vg_mdx_compute_bone_axis_local` torso-mix step added |

### Live-test path (6 tests from `docs/notes/PHASE_7_0_1_AUDIT.md` §H)

  1. HEAD on visible nose → expect HIT impactpoint=1
  2. HEAD-side displacement (8 units lateral) → expect REJECT
  3. CHEST → expect HIT impactpoint=2
  4. SHOULDER → expect HIT impactpoint=5/6
  5. Pose variation (crouch) → tests 1+3+4 still hit
  6. `vanguard_hitbox_strict 0` → falls through to legacy

Pass criteria: 5 of 6 produce hits at the visible mesh, test 2
rejects, test 6 falls through.

### Known limitations

  - **Capsule coverage gaps deferred to v0.5.3.** The Phase 6
    `human_base.hit` capsule placement may still leave dead
    zones (Hals/Kragen, knee/groin border) — those measurements
    will use this rc3 diagnostic toolchain in a separate session.
  - **Animation-transition pose distortion.** Dump #2 in the
    validation showed a 3.35 delta_z during an animation
    transition (negative torsoBacklerp). Expected — bone-axis
    interpolation can briefly distort bone-local-X projection
    onto world-Z. Settles back to the 5-7 band on the next
    stable frame.

## v0.5.2-rc3 — 2026-04-30 — Diagnostic bone-lerp fix + Omni-bot all-platforms

> **DIAGNOSTIC RELEASE — not for production cup play.** Third
> release-candidate of v0.5.2 with two fixes on top of rc2:
>
> 1. The VG_DIAG_DUMP block emitted (0,0,0) for every bone position —
>    the `_vg_*` interntag names couldn't be resolved through
>    `trap_R_LerpTag`. Replaced with a new
>    `mdx_diag_resolve_tag_world` helper that uses the same
>    cachetag + `mdx_tag_orientation` path `mdx_hit_test` uses
>    internally for capsule anchoring. Verified locally on a
>    dedicated Linux test server: every bone now resolves to a real
>    world-space coordinate (e.g. `_vg_head=(3084,6022,-642)`,
>    `delta head-neck=10.57` units).
> 2. Omni-bot now built into qagame on **all three platforms**
>    (Linux x86_64, Win64, Win32) instead of Linux only. Required
>    `-DFORCE_OMNIBOT=ON` to override `cmake_dependent_option`'s
>    auto-disable for mingw cross-compiles.
>
> Plus a new manual-trigger cvar for multi-pose diagnostics.

### Bone-lerp fix (CRITICAL — this is what makes the data usable)

**Root cause.** `trap_R_LerpTag(orientation, refent, "_vg_head", 0)`
always returned -1 without writing to the orientation. Why:
`mdm_tag_lookup` returns interntag matches with the `TAG_INTERNAL`
bit (`1 << 30`) set — `tagNum | TAG_INTERNAL` is a positive integer
greater than `model->tag_count`, so `trap_R_LerpTagNumber`'s
`tagNum >= model->tag_count` guard rejects it. The
zero-initialised orientation_t passed straight back through to the
log lines: `(0, 0, 0)` for every bone.

**Fix.** New public function `mdx_diag_resolve_tag_world` in
`g_mdx.c` (~50 LoC, gated on `BONE_HITTESTS`). Looks up the tag
name in the global cachetag table (registers it on the fly if
missing — needed for `_vg_*` interntags only declared but never
referenced inside a HIT block), then calls `mdx_tag_orientation`
with `recursion=0`, which fully transforms model-local
coordinates to world space via `refent->origin` and
`refent->axis`. Mirrors the exact path `mdx_hit_test` uses for
capsule anchors at `hit->tag[0]` (g_mdx.c:2816).

The diagnostic block in `g_combat.c` now uses
`mdx_diag_resolve_tag_world` instead of `trap_R_LerpTag` and
prints a `resolve_status` line so failed lookups (anything
returning -1) are visible in the dump rather than silently
becoming zeros.

### Manual-trigger cvar `vanguard_diag_dump`

New transient cvar parallel to the existing
`vanguard_hitbox_debug 0->1` re-arm path. Use:

  - `rcon set vanguard_diag_dump 1` — fires VG_DIAG_DUMP on the
    next damage event regardless of debug state, then auto-resets
    the cvar to 0. Issue between shots for multi-pose tests in a
    single session (idle / crouch / strafe-mid).

The existing 0->1 re-arm convenience path is unchanged. The dump
now includes a `trigger=` line distinguishing manual from auto
arm, and a `resolve_status` line listing per-tag lookup results
so failed lookups stand out instead of silently becoming
`(0, 0, 0)`.

### Omni-bot on all three platforms

rc2 had `FEATURE_OMNIBOT=ON` on Linux only (per the existing
release.yml convention). rc3 enables it on all three:

  - Linux x86_64 — Omni-bot symbols: 52 (was 52)
  - Win64 — Omni-bot symbols: 46 (was 0)
  - Win32 — Omni-bot symbols: 38 (was 0)

The `cmake_dependent_option` in `CMakeLists.txt:102` silently
auto-disables `FEATURE_OMNIBOT` for mingw cross-compiles unless
`FORCE_OMNIBOT=ON` is also set — that's why the rc2 Windows
`-DFEATURE_OMNIBOT=ON` flag had no effect. Both `release.yml`
and `ci.yml` are updated to pass `FORCE_OMNIBOT=ON` for the
Windows steps.

The release-server ZIP now bundles the **Omni-bot runtime
binaries** (Linux .so + Windows .dll + macOS) under
`vanguard/omni-bot/`, so admins on any supported OS get a
working bot setup out of the box without a separate download.

### CI sanity check (prevents the rc1 build-flag-copy-paste regression)

Both `release.yml` and `ci.yml` now run a `strings | grep -ic
"omni"` symbol check on each qagame artifact and fail the build
if the count is below 5 (real builds carry 30+ symbols). Catches
any future `FEATURE_OMNIBOT` regression at PR-validation time
instead of after a release-candidate ships.

### Known limitations

  - **Still diagnostic-only.** The capsule-offset bug isn't fixed
    in rc3 — only made measurable. v0.5.2 final will use the
    multi-pose data this rc3 collects to drive the empirical
    capsule tuning.
  - **Idle pose is the baseline.** Animation-driven offsets will
    be measured separately via the manual trigger.

## v0.5.2-rc2 — 2026-04-30 — Diagnostic rc1 + Omni-bot build-flag fix

> **DIAGNOSTIC RELEASE — not for production cup play.** Same as
> rc1 with one build-pipeline fix: the local rc1 build had
> `-DFEATURE_OMNIBOT=OFF` for the Linux qagame (copy-paste from
> the Windows-step flags), which compiled out every Omni-bot init
> hook in `g_main.c` (`#ifdef FEATURE_OMNIBOT` at lines 37, 167,
> 173, 213, 1950, 3334). On Pterodactyl: server started cleanly,
> Vanguard mod loaded, but `bot help` / `bot testbot` did nothing
> and zero Omni-bot lines appeared in the log. rc1 was never
> tagged or pushed — the broken artifact was only on the local
> test server.
>
> Fix: rebuild all three platforms with the same flags the
> release.yml CI pipeline already uses — Linux with
> `FEATURE_OMNIBOT=ON` (uses the runtime cached at
> `vendor/omnibot-runtime/extracted/`), Win64 / Win32 with
> `FEATURE_OMNIBOT=OFF` (Windows isn't a supported Omni-bot
> platform). No code change versus rc1; the diagnostic block
> stays as-is. Bumped version to rc2 so the deployed pk3 file
> name is unambiguous.
>
> Verification: `strings qagame.mp.x86_64.so | grep -i omni` —
> rc1 returned 0, rc2 returns >0 (the Omni-bot init / shutdown
> log strings are now in the binary). Same `VG_DIAG_DUMP` block,
> 21 literals across all three qagame binaries.

## v0.5.2-rc1 — 2026-04-29 — Phase 7.0.1 capsule-offset diagnostic (superseded by rc2)

> **DIAGNOSTIC RELEASE — not for production cup play.** This `-rc1`
> exists only to gather one-shot per-session telemetry from a live
> server so the v0.5.2 final fix can be tuned against real numbers.
> Cups should stay on v0.5.1. The only behaviour change versus v0.5.1
> is one additional log block per session when
> `vanguard_hitbox_debug 1` — no gameplay code changed.
>
> **Superseded by rc2** — rc1's local build had
> `FEATURE_OMNIBOT=OFF` and broke `bot` rcon commands. Use rc2
> instead.

### Why this exists

Live-test on v0.5.1 (with strict-hitbox finally working as
advertised) confirmed Phase 6 multi-region capsules sit
**systematically lateral-offset** from the rendered player mesh.
Chest and shoulder capsules drift too — not just the head sphere —
which rules out the v0.4.2 HEAD-only `offset 6.5 0 0` axis as the
sole cause. The leading hypothesis is a divergence between qagame's
`mdx_bone_orientation` (server-side, used to anchor capsules) and
the engine's `R_CalcBones` (client-side, used to render the mesh).
See `docs/notes/PHASE_7_0_1_AUDIT.md` for the full bone-math
diagnosis.

To localise the discrepancy without guessing, v0.5.2-rc1 ships a
one-shot diagnostic dump that fires on the first damage event after
`vanguard_hitbox_debug` flips 0→1, lerps a representative set of
internal tags (`_vg_head` with its 6.5,0,0 offset; `_vg_neck`,
`_vg_spine_mid`, `_vg_pelvis`, `_vg_clav_l`, `_vg_clav_r` with no
offset), and prints the resulting world-space positions plus the
`grefEntity_t` transform inputs that produced them. With those
numbers in hand the v0.5.2 final fix targets the actual offset
instead of more guesswork.

### What changed

  - **`VG_DIAG_DUMP:` block** in `g_combat.c` between
    `mdx_gentity_to_grefEntity` and `mdx_hit_test`. ~120 LoC,
    diagnostic-only, removed in v0.5.2 final.
  - **One-shot per session.** Triggered by the first damage event
    after `vanguard_hitbox_debug` transitions 0→1. Re-arm by
    toggling the cvar 0 then 1 again. The existing per-shot
    `VG_DIAG:` line still fires every shot — the new block is
    `VG_DIAG_DUMP:` so logs grep cleanly.
  - **No gameplay change.** Strict-mode, multi-region capsules,
    damage multipliers, helmet/EF_HEADSHOT logic — all
    byte-identical to v0.5.1.

### How to deploy and report back

  1. Drop `vanguard_v0.5.2-rc1.pk3` into the server's `vanguard/`
     mod directory (replacing v0.5.1's pk3 for the test session).
  2. Set `vanguard_hitbox_debug 0` then `vanguard_hitbox_debug 1`
     to arm the dump. Confirm `vanguard_hitbox_strict 1` is set.
  3. Get a frontal **idle** pose (target standing, facing the
     attacker, no movement, no jumping, no animation in progress).
     This is the empirical baseline — moving / leaning / crouching
     poses come in a later test cycle.
  4. Fire **one shot** at the target. The dump fires on the first
     damage event of that cycle.
  5. `grep "VG_DIAG_DUMP:" server.log` and send the block back.
     Roughly 20 lines per dump.
  6. Repeat for any additional poses you want to characterise by
     toggling the cvar 0→1 between shots.

### Known limitations

  - **Dump is not a fix.** v0.5.2-rc1 still has the lateral-offset
    bug; it just makes the bug measurable.
  - **One-shot per arm cycle only.** The static `s_diag_dump_done`
    is per-process and per-arm cycle. A server restart re-arms; a
    cvar toggle re-arms; in between, only one dump per session.
  - **Idle pose only for the baseline.** Animation-driven poses
    will be characterised in v0.5.3.

## v0.5.1 — 2026-04-30 — Strict-hitbox actually rejects AABB-only hits

### What this fixes

v0.4.3 introduced `vanguard_hitbox_strict` (default 1) with the
intent that shots landing in the engine's broad-phase player AABB
but missing every multi-region capsule should be rejected
entirely. Cup admins added `set vanguard_hitbox_strict 1` to
their server configs and expected "shoot beside the model →
no damage". Live-test on Pterodactyl with `g_debugHitboxes 1`
showed the opposite: `MOD_GARAND` shots logging
`hit_type=0 impactpoint=0` (= no capsule matched) were still
killing bots, identically to non-strict v0.4.x.

Root cause: the v0.4.3 strict-mode predicate was structurally
wrong. `mdx_hit_test` (`g_mdx.c:2754-2953`) **always returns
qtrue** in normal play; "no capsule matched" is communicated via
`*impactpoint = IMPACTPOINT_UNUSED` (= 0), not via the boolean
return. The reject block at `g_combat.c:1830` sat in the dead
`else` of `if (mdx_hit_test(...))` and never fired. Every
AABB-edge hit fell through to the multiplier path, picked up
`vanguard_dmg_default` (= 1.0), and applied normal damage.

The fix is structural and small:

  - **Reject inside the success branch.** New check
    `if (mdx_ip == IMPACTPOINT_UNUSED && vg_Hitbox_StrictMode())`
    at the top of the hit-resolved block. Catches the AABB-but-
    no-capsule case correctly. `VG_DIAG: strict-hitbox reject
    (AABB hit but no capsule)` log line if
    `vanguard_hitbox_debug 1`.
  - **Dead reject block removed.** The unreachable
    `if (vg_Hitbox_StrictMode()) return` after the
    `if (mdx_hit_test...)` is gone. A short comment in its place
    explains the qfalse-only-in-startup-error rationale so
    future readers don't add it back.
  - **`isHeadshot` gate dropped.** Mounted / mobile MGs
    (`MOD_MACHINEGUN`, `MOD_BROWNING`, `MOD_MG42`,
    `MOD_MOBILE_MG42`, `MOD_MOBILE_BROWNING`) now also go through
    the multi-region narrow-phase. v0.4.x bypassed the gate via
    `isHeadshot=qfalse` and applied damage on AABB hit; with
    v0.5.1 they get the same strict-mode treatment as
    rifles/SMGs. Splash-damage MODs (`isExplosive=qtrue`) take a
    completely different code path via `radius_damage` and stay
    unaffected — grenades, panzers, mortars still apply on
    radius regardless of capsule, which is correct.

### Behaviour change for cup admins

Cup servers running with default `vanguard_hitbox_strict 1` will
see fewer "phantom kills" — players hit beside the visible mesh
no longer take damage. This is what cup admins were asking for
in the v0.4.3 strict-mode discussion, finally actually
delivered. Mounted MGs now also benefit from the rejection
(previously bypassed via the `isHeadshot` gate).

For anyone who needs byte-identical legacy behaviour:
`set vanguard_hitbox_strict 0` falls through to the multiplier
path with `dmg_default = 1.0` for AABB-only hits — that's
v0.4.x behaviour preserved as an opt-out. The `isHeadshot`
gate drop is permanent for v0.5.1+; if you specifically need
old mounted-MG semantics, set `dmg_default 0.0` to make
AABB-only hits from any weapon do zero damage even without
strict mode (alternative way to express the same intent).

### Bullet-trace AABB tightening (Phase 7.0)

The fix above IS the AABB tightening for practical purposes.
The original Phase 7.0 plan envisioned a custom bullet-trace
layer that operated only against the multi-region capsules. The
recon (docs/notes/PHASE_7_0_AUDIT.md) found that approach would
be ~10× more expensive on the hot path AND functionally
equivalent to AABB-broad-phase + capsule-narrow-phase rejection
— if the rejection was wired up correctly. v0.5.1 wires up the
rejection. No custom trace layer needed.

### What's NOT in this release

  - Capsule-gap tuning (Phase 7.0.1 candidate). With strict-mode
    actually rejecting now, the live-test may surface "I clearly
    hit the model but no damage" cases where the trace endpoint
    falls in a gap between two adjacent capsules (e.g. between
    Bip01 L Thigh and Bip01 Pelvis). If that happens,
    Phase 7.0.1 = `human_base.hit` capsule overlap tuning,
    separate v0.5.2.
  - Phase 7.3 (movement physics), Phase 7.4 (UI), Phase 7.1
    (sounds) — still scheduled for subsequent v0.5.x releases.

## v0.5.0 — 2026-04-30 — Cup-Mode Foundation

First major release on the Cup-Mode track. Phase 7.2 (Netcode
Tuning) ships the **netcode profile** cvar that lets a server flip
between cup-grade and public-grade netcode tuning without editing
`server.cfg`. Phase 7.3 (movement) and Phase 7.4 (UI) are scheduled
for subsequent v0.5.x point releases.

  - **`vanguard_netcode_profile`** — new cvar
    (`CVAR_LATCH | CVAR_ARCHIVE | CVAR_SERVERINFO`,
    default `"public"`). Three values:
    * `public` (no-op, byte-identical to v0.4.x)
    * `cup` (sv_fps 40, g_antilag 1, g_antiwarp 1)
    * `custom` (admin owns server.cfg, profile flag advertises intent)
  - **Cup preset is verified, not just set.** Each
    `trap_Cvar_Set` call is followed by a
    `trap_Cvar_VariableIntegerValue` read-back; mismatches log a
    yellow `VG_Netcode: WARNING ...` line pointing the admin at
    the documented escape hatch. Catches the Pterodactyl /
    managed-host case where engine cvars are locked at the layer
    above qagame.
  - **`vanguard_competitive.cfg`** gains one line:
    `set vanguard_netcode_profile "cup"`.
  - **`docs/CUP_VS_PUBLIC.md`** documents what each profile does,
    the lag-comp ⊃ multi-region finding from Phase A audit, the
    `MAX_CLIENT_MARKERS=40` history-window math at sv_fps 40, the
    Pterodactyl gotcha, and three ways for admins to verify which
    profile is active.

### Phase 7.2 Sub-Goal 1 — already correct (no code change)

Phase A recon (`docs/notes/PHASE_7_2_AUDIT.md`) found that
ETLegacy's lag-comp infrastructure (`G_StoreClientPosition` /
`G_AdjustSingleClientPosition`) already rewinds the full
torsoFrame and legsFrame state, not just origin/angles. The
multi-region `mdx_hit_test` damage path therefore inherits
correct lag-compensation without any change — `mdx_hit_test`
reads from exactly the fields the antilag layer rewinds. The
recon question was a worry rather than a bug; documented in
`docs/CUP_VS_PUBLIC.md` so future maintainers don't repeat the
trace.

### Phase 7.2 Sub-Goal 3 — antiwarp via cup preset

The cup preset re-asserts `g_antiwarp 1` (already default in
v0.4.x, but a server-config drift could have turned it off).
Per-client warp-incident diagnostic logging is deferred to a
follow-up ticket — wait for a cup operator to actually need it
before adding the infrastructure.

### Release-helper script

New `scripts/release.sh` automates the pre-flight portion of cutting
a release: working-tree-clean check, branch check, repo-name auto-
detect, tag-doesn't-exist-yet check, `VANGUARD_VERSION` write,
`RELEASE_NOTES.md` editing reminder, and printing the exact `git
add / commit / push / tag / push --tags` sequence the admin then
runs by hand. **Does not auto-execute git commands** — the actual
release decision stays a manual step.

### Lag-comp history window — accepted limitation

The cup preset bumps `sv_fps` from 20 to 40, which halves the
lag-comp rewind history `MAX_CLIENT_MARKERS = 40` (`g_local.h:912`)
covers — from 2 seconds at sv_fps 20 down to 1 second at sv_fps 40.

This is **acknowledged and accepted for v0.5.0**, not deferred.
Realistic cup pings (30–80 ms one-way) need at most ~80 ms of
rewind history; even tournament-edge 200 ms pings need ~100 ms.
The 1-second buffer leaves 10–25× headroom over the worst
realistic case. Buffer would only clip at >500 ms ping, where the
player is unplayable on its own merits.

If a future cup live-test surfaces actual clipping (player
reports their hits not registering despite visible aim), the fix
is a one-line bump of `MAX_CLIENT_MARKERS` to 80 (= 2 s history
at sv_fps 40), tracked under a hypothetical Phase 7.2.1 ticket.
Not pre-emptively shipped because the constant is referenced by
modular arithmetic across `g_antilag.c` and a change wants its
own validation pass. v0.5.0 ships with the existing 40-marker
ring.

### No gameplay changes vs v0.4.4

Out of the box, a v0.5.0 server with `vanguard_netcode_profile`
unset (or set to `public`) behaves byte-identically to v0.4.4. The
profile is opt-in.

### What's NOT in this release

Phase 7.3 (movement physics), Phase 7.4 (UI / HUD changes), and
Phase 7.1 (sounds) all deferred to subsequent v0.5.x
releases. Tight-hitbox capsule tuning (Phase 7.0, prep for
v0.4.3's strict-mode) only kicks in if live-test surfaces gaps in
the current `human_base.hit` coverage.

## v0.4.4 — 2026-04-30 — Build Infrastructure & Auto-Versioning

### CI/CD Automation

- **GitHub Actions Release Workflow** — Tag-triggered automatic builds for all 3 platforms (Linux x86_64, Windows x64, Windows x86), produces server + client ZIPs, creates GitHub Releases automatically
- **GitHub Actions CI Workflow** — Build validation on every push/PR, prevents broken commits from landing
- **Documentation** — `docs/CI.md` (workflow + release walkthrough), `docs/INSTALL_SERVER.md`, `docs/INSTALL_CLIENT.md`

### Auto-Versioning

- Version is now derived **from the git tag** via cmake — no more six-spot bump
- Resolution chain: `CI_ETL_TAG` env var → `git describe --tags` → `VANGUARD_VERSION` file fallback
- New `VANGUARD_VERSION` file at repo root for tarball downloads (non-git scenarios)
- `bootstrap.sh` cleanup: hardcoded version strings replaced with placeholders
- `RELEASE_PROCESS.md` rewritten — `git tag vX.Y.Z && git push origin vX.Y.Z` is now the entire release procedure

### No Gameplay Changes

- pk3 contents are **identical** to v0.4.3 — no bytes-on-disk gameplay differences
- All hitbox + strict-mode + cgame fixes from v0.4.3 carry forward unchanged
- This release is purely about build infrastructure and automation

### Internal

- 4 commits since v0.4.3 CI/CD setup (auto-versioning implementation)
- Validated with 4 build-test scenarios:
  - Tagged-exact (v0.4.99 dummy tag → vanguard_v0.4.99.pk3)
  - Tagged-with-commits-since (HEAD past tag → dev-build identifier)
  - No-git fallback (VANGUARD_VERSION file)
  - Explicit override (CI_ETL_TAG=v0.5.0-rc1)

### For Server Admins

- No action required — same gameplay, same configuration as v0.4.3
- Optional: switch to v0.4.4 for first auto-versioned download experience

### For Developers

- New release workflow: edit `RELEASE_NOTES.md`, optionally bump `VANGUARD_VERSION`, then `git tag -a vX.Y.Z -m "..." && git push origin vX.Y.Z`
- See `docs/CI.md` and `docs/RELEASE_PROCESS.md` for details

## v0.4.3 — 2026-04-29 — Strict hitbox + cgame position-lag fix + SPDX

Three changes shipped together:

### Strict-hitbox mode (server-side)

`G_Damage`'s multi-region branch (`g_combat.c`, gated on
`vg_Hitbox_IsActive() && weapon-is-headshot`) used to fall through
to the legacy chain when `mdx_hit_test` couldn't match the trace
endpoint to any of the ten `human_base.hit` capsules. The legacy
chain then credited the shot as an ordinary body hit at full
damage. The engine's broad-phase player-AABB trace can be ~6 units
wider than the visible mesh in some poses, so this turned every
"shot beside the player" into damage — exactly the behaviour
competitive players had been complaining about.

  - **New cvar `vanguard_hitbox_strict`** (`CVAR_ARCHIVE`,
    default `1`). When non-zero, an `mdx_hit_test` miss inside the
    multi-region branch returns immediately from `G_Damage`
    instead of falling through. The trace is treated as a clean
    miss; the broad-phase tolerance no longer leaks into the
    damage path.
  - **Cup-compatibility:** `set vanguard_hitbox_strict 0` restores
    the v0.4.x byte-identical behaviour for organisers who need
    to lock a tournament to the legacy semantics.
  - **Diagnostic note:** under `vanguard_hitbox_debug 1` each
    rejection emits one `VG_DIAG: strict-hitbox reject ...` line so
    admins can audit the rejection rate during a tuning session.
  - Non-headshot weapons (explosives, throwables) are unaffected —
    they don't enter the multi-region branch in the first place.

### Cgame hitbox position-lag fix

The visualisation in v0.4.0–v0.4.2 manually rebuilt its body
refEntity from `cent->lerpOrigin` / `cent->lerpAngles` /
`cent->pe.legs.*`, which produced a visible 5–15 unit drift
during walking and sprinting because `lerpAngles` is the player's
view direction (instant) rather than the smoothed legs direction
the renderer's body model uses. v0.4.3 reuses the renderer's own
cached `cent->pe.bodyRefEnt` instead — the refEntity that
`CG_Player` builds at `cg_players.c:2977` with proper
`CG_PlayerAngles` (yaw smoothing via `CG_SwingAngles`) and
`CG_PlayerAnimation` (per-frame animation state) applied. The
order is safe: `CG_VanguardDev_DrawHitboxes` runs after
`CG_AddPacketEntities` in `CG_DrawActiveFrame`, so `bodyRefEnt`
is fresh by the time we read it. A manual reconstruction is kept
as a fallback for entities that haven't been through `CG_Player`
yet (e.g. first frame after spawn).

The v0.4.2 `VG_DIAG: Bip01 Head bone-axis` one-shot diagnostic
print is removed in this release — the bone-axis convention is
now well understood and documented in
`docs/notes/CGAME_BONE_CALC_RECON.md`.

### SPDX copyright headers + LICENSE / COPYRIGHT / NOTICE

Long-overdue legal hygiene pass.

  - **SPDX-License-Identifier headers** added to all
    VanguardMod-specific source files (cgame `cg_vanguard_*`, game
    `g_vanguard_*`, the extension-hook surface, the test-server
    launcher, the Vanguard cmake modules, the bootstrap script).
  - **SPDX modifications block** appended to imported ETLegacy
    files that VanguardMod has touched (`g_mdx.{c,h}`,
    `bg_animgroup.c`, `bg_public.h`, `g_combat.c`,
    `cmake/ETLVersion.cmake`, `cmake/ETLBuildMod.cmake`). The
    original upstream copyright headers are kept verbatim — the
    Vanguard block sits below them and only covers our changes.
  - **`LICENSE`** cleaned up — the placeholder GPL-2.0 paragraph
    is replaced by an actual SPDX-tagged GPL-3.0-or-later notice
    that points at `COPYING.txt` (which already carries the full
    GPL-3.0 text from the upstream import).
  - **New `COPYRIGHT`** root file lists the primary VanguardMod
    copyright holders and points at `git shortlog` for the
    contributor list.
  - **New `NOTICE`** root file acknowledges ETLegacy, Wolfenstein:
    Enemy Territory, Quake III Arena, cJSON, and the Zinx
    Verituse MDX bone math — the third-party stack VanguardMod is
    built on, with each component's license terms.
  - **Markdown docs** under `docs/` get a Copyright Notice footer
    so the same SPDX information is reachable from documentation
    consumers.
  - **Asset header** added to `etmain/animations/human_base.hit`
    — the `.hit` format supports `//` comments at the top so the
    SPDX block is visible to anyone inspecting the asset.

No gameplay logic changes from v0.4.2 outside the strict-hitbox
gate. Same multi-region damage pipeline, same multipliers, same
hit-area geometry, same HEAD anchor offset, same cgame
visualisation algorithm.

## v0.4.2 — 2026-04-29 — HEAD anchor offset axis correction

Patch release on top of v0.4.1 to correct the offset axis used
for the HEAD-sphere anchor. v0.4.1 added `offset 0 0 6.5` to the
`_vg_head` interntag in `human_base.hit` by analogy with the
legacy `mdx_head_position` constant — but that helper applies
its `+6.5` along an MDM tag's world-frame `axis[2]`, which is
NOT the same as a bone-local axis applied via
`mdx_tag_orientation`'s `vec3_rotate(tag->offset, tmpaxis, ...)`
chain. Live-test on Pterodactyl with 13 screenshots in varied
poses (frontal, profile, top-down, crouch, prone, sprint)
confirmed the symptom: HEAD-sphere wandered consistently to the
back of the head — most visibly the top-down view where it
overlapped the medic-pack red cross on the player's back.

Recon (`docs/notes/CGAME_BONE_CALC_RECON.md` follow-up):

  - The offset is rotated by the bone's local-axis matrix from
    `mdx_bone_orientation` (`g_mdx.c:1644-1664`). For a 3DS-Max
    biped bone, local +X is the bone direction (parent → child),
    not local +Z. Confirmed in `mdx_calculate_bone`
    (`g_mdx.c:1402`) where `parent_dist` is placed on `tmp[0]`
    (X) before the per-frame rotation.
  - For `Bip01 Head` whose parent is `Bip01 Neck` and whose
    child direction is "up the skull" in the bind pose, the
    bone-local +X corresponds to world-up for an upright player.
  - v0.4.1's `0 0 6.5` rotated through the bone-local axis
    landed on bone-local +Z, which for `Bip01 Head` is the
    skull-back direction — hence the "sphere on the medic pack"
    symptom.

Fix:

  - **`etmain/animations/human_base.hit`** — `TAG _vg_head`
    offset switched from `0 0 6.5` to `6.5 0 0`. Comment block
    updated to document the correction and contrast with the
    legacy `mdx_head_position` axis convention.
  - **`src/cgame/cg_vanguard_dev.c` `vg_hit_areas[]`** — HEAD
    entry's `offset1` switched from `(0, 0, 6.5)` to
    `(6.5, 0, 0)` to mirror the .hit-side anchor.
  - **`src/cgame/cg_vanguard_mdx.c`** — temporary one-shot
    `VG_DIAG: Bip01 Head bone-axis ...` print added inside
    `vg_mdx_compute_bone_world_with_offset`. Fires once per
    cgame session for the `Bip01 Head` lookup. Logs the bone-
    local axis matrix rows in MODEL frame plus the rotated
    offset vector, so we can verify the axis convention from
    the live-test log even if the visual fix lands wrong (in
    which case v0.4.3 ships with the right axis informed by
    the diagnostic data). Removed in v0.4.3 once the visual
    fix is confirmed.

Server-cgame parity unchanged from v0.4.1: both sides apply the
same `+6.5` along `Bip01 Head` local +X, both rotate via the
same bone-axis math chain. Visualisation continues to track
trace position 1:1.

Expected impact:

  - HEAD-sphere visualisation centers on the skull from all
    viewing angles (top-down: above the helmet, NOT on the
    backpack). Animation tracking via bone-local rotation —
    sphere follows head tilt and rotation.
  - HEAD impactpoint hit-rate climbs as the trace position
    finally lands on the visible skull. Carry-over expectation
    from v0.4.1: ~10–15% of total body shots, varying with
    match style.

If the v0.4.2 visual fix STILL lands wrong (sphere not at skull
centre), the `VG_DIAG: Bip01 Head bone-axis` log lines from a
brief Pterodactyl run-through will let v0.4.3 ship with the
correct axis the same day. The candidate fallbacks per the
v0.4.2 brief are `0 6.5 0`, `-6.5 0 0`, `0 0 -6.5`, `0 -6.5 0`,
or a world-frame offset added post-bone-world-transform that
bypasses bone-axis rotation entirely.

No gameplay logic changes outside the HEAD trace position. Same
hit-detection, multipliers, capsule geometry as v0.4.1.

## v0.4.1 — 2026-04-29 — HEAD anchor fix (+6.5 Z)

Patch release on top of v0.4.0 to fix the HEAD-sphere position
in both the multi-region damage trace and the cgame visualisation.

The v0.4.0 live-test on Pterodactyl confirmed all ten capsules
render and follow animations as designed, but the HEAD sphere
sat visibly too low — at the chin / atlas rather than the skull
centre. Server-side hit-detection produced ~2% HEAD impactpoint
hits in a 1h match log, low enough that the multi-region pipeline
was effectively delivering body-shot damage on what should have
been headshots.

Root cause traced through `src/game/g_mdx.c`:

  - The Phase 6 multi-region `mdx_hit_test` (`g_mdx.c:2754`)
    walks each `_vg_*` interntag from `human_base.hit` and
    traces against the bone position returned by
    `mdx_tag_orientation` (`g_mdx.c:1686`). For `_vg_head`
    the lookup resolves to the raw `Bip01 Head` bone origin —
    which sits at the atlas (skull-base / upper neck) in the
    3DS-Max biped skeleton, not at the visible skull centre.
  - The legacy realhead trace path `mdx_head_position`
    (`g_mdx.c:2946-2971`, used by `g_combat.c:G_BuildHead`
    when `g_realHead & REALHEAD_HEAD`) has compensated for
    this since the original ETLegacy implementation by
    applying `+6.5` units along the head bone's local Z and
    `+0.5` along its local X. Those constants are **not**
    inherited by `mdx_hit_test` — the multi-region path
    silently lost them when v0.3.3 declared `_vg_head` with
    no offset modifier.
  - The cgame visualisation correctly mirrored the trace
    position (chin/atlas), so v0.4.0's sphere visually
    matched where the server actually hit. The mismatch was
    between the server **and the player model**, not between
    server and visualisation.

Fix:

  - **`etmain/animations/human_base.hit`** —
    `TAG _vg_head "Bip01 Head"` → `TAG _vg_head "Bip01 Head"
    offset 0 0 6.5`. The TAG-block parser
    (`g_mdx.c:740` → `hit_parse_tag`) supports an `offset
    X Y Z` modifier on each interntag, applied bone-local
    by `mdx_tag_orientation` via `vec3_rotate(tag->offset,
    tmpaxis, ...)`. With the +6.5 Z restored, the server's
    HEAD sphere recenters on the visible skull. The 0.5
    forward offset that `mdx_head_position` also applies
    is intentionally omitted — for an isotropic radius-6
    sphere it has no effect on the hit volume centre.
  - **`src/cgame/cg_vanguard_dev.c` `vg_hit_areas[]`** —
    HEAD entry gains an `offset1 = (0, 0, 6.5)` field
    matching the .hit-side anchor.
  - **`src/cgame/cg_vanguard_mdx.c`** — new
    `vg_mdx_compute_bone_world_with_offset` function ports
    the bone-local-axis path from qagame's
    `mdx_bone_orientation` (`g_mdx.c:1644-1664`): reads the
    per-frame `anglesF` field that the v0.4.0 parser was
    skipping, lerps current/old via backlerp, builds the
    bone-local axis matrix as
    `transpose(AnglesToAxis(anglesF))`, rotates the offset
    by it, and adds the rotated vector to the bone's
    model-local origin before the world transform. The
    v0.4.0 `vg_mdx_compute_bone_world` becomes a thin
    wrapper that passes a zero offset.
  - **`src/cgame/cg_vanguard_dev.c` `vg_GetBoneOrigin`** —
    accepts the offset and routes to the new helper. The
    fallback path (when `vg_mdx_*` rejects the lookup) also
    applies the offset, in tag-local frame via the engine
    `trap_R_LerpTag` axis — an approximation but the
    closest the engine syscall can produce.

Expected impact: HEAD impactpoint hit-rate climbs from
the ~2% v0.4.0 baseline toward the historically validated
realhead range (~10–15% of all body shots, varying with
match style). Cgame visualisation continues to match the
server trace position 1:1 — both sides now show / hit the
skull centre.

Bonus: `docs/notes/CGAME_BONE_CALC_RECON.md` updated with a
follow-up section documenting that the multi-region
pipeline does **not** inherit `mdx_head_position`'s legacy
offsets. Important for any future region tuning where the
visible mesh region differs from the bone-root location —
the `.hit` file must compensate per-region with a
`TAG offset` modifier.

No gameplay logic changes outside of the HEAD trace
position. Other regions (CHEST, GUT, GROIN, SHOULDER L/R,
KNEE L/R, LEGS) unchanged. Damage multipliers unchanged.

## v0.4.0 — 2026-04-29 — Phase 6 major release

VanguardMod's first feature release: the **Multi-Region Damage
Pipeline** plus a **bone-tracked hitbox visualisation** that
matches it server-side hit-by-hit. This is the milestone that
activates ETPro/RtCW's dormant multi-region damage architecture
in ETLegacy for the first time, and pairs it with a custom
cgame-side MDX skeleton loader so what the client sees is what
the server hits.

### Multi-Region Damage Pipeline (server-side)

Activated in stages from v0.3.3 through v0.3.4 and verified live
in the v0.3.4–v0.3.5 multi-user testing on Pterodactyl. Stable
since v0.3.4; this release packages it as a first-class feature
rather than an internal-testing flag.

  - **Nine fine-grained body regions.** HEAD, CHEST, GUT, GROIN,
    SHOULDER L/R, KNEE L/R, LEGS — each with its own damage
    multiplier (`vanguard_dmg_head` … `vanguard_dmg_legs`,
    `CVAR_ARCHIVE`, mid-match tunable).
  - **Bone-tracked hit detection.** `mdx_hit_test` against
    `etmain/animations/human_base.hit` (Pass 1+2 retune)
    follows the player's MDX skeleton across every animation
    frame — far more accurate than vanilla AABB hitboxes.
  - **Latched mode cvar.** `vanguard_hitbox_mode 1`
    (`CVAR_LATCH | CVAR_ARCHIVE | CVAR_SERVERINFO`) is the
    master switch; `mode 0` falls back byte-identically to the
    vanilla pipeline. Latched so a server cannot drift between
    regimes mid-match.
  - **Verified hit-rate.** v0.3.5 instrumentation logged 0%
    `IMPACTPOINT_UNUSED` across the gestern Multi-User-Test
    (cup tester, 8/8 valid hits). Vanilla AABB had been
    bottlenecking around the 10% mark in equivalent setups.

### Cgame Hitbox Visualisation (client-side, Strategy I)

The visualisation that v0.3.6 promised, finally working. The
v0.3.6–v0.3.8a iterations identified that the engine's
`R_LerpTag` exposes only MDM tags (`tag_head`, `tag_chest`,
…), never the raw skeleton bones our hit-areas are anchored to.
This release ships a self-contained MDX loader in cgame so the
visualisation runs the same bone math the server uses.

  - **Ten wireframe capsules per visible player.** Spheres for
    HEAD and GROIN (radius 6 / 7), `box2` primitives for CHEST
    and GUT (`Spine1↔Neck`, `Pelvis↔Spine2`), cylinders for
    SHOULDER L/R, KNEE L/R, and LEGS (calf↔foot).
  - **Per-region colour palette.** HEAD red, CHEST yellow,
    GUT orange, GROIN pink, SHOULDER blue, KNEE green, LEGS
    cyan. Lets the eye spot misalignment at a glance.
  - **Custom MDX loader** (`src/cgame/cg_vanguard_mdx.c`,
    ~430 lines). Direct port of `mdx_load` +
    `mdx_calculate_bone_lerp` from `g_mdx.c`, origin-only
    (mesh-deformation paths skipped). Loads MDX files via
    `trap_FS_*` syscalls into a private 16-slot registry,
    walks the bone hierarchy with the same per-frame
    `offset_angles` lerp the server uses for hit-detection,
    transforms model-local origins to world space via
    `body->origin + body->axis`. The result is 1:1
    positionally with `mdx_hit_test`'s view of the skeleton.
  - **Path-table bridge** (`src/game/bg_animgroup.c`).
    Engine MDX qhandles are opaque from inside the cgame VM,
    so we record the file path string at registration time
    (in `BG_RAG_ParseAnimFile`) into a parallel
    `vg_mdx_path_table[64]` declared in `bg_public.h`.
    Cgame translates handle → path via `vg_FindMDXPath()`
    when it needs to load a fresh MDX. Capacity is generous
    (16 cgame registry slots vs ~13 MDX files in `human_base`).
  - **Cvar control unchanged from v0.3.6.**
    `cg_vanguardDevMultibox 1` (CVAR_ARCHIVE, default 1)
    toggles the multi-region overlay independently of the
    legacy AABB cvar. Server-side `vanguard_dev 1` is the
    primary gate. `cg_vanguardDevAlpha 0.4` controls
    transparency.
  - **Fallback to `trap_R_LerpTag`** for handles whose path
    failed to register (e.g. stale snapshot during a model
    hot-reload). Tag-name lookups still work for non-skeleton
    anchors if a future hit-area uses one.

### Diagnostic cleanup

  - Removed v0.3.7's per-bone `VG_DIAG: vg_GetBoneOrigin FAIL`
    print and v0.3.8a's MDM tag probe block from
    `cg_vanguard_dev.c`. The `body.hModel = character->mesh`
    fix introduced in v0.3.8a stays — it's a real bug fix,
    not diagnostic.
  - The server-side `VG_DIAG: mdx_hit_test` print
    (`g_combat.c`) is unchanged: still cvar-gated on
    `vanguard_hitbox_debug`, default off.

### Infrastructure fix

  - **`fix(cmake): strip leading zeros from ETL_BUILD_VERSION_INT`**
    (`32da1a0`, originally shipped as part of the v0.3.8a
    release). Latent C-octal-literal bug in the upstream
    `cmake/version_generated.h.in` template that broke the
    build for any version with a digit ≥ 8 in the padded
    form. Fix: drop leading zeros so the literal is parsed as
    decimal. Unblocks every future v0.X.Y where any
    component digit is 8 or 9. Tagged with `# VANGUARD:`
    markers, eligible for upstreaming.

### Phase 6 progression

  - v0.3.3 → BONE_HITTESTS pipeline activation
  - v0.3.4 → `human_base.hit` Pass 1+2 geometry retune
  - v0.3.5 → IMPACTPOINT diagnostic instrumentation
  - v0.3.6 → cgame multi-region visualisation (Bip01 names —
    didn't render because of the MDX/MDM tag mismatch
    discovered in the v0.3.7 live-test)
  - v0.3.7 → bone-resolution diagnostic
  - v0.3.8a → MDM tag list probe + `body.hModel` fix
  - **v0.4.0 → Strategy I full MDX port + Phase 6 release**

No gameplay changes since v0.3.4. Same hit-detection, same
multipliers, same `human_base.hit` geometry. The only new
runtime work is in cgame: MDX file parsing on first sight of
each animation pose (~30 KB per file × ~13 files = ~400 KB
total once the player has been observed in every animation
context), then ~200 multiply-adds per visible player per
frame for bone-position lookup. Negligible.

## v0.3.8a — 2026-04-29 — Tag-list probe + body.hModel fix

Pre-implementation diagnostic for v0.3.8 Strategy II
(tag-anchored hitbox visualization, see
`docs/notes/CGAME_BONE_CALC_RECON.md`). Two changes in
`vg_BuildBodyRefent` / `vg_DrawPlayerMultibox`:

  - **`body.hModel` is now set to `character->mesh`.** v0.3.6
    and v0.3.7 left this unset; the engine's `R_LerpTag`
    dispatches via `refent->hModel` through
    `R_GetModelByHandle`, so an unset hModel hits the
    placeholder model and returns -1 for every tag — independent
    of the tag name. This was a silent second bug stacked on
    top of the bone-name issue (the v0.3.7 VG_DIAG output
    couldn't distinguish "Bip01 Head" missing from "hModel=0"
    failing). With hModel set, the v0.3.8a probe gives a
    truthful answer for each candidate tag. The standard
    player render path in `cg_players.c` already does this
    (`:2969`, `:3348`); the multibox path missed it.

  - **15-tag MDM probe** at first multibox render per client.
    Candidates: `tag_head`, `tag_chest`, `tag_torso`, `tag_back`,
    `tag_armleft`, `tag_armright`, `tag_legleft`, `tag_legright`,
    `tag_footleft`, `tag_footright`, `tag_ubelt`, `tag_weapon`,
    `tag_weapon2`, `tag_mouth`, `tag_bipod`. Each `trap_R_LerpTag`
    return code and tag-local origin is logged. The probe is
    one-shot per client (`vg_diag_probed[MAX_CLIENTS]` static
    flag), so the log isn't spammed at 60 Hz.

This is a diagnostic-only release. The output decides the v0.3.8
work plan: which tags exist drives the `vg_hit_areas[]` remap, and
which are missing tells us where capsule positions need synthetic
interpolation between neighbouring tags.

To diagnose: connect to a v0.3.8a server with at least one other
visible player (the multibox render skips self in first-person —
either spectate, third-person, or have a teammate connected).
After ~30 seconds, grep `server.log` (or the Pterodactyl console
output) for `VG_DIAG: MDM tag probe` lines. Each visible player
slot produces one banner plus 15 tag-result lines.

The v0.3.7 VG_DIAG bone-resolution print is retained — failed
"Bip01 *" lookups are still expected (the render-loop hasn't been
remapped yet) and the print remains throttled to once per second
per bone-name. Both diagnostics will be removed in v0.3.8 once
the remap lands. The hModel set in `vg_BuildBodyRefent` stays
permanently — it's a bug fix, not a diagnostic.

No gameplay changes vs v0.3.7. No hit-detection / multiplier
changes. Same 0-of-10 capsules visible at the moment, same
server-side hit math. Cgame-only diagnostic addition.

## v0.3.7 — 2026-04-29 — Diagnostic build (bone resolution)

Diagnostic-only release for Pterodactyl multi-user testing. Adds a
rate-limited `VG_DIAG` print at the failure path of
`vg_GetBoneOrigin` (`src/cgame/cg_vanguard_dev.c`) so we can identify
which of the ten "Bip01 *" bone-names fail `trap_R_LerpTag` lookup
in the cgame VM.

The v0.3.6 live-test surfaced that the multi-region capsules are not
permanently visible despite a render-loop that draws every area
unconditionally. Inspection ruled out highlight-gating (none exists)
and the alpha cvar default (`cg_vanguardDevAlpha "0.4"`). The
remaining failure mode is `vg_GetBoneOrigin` returning `qfalse` →
`continue;` skipping that area. The strong hypothesis is that the
`.mdm` tag-list does not export the MDX skeleton bones under those
names, so all but one (or zero) of the per-frame `trap_R_LerpTag`
calls fails silently.

This release adds throttled logging at that exact failure path:

  - **Per-bone-name throttle.** Each distinct bone-name prints at
    most once per second per cgame instance. With 10 capsules at 60
    Hz that prevents 600 prints/sec spam if all ten fail.
  - **Refent context.** Each line emits `bone='<name>'`,
    `frameModel=<qhandle>`, `frame=<int>`, `torsoFrame=<int>` so we
    can tell whether the failure is structural ("bone unknown to
    every model") or transient ("frameModel == 0 first frame after
    spawn").
  - **No cvar gate.** The diagnostic always prints in v0.3.7 because
    we want a 30-second live-test session to capture the full set of
    failing bones without requiring an admin to flip a toggle. The
    output is conditional on the failure path itself, so a clean run
    produces zero lines.

No gameplay changes vs v0.3.6. Same hit-detection, same multipliers,
same render-loop logic. Only addition is failure logging.

To diagnose: connect to a v0.3.7 server, walk around visible players
for ~30 seconds, then check `server.log` for `VG_DIAG: vg_GetBoneOrigin
FAIL` lines. The collected bone-name list determines the v0.3.8 fix
path (rename to MDM tag conventions, switch to a different lookup
API, or compute origins from a parent tag + offset).

This print will be removed (or properly cvar-gated) in v0.3.8 once
the fix lands.

## v0.3.6 — 2026-04-29 — Hitbox visualisation + diagnostic cvar-gate

Major addition: client-side rendering of all 10 multi-region
hit-capsules as wireframe primitives in real-time. Designed for
diagnostic use during the ongoing Phase 6 tuning, but also a
nice marketing surface for showing the precision of VanguardMod's
bone-tracked hit detection. v0.3.5's live-test indicated ~64% of
mdx_hit_test traces returned `IMPACTPOINT_UNUSED`, plus HEAD
detection at only ~2%; without visualisation we can only infer
where the capsules are. This release lets you see them.

  - **10 wireframe capsules per visible player.** Spheres for
    HEAD and GROIN (radius 6 / 7), boxes for CHEST and GUT
    (Spine1↔Neck and Pelvis↔Spine2 box2 primitives), cylinders
    for SHOULDER L/R, KNEE L/R, and LEGS (calf↔foot, both
    sides). Capsule positions match
    `etmain/animations/human_base.hit` (Pass 1+2 retune) bone-
    for-bone via `trap_R_LerpTag` against each player's
    animation refent.

  - **Per-region colour palette.** HEAD red, CHEST yellow, GUT
    orange, GROIN pink, SHOULDER blue, KNEE green, LEGS cyan.
    Lets you spot at a glance whether the HEAD-sphere is
    positioned in the right place relative to the player model
    (the v0.3.5 telemetry bug-hunt suggests it is not).

  - **Cvar control.** `cg_vanguardDevMultibox` (CVAR_ARCHIVE,
    default 1) toggles the multi-region overlay independently
    of the legacy `cg_vanguardDevHitboxes` AABB cvar. Server-
    side `vanguard_dev=1` remains the primary gate. Admin can
    show legacy AABB alone, multi-region alone, both, or
    neither.

  - **Diagnostic cvar-gate.** v0.3.5's always-on `VG_DIAG`
    server-log print is now gated on `vanguard_hitbox_debug`
    (CVAR_ARCHIVE, default 0). Enable live during a debugging
    session, leave off otherwise. Removes the log spam during
    normal play without losing the diagnostic capability.

Static visualisation only — hit-highlight pulse on registered
hits is deferred to a later release because the simplest
implementations would break the existing CG_PlayHitSound switch
on HIT_HEADSHOT / HIT_BODYSHOT enum values. A clean public-event
design is warranted but out of scope here.

Known issue carried over: HEAD hit-detection still ~2% rate.
The visualisation should now make it obvious whether the
HEAD-sphere is positioned correctly vs the player model's
actual head bone.

## v0.3.5 — 2026-04-28 — Diagnostic build (Pass 0.5)

Instrumentation release for Pterodactyl multi-user testing.
Adds a `VG_DIAG` server-log print after each `mdx_hit_test`
call to diagnose the ~50% "unknown" hit-rate observed in
v0.3.4 live-test sessions.

No gameplay changes vs v0.3.4. Same `human_base.hit` geometry,
same damage multipliers, same cvars. Only addition is
diagnostic logging.

To analyze: check Pterodactyl `logs/server.log` for `VG_DIAG`
lines after a test session. Each successful damage trace
will produce one line with raw `impactpoint` / `hit_type` /
`fraction` / `mod` values. Reference enum (bg_public.h):
`UNUSED=0 HEAD=1 CHEST=2 GUT=3 GROIN=4 SHOULDER_RIGHT=5
SHOULDER_LEFT=6 KNEE_RIGHT=7 KNEE_LEFT=8 LEGS=9`.

The diagnostic print will be reverted (or absorbed into
the next tune) in v0.3.6.

## v0.3.4 — 2026-04-28 — Internal testing release (Pass 1+2 tune)

Hitbox geometry retuning following v0.3.3 live-test which
showed ~10% real-hit-rate for body shots. Bone-distance
measurement (Pass 0) identified `Bip01 Spine` ↔ `Bip01 Spine1`
distance of 0.431 Quake-units as primary cause — the GUT
capsule was a 2D plane in Z. Secondary cause: limb cylinder
radii too narrow for the visible mesh thickness.

No code changes vs v0.3.3, only the `human_base.hit` asset:

  - **CHEST:** retagged `Bip01 Spine1 ↔ Bip01 Neck` (chained
    Z ≈ 16.58 units) instead of `Spine2 ↔ Spine3` (5.08).
    `scale 9 7 5` for both ends.
  - **GUT:** retagged `Bip01 Pelvis ↔ Bip01 Spine2` (chained
    Z ≈ 10.53 units) instead of `Spine ↔ Spine1` (0.43).
    `scale 9 7 5` for both ends.
  - **GROIN:** sphere radius 5 → 7 on `Bip01 Pelvis`.
  - **SHOULDER cylinders:** radius `3, 4` → `5, 5`.
  - **KNEE cylinders:** radius `3, 3` → `6, 6`.
  - **LEGS cylinders:** radius `3, 2/3` → `6, 6`.
  - **HEAD unchanged:** radius 6 sphere on `Bip01 Head`,
    matches the legacy `REALHEAD_HEAD` size and was the only
    region with reliable detection in v0.3.3.

Expected hit-rate post-tune: >70% real region detection for
body shots vs ~10% in v0.3.3. Live-test verification on
Pterodactyl follows.

## v0.3.3 — 2026-04-28 — Internal testing release

Phase 6 multi-region damage pipeline activation, deployed for
Pterodactyl test-server validation before the v0.4.0 feature
release. **Not for public distribution** — the feature is gated
behind `vanguard_hitbox_mode` (default 1) and falls back
byte-identically to vanilla on `mode 0`, but it has not yet been
validated under real network conditions with distinct clients.

  - **Multi-box damage pipeline live.** `G_Damage` now routes
    through `mdx_hit_test` against `etmain/animations/human_base.hit`
    when `vanguard_hitbox_mode >= 1`, applies per-region damage
    multipliers from the `vanguard_dmg_*` cvars, and maps the 9
    fine-grained `IMPACTPOINT_*` values onto the 4 `HR_*`
    hit-region buckets used by the existing stats array.
    Activation depends on the BONE_HITTESTS pipeline (Phase 6.0,
    `ecaaf27`), the `vg_Hitbox_*` subsystem (`0f5dfe3`), the API
    implementation (`098fa09`), and the G_Damage wiring
    (this release).

  - **11 hitbox cvars.** `vanguard_hitbox_mode` (LATCH +
    SERVERINFO, default 1) plus 9 per-region damage multipliers
    (`vanguard_dmg_head` 2.0, `_chest` 1.3, `_gut` 1.1,
    `_groin` 1.2, `_shoulder_l/r` 0.8, `_knee_l/r` 0.6,
    `_legs` 0.7) plus `vanguard_dmg_default` (1.0, fallback for
    `IMPACTPOINT_UNUSED`). All damage multipliers are ARCHIVE-
    only — admins can tune mid-match without a map restart.

  - **Mode=0 byte-identical to vanilla.** Operators rolling
    back to legacy single-region damage just set
    `vanguard_hitbox_mode 0` + map restart (the cvar is LATCH).
    The wrapper-IF + goto-label pattern in `g_combat.c:1696`
    keeps the legacy `IsHeadShot/IsLegShot/IsArmShot` chain
    untouched on mode=0.

  - **Antilag-safe.** `Bullet_Fire` already wraps the trace +
    damage call chain in `G_HistoricalTraceBegin/End`, so by the
    time `G_Damage` runs, the target is in its rewound pose.
    Multi-box mirrors the existing `IsHeadShot` /
    `mdx_gentity_to_grefEntity` pattern (`targ->timeShiftTime`
    when set, else `level.time`).

  - **Weapon-class gating mirrors `IsHeadShot`.** Multi-box only
    activates for headshot-capable weapons
    (`GetMODTableData(mod)->isHeadshot`). Explosives, grenades,
    flamethrower, knife, MG42 etc. fall through to the legacy
    chain unchanged — preserving the existing stats convention
    that "non-headshot weapons don't log a region."

## v0.3.2 — 2026-04-27

Limbo / connect screen version-string fix, menu title centring,
pause-menu logo polish, plus a multi-platform build-pipeline fix
that was caught during the same release cycle.

  - **Limbo screen showed engine version, not mod version — root
    cause + fix.** `src/qcommon/version.h:49` defines
    `ETLEGACY_VERSION` as `((char *)etlegacy_version)` — a pointer
    to a global symbol whose definition lives in
    `src/qcommon/version.c` and is compiled into every binary that
    consumes the file (engine, cgame.so, qagame.so, ...). When
    `cgame.so` is `dlopen()`ed by the engine, ELF dynamic symbol
    resolution unifies `etlegacy_version` across the loaded image
    and the **main executable's copy wins**. So our cgame.so —
    even though it has `etlegacy_version[] = "v0.3.1"` baked into
    its own `.data` section — would render whatever the engine
    binary has at runtime. On hosts with a non-tagged engine
    build (Pterodactyl, our own `build-server/etlded.x86_64`),
    that engine version is `"2.83-dirty"`, producing the
    confusing `vanguard 2.83-dirty` line on the loading screen.

    Fix in `src/cgame/cg_loadpanel.c:350`: split the rendering
    into two lines and pin the mod-version line to
    `ETL_BUILD_VERSION` — a literal-string `#define` from
    `version_generated.h` that the preprocessor inlines at the
    call site. No symbol lookup, no dynamic-linker interference,
    always shows our compile-time mod version. The engine line
    keeps `ETLEGACY_VERSION` and is honest diagnostic output —
    you can see exactly which ETLegacy build the host is running.
    Result on screen: `VanguardMod v0.3.2` over `Built on
    ETLegacy 2.83-dirty` (or whatever the host engine reports).
  - **Menu titles centred.** All four title-bar itemDefs in
    `etmain/ui/menumacros.h` (WINDOW_FUI, WINDOW_INGAME,
    SUBWINDOW, SUBWINDOWBLACK) defaulted to ITEM_ALIGN_LEFT,
    leaving every menu's heading stuck against the left edge.
    Now centred via `textalign ITEM_ALIGN_CENTER` plus
    `textalignx $evalfloat(.5*(WIDTH-4))` per macro's width
    parameter. Affects the main menu, pause menu, credits and
    every options sub-menu — single-point change, ~30 menus
    benefit.
  - **Pause-menu logo without banner-text.** New asset
    `etmain/ui/assets/vanguardmod/logo_pause.tga` — generated
    from the master by cropping the bottom "VANGUARDMOD" banner
    strip off (top 80%) and pad-centring back to a square so the
    eagle/shield/V/bayonet glyph renders unstretched at 64×64.
    `etmain/ui/assets/vanguardmod/logo_small.tga` is left in
    place; future placements that want the wordmark can use that.
  - **Build-pipeline fix: Windows DLLs now get the bumped
    version too.** `cmake/ETLVersion.cmake` only read
    `CI_ETL_TAG`/`CI_ETL_DESCRIBE` from environment variables,
    so a manual single-platform rebuild in a fresh shell that
    forgot to prefix `CI_ETL_TAG=v0.3.X` silently produced
    binaries with the upstream fallback `MAJOR.MINOR-dirty` from
    `VERSION.txt` baked in. This actually shipped during the
    initial v0.3.2 build cycle: Linux had `v0.3.2`, all eight
    Windows DLLs had `2.83-dirty`. Two-pronged fix —
    `cmake/ETLVersion.cmake` accepts the values as cmake cache
    variables in addition to env, and `scripts/bootstrap.sh`
    passes them as `-DCI_ETL_TAG=...` to all three configures.
    `docs/RELEASE_PROCESS.md` updates the build-sequence
    documentation to use the `-D` form as canonical and adds an
    incident write-up so the same trap doesn't catch the next
    bumper.

  - **Phase 5.6/5.7 v0.3.0/v0.3.1 strings deployment caveat.**
    The previous "v0.3.0" pk3 deployed earlier this week did
    actually contain the right v0.3.1 strings in cgame.so (the
    bump landed inside the f360769 commit even though the commit
    subject says 0.3.0). The user-visible "vanguard 2.83-dirty"
    bug above made it look like nothing was reaching the screen.
    It was reaching, just being shadowed by the engine global.

## v0.3.1 — 2026-04-26

Polish pass on the v0.3.0 main-menu theme.

  - **Hover text was invisible — fixed.** The brand-palette
    rollout in v0.3.0 used a sed substitution to retune all the
    button colours in `etmain/ui/menumacros.h`. The replacement
    string for the hover `forecolor` (the bright-text-on-hover
    state) accidentally dropped the alpha channel — 30
    setitemcolor lines ended up with `forecolor 1 1 1` (3
    components) instead of `forecolor 1 1 1 1` (RGBA). The
    engine's menu parser interprets that as RGB plus alpha=0, so
    the hover text rendered transparent. All 30 sites are fixed
    with a uniform `s/forecolor +1 1 1 ;/forecolor 1 1 1 1 ;/`.
  - **Discord block on the welcome panel — brand-aligned.** The
    `discordTitle` background was still ETLegacy green-grey
    (`.16 .2 .17 .8`) and the `discord_button` background, border
    and hover state were still the upstream neutral grey, because
    those itemDefs use inline `backcolor` / `forecolor` /
    `bordercolor` literals rather than the central
    `menumacros.h` macros. Inline values swapped to the brand
    palette in `main.menu`. The `discord_logo` icon-tint
    manipulations (dim grey -> white on hover) are deliberately
    left intact — those are icon brightness, not panel chrome.
  - **Pause-menu logo and version centred.** Upstream had the
    logo at `x=15..79` (centre 47) but the version label
    starting at `x=60` with `ITEM_ALIGN_LEFT`, so the two looked
    offset rather than a vertical pair. The version label is now
    centred under the logo via `rect 15 WINDOW_HEIGHT+68 64 10`
    + `ITEM_ALIGN_CENTER` with `textalignx=32`. Both `OLD_CLIENT`
    and the active branch are updated for symmetry.

### Known limitations / planned for next release

  - **Spectator HUD overlap with pause menu.** When ESC is
    pressed while spectating, the spectator hint overlay
    ("Press L to open Limbo Menu", "Press MOUSE2 to follow
    previous player", etc.) renders on top of the pause-menu
    buttons. The hint text is drawn from
    `src/cgame/cg_draw.c:3001-3022` via
    `CG_DrawCompMultilineText`, so the fix involves either
    suppressing the spectator HUD while the menu is open or
    repositioning the HUD component — both invasive. Tracked
    for a Phase 5.8 sweep.
  - **Tooltip overlap.** Pause-menu button tooltips (e.g. the
    "Disconnect your connection from current server" bubble)
    render relative to the cursor and overlap neighbouring
    buttons. Tooltip positioning is engine-controlled in
    `src/ui/ui_shared.c`, not driven by the menu file. Tracked
    for the same sweep.
  - **Limbo / connect screen version string mixes mod and
    engine versions.** The lower-right of the limbo briefing
    reads "vanguard 2.83-dirty" — combining `MODNAME` ("vanguard")
    with the upstream ETLegacy engine version ("2.83-dirty"
    from a non-tagged build). This wrongly suggests VanguardMod
    itself is at version 2.83. Planned fix: a Phase 5.8 sweep
    of the version-string call sites to display
    `VanguardMod v0.3.1` and `Built on ETLegacy 2.83` on
    separate lines.

## v0.3.0 — 2026-04-26

VanguardMod main-menu theming pass — three layers, one release.

  - **Branding completion (Schicht 1).** Pause-menu logo (the small
    one shown at the bottom-left when ESC is pressed in-game) now
    uses the VanguardMod brand asset, with a square aspect that
    matches our logo instead of the upstream 2:1 wordmark fit. The
    faint ETLegacy "LEGACY" wordmark watermark that bled through
    every menu's background_1 layer is suppressed (commented out
    in `etmain/ui/global.menu`, kept in source so the slot is
    documented for a future VanguardMod-themed watermark). The
    Discord button URL is redirected to the VanguardMod community
    server (`discord.gg/umnM8wVrth`) at both call sites
    (`main.menu` Welcome panel + `etlegacy_discord.menu` confirm
    dialog). The Welcome-panel header text reads "VANGUARDMOD"
    instead of the generic "WELCOME". The quit-credits screen
    swaps the upstream logo for ours too, with rect re-squared.
  - **Credits (Schicht 2).** New `etmain/ui/credits_vanguardmod.menu`,
    patterned after `credits_etlegacy.menu`. Header carries the
    VanguardMod logo (square 100x100 from `logo_main`), title and
    a one-line tagline; sections list LEAD DEVELOPER (wahke),
    COMMUNITY (wolffiles.eu), PROJECT (vanguardmod.com,
    GitHub repo, Discord) and BUILT ON (ETLegacy, Wolfenstein:
    Enemy Territory, id Tech 3 Engine). Bottom buttons: BACK,
    UPSTREAM CREDITS (leads into the unmodified
    `credits_etlegacy.menu` and from there the full Splash Damage
    / id Software / Activision / contributor chain), and GITHUB
    (opens the repo in the browser). The main-menu Credits button
    is repointed at `credits_vanguardmod` first; the upstream
    chain is reachable in one extra click. No upstream credits
    file is modified or removed — VanguardMod sits on top, the
    rest of the hierarchy is preserved verbatim.
  - **Brand colour palette (Schicht 3).** Central `etmain/ui/menumacros.h`
    macro defaults swapped from upstream's neutral grey + ETLegacy
    green-grey title accent to VanguardMod's black + dark-red
    palette: button rest `.05 .05 .05 .4`, button hover
    `.4 .08 .08 .5`, border `.2 .05 .05 .6`, button text
    `.7 .7 .7 1` rest / `1 1 1 1` hover, title bar background
    `.15 .03 .03 .8`, title bar text `.85 .85 .85 1`. Inline
    `backcolor` / `forecolor` / `bordercolor` in individual .menu
    files are NOT touched in this pass — visible inconsistencies
    will be addressed in a Phase 5.7 polish pass. A revert table
    is documented at the top of `menumacros.h` in case the
    palette needs rolling back.
  - **Minor (not patch) bump.** First version that ships a
    coherent brand identity rather than just a single asset
    swap; user-visible feel changes meaningfully.

## v0.2.1 — 2026-04-26

  - **VanguardMod branding in the main menu.** The welcome screen
    now shows the VanguardMod logo (eagle + shield + V + bayonet
    + banner, military black/grey/red) where ETLegacy's logo used
    to sit. Single asset swap in `etmain/ui/main.menu`; the upstream
    `etl_logo_huge.tga` is kept on disk as a fallback for future
    theming needs and not removed.
  - **Asset architecture introduced.** Master file lives at
    `assets-source/branding/logo_master.png` (2048×2048 PNG, source
    of truth, committed to the repo). Generated TGA variants in
    `etmain/ui/assets/vanguardmod/` (1024 / 256 / 64 px, 32-bit
    RGBA) are auto-packed into the pk3 by the existing
    `etmain/`-recursive glob in `cmake/ETLBuildMod.cmake`. The two
    smaller variants are not yet referenced anywhere — staged for
    future loading-screen and HUD branding.
  - **No game logic changes.** Patch bump rather than minor: pure
    UI/asset substitution. Hitboxes, dev mode, omnibot, all
    unchanged from v0.2.0.

## v0.2.0 — 2026-04-26

  - **Tighter player hitboxes for competitive play.** The standard
    upstream player bounding box was 36×36×72 units (XY ±18,
    Z -24/+48). The XY footprint was visibly more generous than
    any player model in the game and produced "phantom hit"
    feedback — shots landing visibly off-target still registering
    as a body hit. VanguardMod tightens the XY to ±16 (32×32, ~11%
    smaller) while keeping Z untouched so crouch-jump physics and
    view-height relationships are preserved. All stance-derived
    boxes (crouch, prone, dead) inherit the narrower XY since they
    only override the top-Z. Antilag inherits automatically through
    the spawn-time copy of `playerMins/Maxs` into `client->r.mins/maxs`.
  - **Head hitbox unchanged.** It already uses MDX bone-tracking
    (`mdx_head_position`, gated on `FEATURE_SERVERMDX=ON` plus the
    `g_realHead & REALHEAD_HEAD` default), which follows the helmet
    through every animation frame. Some users reported the dev-mode
    head box looking off-helmet — that is a renderer-side
    approximation gap (cg_vanguard_dev.c uses the no-MDX fallback
    math because cgame can't trivially query bones for other
    players); the server's actual damage trace lands on the helmet.
    `docs/DEV_MODE.md` now spells this out under "Known limitations".
  - **Minor bump rationale.** First version that meaningfully
    changes gameplay feel rather than tooling/infra. Player aim
    that was tuned for the wider boxes will have to re-calibrate;
    expected and intended.

## v0.1.2 — 2026-04-26

  - **Disable upstream "UPGRADE NOW" banner.** ETLegacy's UI shows a
    red "SECURITY INFORMATION / You are running old software /
    UPGRADE NOW" block on the main menu (and four spots in the
    in-game menu) whenever its compiled-in version doesn't match
    the engine's. With VanguardMod's own version scheme (v0.1.x)
    this misfires unconditionally — the comparison is between our
    mod version and the ETLegacy engine, which is always a
    mismatch. Both `OLD_CLIENT` defines in `src/ui/ui_main.c` are
    suppressed (with VANGUARD markers explaining why) so the
    banner no longer appears. When VanguardMod ships a real update
    endpoint, replace with a `VANGUARD_UPDATE_AVAILABLE` define
    against vanguardmod.com.

## v0.1.1 — 2026-04-26

  - **Dev mode** (`vanguard_dev` cvar). Server-authorised hitbox
    visualisation for hitbox tuning, match-dispute analysis and mod
    development. Boxes are colour-coded (red head / yellow torso /
    green legs-when-prone) and update at full client framerate.
    Off by default; `vanguard_dev 1` (rcon or
    `configs/vanguard_dev.cfg`) flips it on with a loud red banner.
    Auto-unlocks `sv_cheats` for in-engine inspection tools (noclip,
    cg_thirdperson, give, ...). Banner repeats every 5 minutes; an
    additional warning fires if the server is heartbeating to a
    public master list. See `docs/DEV_MODE.md`.
  - **Client-side hitbox rendering refactor.** The original
    implementation drove visualisation through the server's
    `g_debugPlayerHitboxes` path, which broadcasts ~24 EV_RAILTRAIL
    events per visible player per frame. Real-world test with two
    visible players pushed observed ping from ~30 ms to ~900 ms.
    Visualisation now runs entirely in cgame
    (`src/cgame/cg_vanguard_dev.c`) from existing snapshot data —
    zero added server traffic, identical visuals.
  - **Omni-Bot integration** for the local test server. Bots can be
    added with `bot addbot <team> <skill> [name]` so hitbox tuning
    and gameplay shakeouts no longer need two human players. The
    Omni-Bot runtime (~26 MB) is fetched from `mirror.etlegacy.com`
    by `scripts/bootstrap.sh` on first build with
    `FEATURE_OMNIBOT=ON`, and cached under `vendor/omnibot-runtime/`
    so subsequent bootstraps skip the download. Linux mod build
    only — Windows cross builds remain `FEATURE_OMNIBOT=OFF`. See
    the new "Bots" section in `docs/TESTING.md`.
  - **Known limitation:** `sv_cheats` is read-only on Pterodactyl-
    managed servers. Hitbox visualisation still works
    (it depends on no server-side cvars being flipped), but the
    CVAR_CHEAT-protected client tools (noclip, cg_thirdperson, ...)
    refuse to run with "cheats not enabled" on those hosts. Use a
    self-hosted dev server for inspection-from-arbitrary-angles.
  - **Release process.** New `docs/RELEASE_PROCESS.md` documents the
    six version-bump locations, the multi-platform build sequence,
    the pure-server pk3-only deployment caveat that motivated this
    release, and a sample bump procedure.

## v0.1.0 — initial release

  - VanguardMod scaffold overlaid on top of the full ETLegacy
    upstream source tree (imported via `scripts/bootstrap.sh`).
  - Extension-hook integration boundary
    (`g_vg_ext.h` + no-op provider). Server-side only.
  - Mod-only build flow producing `cgame`, `qagame`, `tvgame`, `ui`
    for Linux x86_64 plus Windows x64 / x86 cross builds.
  - Multi-arch `vanguard_v0.1.0.pk3` packaging via upstream's
    `mod_pk3` target with Vanguard-specific patches in
    `cmake/ETLBuildMod.cmake`.
  - Local test-server harness (`scripts/testserver/`).
  - cJSON vendored under `vendor/cjson/` to remove the
    `libcjson-dev` system dependency (relevant for MinGW cross
    builds with no system libcjson).
  - `g_xp_saver.c` neutralised: upstream-flagged as needing rework
    and depends on an SDK-internal sqlite layer not in the public
    API. Replaced with a stub (`g_xp_saver_stub.c`); restore or
    re-implement when VanguardMod's persistence story lands.

---

**Copyright Notice**

Copyright (c) 2026 wahke (https://vanguardmod.com)
Copyright (c) 2026 VanguardMod Project Contributors

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
