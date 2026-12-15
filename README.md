# DMC-Repeater mit Kanal-Whitelist

> **English summary:** This fork adds a channel whitelist to the DutchMeshCore (DMC) repeater filter. When it is on, the repeater only forwards group text messages from the channels you list. Everything else in DMC stays as it is. See the [CLI documentation](./whitelist/docs_whitelist.md).

Dieser Fork ergänzt die Repeater-Firmware von [DutchMeshCore (DMC)](https://github.com/Dutch-MeshCore/MeshCore) um eine **Whitelist für Kanäle**: Der Repeater leitet nur noch Kanalnachrichten weiter, deren Kanal du ausdrücklich erlaubt hast.

## Warum gibt es diesen Fork?

DMC kann einzelne Kanäle sperren (`filter channel`). Das hat im Alltag Grenzen:

- Man läuft den Störern hinterher, denn jeder neue Kanal muss erst auffallen und dann einzeln gesperrt werden.
- Die Sperrliste fasst höchstens 16 Kanäle.
- Bis dahin belegen unerwünschte Kanäle Sendezeit, die im Funknetz knapp ist.

Die Whitelist dreht das um: Einmal die gewünschten Kanäle eintragen, alle anderen werden nicht mehr weitergeleitet. Bei DMC ist die Funktion als [Feature-Wunsch](https://github.com/Dutch-MeshCore/MeshCore/issues/128) eingereicht. Bis sie dort vielleicht übernommen wird, wird sie hier gepflegt.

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

## Optional: Tageslimit statt Komplettsperre

Wer fremde Kanäle nicht ganz aussperren will, kann ihnen ein Tageslimit geben. Die Funktion ist ab Werk **aus**, die Whitelist sperrt dann wie beschrieben alles andere.

```
filter whitelist limit 50
```

- Jeder Kanal, der nicht in der Whitelist steht, darf 50 Nachrichten pro Tag senden. Ab der 51. ist er sofort gesperrt.
- Einmal am Tag wird ausgewertet (3 Uhr UTC, also 4 Uhr Winterzeit oder 5 Uhr Sommerzeit). Wer über dem Limit lag, bleibt bis zur nächsten Auswertung gesperrt, alle anderen beginnen wieder bei 0.
- Gesperrte Kanäle werden weiter mitgezählt. Ein Dauerstörer kommt also erst zurück, wenn er einen Tag lang unter dem Limit geblieben ist.
- Kanäle in der Whitelist sind nicht begrenzt.

| Befehl | Wirkung |
|---|---|
| `filter whitelist limit` | Zustand anzeigen |
| `filter whitelist limit <Anzahl>` / `off` | Limit setzen oder ausschalten |
| `filter whitelist limit hour <0-23>` | Stunde der Auswertung in UTC |
| `filter whitelist limit list` | Gesperrte und aktivste Kanäle, z. B. `3c:120! 7f:12` (`!` = gesperrt) |
| `filter whitelist limit reset` | Zähler und Sperren löschen |

Das Limit wirkt nur bei `filter on` und `filter whitelist on`. Der Repeater kann private und öffentliche Kanäle nicht unterscheiden, **private Kanäle gehen also bis zum Limit ebenfalls durch**. Kanäle mit demselben Hash-Byte teilen sich ein Kontingent. Nach einem Neustart beginnen die Zähler bei 0, die Sperren der letzten Auswertung bleiben. Details: [CLI-Dokumentation](./whitelist/docs_channel_limit.md).

## Gut zu wissen

- Die Whitelist ist ab Werk **aus** und wirkt nur bei `filter on`. Ist sie leer, blockiert sie nichts.
- Sie betrifft nur Kanal-Textnachrichten, die als Flood ankommen. Direktnachrichten, Adverts und andere Pakettypen bleiben unberührt.
- Es passen bis zu 16 Kanäle hinein. Die Sperrliste von DMC wird weiterhin zuerst geprüft.
- Ein Eintrag mit `0xNN` lässt **alle** Kanäle mit diesem Hash-Byte durch. Nimm bei Hashtag-Kanälen deshalb besser den Namen.
- Mit `filter dryrun on` lässt sich alles gefahrlos ausprobieren: Es wird gezählt, aber trotzdem weitergeleitet.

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
