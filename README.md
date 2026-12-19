> ## Hinweis (Stand 19.12.2026): Dieser Fork wird nicht weiter gepflegt
>
> Kanal-Whitelist und Tageslimit stecken jetzt in DutchMeshCore selbst (Branch [`dmc-dev`](https://github.com/Dutch-MeshCore/MeshCore/tree/dmc-dev), noch in keinem Release, Stand heute). Bitte nehmt DMC. Das Limit dort verhält sich etwas anders als unten beschrieben: Auswertung ab Werk um 0 Uhr UTC, ein Kanal über dem Limit bleibt einen weiteren Tag gesperrt, Sperren überstehen keinen Neustart, und ohne Whitelist-Eintrag wirkt das Limit nicht.
>
> Die Texte und Patches hier bleiben als Archiv stehen. Offener Punkt bei DMC: [#153](https://github.com/Dutch-MeshCore/MeshCore/issues/153) (Minutenlimit für Kanal-Daten).
> **Branch `upstream-whitelist`.** Hier steckt die Kanal-Whitelist von DMC selbst in der Firmware (seit 18.12.2026 in `dmc-dev`). Der Branch `main` ist der Stand davor, mit der eigenen Whitelist (nur zur Sicherheit aufgehoben). Das Tageslimit pro Kanal ist auch hier wieder dabei, solange es DMC selbst nicht hat.

# DMC-Repeater mit Community-Standardwerten

> **English summary:** This fork builds the DutchMeshCore (DMC) repeater firmware with three additions: a daily limit per channel for channels that are not on the whitelist, community defaults for a device that has no saved settings yet (radio, block list, whitelist, regions, flood limits), and a small fix that rate limits group data after the channel lists instead of before. The channel whitelist itself is part of DMC since 2026-12-18 (`dmc-dev`, [PR #130](https://github.com/Dutch-MeshCore/MeshCore/pull/130)). Branch `main` still has the older own whitelist.

Dieser Fork baut die Repeater-Firmware von [DutchMeshCore (DMC)](https://github.com/Dutch-MeshCore/MeshCore) mit **Standardwerten für unser Netz im Ruhrgebiet**, damit ein neues Gerät ohne langes Einrichten passt. Die Kanal-Whitelist, mit der der Repeater nur noch ausdrücklich erlaubte Kanäle weiterleitet, bringt DMC inzwischen selbst mit.

> **Merkblatt zum Ausdrucken:** [Empfohlene MeshCore-Settings für regionale Kommunikation (PDF)](./merkblatt/MeshCore-Settings-regionale-Kommunikation.pdf)

## Warum gibt es diesen Fork?

Die Whitelist entstand hier als [Feature-Wunsch](https://github.com/Dutch-MeshCore/MeshCore/issues/128) an DMC. Seit sie dort übernommen wurde, braucht es dafür keinen eigenen Code mehr. Der Fork liefert noch:

- **Tageslimit pro Kanal:** Nicht gelistete Kanäle dürfen eine einstellbare Zahl Nachrichten pro Tag senden, statt komplett gesperrt zu sein (siehe [unten](#tageslimit-pro-kanal)). Das gibt es in DMC selbst nicht.
- **Standardwerte für neue Geräte:** Funk, Sperrliste, Whitelist, Regionen und Flood-Grenzen sind schon gesetzt (siehe [unten](#standardwerte-für-neue-geräte)).
- **Einen kleinen Fix:** Kanal-Daten werden erst nach Sperrliste und Whitelist auf das Minutenlimit geprüft. Vorher konnte Spam auf einem fremden Kanal das Budget aufbrauchen und Daten eines erlaubten Kanals verdrängen, zum Beispiel Fleet-Jobs. Er ließe sich als Vorschlag an DMC weitergeben.
- **Dieses Merkblatt und die Erklärungen** für die Community.

## Warum Filter? Damit das Netz im Notfall frei ist

LoRa hat nur wenig Sendezeit, und alle teilen sich denselben Funkkanal. Jede Nachricht, die ein Repeater weiterleitet, belegt diese Zeit. Testnachrichten, Spam und fremde Kanäle erhöhen so das Risiko, dass wichtige Meldungen kollidieren und nicht ankommen. Im Notfall muss das Netz zuverlässig sein, deshalb sollten Repeater möglichst nur weiterleiten, was gebraucht wird.

**Funk ist halbduplex:** Während ein Repeater eine Nachricht sendet, kann er nichts anderes hören, und während er eine empfängt, keine zweite, die zur selben Zeit eintrifft. Jede Spam-Nachricht, die weitergeleitet wird, macht Repeater und ihre Nachbarn für diesen Moment blockiert oder taub für wichtige Meldungen. Das geht direkt zulasten der Zuverlässigkeit.

**So entlastest du das Netz:**

1. **Whitelist:** Nur die vereinbarten Kanäle werden weitergeleitet, z. B. `Public`, `#duesseldorf` und `#nrw`.
2. **Sperrliste:** Spam-Kanäle gezielt sperren, derzeit vor allem `#test`.
3. **Regionen und Hop-Grenzen:** Nachrichten bleiben in der Region und wandern nicht unnötig weit.
4. **Sparsam senden:** Tests kurz halten und nicht zu häufig Adverts schicken.

**Direktnachrichten** sind von Whitelist und Sperrliste nicht betroffen.

**Wichtig für den Notfall:** Ein nicht freigeschalteter Kanal wird nicht weitergeleitet, auch wenn die Meldung dringend ist. Vereinbart deshalb **vorher**, welche Kanäle im Ernstfall gelten, tragt sie auf allen Repeatern ein und übt ihre Nutzung.

Filter entlasten das Netz, garantieren aber keine Zustellung. Dafür braucht es auch gute Standorte, mehrere Wege und eine gesicherte Stromversorgung. Und je mehr Betreiber mitmachen, desto größer die Wirkung.

## Schnellstart

Auf einem **neuen Gerät** ist das alles schon eingestellt (siehe [Standardwerte](#standardwerte-für-neue-geräte)). Auf einem laufenden Repeater:

```
filter on
filter whitelist add Public
filter whitelist add #deinkanal
filter whitelist on
filter stats whitelist
```

Der letzte Befehl zeigt, ob die Whitelist an ist, wie viele Kanäle drinstehen und wie viele Nachrichten sie verworfen hat.

## Befehle

| Befehl | Wirkung |
|---|---|
| `filter stats whitelist` | Zustand, Zahl der Kanäle und verworfene Nachrichten |
| `filter whitelist on` / `off` | Ein- oder ausschalten |
| `filter whitelist list` | Eingetragene Kanäle anzeigen |
| `filter whitelist add #name` | Kanal erlauben, der Schlüssel wird geprüft |
| `filter whitelist add hash #name` | Kanal nur über sein Hash-Byte erlauben |
| `filter whitelist add 0x3c` | Privaten Kanal über sein Hash-Byte erlauben |
| `filter whitelist remove #name` | Kanal entfernen |
| `filter channel add #name` / `remove` / `list` | Sperrliste |
| `filter loop on` / `off` | Fluten verwerfen, die im Kreis über dieselben Repeater gelaufen sind (neu in DMC, ab Werk aus) |

Die ausführliche Beschreibung steht in der [Filter-Dokumentation von DMC](https://github.com/Dutch-MeshCore/MeshCore/blob/dmc-dev/docs/packet_filter_reference.md).

### Die Whitelist-Befehle im Detail

| Du gibst ein | Was der Repeater daraus macht |
|---|---|
| `filter whitelist add #bochum` | Erlaubt den Hashtag-Kanal. Ein Paket gilt nur dann als dieser Kanal, wenn Hash-Byte **und** Schlüssel stimmen. Ein fremder Kanal mit demselben Hash-Byte kommt nicht durch. |
| `filter whitelist add Public` | Erlaubt den öffentlichen Kanal. Er wird nicht von selbst durchgelassen, sondern muss eingetragen sein. |
| `filter whitelist add hash #bochum` | Erlaubt alle Pakete mit dem Hash-Byte dieses Kanals, ohne den Schlüssel zu prüfen. Das ist gröber und spart Rechenzeit. |
| `filter whitelist add 0x3c` | Erlaubt einen privaten Kanal über sein Hash-Byte (zwei Hex-Stellen, mit oder ohne `0x`). Ein privater Kanal hat keinen Namen, aus dem sich ein Schlüssel ableiten ließe, deshalb geht es nur über das Byte. Gespeichert wird er als `3C`. |
| `filter whitelist add #bochum` **noch einmal** | Wechselt nur die Art des Eintrags, es entsteht kein zweiter. |
| `filter whitelist remove #bochum` | Entfernt den Eintrag. Bei einem Hex-Eintrag gibst du ihn so an, wie `list` ihn zeigt, z. B. `3C`. |
| `filter whitelist list` | Zeigt die Einträge, bei Hex- und Hash-Einträgen mit dem Zusatz „hash“. |
| `filter whitelist` | Zeigt nur die Hilfe. Den Zustand liefert `filter stats whitelist`. |
| `filter stats whitelist` | `> Whitelist: on, 3 channels, dropped N` oder `> Filter: whitelist off`. |

Gut zu wissen: Ist die Whitelist an, aber leer, antwortet `filter whitelist on` mit „(empty, no effect)“, und es wird nichts blockiert. Mit `filter dryrun on` werden Pakete nur als verworfen gezählt, aber trotzdem weitergeleitet. Wer zwischen `#name` und `0xNN` wählt: Der Name ist genauer, das Byte lässt auch fremde Kanäle mit gleichem Hash-Byte durch.
## Gut zu wissen

- Bei DMC ist die Whitelist ab Werk **aus**. Auf einem neuen Gerät mit dieser Firmware ist sie **an**. Sie wirkt nur bei `filter on`, und eine leere Liste blockiert nichts.
- Ein Kanal wird **komplett** gesperrt oder erlaubt: Textnachrichten und Kanal-Daten, die Apps statt Text über einen Kanal schicken (`GRP_DATA`). Das gilt auch für die Sperrliste.
- Direktnachrichten, Adverts und andere Pakettypen bleiben unberührt.
- Es passen bis zu 16 Kanäle hinein. Die Sperrliste wird zuerst geprüft: Steht ein Kanal auf beiden Listen, wird er gesperrt.
- Ein Eintrag mit `0xNN` oder `add hash` lässt **alle** Kanäle mit diesem Hash-Byte durch. Nimm bei Hashtag-Kanälen deshalb besser den Namen.
- Mit `filter dryrun on` lässt sich alles gefahrlos ausprobieren: Es wird gezählt, aber trotzdem weitergeleitet.

## Tageslimit pro Kanal

Ergänzung zur Whitelist, ab Werk **aus**. Ohne Limit wird jeder Kanal verworfen, der nicht auf der Whitelist steht (wie in DMC). Mit Limit dürfen auch fremde Kanäle senden, aber nur so viele Nachrichten pro Tag. Whitelist-Kanäle sind nie begrenzt, und die Sperrliste hat weiter Vorrang.

| Befehl | Wirkung |
|---|---|
| `filter whitelist limit 50` | 50 Nachrichten pro Tag und fremdem Kanal, ab der 51. gesperrt (1 bis 65534) |
| `filter whitelist limit` | Status anzeigen |
| `filter whitelist limit list` | Aktivste Kanäle, z. B. `3c:120! 7f:12` (`!` = gesperrt) |
| `filter whitelist limit hour 3` | Stunde der täglichen Auswertung in UTC (0 bis 23, ab Werk 3) |
| `filter whitelist limit reset` | Zähler und Sperren löschen |
| `filter whitelist limit off` | Limit aus, fremde Kanäle wieder ganz gesperrt |

`filter stats whitelist` zeigt das Limit zusätzlich an („unlisted max 50/day“). Die Auswertung läuft einmal täglich zur eingestellten Stunde: Wer über dem Limit lag, bleibt bis zur nächsten Auswertung gesperrt. Dafür braucht der Repeater eine gültige Uhrzeit (`clock mesh on` hilft). **Private Kanäle gehen bis zum Limit auch durch**, weil der Repeater ihren Namen nicht kennt.

Das Limit ist ein Zusatz dieses Forks. Die Zähler beginnen nach einem Neustart von vorn, die letzten Sperren bleiben gespeichert. Läuft ein Gerät mit der Firmware von `main`, muss man die Whitelist beim Wechsel neu eintragen, weil beide sie unterschiedlich speichern.

## Standardwerte für neue Geräte

Diese Firmware bringt Einstellungen mit, die für unser Netz im Ruhrgebiet passen. Sie gelten **nur, wenn ein Gerät noch keine eigenen Einstellungen hat**, also bei einem neuen Gerät oder nach `erase`. Ein Repeater, der schon läuft, behält alles, was er gespeichert hat. Wer die Firmware auf einem laufenden Repeater aufspielt, merkt davon nichts.

| Bereich | Standard |
|---|---|
| Funk (EU) | 869.618 MHz, 62.5 kHz, SF 8, CR 8 |
| Sperrliste | `#test`, `#ping`, `#wardriving` |
| Whitelist (an) | `Public`, `#bochum`, `#nrw` |
| Filter | an, mindestens 2 Byte Pfad-Hash, Prüfung auf fehlerhafte Texte an |
| Regionen | `*` nicht weiterleiten, `de` nicht weiterleiten, `de-nw` weiterleiten, `ruhrgebiet` weiterleiten (Standardregion) |
| Reichweite | `flood.max` 7, `flood.max.unscoped` 1, `flood.max.advert` 4 |
| Adverts | `flood.advert.interval` 48, `advert.interval` 240 |
| Sonstiges | `cad` an, `loop.detect` moderate, `path.hash.mode` 1 (2 Byte) |

Die Whitelist ist ab dem ersten Start **an**: Das Gerät leitet nur die drei Kanäle weiter. Weitere trägst du mit `filter whitelist add #name` ein, ganz ausschalten kannst du sie mit `filter whitelist off`. Alle Werte lassen sich mit den normalen Befehlen ändern.

Wer selbst baut, braucht die Build-Flags `-DDMC_BOOT_DEFAULTS -DLORA_CR=8`. Das Build-Workflow dieses Repos setzt sie. Ohne `DMC_BOOT_DEFAULTS` bleibt alles wie bei DMC.
## Nützliche DMC-Funktionen: Strom sparen und Uhrzeit

> **Hinweis:** Diese Funktionen stammen **nicht** aus diesem Fork. Sie sind in der originalen [DMC-Firmware](https://github.com/Dutch-MeshCore/MeshCore) bereits enthalten und funktionieren hier genauso. Sie stehen hier nur, weil oft danach gefragt wird. Alle Einzelheiten: [DMC-Befehlsübersicht](https://github.com/Dutch-MeshCore/MeshCore/blob/dmc-dev/docs/cli_commands.md) (Englisch).

### Strom sparen

| Befehl | Wirkung |
|---|---|
| `powersaving on` | Der Prozessor schläft, wenn nichts zu tun ist. Auf nRF52-Geräten (XIAO, RAK4631, SenseCAP) wirkt es sofort, der Funkempfang läuft weiter |
| `set radio.rxps 1` | Zusätzlich schläft der Funkchip in sehr kurzen Pausen. Stufe `1` (vorsichtig) bis `3` (sparsamste), `off` schaltet es aus |
| `gps off` | Schaltet das GPS aus, wenn es nicht gebraucht wird |

- Beide Schlaffunktionen sind ab Werk aus. Für Akku- und Solarbetrieb ist `powersaving on` der beste erste Schritt.
- Mit `radio.rxps` können Pakete von Geräten mit Firmware **vor v1.16** verloren gehen. Nur einschalten, wenn der Strom wirklich knapp ist.
- **SenseCAP Solar:** DMC schaltet das GPS beim ersten Start einmalig ein, auch nach einem Update von älterer Firmware. Ein `gps off` danach bleibt gespeichert.

### Uhrzeit automatisch stellen

Viele Repeater verlieren bei einem Neustart die Uhrzeit, und mit der Zeit kann die Uhr abweichen. Eine richtige Uhr hilft zum Beispiel bei Zeitstempeln in Logs und bei Jobs mit Ablaufzeit.

**Möglichkeit 1: aus den Adverts anderer Geräte, ganz ohne GPS**

```
clock mesh on
```

- Die Uhr wird gestellt, sobald mindestens 5 verschiedene Geräte ungefähr dieselbe Zeit melden. Laut DMC dauert das meist ein bis zwei Stunden.
- Danach prüft der Repeater alle 6 Stunden nach und gleicht kleine Abweichungen aus.
- Es greift nur, wenn die Uhr noch nicht gestellt ist. Eine per GPS oder von Hand gestellte Uhr wird nicht überschrieben.
- Adverts sind keine absolut sichere Zeitquelle. Für den normalen Betrieb reicht es.

**Möglichkeit 2: einmal am Tag per GPS**

```
gps period 24h
gps on
```

- Das GPS geht einmal täglich an, stellt die Uhr und schaltet sich nach dem ersten guten Signal selbst wieder aus.
- Ohne Signal hört es nach 5 Minuten auf. Nur beim ersten Mal nach einem Neustart sucht es bis zu einer Stunde.

**Möglichkeit 3: einmalig per GPS**

```
gps once -s
```

War das GPS aus, geht es nur für diese eine Abfrage an und danach wieder aus.

Mit `clock` siehst du die aktuelle Uhrzeit (UTC), mit `clock mesh` und `gps` den jeweiligen Zustand.

## Nützliche DMC-Funktionen: Mehrere Repeater verwalten (Fleet-Jobs)

> Diese Funktion kommt aus dem **originalen DMC** und ist nicht Teil dieses Forks. Sie steckt in den Builds für XIAO nRF52, RAK4631, SenseCAP Solar und T-Beam 1W. Auf den kleinen STM32-Geräten (z. B. Wio-E5) gibt es sie nicht.

Mit Fleet-Jobs schickst du **einen signierten Befehl über Funk** an mehrere Repeater gleichzeitig, statt dich bei jedem einzeln anzumelden. Jeder Repeater prüft die Signatur, führt den Befehl genau einmal aus und kann das Ergebnis zurückmelden. Ein Job fasst höchstens 82 Zeichen für Ziel und Befehle, mit `;` getrennt, bis zu 8 Befehle.

**Einmal pro Repeater einrichten** (Admin-Login oder USB):

```
fleet channel #mein-fleet-kanal
filter whitelist add #mein-fleet-kanal
fleet key set 0 <öffentlicher Schlüssel> admin
fleet tags bochum
fleet on
fleet status
```

Den Schlüssel erzeugst du auf der [Fleet-Seite der DMC-Toolbox](https://toolbox.dutchmeshcore.nl/#/fleet-jobs). Der **private** Schlüssel bleibt bei dir, auf die Repeater kommt nur der öffentliche. Der Kanal muss zusätzlich in der Companion-App angelegt sein (Hashtag-Kanal, ohne Unterstrich im Namen). Gesendet wird über einen per **USB** angeschlossenen Companion. Der Fleet-Kanal gehört auch in die **Whitelist**, sonst leiten die Repeater die Jobs nicht weiter.

| Befehl | Wirkung |
|---|---|
| `fleet` / `fleet status` | Zustand, Kanal, Zahl der Schlüssel, Tags, höchste Stufe, letzter Job |
| `fleet stats` | Zähler (empfangen, ausgeführt, abgelehnt, Antworten) |
| `fleet on` / `fleet off` | Ein- oder ausschalten, `on` braucht einen Kanal |
| `fleet channel #name` | Kanal festlegen, nur lokal oder per Admin-Login |
| `fleet key set <0\|1> <Schlüssel> <read\|config\|admin\|keys>` | Öffentlichen Schlüssel eintragen |
| `fleet key del <0\|1>` | Schlüssel entfernen |
| `fleet tags a,b,c` | Bis zu 8 Tags, mit denen ein Job einzelne Repeater anspricht |
| `fleet maxlevel <Stufe>` | Höchste Stufe, die dieser Repeater überhaupt annimmt (Standard `config`) |
| `fleet ack.spread <0-600>` | Zufällige Wartezeit der Antwort in Sekunden |

**Ziele** in einem Job: `*` alle, `tag` einer davon, `+tag` muss haben, `!tag` darf nicht haben, `@a1b2c3` Anfang des öffentlichen Schlüssels eines Repeaters.

**Stufen:** `read` darf nur abfragen, `config` darf Einstellungen und Listen ändern, `admin` darf zusätzlich neu starten, Funkwerte und Uhrzeit ändern, `keys` darf Schlüssel tauschen. Passwörter, den privaten Schlüssel und `erase` kann ein Job nie ändern. Eine Stufe nur für die Listen gibt es nicht: Wer Listen ändern darf, darf mit `config` fast alle Einstellungen ändern. Betreiber fremder Repeater sollten deshalb genau überlegen, wem sie einen Schlüssel eintragen.

**Antworten** kommen als Nachricht im Fleet-Kanal und werden mit dem Schlüssel des Repeaters geprüft. Bei schwachen Verbindungen kann die Antwort ausbleiben, obwohl der Job ausgeführt wurde. Das zeigt `fleet stats` auf dem Repeater (`run`).

Die ausführliche Beschreibung steht in der [Fleet-Dokumentation von DMC](https://github.com/Dutch-MeshCore/MeshCore/blob/dmc-dev/docs/fleet_reference.md).
## Firmware

Gebaut wird aus dem aktuellen DMC-Stand (`dmc-dev`), in den die Standardwerte und der Fix für Kanal-Daten eingesetzt werden. Davor laufen die Filter-Tests von DMC und die eigenen.

| Gerät | Build |
|---|---|
| Seeed XIAO nRF52840 | `Xiao_nrf52_repeater` |
| LilyGo T-Beam 1W | `LilyGo_TBeam_1W_repeater` |
| Seeed SenseCAP Solar | `SenseCap_Solar_repeater` (weiße LED abgeschaltet) |
| RAK4631 | `RAK_4631_repeater` |

Die fertigen Dateien hängen unter [Actions](https://github.com/rug1024/dmc/actions/workflows/whitelist-build.yml) am jeweiligen Lauf bei „Artifacts“. Zum Herunterladen muss man bei GitHub angemeldet sein, und GitHub löscht sie nach einiger Zeit.

Die Patches (Tageslimit, Standardwerte, Fix für Kanal-Daten) liegen im Ordner [`whitelist/`](./whitelist). Sie werden erst beim Bauen eingesetzt, den Branch direkt zu kompilieren ergibt also eine Firmware ohne Standardwerte. Wer selbst baut, braucht dazu außerdem die Flags `-DDMC_BOOT_DEFAULTS -DLORA_CR=8`.

Dies ist ein privates Projekt und keine offizielle Firmware von DMC oder MeshCore. Nutzung auf eigene Gefahr.

---

*Ab hier folgt die ursprüngliche README von MeshCore.*

## About MeshCore

MeshCore is a lightweight, portable C++ library that enables multi-hop packet routing for embedded projects using LoRa and other packet radios. It is designed for developers who want to create resilient, decentralized communication networks that work without the internet.

## 🔍 What is MeshCore?

MeshCore now supports a range of LoRa devices, allowing for easy flashing without the need to compile firmware manually. Users can flash a pre-built binary using tools like Adafruit ESPTool and interact with the network through a serial console.
MeshCore provides the ability to create wireless mesh networks, similar to Meshtastic and Reticulum but with a focus on lightweight multi-hop packet routing for embedded projects. Unlike Meshtastic, which is tailored for casual LoRa communication, or Reticulum, which offers advanced networking, MeshCore balances simplicity with scalability, making it ideal for custom embedded solutions, where devices (nodes) can communicate over long distances by relaying messages through intermediate nodes. This is especially useful in off-grid, emergency, or tactical situations where traditional communication infrastructure is unavailable.

## ⚡ Key Features

* Multi-Hop Packet Routing
  * Devices can forward messages across multiple nodes, extending range beyond a single radio's reach.
  * Supports up to a configurable number of hops to balance network efficiency and prevent excessive traffic.
  * Nodes use fixed roles where "Companion" nodes are not repeating messages at all to prevent adverse routing paths from being used.
* Supports LoRa Radios – Works with Heltec, RAK Wireless, and other LoRa-based hardware.
* Decentralized & Resilient – No central server or internet required; the network is self-healing.
* Low Power Consumption – Ideal for battery-powered or solar-powered devices.
* Simple to Deploy – Pre-built example applications make it easy to get started.

## 🎯 What Can You Use MeshCore For?

* Off-Grid Communication: Stay connected even in remote areas.
* Emergency Response & Disaster Recovery: Set up instant networks where infrastructure is down.
* Outdoor Activities: Hiking, camping, and adventure racing communication.
* Tactical & Security Applications: Military, law enforcement, and private security use cases.
* IoT & Sensor Networks: Collect data from remote sensors and relay it back to a central location.

## 🚀 How to Get Started

- Watch the [MeshCore QuickStart Playlist](https://www.youtube.com/watch?v=iaFltojJrAc&list=PLshzThxhw4O4WU_iZo3NmNZOv6KMrUuF9) by The Comms Channel
- Watch the [MeshCore Technical Presentation](https://www.youtube.com/watch?v=OwmkVkZQTf4) by Liam Cottle.
- Read through our [Frequently Asked Questions](./docs/faq.md) and [Documentation](https://docs.meshcore.io).
- Flash the MeshCore firmware on a supported device.
- Connect with a supported client.

For developers:

- Install [PlatformIO](https://docs.platformio.org) in [Visual Studio Code](https://code.visualstudio.com).
- Clone and open the MeshCore repository in Visual Studio Code.
- For the LilyGO T3 STM32, see the [board build and flashing guide](./variants/lilygo_t3_stm32/README.md).
- See the example applications you can modify and run:
  - [Companion Radio](./examples/companion_radio) - For use with an external chat app, over BLE, USB or Wi-Fi.
  - [KISS Modem](./examples/kiss_modem) - Serial KISS protocol bridge for host applications. ([protocol docs](./docs/kiss_modem_protocol.md))
  - [Simple Repeater](./examples/simple_repeater) - Extends network coverage by relaying messages.
  - [Simple Room Server](./examples/simple_room_server) - A simple BBS server for shared Posts.
  - [Simple Secure Chat](./examples/simple_secure_chat) - Secure terminal based text communication between devices.
  - [Simple Sensor](./examples/simple_sensor) - Remote sensor node with telemetry and alerting.

The Simple Secure Chat example can be interacted with through the Serial Monitor in Visual Studio Code, or with a Serial USB Terminal on Android.

## ⚡️ MeshCore Flasher

We have prebuilt firmware ready to flash on supported devices.

- Launch https://meshcore.io/flasher
- Select a supported device
- Flash one of the firmware types:
  - Companion, Repeater or Room Server
- Once flashing is complete, you can connect with one of the MeshCore clients below.

## 📱 MeshCore Clients

**Companion Firmware**

The companion firmware can be connected to via BLE, USB or Wi-Fi depending on the firmware type you flashed.

- Web: https://app.meshcore.nz
- Android: https://play.google.com/store/apps/details?id=com.liamcottle.meshcore.android
- iOS: https://apps.apple.com/us/app/meshcore/id6742354151?platform=iphone
- NodeJS: https://github.com/liamcottle/meshcore.js
- Python: https://github.com/fdlamotte/meshcore-cli

**Repeater and Room Server Firmware**

The repeater and room server firmware can be set up via USB in the web config tool.

- https://config.meshcore.io

They can also be managed via LoRa in the mobile app by using the Remote Management feature.

## 🛠 Hardware Compatibility

MeshCore is designed for devices listed in the [MeshCore Flasher](https://meshcore.io/flasher)

## 📜 License

MeshCore is open-source software released under the MIT License. You are free to use, modify, and distribute it for personal and commercial projects.

## Contributing

Please submit PR's using 'dev' as the base branch!
For minor changes just submit your PR and we'll try to review it, but for anything more 'impactful' please open an Issue first and start a discussion. It is better to sound out what it is you want to achieve first, and try to come to a consensus on what the best approach is, especially when it impacts the structure or architecture of this codebase.

Here are some general principles you should try to adhere to:
* Keep it simple. Please, don't think like a high-level lang programmer. Think embedded, and keep code concise, without any unnecessary layers.
* No dynamic memory allocation, except during setup/begin functions.
* Use the same brace and indenting style that's in the core source modules. (A .clang-format is probably going to be added soon, but please do NOT retroactively re-format existing code. This just creates unnecessary diffs that make finding problems harder)

Help us prioritize! Please react with thumbs-up to issues/PRs you care about most. We look at reaction counts when planning work.

### Running unit tests

To run unit tests, run the following command:

```bash
pio test --environment native --verbose
```

## Road-Map / To-Do

There are a number of fairly major features in the pipeline, with no particular time-frames attached yet. In very rough chronological order:
- [X] Companion radio: UI redesign
- [X] Repeater + Room Server: add ACL's (like Sensor Node has)
- [X] Standardise Bridge mode for repeaters
- [ ] Repeater/Bridge: Standardise the Transport Codes for zoning/filtering
- [X] Core + Repeater: enhanced zero-hop neighbour discovery
- [ ] Core: round-trip manual path support
- [ ] Companion + Apps: support for multiple sub-meshes (and 'off-grid' client repeat mode)
- [ ] Core + Apps: support for LZW message compression
- [ ] Core: dynamic CR (Coding Rate) for weak vs strong hops
- [ ] Core: new framework for hosting multiple virtual nodes on one physical device
- [ ] V2 protocol spec: discussion and consensus around V2 packet protocol, including path hashes, new encryption specs, etc

## 📞 Get Support

- Report bugs and request features on the [GitHub Issues](https://github.com/meshcore-dev/meshcore/issues) page.
- Find additional guides and components on [my site](https://buymeacoffee.com/ripplebiz).
- Join [MeshCore Discord](https://meshcore.gg) to chat with the developers and get help from the community.
