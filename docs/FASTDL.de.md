# FastDL-Upload (Maintainer)

[English](FASTDL.md)

Wie das Projekt seinen FastDL-Webspace (`https://dl.vanguardmod.com`)
aktuell hält. Für Server-Admins erklärt das Handbuch FastDL selbst
(Kapitel "Installation", Abschnitt "FastDL"), ebenso das
[README des Pterodactyl-Eggs](https://github.com/vanguardmod/vanguard-egg/blob/main/README.de.md#fastdl-schnelle-downloads).

Ein Server kommt auch ohne Webspace aus: [DOWNLOADS.de.md](DOWNLOADS.de.md).

## Was wo läuft

| Workflow | Auslöser | Macht |
|---|---|---|
| `.github/workflows/fastdl.yml` (`fastdl`) | Release **veröffentlicht**; von `release.yml` nach dem macOS-Backfill aufgerufen; **Run workflow** mit `tag` (+ `dry_run`) | lädt `vanguard_<tag>.pk3` (und `zzz_vanguard_modules_<tag>.pk3`) aus dem Client-ZIP des Releases (bei einem Release ohne Client-ZIP aus dessen Server-ZIP) nach `<FASTDL_PATH>/vanguard/`; löscht Mod-pk3s derselben [Release-Linie](#release-lines), die älter sind als die neuesten `FASTDL_KEEP`; schreibt die Startseite (nur Stable-Releases) `<FASTDL_PATH>/index.html` ([Startseite](#landing-page)) |
| `.github/workflows/fastdl-maps.yml` (`fastdl-maps`) | stündlich (Minute 23); **Run workflow** (+ `dry_run`, `rehash`) | schreibt `<FASTDL_PATH>/etmain/maps.txt` aus den Map-pk3s in `etmain/` neu |

Beide rufen [`scripts/ci/fastdl.sh`](../scripts/ci/fastdl.sh) auf, das
nur den OpenSSH-Client des Runners nutzt: `sftp`, oder einfache
`ssh`-Befehle, wenn das SFTP-Subsystem des Servers kaputt ist (siehe
[Transporte](#transports); kein rsync, keine Fremd-Action).

Aufbau des Webspace (ETLegacy fragt `<sv_wwwBaseURL>/<Ordner>/<Datei>` an):

```
<FASTDL_PATH>/index.html                             Startseite (Workflow, EN + DE)
<FASTDL_PATH>/vanguard/vanguard_v000.016.000.pk3     Mod (Workflow; ab v0.16.0 mit Nullen aufgefüllt,
                                                     ältere Releases: vanguard_v0.15.0.pk3)
<FASTDL_PATH>/vanguard/zzz_vanguard_modules_v000.016.000.pk3   (nur nach einem macOS-Backfill)
<FASTDL_PATH>/etmain/<map>.pk3                       eigene Maps (lädt der Owner hoch;
                                                     Bot-Wegpunkte dafür kommen im
                                                     Server-ZIP, Repo
                                                     assets/omni-bot/nav/)
<FASTDL_PATH>/etmain/maps.txt                        Manifest (Workflow)
<FASTDL_PATH>/etmain/.maps-cache                     Prüfsummen-Cache (Workflow)
```

<a id="release-lines"></a>
## Release-Linien: Stable und Dev in einem Ordner

Die Stable-Releases (`vanguardmod/vanguard-mod`: `v0.24.1`, `v0.25.0-rc1`)
und die Dev-Builds (`vanguardmod/vanguard-dev`: Tags mit `-dev`, z. B.
`v0.25.0-dev1` → `vanguard_v000.025.000-dev1.pk3`) laden in **denselben**
Ordner `<FASTDL_PATH>/vanguard/` mit denselben Secrets. Gameserver beider
Linien nutzen dann eine `FASTDL_URL`, und die eigenen Maps in `etmain/`
(Gameserver und Clients holen sie von `<FASTDL_URL>/etmain/`) gibt es nur
einmal.

Jedes Repository kennt nur seine eigenen Releases, seine Behalten-Liste
sagt also nichts über die andere Linie. Deshalb **räumt ein Lauf nur
pk3s seiner eigenen Linie auf** (der Linie der pk3s, die er hochlädt; ein
pk3-Ordner mit beiden Linien wird abgelehnt) und meldet die pk3s der
anderen Linie als `left alone`. Ohne das würde ein Dev-Upload die
Stable-pk3 löschen, die jeder Stable-Server braucht, und das nächste
Stable-Release den Dev-Build. Ein Dev-Lauf schreibt außerdem nie
`index.html`: Die öffentliche Startseite listet nur Stable-Releases.

Dev-Releases haben kein Client-ZIP, deshalb nimmt der Workflow ihre pk3s
aus dem Server-ZIP: genau die Datei, die das Egg auf dem Gameserver
installiert. Die pk3 auf FastDL muss Byte für Byte die des Servers sein,
sonst schlägt die Pure-Prüfung fehl und Clients laden sie immer wieder
(VanguardMod v0.24.1, 2026-12-12).

`fastdl-maps` muss nur in einem Repository laufen, weil `etmain/` geteilt
ist: Es läuft in `vanguard-mod` und ist in `vanguard-dev` deaktiviert
(Actions → fastdl-maps → Disable workflow). So hat das Manifest einen
einzigen Schreiber, und das private Repository verbraucht dafür keine
Actions-Minuten.

<a id="landing-page"></a>
## Startseite

`https://dl.vanguardmod.com/` zeigte bisher die "Domain Default page" des
Hosting-Panels (Plesk, mit JavaScript von einem fremden Host). Der
Workflow `fastdl` ersetzt sie jetzt durch eine eigene `index.html`, gebaut
von [`scripts/ci/fastdl-index.py`](../scripts/ci/fastdl-index.py)
(Python-Standardbibliothek) im Schritt "Build the landing page":

- was der Host ist (FastDL für VanguardMod-Gameserver; das Spiel lädt
  fehlende pk3s automatisch), auf Englisch und Deutsch auf einer Seite
  (Anker `#en` / `#de`, kein JavaScript);
- die Mod-pk3s aller behaltenen Releases (dieselbe Liste wie
  `Kept on FastDL` in der Run-Zusammenfassung) mit direkten Links
  `vanguard/<pk3>`, Größe und SHA-256. Größen und Prüfsummen stammen aus
  den echten pk3s: die des hochgeladenen Tags aus seinem Client-ZIP, die
  jedes anderen behaltenen Releases aus dessen eigenem Client-ZIP. Ein
  ZIP, das sich nicht laden lässt, lässt dieses Release mit einer Warnung
  von der Seite weg; der pk3-Upload hängt nie von der Seite ab;
- die Server-Einstellungen (`sv_allowDownload 1`, `sv_wwwDownload 1`,
  `sv_wwwBaseURL "https://dl.vanguardmod.com"`, `sv_wwwDlDisconnected 1`;
  `sv_wwwFallbackURL` bleibt leer, wie im Handbuch), der Hinweis zu
  eigenen Maps (`etmain/`, `maps.txt`, die das Pterodactyl-Egg liest),
  Links zu Website, Discord und GitHub sowie die Erstellungszeit.

Die Seite ist eigenständig: Inline-CSS in den Farben der Website, das
Emblem (`assets-source/branding/emblem-128.png`, das
`public/images/brand/emblem-128.png` der Website) als `data:`-URI, keine
Skripte, Webfonts, Cookies oder Anfragen an andere Hosts.

`fastdl.sh` lädt sie (Env `FASTDL_INDEX`) wie eine pk3 hoch: Temp-Name
`.index.html.tmp`, dann atomares Umbenennen, im selben Commit wie die
pk3s und nach deren Umbenennung. Vorher lädt es die Live-Seite und
vergleicht beide ohne die eine mit `data-fastdl-generated` markierte
Zeile (die Erstellungszeit); unterscheidet sich sonst nichts, steht im
Log `index.html: unchanged` und es wird nichts geschrieben, ein erneuter
Lauf bleibt also ohne Änderung.

`index.html` (plus Temp-Name) ist die **einzige** Datei, die der Workflow
im Wurzelverzeichnis des Webspace schreibt, und dort wird nie etwas
gelöscht. Keine `robots.txt`: Der Host liefert öffentliche, frei
herunterladbare Dateien, vor Suchmaschinen gibt es nichts zu verbergen,
und jede weitere Datei im Wurzelverzeichnis würde erweitern, was der
Workflow außerhalb von `vanguard/` und `etmain/` schreibt.

<a id="transports"></a>
## Transporte

Repository-Variable `FASTDL_TRANSPORT` (optional, kein Secret):

| Wert | Was passiert |
|---|---|
| `auto` (Standard) | öffnet eine SFTP-Sitzung und schickt `pwd`. Klappt das: `sftp`. Scheitert es, aber ein einfacher `ssh`-Befehl klappt: `shell`, mit einem `::notice::` im Log. Scheitert beides, ist es ein Verbindungsproblem (Host-Key, Benutzer, Schlüssel) und der Lauf bricht ab. |
| `sftp` | OpenSSH-`sftp` im Batch-Modus. Braucht keine Shell auf dem Server, passt also auch zu reinen SFTP-Konten. |
| `shell` | einfaches `ssh <host> '<befehl>'`: Upload = die Datei wird in `cat > <ordner>/.<name>.tmp` gestreamt, die Größe mit `ls -ln` geprüft, dann per `mv -f` an ihren Platz verschoben; Auflisten = `ls -ln`; dazu `mkdir -p` und `rm -f`. Auf dem Server nutzt es nur Bash-Builtins und `cat ls mkdir mv rm`; Auswerten und Hashen laufen auf dem Runner. |

**Plesk:** ein Abonnement-Benutzer mit "/bin/bash (chrooted)" bekommt
eine minimale Chroot. Deren Kopie von `sftp-server` kann veraltet sein
(gegen ein älteres OpenSSL gebaut als das des Hosts: "OpenSSL version
mismatch"); dann beendet sich das SFTP-Subsystem direkt nach dem Login,
und `scp` (das das SFTP-Protokoll spricht) scheitert ebenso. `shell`
funktioniert mit dieser minimalen Chroot (ihr fehlen `find`, `stat`,
`sha256sum`, `sed`, `awk`, `cut`, `wc`, die es nicht braucht). `auto`
erkennt das selbst; `FASTDL_TRANSPORT=shell` spart die Probe. Der
Webspace des Projekts nutzt `shell`.

Sicherheit bei `shell`: jeder Pfad auf dem Server darf nur aus
Buchstaben, Ziffern und `. _ / ~ + -` bestehen und steht in einfachen
Anführungszeichen in der Befehlszeile; Namen vom Server werden erst
benutzt, wenn sie die Map- oder Mod-Namensregeln bestanden haben (eine
Datei `x;rm -rf ~.pk3` wird gemeldet, nie ausgeführt). `mv` innerhalb
eines Ordners ist `rename(2)`, das Ersetzen ist also atomar. Ein
relativer `FASTDL_PATH` (oder einer, der mit `~/` beginnt) meint bei
beiden Transporten denselben Ordner: den Login-Ordner, unter Plesk die
Wurzel der Chroot.

## Warum so

- **`release: published`, nicht `created`**: `release.yml` legt einen
  *Entwurf* an; der Owner veröffentlicht ihn. Entwürfe dürfen keine
  Spieler erreichen, und ein mit `GITHUB_TOKEN` angelegtes Release würde
  ohnehin keine anderen Workflows auslösen. Der macOS-Backfill (Job
  `complete`) fügt später ein pk3 hinzu, deshalb ruft `release.yml`
  danach `fastdl.yml` noch einmal auf (ein Entwurf wird mit Hinweis
  übersprungen).
- **N Versionen behalten** (Repository-Variable `FASTDL_KEEP`, Standard
  `3`, nach Veröffentlichungsdatum, Pre-Releases zählen mit): Gameserver
  aktualisieren beim nächsten Neustart (Egg `AUTO_UPDATE`) oder bei einer
  Neuinstallation, nicht alle gleichzeitig. Ein Server auf der vorherigen
  Version schickt seine Spieler zum vorherigen pk3, das noch da sein muss.
- **Nur eigene Namen löschen**: `vanguard_v*.pk3`,
  `zzz_vanguard_modules_v*.pk3` und unsere Temp-Dateien in `vanguard/`.
  Ein falscher `FASTDL_PATH` kann fehlschlagen, aber nie eine Website
  leeren.
- **Nur eigene Dateien schreiben**: die Mod-pk3s in `vanguard/`,
  `maps.txt` und `.maps-cache` in `etmain/` sowie `index.html` im
  Wurzelverzeichnis (die Standardseite des Panels dort zu überschreiben
  ist gewollt; sonst nichts im Wurzelverzeichnis).
- **Atomares Ersetzen**: Upload nach `.<name>.tmp`, dann Umbenennen
  (`sftp`: die posix-rename-Erweiterung, die atomar ersetzt; ohne sie
  fällt das Skript auf Löschen + Umbenennen zurück und warnt. `shell`:
  `mv -f` im selben Ordner, immer atomar).
- **Host-Key-Pinning**: `StrictHostKeyChecking=yes` mit ausschließlich
  `FASTDL_KNOWN_HOSTS` als bekannten Hosts; kein Vertrauen beim ersten
  Kontakt.
- **Fehlende Secrets = Hinweis, Exit 0**, damit Forks und Klone grün
  bleiben.

## Secrets und Variable (Owner)

Repository **Settings → Secrets and variables → Actions**:

| Secret | Wert |
|---|---|
| `FASTDL_HOST` | SSH-Hostname des Webspace |
| `FASTDL_PORT` | SSH-Port (optional, Standard `22`) |
| `FASTDL_USER` | SSH-/SFTP-Benutzer, beschränkt auf den Webspace |
| `FASTDL_SSH_KEY` | privater Schlüssel eines nur dafür erzeugten Deploy-Schlüsselpaars (OpenSSH-Format, ohne Passphrase) |
| `FASTDL_PATH` | Wurzel des Webspace, absolut oder relativ zum Login-Ordner (z. B. `dl.vanguardmod.com`) |
| `FASTDL_KNOWN_HOSTS` | Host-Key-Zeile(n) des Servers, aus `ssh-keyscan -p <port> <host>`; den Fingerprint (`ssh-keygen -lf`) mit dem vergleichen, den Hosting-Panel oder Provider anzeigen |

Variablen (optional): `FASTDL_KEEP` = Anzahl der behaltenen Releases
(1-99); `FASTDL_TRANSPORT` = `auto` (Standard), `sftp` oder `shell`
(siehe [Transporte](#transports)).

Keinen dieser Werte je ins Repository, in ein Issue oder ein Log schreiben.

## Testplan

1. **Lokaler / CI-Unit-Test** (CI-Job `fastdl` in `ci.yml`):
   `tests/fastdl/run_tests.sh` startet zwei echte OpenSSH-`sshd`s als
   aktueller Benutzer auf 127.0.0.1: einen normalen und einen mit
   `Subsystem sftp /bin/false` (so sieht eine Plesk-Chroot mit veraltetem
   `sftp-server` aus). Geprüft werden: fehlende Secrets (Hinweis, Exit 0),
   ungültiger `FASTDL_PATH` / `FASTDL_TRANSPORT`, `auto` wählt `sftp` am
   normalen Server, erzwungenes `sftp` scheitert am kaputten; dann
   dreimal (`sftp` am normalen Server, `shell` am normalen Server, `auto`
   am kaputten Server, das mit Hinweis auf `shell` ausweichen muss):
   falscher Host-Key (abgelehnt), Dry-Run (keine Änderung), Upload +
   Aufräumen (fremde Dateien bleiben, Temp-Reste verschwinden, Namen mit
   Shell-Sonderzeichen werden nie ausgeführt), erneuter Lauf (keine
   Änderung), defekte Kopie auf dem Server ersetzt, Map-Manifest erster
   Lauf / Lauf aus dem Cache / geänderte + entfernte + neue Map,
   `sha256sum -c` auf das Ergebnis, die Startseite (Dry-Run-Plan, Upload
   ins Wurzelverzeichnis neben eine fremde Datei, ein Neubau mit nur neuer
   Zeit gilt als unverändert, eine echte Änderung wird hochgeladen, eine
   Datei ohne Markierung wird abgelehnt). Vor den Durchläufen der
   Seitenbauer selbst (Links, SHA-256, beide Sprachen, keine externen
   Ressourcen). Zum Schluss: relativer und
   `~/`-`FASTDL_PATH` landen bei beiden Transporten im selben Ordner, und
   ein Map-Cache des einen Transports gilt auch für den anderen.
2. **Lint**: `shellcheck -S warning scripts/ci/fastdl.sh tests/fastdl/run_tests.sh`;
   `actionlint .github/workflows/fastdl*.yml .github/workflows/release.yml`,
   wenn actionlint installiert ist.
3. **Dry-Run gegen den echten Webspace** (sobald die Secrets existieren):
   Actions → `fastdl` → Run workflow, `tag` = neuestes Release, `dry_run`
   an. Das Log zeigt den gewählten Transport, die Ordnerliste und die
   geplanten `upload`-/`rename`-/`delete`-Zeilen; nichts ändert sich. Dann Actions → `fastdl-maps` → Run workflow mit
   `dry_run` an: das Log zeigt die neue `maps.txt`.
4. **Echter Lauf**: dieselben beiden ohne `dry_run`. Im Browser prüfen:
   `https://dl.vanguardmod.com/vanguard/<pk3>` lädt herunter (`<pk3>` =
   `scripts/ci/pk3-name.sh main <tag>`, z. B. `vanguard_v000.016.000.pk3`),
   `https://dl.vanguardmod.com/etmain/maps.txt` listet die Maps, und
   `https://dl.vanguardmod.com/` zeigt die Startseite mit den behaltenen
   pk3s (deren SHA-256 muss zu `sha256sum` der heruntergeladenen Dateien
   passen).
5. **Ende zu Ende**: ein Gameserver mit gesetztem `FASTDL_URL`; ein Client
   ohne das pk3 verbindet sich, und die Serverkonsole zeigt
   `Redirecting client '…' to https://dl.vanguardmod.com/vanguard/…`.

## Fehlersuche

| Log | Ursache |
|---|---|
| `skipped, secrets not set: …` | die genannten Secrets fehlen |
| `Host key verification failed` | `FASTDL_KNOWN_HOSTS` passt nicht zum Server (oder falsches Port-Format: Ports außer 22 brauchen `[host]:port`, was `ssh-keyscan -p` so schreibt) |
| `Permission denied (publickey)` | öffentlicher Schlüssel nicht in `authorized_keys` des Benutzers, oder der Schlüssel hat eine Passphrase |
| `… still a draft - nothing uploaded` | erwartet beim Backfill-Aufruf, bevor das Release veröffentlicht ist |
| `SFTP subsystem not usable on the server (…); using the shell transport` | `auto` ist auf `shell` ausgewichen, typisch für eine Plesk-Chroot mit veraltetem `sftp-server`; in Ordnung. `FASTDL_TRANSPORT=shell` spart die Probe |
| `SFTP connection failed (… try auto or shell)` | `FASTDL_TRANSPORT=sftp`, aber Verbindung oder SFTP-Subsystem scheitern; bei funktionierendem `ssh`-Login `auto` oder `shell` nehmen |
| `remote command over SSH failed or printed unexpected output` | `FASTDL_TRANSPORT=shell`, aber das Konto hat keine Shell (nur SFTP: `sftp`/`auto` nehmen) oder ein Login-Skript gibt Text aus (der würde Downloads verfälschen) |
| `… bytes on the server, … expected (upload truncated? disk quota?)` | `shell`: die hochgeladene Temp-Datei ist unvollständig; nichts wurde umbenannt, die Live-Dateien sind unverändert |
| `etmain/<name>: name not allowed` | Map umbenennen: Buchstaben, Ziffern, `_ . + -`, kleingeschriebenes `.pk3` |
