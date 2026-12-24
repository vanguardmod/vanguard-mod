# Installing VanguardMod (Client)

You usually do **not** need to install VanguardMod manually.

When you connect to a VanguardMod server, ETLegacy auto-downloads
the matching `vanguard_vX.Y.Z.pk3` from the server (visible as a
brief "Awaiting downloads…" screen on first connect). The download
is cached in your local game folder and reused on subsequent
connects to any server running the same version.

The same pk3 works on every platform ETLegacy runs on: Linux
(x86_64, 32-bit x86, ARM64, 32-bit ARM), Windows (64- and 32-bit)
and macOS (Intel and Apple Silicon). The game picks the matching
module out of the pk3 automatically.

**Supported ET: Legacy clients: 2.83.x to 2.86.2** (tested against the
official 2.86.2 builds for Linux x86_64 and i386; the mod API of these
versions is identical). Both 32- and 64-bit clients are supported.
v0.19.0 did not work on 32-bit clients (Windows "win-x86", Linux
i386): the game closed right after joining because the menus needed
more menu memory than 32-bit builds had - fixed in v0.19.1. Every start
logs the menu memory use in `etconsole.log`
(`VanguardMod: ui memory pool ... (NN%)`); please attach that line to
bug reports about crashes on joining.

**Unterstützte ET:-Legacy-Clients: 2.83.x bis 2.86.2**, 32- und 64-Bit.
v0.19.0 lief auf 32-Bit-Clients (Windows "win-x86", Linux i386) nicht:
das Spiel schloss sich direkt nach dem Beitreten, weil die Menüs mehr
Menüspeicher brauchten, als 32-Bit-Builds hatten - behoben in v0.19.1.
Jeder Start schreibt den Menüspeicher-Füllstand in die `etconsole.log`
(`VanguardMod: ui memory pool ... (NN%)`); bitte diese Zeile bei
Absturz-Meldungen mitschicken.

The client archive (`vanguard-vX.Y.Z-client.zip`) is provided for
players who want to **pre-stage** the mod — for example, on a
slow connection, on LAN where auto-download is disabled, or when
joining a server right after a release while seeders are still
warming up.

## Manual install

1. Unzip `vanguard-vX.Y.Z-client.zip` somewhere convenient.
2. Inside you'll find a single `vanguard/` directory containing the
   `.pk3`:

   ```
   vanguard/
   └── vanguard_vX.Y.Z.pk3
   ```

3. Copy the `vanguard/` directory into your ETLegacy game folder:

   - **Linux:** `~/.etlegacy/vanguard/`
   - **Windows:** `%APPDATA%\etlegacy\vanguard\`
   - **macOS:** `~/Library/Application Support/etlegacy/vanguard/`

4. Connect to a VanguardMod server. The pk3 hash matches → no
   download needed → no "Awaiting downloads…" screen.

## Verifying the install

In the in-game console (default key: `~`), check:

```
\fs_game vanguard
\dir vanguard
```

You should see `vanguard_vX.Y.Z.pk3` listed.

## Where the auto-downloaded pk3 lives

After your first connection to a VanguardMod server, the .pk3
will be in the same directory listed in step 3 above. You can
delete it any time — the server will re-deliver on next connect.

## Old pk3s and the version in the main menu

ETLegacy keeps every pk3 it ever downloaded and, outside a pure
server (main menu, `sv_pure 0` servers), uses the one whose **name**
sorts last. Up to v0.15.0 the pk3s were named `vanguard_v0.8.0.pk3`,
`vanguard_v0.15.0.pk3`, … and `v0.8.0` (or any `v0.9.x`) sorts after
`v0.15.0` — so an old download made the main menu show the old menus
and an old version in the corner. Since v0.16.0 the name carries
zero-padded numbers (`vanguard_v000.016.000.pk3`), which always sorts
after every older name, so the newest release wins again. If your
main menu still shows an old version, delete every
`vanguard_v0.*.pk3` from the folder above (or all `vanguard_*.pk3`;
the server sends the right one on the next connect).

## Key bindings (v0.15.0)

VanguardMod's own commands can be bound like every stock key:
**ESC → OPTIONS → CONTROLS → VANGUARDMOD**. Click a line (or select
it with the arrow keys / TAB and press ENTER), then press the key.
BACKSPACE clears the line, ESC cancels. A key that already belongs to
another command moves to the new one, exactly as in the stock Controls
menu.

**Only one line is bound by default: the Hider Cam on `F5`** (v0.17.1,
Hide 'n Seek). `F5` is free in both stock layouts; the mod binds it once,
and only when `F5` is still unbound and `vg_hidecam` has no key yet
(`cg_vgHideCamBind` remembers that it tried, so a player who unbinds it
is never bound again). Everything else stays unbound: the mod never takes
a key away from a player, and the Controls menu's DEFAULT button leaves
those lines unbound (and puts the Hider Cam back on `F5`). The
suggestions below use only keys that are free in both stock layouts
(`default.cfg` and the left-handed `default_left.cfg`);
`tests/keybinds/test_keybinds.py` keeps this table honest. Up to v0.17.0
this table suggested `F5` for Active Fun Features; a player who followed
that keeps it (the one-time bind does not touch a bound key) and can put
the Hider Cam on another key in the menu.

| Menu line | Command | Suggested key | Works when |
|---|---|---|---|
| Drop Ammo (Magazine) | `vg_drop clip` | `MOUSE5` | server: `vg_fun_drop` bit 4 |
| Drop Weapon | `vg_drop weapon` | `KP_DEL` | server: `vg_fun_drop` bit 1 |
| Drop Grenade | `vg_drop nade` | `KP_PGUP` | server: `vg_fun_drop` bit 2 |
| Give Adrenaline | `vg_adrenother` | `KP_STAR` | server: `vg_fun_adrenshare` bit 2 |
| Aim Down Sights | `+vg_ads` | - (see below) | server: `vg_fun_ads` (since v0.25.0) |
| Throw Knife | `vg_throwknife` | `MOUSE4` | server: `vg_fun_throwknives` |
| Play Dead | `vg_playdead` | `KP_SLASH` | server: `vg_fun_playdead` |
| Trip Mine | `vg_tripmine` | - | server: `vg_fun_tripmines` (engineers only; the landmine key 7 also cycles to it) |
| Use (Activate) | `+activate` | stock: `F` (left-handed: `ENTER`) | always (stock key) |
| Next Kind of Mine / Smoke | `vg_nextkind` | - | server: `vg_fun_bouncemine`, `vg_fun_gasmine`, `vg_fun_tripmines`, `vg_fun_gasnade`; the Alt Weapon key and the weapon's own key do it as well |
| Active Fun Features | `vg_funinfo` | `PAUSE` | always |
| Dog Tags | `vg_dogtags` | `F6` | server: `vg_fun_dogtags` |
| Killer Cam On/Off | `vg_killercam` | - | your own switch (`cg_vgKillerCam`) |
| Missile Cam On/Off | `vg_missilecam` | - | your own switch (`cg_vgMissileCam`) |
| Hider Cam (Hide 'n Seek) | `vg_hidecam` | `F5` | server: `vg_fun_hns_hidecam` (hiders only; the default key, see above) |
| Admin Menu | `vg_adminmenu` | `F8` | admins only |
| Admin Fun Panel | `vg_adminmenu fun` | - | admins only |
| Admin Results | `vg_adminpanel` | - | admins only |
| Admin Chat | `vg_adminpanel chat` | - | admins only |
| Admin Banners | `vg_adminmenu banners` | - | admins only (v0.16.0) |
| Admin Levels | `vg_adminmenu levels` | - | admins only (v0.16.0) |
| Save Position | `save` | - | server: `vg_mode trickjump` (since v0.21.0) |
| Load Position | `load` | - | server: `vg_mode trickjump` (since v0.21.0) |
| Back to the Start | `tjreset` | - | server: `vg_mode trickjump` (since v0.21.0) |

- **Aim Down Sights needs no key of its own: the right mouse button
  aims too.** The stock Alt Weapon key (`weapalt`, MOUSE2, "Switch to
  Alternate" under Controls, WEAPONS) aims down the sights on weapons
  **without** an alt function you can use - SMGs, the pistols of every
  class but covert ops, a Kar98 / Carbine without a rifle grenade - on
  fun servers that enable it (`vg_fun_ads`). Where the weapon has an alt
  function (scope, rifle grenade, silencer, MG bipod, the knife throw)
  the key stays exactly stock, and on cup servers and servers without
  the feature it always is. The YES / NO line "Aim: Also on Alt Weapon
  Key" (`cg_vgAdsOnAlt 0`) turns this off. Your MOUSE2 bind stays
  untouched; nothing to rebind.
- **Aim Down Sights** (`+vg_ads`, since v0.25.0) is the optional
  key of its own, for players who want ADS on a separate key - also on
  weapons whose alt function MOUSE2 keeps (a covert ops' pistol). No
  default key and no suggestion in the table (MOUSE2 already aims, see
  above). By default the sights stay up while the key is held (both
  keys); "Aim: Toggle Instead of Hold" (`cg_vgAdsToggle 1`) makes one
  press raise them and the next press lower them (sprinting, dying,
  switching the weapon or a server without the feature lower them too).
  Further client settings: `cg_vgAdsSensitivity` (mouse speed while
  aiming, `0` = automatic: the same screen speed as without the zoom)
  and `cg_vgAdsCrosshair` (`0` = the crosshair hides while you aim, the
  sights are the crosshair; `1` = keep it). Details: docs/VG_FUN_MODE.md,
  "Aim down sights".
- The **Hider Cam** line moved from FUN MODE: ACTIONS to INFO AND
  CAMERAS (next to the other cameras) to make room for "Aim: Also on
  Alt Weapon Key"; its key and default (F5) are unchanged.
- Fun-mode keys are bindable everywhere. On a server that has the
  feature off, the server answers with a translated "... is disabled on
  this server" line instead of doing nothing.
- Shove, grenade kicking, body dragging and uniform stealing have no
  command of their own: they use the stock Use (Activate) key, which the
  page repeats for convenience.
- `vg_killercam` and `vg_missilecam` (new in v0.15.0) are client
  commands: without an argument they switch between off and on (both
  missile cameras), `on`/`off` (also `1`/`0`, `an`/`aus`) set the state.
  They print the result, and say so when the server has that camera
  switched off. The choice is stored in `cg_vgKillerCam` /
  `cg_vgMissileCam`.
- Console users can still bind by hand, e.g. `/bind MOUSE5 "vg_drop
  clip"`; the menu shows such binds too.

---

**Copyright Notice**

Copyright (c) 2026 wahke (https://vanguardmod.com)  
Copyright (c) 2026 VanguardMod Project Contributors

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
