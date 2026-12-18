> **Branch `upstream-whitelist`:** Hier nutzt der Fork die Whitelist von DMC selbst (seit 18.12.2026 in `dmc-dev`). Der Fork liefert nur noch die Standardwerte für neue Geräte und einen kleinen Fix für das Minutenlimit von Kanal-Daten. Das Tageslimit und die eigene Whitelist gibt es nur auf `main`. Die Abschnitte darunter beschreiben teilweise noch den Stand von `main`.

# DMC-Repeater mit Kanal-Whitelist

> **English summary:** This fork adds a channel whitelist to the DutchMeshCore (DMC) repeater filter. When it is on, the repeater only forwards channel messages (group text and group data) from the channels you list. Everything else in DMC stays as it is. See the [CLI documentation](./whitelist/docs_whitelist.md).

Dieser Fork ergänzt die Repeater-Firmware von [DutchMeshCore (DMC)](https://github.com/Dutch-MeshCore/MeshCore) um eine **Whitelist für Kanäle**: Der Repeater leitet nur noch Kanalnachrichten weiter, deren Kanal du ausdrücklich erlaubt hast.

> **Merkblatt zum Ausdrucken:** [Empfohlene MeshCore-Settings für regionale Kommunikation (PDF)](./merkblatt/MeshCore-Settings-regionale-Kommunikation.pdf)

## Warum gibt es diesen Fork?

DMC kann einzelne Kanäle sperren (`filter channel`). Das hat im Alltag Grenzen:

- Man läuft den Störern hinterher, denn jeder neue Kanal muss erst auffallen und dann einzeln gesperrt werden.
- Die Sperrliste fasst höchstens 16 Kanäle.
- Bis dahin belegen unerwünschte Kanäle Sendezeit, die im Funknetz knapp ist.

Die Whitelist dreht das um: Einmal die gewünschten Kanäle eintragen, alle anderen werden nicht mehr weitergeleitet. Bei DMC ist die Funktion als [Feature-Wunsch](https://github.com/Dutch-MeshCore/MeshCore/issues/128) eingereicht. Bis sie dort vielleicht übernommen wird, wird sie hier gepflegt.

## Warum Filter? Damit das Netz im Notfall frei ist

LoRa hat nur wenig Sendezeit, und alle teilen sich denselben Funkkanal. Jede Nachricht, die ein Repeater weiterleitet, belegt diese Zeit. Testnachrichten, Spam und fremde Kanäle erhöhen so das Risiko, dass wichtige Meldungen kollidieren und nicht ankommen. Im Notfall muss das Netz zuverlässig sein, deshalb sollten Repeater möglichst nur weiterleiten, was gebraucht wird.

**Funk ist halbduplex:** Während ein Repeater eine Nachricht sendet, kann er nichts anderes hören, und während er eine empfängt, keine zweite, die zur selben Zeit eintrifft. Jede Spam-Nachricht, die weitergeleitet wird, macht Repeater und ihre Nachbarn für diesen Moment blockiert oder taub für wichtige Meldungen. Das geht direkt zulasten der Zuverlässigkeit.

**So entlastest du das Netz:**

1. **Whitelist:** Nur die vereinbarten Kanäle werden weitergeleitet, z. B. `Public`, `#duesseldorf` und `#nrw`.
2. **Blacklist:** Spam-Kanäle gezielt sperren, derzeit vor allem `#test`.
3. **Tageslimit (optional):** Nicht gelistete Kanäle dürfen nur eine begrenzte Zahl Nachrichten pro Tag senden.
4. **Regionen und Hop-Grenzen:** Nachrichten bleiben in der Region und wandern nicht unnötig weit.
5. **Sparsam senden:** Tests kurz halten und nicht zu häufig Adverts schicken.

**Direktnachrichten** sind von Whitelist und Tageslimit nicht betroffen.

**Wichtig für den Notfall:** Ein nicht freigeschalteter Kanal wird gesperrt oder begrenzt, auch wenn die Meldung dringend ist. Vereinbart deshalb **vorher**, welche Kanäle im Ernstfall gelten, tragt sie auf allen Repeatern ein und übt ihre Nutzung.

Filter entlasten das Netz, garantieren aber keine Zustellung. Dafür braucht es auch gute Standorte, mehrere Wege und eine gesicherte Stromversorgung. Und je mehr Betreiber mitmachen, desto größer die Wirkung.

## Schnellstart

```
filter on
filter whitelist add Public
filter whitelist add #deinkanal
filter whitelist on
filter whitelist
```

Der letzte Befehl zeigt den Zustand, die Zahl der Kanäle und wie viele Nachrichten verworfen wurden.

## Befehle

| Befehl | Wirkung |
|---|---|
| `filter whitelist` | Zustand und Zähler anzeigen, auch warum die Whitelist gerade nicht wirkt |
| `filter whitelist on` / `off` | Ein- oder ausschalten |
| `filter whitelist list [Seite]` | Eingetragene Kanäle anzeigen |
| `filter whitelist add #name` | Kanal erlauben, der Schlüssel wird geprüft |
| `filter whitelist add 0x3c` | Kanal nur über sein Hash-Byte erlauben, z. B. einen privaten Kanal |
| `filter whitelist remove #name` | Kanal entfernen |

## Optional: Tageslimit als Ergänzung zur Whitelist

**Kurz gesagt:** Ohne Limit lässt der Repeater nur die Kanäle aus deiner Whitelist durch. Mit Limit dürfen auch alle anderen Kanäle senden, aber nur eine begrenzte Zahl von Nachrichten pro Tag. Wer zu viel sendet, wird gesperrt.

Das Limit ersetzt weder Whitelist noch Sperrliste, sondern **ergänzt** sie. Kombiniert gilt: Kanäle der Whitelist sind unbegrenzt, gesperrte Kanäle (Sperrliste, z. B. `#test`) bleiben ganz gesperrt, und alle übrigen bekommen das Tageslimit.

Das Limit ist ab Werk **aus**. Wer es nicht braucht, muss nichts tun.

### Welche Einstellung passt zu mir?

| Ich möchte … | Einstellung |
|---|---|
| nur meine eigenen Kanäle weiterleiten | Whitelist an, Limit aus |
| auch fremde Kanäle weiterleiten, aber Dauersender bremsen | Whitelist an, Limit z. B. 50 |
| alles weiterleiten wie bei der normalen DMC-Firmware | Whitelist aus |

### Einschalten

Trage zuerst deine wichtigen Kanäle ein, denn sie sind vom Limit ausgenommen:

```
filter on
filter whitelist add Public
filter whitelist add #deinkanal
filter whitelist on
filter whitelist limit 50
```

Mit `filter whitelist limit off` schaltest du das Limit wieder aus. Fremde Kanäle sind dann wieder ganz gesperrt.

### Ein Beispiel mit Limit 50

| Zeitpunkt | `#ruhig` (10 Nachrichten am Tag) | `#dauersender` (300 Nachrichten am Tag) |
|---|---|---|
| Tag 1 | Alles geht durch | Die ersten 50 gehen durch, danach ist sofort gesperrt |
| Auswertung in der Nacht | Beginnt wieder bei 0 | War über 50 und bleibt gesperrt |
| Tag 2 | Alles geht durch | Den ganzen Tag gesperrt |
| Danach | Alles geht durch | Wieder frei, sobald er zwischen zwei Auswertungen höchstens 50 Nachrichten sendet |

Die Auswertung läuft einmal täglich um 3 Uhr UTC. Das ist in Deutschland 4 Uhr im Winter und 5 Uhr im Sommer. Wird die Uhr des Repeaters korrigiert, etwa per GPS oder clock mesh, gibt das niemanden vorzeitig frei: Zwei Auswertungen liegen mindestens 6 Stunden auseinander, und eine übersprungene wird spätestens nach 30 Stunden nachgeholt. Gezählt wird, was beim Repeater ankommt und das Limit erreicht, auch wenn eine spätere Regel die Nachricht noch verwirft: Das Limit misst, wie aktiv ein Kanal ist, nicht wie viel davon weitergeleitet wurde.

### Beispiel: Zwei Kanäle mit demselben Hash

Es gibt nur 256 verschiedene Hash-Werte, deshalb können zwei Kanäle denselben haben. **Ein Kanal, der mit Namen auf der Whitelist steht, wird trotzdem nie durch das Tageslimit gesperrt.**

Angenommen, `#nrw` steht auf der Whitelist und hat den Hash `d0`. Ein fremder Kanal hat zufällig ebenfalls `d0` und sendet 300 Nachrichten am Tag. Das Limit ist 50:

| | `#nrw` (auf der Whitelist) | Fremder Kanal (gleicher Hash) |
|---|---|---|
| Passt der Schlüssel zu `#nrw`? | Ja | Nein |
| Zählt für das Limit? | Nein | Ja |
| Nach 50 Nachrichten | Läuft normal weiter | Gesperrt |

Der Repeater prüft also zuerst, ob eine Nachricht wirklich zu einem Kanal der Whitelist gehört. Erst wenn nicht, gilt das Limit.

**Wichtig:** Das klappt nur bei Einträgen mit Namen.

| Eintrag | Ergebnis |
|---|---|
| `filter whitelist add #nrw` | Nur `#nrw` ist vom Limit ausgenommen |
| `filter whitelist add 0xd0` | **Alle** Kanäle mit dem Hash `d0` gehen unbegrenzt durch, auch der fremde |

Unabhängig vom Tageslimit gibt es im DMC-Filter Minutenlimits (Befehl `filter rate`). Standard: 20 pro Minute für Kanal-Textnachrichten und 5 pro Minute für Kanal-Daten, jeweils für alle Kanäle zusammen. Bei sehr viel Betrieb kann dadurch auch eine Nachricht aus einem Whitelist-Kanal wegfallen. Das Tageslimit zählt beide Arten zusammen.

### Befehle zum Limit

| Befehl | Wirkung |
|---|---|
| `filter whitelist limit` | Zeigt Limit, Uhrzeit der Auswertung und Zahl der gesperrten Kanäle |
| `filter whitelist limit 50` | Setzt das Limit auf 50 Nachrichten pro Tag und Kanal |
| `filter whitelist limit off` | Schaltet das Limit aus |
| `filter whitelist limit list` | Bis zu 14 Kanäle, gesperrte zuerst, z. B. `3c:120! 7f:12` (`!` = gesperrt) |
| `filter whitelist limit hour 3` | Ändert die Stunde der Auswertung (in UTC) |
| `filter whitelist limit reset` | Löscht alle Zähler und Sperren |

Die Liste sieht zum Beispiel so aus: `3c:120! 7f:12`. Der Kanal mit dem Hash `3c` hat 120 Nachrichten gesendet und ist gesperrt (`!`). Der Kanal `7f` hat 12 gesendet und ist frei. Namen kann der Repeater hier nicht anzeigen, weil er fremde Kanäle nur an ihrem Hash erkennt.

### Häufige Fragen

**Wird ein einzelner Nutzer gesperrt?**
Nein, immer der ganze Kanal. Wer eine Kanalnachricht geschrieben hat, ist verschlüsselt und für den Repeater nicht sichtbar.

**Gehen auch private Kanäle durch?**
Ja, bis zum Limit. Der Repeater kann private und öffentliche Kanäle nicht unterscheiden. Wer das nicht möchte, lässt das Limit aus.

**Kann ein ruhiger Kanal versehentlich gesperrt werden?**
Das kann vorkommen. Es gibt nur 256 verschiedene Hash-Werte, und Kanäle mit demselben Wert teilen sich ein Limit. Trage einen betroffenen Hashtag-Kanal einfach mit Namen in die Whitelist ein.

**Was passiert bei einem Neustart?**
Das Limit und die Sperren der letzten Auswertung bleiben erhalten. Die laufenden Zähler beginnen wieder bei 0. Das gilt auch nach längerer Pause: Ein Repeater, der eine Woche aus war, behält die alten Sperren bis zur nächsten Auswertung.

**Muss die Uhr des Repeaters stimmen?**
Am besten ja. Ist sie nicht gestellt, wertet er alle 24 Stunden Laufzeit aus statt zur eingestellten Stunde.

Technische Einzelheiten stehen in der [CLI-Dokumentation](./whitelist/docs_channel_limit.md) (Englisch).

## Gut zu wissen

- Die Whitelist ist ab Werk **aus** und wirkt nur bei `filter on`. Ist sie leer, blockiert sie nichts.
- Ein Kanal wird **komplett** gesperrt oder erlaubt: Textnachrichten und Kanal-Daten, die Apps statt Text über einen Kanal schicken (`GRP_DATA`). Das gilt ab Version `wl3` auch für die Sperrliste und das Tageslimit. Ältere Versionen prüfen nur Textnachrichten.
- Direktnachrichten, Adverts und andere Pakettypen bleiben unberührt.
- Es passen bis zu 16 Kanäle hinein. Die Sperrliste von DMC wird weiterhin zuerst geprüft.
- Ein Eintrag mit `0xNN` lässt **alle** Kanäle mit diesem Hash-Byte durch. Nimm bei Hashtag-Kanälen deshalb besser den Namen.
- Mit `filter dryrun on` lässt sich alles gefahrlos ausprobieren: Es wird gezählt, aber trotzdem weitergeleitet.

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

Viele Repeater verlieren bei einem Neustart die Uhrzeit, und mit der Zeit kann die Uhr abweichen. Eine richtige Uhr ist auch für das Tageslimit nützlich, damit die Auswertung zur eingestellten Stunde läuft.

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

## Firmware

Gebaut wird aus dem aktuellen DMC-Stand (`dmc-dev`), in den die Whitelist eingesetzt wird. Davor laufen die Filter-Tests.

| Gerät | Build |
|---|---|
| Seeed XIAO nRF52840 | `Xiao_nrf52_repeater` |
| LilyGo T-Beam 1W | `LilyGo_TBeam_1W_repeater` |
| Seeed SenseCAP Solar | `SenseCap_Solar_repeater` (weiße LED abgeschaltet) |
| RAK4631 | `RAK_4631_repeater` |

Die fertigen Dateien hängen unter [Actions](https://github.com/rug1024/dmc/actions/workflows/whitelist-build.yml) am jeweiligen Lauf bei „Artifacts“. Zum Herunterladen muss man bei GitHub angemeldet sein, und GitHub löscht sie nach einiger Zeit.

Der Quellcode der Whitelist liegt im Ordner [`whitelist/`](./whitelist). Er wird erst beim Bauen eingesetzt. Wer diesen Branch direkt kompiliert, bekommt eine Firmware **ohne** Whitelist.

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
