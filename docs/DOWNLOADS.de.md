# Schnelle Downloads direkt vom Spielserver

[English](DOWNLOADS.md)

Fehlt einem Spieler eine Karte oder der Mod, lädt sein Spiel die Datei beim
Verbinden. Bisher gab es zwei Wege: vom Spielserver in kleinen Stücken (langsam,
ab Werk 100 KB/s, `sv_dlRate`) oder von einem Webspace (FastDL), den jemand
einrichten und pflegen muss. VanguardMod hat einen dritten: **Der Spielserver
gibt die Dateien selbst heraus, mit vollem Tempo.** pk3 auf den Server legen,
fertig. Spieler müssen nichts installieren; jedes ET: Legacy und jedes ET 2.60b
kann das.

## Einschalten

```
set sv_allowDownload 1
set vg_download 1
```

Mehr braucht es nicht, wenn der Server eine eigene öffentliche Adresse hat und
sein Port auch für TCP offen ist. Benutzt wird **dieselbe Portnummer wie fürs
Spiel**: Das Spiel spricht UDP, die Downloads TCP. Hoster öffnen meistens beides;
zu Hause leitest du den Port im Router für TCP und UDP weiter.

**Testen:** `vg_downloads` in der Serverkonsole zeigt die Adresse, zum Beispiel
`http://203.0.113.5:27960/vgdl`. Öffne sie im Browser über eine andere
Internetverbindung (Handy ohne WLAN). Steht dort „The VanguardMod download
service works“, kommen die Spieler durch.

## Die drei Möglichkeiten

| Du willst | Einstellungen |
|---|---|
| Den Server selbst | `vg_download 1`, und kein FastDL eingetragen |
| Deinen FastDL-Webspace | `sv_wwwDownload 1` und `sv_wwwBaseURL "https://..."`. Er hat bei `vg_download 0` und `1` Vorrang; `2` nimmt den Server selbst, obwohl ein FastDL eingetragen ist |
| Den normalen, langsamen Weg | `vg_download 0`, `sv_wwwDownload 0` |

Der Mod leiht sich `sv_wwwDownload` und `sv_wwwBaseURL` nur: Was du dort stehen
hattest, kommt zurück, sobald der Dienst endet.

## Einstellungen

| Cvar | Standard | Bedeutung |
|---|---|---|
| `vg_download` | `0` | 0 = aus, 1 = an, außer es ist ein FastDL eingetragen, 2 = immer |
| `vg_download_address` | leer | Adresse, mit der sich Spieler verbinden: `1.2.3.4`, `name` oder `name:port`. Leer = wird selbst gefunden |
| `vg_download_port` | `0` | TCP-Port, 0 = dieselbe Nummer wie der Spielport |
| `vg_download_rate` | `10000` | KB/s für alle Downloads zusammen, 0 = ohne Grenze. 10000 sind etwa 80 Mbit/s und lassen bei 100 Mbit/s Platz fürs Spiel |
| `vg_download_rate_client` | `0` | KB/s für einen Spieler, 0 = alle teilen sich, was da ist |
| `vg_download_max` | `64` | Downloads gleichzeitig; wer darüber liegt, wartet in der Schlange |
| `vg_download_max_ip` | `8` | davon für eine Adresse, etwa mehrere Spieler an einem Ort |

Ist die Leitung langsamer oder teilen sie sich mehrere Server, stell
`vg_download_rate` auf etwa 80 % davon: Eine volle Leitung spüren alle, die
spielen, als Lag. `vg_downloads` zeigt Adresse, Zustand und laufende Downloads.

## So wird die Adresse gefunden

Der Reihe nach: `vg_download_address`; `net_ip`; `SERVER_IP`, das Panels wie
Pterodactyl setzen; die Adresse, die der Rechner fürs Internet benutzt (steht in
seinen eigenen Routen, niemand wird gefragt). Mit einer privaten Adresse
(`192.168.x.x`, `10.x.x.x`) können Spieler im Internet nichts anfangen. Bei
`dedicated 2` hält sich der Dienst dann heraus und schreibt es ins Log: Trage
`vg_download_address` ein. Nur IPv4; wer über IPv6 spielt, lädt auch über IPv4.

## Wenn ein Spieler den Port nicht erreicht

Sein Spiel wartet (etwa 20 Sekunden unter Windows, bis zu zwei Minuten unter
Linux) und lädt die Datei dann auf dem normalen Weg. Fehlen mehrere Dateien,
fängt das Original danach immer wieder mit der ersten an, ohne Ende. Das
verhindert der Mod: Verbindet sich ein Spieler schon eine Weile und taucht beim
Dienst nicht auf, wird niemand dorthin geschickt, bis er drin ist. Kam noch nie
jemand durch, ist der Dienst für zehn Minuten aus (dann zwanzig und so weiter),
mit einer Zeile im Log. Der erste Besucher von außen, auch du mit dem Browser,
schaltet ihn wieder ein.

## Was herausgegeben wird

- Nur die pk3s, die die Engine für die laufende und die vorige Karte aufzählt
  (`sv_referencedPakNames`), verglichen nach genauem Namen. Kein Pfad aus einer
  Anfrage wird je zum Öffnen einer Datei benutzt.
- Nie `pak0` bis `pak2`, `mp_bin` und Ähnliches, nie Configs, Logs oder etwas, das
  nicht wie eine pk3 anfängt. Keine Dateiliste, keine Uploads.
- Eine Anfrage darf 2 KB lang sein und 10 Sekunden dauern. Wer schweigt, macht
  dem Nächsten Platz; ein Download, der in einer Minute keine 16 KB weiterkommt,
  endet.

## Gut zu wissen

- **Kartenwechsel:** Laufende Downloads machen eine Pause, solange die Karte lädt,
  und gehen danach weiter.
- **Lange Downloads:** Das Original wirft jeden nach 300 Sekunden hinaus
  (`sv_dl_timeout`). Solange sich ein Download bewegt, wächst diese Grenze mit.
- **ET 2.60b** liest höchstens 16 KB pro gezeichnetem Bild, von jedem Webserver:
  rund 2 MB/s bei 125 Bildern pro Sekunde.

Wie es innen aussieht, steht in der [englischen Fassung](DOWNLOADS.md#how-it-works).

---

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
