# Fast downloads from the game server

[Deutsch](DOWNLOADS.de.md)

Players who miss a map or the mod get it when they join. The engine knows two
ways: from the game server in small pieces (slow, 100 KB/s by default,
`sv_dlRate`), or from a web space (FastDL), which somebody has to set up and keep
up to date. VanguardMod adds a third: **the game server hands the files out
itself, at full speed**. Put a pk3 on the server, done. Nobody has to install
anything; every ET: Legacy and ET 2.60b client can do it.

## Switching it on

```
set sv_allowDownload 1
set vg_download 1
```

That is all when your server has a public address of its own and its port is
open for TCP as well. The service uses **the same port number as the game**: the
game talks UDP, the downloads TCP. Game server hosts usually open both; at home
you forward the port in the router for TCP and UDP.

**To test it**, type `vg_downloads` on the server console. It prints the
address, for example `http://203.0.113.5:27960/vgdl`. Open that address in a
browser on another internet connection (a phone without WLAN): "The VanguardMod
download service works" means that players get through.

## The three choices

| You want | Settings |
|---|---|
| The server itself | `vg_download 1`, and no FastDL set |
| Your FastDL web space | `sv_wwwDownload 1` and `sv_wwwBaseURL "https://..."`. It keeps priority with `vg_download 0` and `1`; `2` uses the server itself although a FastDL is set |
| The normal, slow way | `vg_download 0`, `sv_wwwDownload 0` |

The mod only borrows `sv_wwwDownload` and `sv_wwwBaseURL`: what you had in there
comes back when the service stops.

## Settings

| Cvar | Default | Meaning |
|---|---|---|
| `vg_download` | `0` | 0 = off, 1 = on unless a FastDL is set, 2 = always |
| `vg_download_address` | empty | the address players connect to, `1.2.3.4`, `name` or `name:port`. Empty = found by itself |
| `vg_download_port` | `0` | TCP port, 0 = the number of the game port |
| `vg_download_rate` | `10000` | KB/s for all downloads together, 0 = no limit. 10000 is about 80 Mbit/s and leaves room for the game on a line with 100 Mbit/s |
| `vg_download_rate_client` | `0` | KB/s for one player, 0 = the downloads share what there is |
| `vg_download_max` | `64` | downloads at the same time; whoever comes on top waits in line |
| `vg_download_max_ip` | `8` | of these for one address, for example several players at one place |

With a slower or shared line set `vg_download_rate` to about 80 % of it: a full
line is felt as lag by everybody who plays. `vg_downloads` shows address, state
and running downloads.

## How the address is found

In this order: `vg_download_address`; `net_ip`; `SERVER_IP`, which hosting panels
such as Pterodactyl set; the address this machine uses for the internet (looked
up in its own routes, nobody is asked). A private address (`192.168.x.x`,
`10.x.x.x`) is of no use to players on the internet. With `dedicated 2` the
service then stays out of the way and says so in the log: set
`vg_download_address`. IPv4 only; players who play over IPv6 load over IPv4 too.

## When a player cannot reach the port

His game waits (about 20 seconds on Windows, up to two minutes on Linux), then
loads the file the normal way. With several missing files the stock engine then
starts over with the first one, for ever. The mod prevents that: if a player has
been connecting for a while without showing up at the service, nobody is sent
there until he is in. If nobody has ever got through, it is switched off for ten
minutes (then twenty, and so on) with a line in the log. The first visitor from
outside, also you with the browser, switches it on again.

## What is handed out

- Only the pk3s the engine lists for the running map and the one before
  (`sv_referencedPakNames`), compared by exact name. No path from a request is ever used to open a file.
- Never `pak0`-`pak2`, `mp_bin` and the like, never configs, logs or anything
  that does not start like a pk3. No list of files, no uploads.
- A request may have 2 KB and 10 seconds. Whoever says nothing makes room for
  the next; a download that moves less than 16 KB in a minute ends.

## How it works

`g_vg_download_net.c` is one thread with one loop, `g_vg_download_core.c` reads the
requests, `g_vg_download.c` decides in the game what is offered and where. The
game never waits for a disk or a player. Nobody is turned away when all places are
taken: a second missing file that fails would send the engine back to the first
one, so the request waits in line; the game has no time limit for that.

At a map change the engine unloads the mod. No thread may be left then, but
sockets belong to the process: the thread ends, connections and files stay open,
their numbers wait in an environment variable, and the freshly loaded mod goes on
where the old one stopped. Downloads pause while the map loads; neither client
has a time limit for that (both start from zero after a broken connection, so
resuming would not have been invisible). The other way, a helper that stays
loaded, would have meant code of an old version running next to a new one.

`sv_dl_timeout` is borrowed too: the engine drops whoever downloads for more than
300 seconds, so the limit grows while a download that is moving takes longer.

ET 2.60b reads at most 16 KB per drawn frame, from every web server: about
2 MB/s at 125 frames per second.

Tests: `tests/download/run_tests.sh`.

---

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
