# MeshUSF Architecture Notes

How stock MeshCore companion firmware is put together, for the parts MeshUSF touches. Line numbers refer to the `companion-v1.19.0` tag (the base of `meshusf/v2`). When you add a hook, check the line still matches.

Boards in scope:

| Role | Board | MCU | Env |
|---|---|---|---|
| Target | Heltec Mesh Node T114 (with GPS module) | nRF52840, 256 KB RAM | `Heltec_t114_companion_radio_ble` |
| Test | Heltec WiFi LoRa 32 V3 | ESP32-S3 | `Heltec_v3_companion_radio_ble` |

The V4 is out of scope (see PLAN.md Addendum).

---

## 1. Build envs and where the code is compiled from

- **V3:** `variants/heltec_v3/platformio.ini:172` (`[env:Heltec_v3_companion_radio_ble]`). It extends `[Heltec_lora32_v3]` (line 1). Display is `SSD1306Display`. The env also sets `ENABLE_WIFI_INTERFACE`, `BLE_DEBUG_LOGGING=1` and `AUTO_SHUTDOWN_MILLIVOLTS=3400`. The display, button and `UITask` objects come from `variants/heltec_v3/ui-companion/target.cpp`.
- **T114:** `variants/heltec_t114/platformio.ini:215` (`[env:Heltec_t114_companion_radio_ble]`). It extends `[Heltec_t114_with_display]` (line 143), which extends `[Heltec_t114]` (line 4). Display is `ST7789Display`. The env sets `ENV_INCLUDE_GPS=1`, `UI_SHOW_CLOCK=1` and uses the `nrf52840_s140_v6_extrafs.ld` linker script with a 712704-byte upload limit.
- Both envs use the same companion app (`examples/companion_radio/*.cpp`) and the same UI (`src/helpers/ui/companion-new/`).
- **The source filter is not recursive:** `+<../examples/companion_radio/*.cpp>` does not pick up a `meshusf/` subfolder. MeshUSF code under `examples/companion_radio/meshusf/` needs its own `build_src_filter` line. The cleanest way is to add new MeshUSF envs that extend the stock ones and add `-D MESHUSF_UI` plus the `meshusf/` source path. That leaves the stock envs untouched. (Done: `variants/meshusf/platformio.ini`. Its `[meshusf]` section also changes what a new radio starts on, from MeshCore's 869.618 MHz / SF 8 to the client's USA/Canada setting, 910.525 MHz / SF 7.)

## 2. Board adapter inputs

| Item | V3 | T114 |
|---|---|---|
| User button pin | `PIN_USER_BTN=0` (`variants/heltec_v3/platformio.ini:24`), active LOW | `PIN_BUTTON1 (42)` → `PIN_USER_BTN` (`variants/heltec_t114/variant.h:94,100`), active LOW |
| Button object | `MomentaryButton user_btn(PIN_USER_BTN, 1000, true)` (`variants/heltec_v3/ui-companion/target.cpp:6`) | same constructor (`variants/heltec_t114/target.cpp:34`) |
| Display class | `SSD1306Display`, physically 128x64, I2C 0x3C (`src/helpers/ui/SSD1306Display.h:15,22`) | `ST7789Display`, physically 240x135 colour TFT on SPI1 (`src/helpers/ui/ST7789Display.h:22`) |
| Logical canvas | 128x64 | **128x64**: the driver calls `DisplayDriver(128, 64)` and scales by 1.875 x 2.109 (`src/helpers/ui/ST7789Display.h:22`, `ST7789Display.cpp:17-18`) |
| GPS | none built in; the stock env does not set `ENV_INCLUDE_GPS` | `ENV_INCLUDE_GPS=1`, NMEA on `Serial1` (`variants/heltec_t114/target.cpp:23-27`) |
| Persistence FS | SPIFFS (`examples/companion_radio/main.cpp:109-111, 185`) | InternalFS (LittleFS) + ExtraFS (`main.cpp:92-105, 164-178`) |
| Low-power loop | none in `main.cpp` | `board.sleep(0)` when idle (`main.cpp:366-370`) |

Because the T114 driver already presents 128x64, one MeshUSF layout works on both boards. The adapter mainly hides the GPS, the filesystem and the RAM budget.

## 3. Button input

- **Class:** `src/helpers/ui/MomentaryButton.h:11` / `MomentaryButton.cpp`. Call `check()` (`MomentaryButton.cpp:65`) every loop. It returns one of the `BUTTON_EVENT_*` values (`MomentaryButton.h:5-9`).
- **Double click: yes, already detected.** `BUTTON_EVENT_DOUBLE_CLICK` and `BUTTON_EVENT_TRIPLE_CLICK` (4+ clicks also report triple) come out of `MomentaryButton.cpp:119-142`. Multi-click is on by default (`multiclick=true`, `MomentaryButton.h:26`).
- **Multi-click window is 280 ms**, hard-coded as `MULTI_CLICK_WINDOW_MS` in `MomentaryButton.cpp:3`. PLAN.md asks for about 350 ms as a named constant. Changing it in place would change stock behaviour for every board.
- **A single click is reported only after the window closes**, so every short press is delayed by about 280 ms (`MomentaryButton.cpp:119`).
- **Long press fires while the button is still held**, the moment `millis() - down_at >= _long_millis` (`MomentaryButton.cpp:100-111`). Both boards construct it with 1000 ms. A long press that starts during multi-click detection cancels the pending clicks instead (`MomentaryButton.cpp:101-103`).
- `isPressed()` (`MomentaryButton.cpp:41`) gives the raw pin level, with no debounce. That is enough to draw a live fill bar.
- **Where it is read:** `UITask::loop()` at `src/helpers/ui/companion-new/UITask.cpp:1075`. Both boards take the single-button branch at `UITask.cpp:1114-1135` (no `UI_HAS_NAV_INPUT`). Stock mapping:
  - click → `KEY_NEXT` (next page)
  - long press → `KEY_ENTER` (in the first 8 s after boot it enters CLI Rescue instead, `UITask.cpp` `handleLongPress`)
  - double click → `KEY_PREV`
  - triple click → toggle buzzer
- **Implication for Phase 2:** the MeshUSF gesture layer should own its timing: 350 ms double-click window, ~700 ms long-press fill bar, triple press ignored. It can read the same pin through `user_btn.isPressed()`, or through a MeshUSF-owned button object in `meshusf/`, so `MomentaryButton.cpp` stays stock.

## 4. Display and the stock UI

- **Driver interface:** `src/helpers/ui/DisplayDriver.h:14`. Useful calls: `width()/height()` (22-23), `turnOn/turnOff` (29-32), `startFrame/endFrame` (34, 113), `setColor` (36), `fillRect` (40), `getTextWidth` (43), `drawTextEllipsized` (76) for truncating rows.
- **UITask:** `src/helpers/ui/companion-new/UITask.h:50` (class), `UITask.cpp:863` (`begin`), `UITask.cpp:1075` (`loop`). It builds three screens with `new` at startup (`UITask.cpp:903-905`): `SplashScreen`, `HomeScreen`, `MsgPreviewScreen`.
- **Home screen:** `class HomeScreen` at `UITask.cpp:124`. The pages are in `enum HomePage` (`UITask.cpp:125-145`): FIRST, RECENT, RADIO, BLUETOOTH, ADVERT, GPS (T114 only), SENSORS, DISCOVERY, SHUTDOWN. Drawing is in `render()` (`UITask.cpp:311`) and input in `handleInput()` (`UITask.cpp:693`).
- **Frame loop and auto-off:** `UITask.cpp:1221` onward in `loop()`. The auto-off delay comes from `NodePrefs::ui_auto_off_delay` (default `AUTO_OFF_MILLIS` = 15 s, `UITask.cpp:10-11`). Alerts are drawn by `showAlert()` (`UITask.cpp:909`).
- **"First press only wakes the screen" already exists:** `UITask::checkDisplayOn()` (`UITask.cpp:1289`) turns the display on and consumes the key.
- Stock `loop()` has a blocking `delay(3000)` on the low-battery shutdown path (`UITask.cpp:1279`). That is stock behaviour; MeshUSF code must not add more.

## 5. Receive callbacks

All received messages go through `MyMesh` and then to **one** listener.

- **Listener interface:** `src/helpers/MeshEventListener.h:7`. It has `onMessageRecv` (9), `onChannelMessageRecv` (10), `onQueueSizeChanged` (11) and `onACKRecv` (16).
- **Only one listener slot:** `MyMesh::setListener()` (`examples/companion_radio/MyMesh.h:93`). `main.cpp:326` sets it to `&ui_task`. MeshUSF needs a small forwarding listener that records into its store and then calls `UITask`, or replaces `UITask` when `MESHUSF_UI` is on.
- **DMs:** `MyMesh::onMessageRecv` (`MyMesh.cpp:514`) and `onSignedMessageRecv` (`MyMesh.cpp:537`) both call `MyMesh::queueMessage` (`MyMesh.cpp:427`). That function:
  1. builds the app frame and calls `addToOfflineQueue()` (`MyMesh.cpp:454`), which is the phone queue;
  2. pushes `PUSH_CODE_MSG_WAITING` if a phone is connected;
  3. then calls `_listener->onMessageRecv(pkt, from, txt_type, sender_timestamp, text)` (`MyMesh.cpp:462-465`).
  CLI data and CLI command messages also pass through `queueMessage`. `UITask` filters to `TXT_TYPE_PLAIN` / `TXT_TYPE_SIGNED_PLAIN` (`UITask.cpp:945`), and MeshUSF should do the same.
- **Channel messages:** `MyMesh::onChannelMessageRecv` (`MyMesh.cpp:545`) queues the app frame (`MyMesh.cpp:570`), then calls `_listener->onChannelMessageRecv(pkt, channel_details, text)` (`MyMesh.cpp:577-585`). The channel index comes from `findChannelIdx` (`MyMesh.cpp:557`) and the name from `getChannel`.
- **The phone queue fills before the listener runs**, so a MeshUSF listener cannot take anything away from the phone. `OFFLINE_QUEUE_SIZE` is 256 on both envs.
- **Stock UI handling:** `UITask::onMessageRecv` (`UITask.cpp:943`) and `onChannelMessageRecv` (`UITask.cpp:969`) add a preview, switch to the preview screen, and wake the display only when no phone is connected.

## 6. Send functions the app path uses

- **DM:** `CMD_SEND_TXT_MSG` handler at `MyMesh.cpp:1121`. It calls `BaseChatMesh::sendMessage(recipient, timestamp, attempt, text, expected_ack, est_timeout)` (`src/helpers/BaseChatMesh.h:159`, `BaseChatMesh.cpp:485`). It returns `MSG_SEND_FAILED / SENT_FLOOD / SENT_DIRECT` (`BaseChatMesh.h:14-16`). The recipient is found with `lookupContactByPubKey`.
- **Channel:** `CMD_SEND_CHANNEL_TXT_MSG` handler at `MyMesh.cpp:1167`. It calls `getChannel(channel_idx, channel)` and then `sendGroupMessage(timestamp, channel.channel, _prefs.node_name, text, len)` (`BaseChatMesh.h:161`).
- **Advert with location:** `createSelfAdvert(name, lat, lon)` (`BaseChatMesh.h:158`, `BaseChatMesh.cpp:33`), sent with `sendFloodScoped(default_scope, pkt, 0)` (`MyMesh.cpp:1288-1300`). The stock home screen's ADVERT page does the same (`UITask.cpp:720-735`).
- **Timestamps:** the app supplies them. Local sends should use `getRTCClock()->getCurrentTimeUnique()`, as the CLI-data path does (`MyMesh.cpp:1139`).

## 7. How DM acks are reported

- When the app sends a DM, the handler stores `expected_ack` in `expected_ack_table` (8-entry circular table, `MyMesh.h:261-262`, filled at `MyMesh.cpp:1149-1154`). It also returns the ack hash to the app in `RESP_CODE_SENT` (`MyMesh.cpp:1156-1159`).
- When an ack arrives, `BaseChatMesh` calls `MyMesh::processAck` (`MyMesh.cpp:404`, called from `BaseChatMesh.cpp:374,385`). It:
  1. **always calls `_listener->onACKRecv(ack_crc)` first** (`MyMesh.cpp:405-409`);
  2. then, if the hash is in `expected_ack_table`, sends `PUSH_CODE_SEND_CONFIRMED` with the round-trip time to the app (`MyMesh.cpp:410-422`).
- **For Phase 3 "Delivered":** MeshUSF calls `sendMessage()`, keeps the `expected_ack` it gets back, and matches it in its own `onACKRecv`. It does not need to touch `expected_ack_table`, so the app's ack tracking stays exactly as stock. The same ack can arrive more than once (comment at `MyMesh.cpp:418`).
- Channel messages have no ack.

## 8. Advert lat/lon

- The live values are `sensors.node_lat` / `sensors.node_lon` (`src/helpers/SensorManager.h:14`: "modify these, if you want to affect Advert location").
- At boot they are loaded from prefs (`MyMesh.cpp:967-969`).
- **From the phone:** `CMD_SET_ADVERT_LATLON` (`MyMesh.cpp:1257-1270`) sets them and calls `savePrefs()`.
- **From GPS:** `EnvironmentSensorManager::loop()` overwrites them on each valid fix (`src/helpers/sensors/EnvironmentSensorManager.cpp:738-743`).
- `MyMesh::savePrefs()` copies them back into `_prefs` before writing (`MyMesh.h:104-107`).
- Whether adverts include location is set by `_prefs.advert_loc_policy` (`ADVERT_LOC_NONE` sends no location, `MyMesh.cpp:1290`).
- **There is no companion serial CLI command to set lat/lon.** `MyMesh::handleCommand` (`MyMesh.cpp:2070`) has no `set lat` / `set lon`. Those commands exist only in `src/helpers/CommonCLI.cpp:537-545`, which repeaters and room servers use. See Open questions.

## 9. GPS

- **V3:** no GPS on the board. The base env defines `PIN_GPS_RX/TX/EN` (`variants/heltec_v3/platformio.ini:30-32`) for an external module, but the companion env does not set `ENV_INCLUDE_GPS`. `sensors` is built without a location provider (`variants/heltec_v3/target.cpp:23-25`). MeshUSF uses the saved-location path.
- **T114:** `ENV_INCLUDE_GPS=1` in the companion env. `NmeaGpsDriver gps_driver(Serial1)` plus `MicroNMEALocationProvider nmea` are passed to `EnvironmentSensorManager` (`variants/heltec_t114/target.cpp:23-27`). Pins: `GPS_EN 21`, `GPS_RESET 38`, `PIN_GPS_RX 39` (to GPS), `PIN_GPS_TX 37` (to CPU) (`variants/heltec_t114/variant.h:127-132`). `T114Board` drives `GPS_EN` low at power-off (`T114Board.cpp:16-18`).
- **GPS on/off:** `EnvironmentSensorManager::start_gps/stop_gps` (`EnvironmentSensorManager.cpp:713-727`), reached through the `"gps"` sensor setting. The stock UI toggles it with `UITask::toggleGPS()`, which also persists `gps_enabled` through `CommonGpsPrefs::setGpsEnabled` and `savePrefs()`. `MyMesh::applyGpsPrefs()` applies the saved state at boot (`main.cpp:320-322`).
- **Fix data:** `sensors.getLocationProvider()` gives `hasValidFix()` (58), `getLatitude()/getLongitude()` in micro-degrees (53-54), `isGpsOn()` (94) in `src/helpers/sensors/LocationProvider.h`. The serial CLI already has GPS commands (`CommonGpsPrefs::handleCommand`, reached from `MyMesh.cpp:2085`).

## 10. Prefs persistence

- **Object:** `NodePrefs` (`src/helpers/CompanionNodePrefs.h:15`), a `ConfigSerializer` (`src/helpers/ConfigSerializer.h:17`). Fields are declared with `def("key", field)` in `structure()` (`CompanionNodePrefs.h:284-300`). Nested groups are sub-serializers, for example `UI_Prefs` (`CompanionNodePrefs.h:262-281`, only when `DISPLAY_CLASS` is set).
- **File:** `/prefs.json`, written by `DataStore::savePrefs` (`examples/companion_radio/DataStore.cpp:249`) and read by `DataStore::loadPrefs` (`DataStore.cpp:192`). It is keyed JSON, so adding a new key or sub-object does not break older files. There is a legacy binary `/new_prefs` migration path (`DataStore.cpp:199-205`).
- **Save trigger:** `MyMesh::savePrefs()` (`MyMesh.h:104`), called after any setting change.
- **Generic key/value slot:** `NodePrefs::custom` is a `KeyValueStore` (`src/helpers/KeyValueStore.h:5`, `setByKey/getByKey`), already persisted. It could hold MeshUSF settings without adding fields to `NodePrefs`.
- **Phase 5 chose (b)**, which needs no change to stock files (`meshusf/Settings.cpp`). The options were: (a) a `MeshUSF_Prefs` sub-serializer registered under `MESHUSF_UI`, which is one guarded `def("musf", ...)` line in `CompanionNodePrefs.h`; or (b) the `custom` key/value store. Both use MeshCore's own pattern, and prefs are not part of the BLE protocol.

## 11. Main loop and serial

- `setup()` is at `examples/companion_radio/main.cpp:139`, and `ui_task.begin()` plus `setListener` at `main.cpp:325-326`.
- `loop()` is at `main.cpp:355`: `loopCore()` (mesh, interfaces, sensors), then `ui_task.loop()`, `rtc_clock.tick()`, `board.loop()`, then nRF sleep when idle.
- **USB serial on BLE builds:** the phone talks over BLE, so `Serial` (USB) is free in normal operation. It is used for debug output (`BLE_DEBUG_LOGGING=1` on the V3). The companion text CLI on `Serial` runs **only in CLI Rescue mode**, entered by a long press in the first 8 s (`UITask.cpp:1304` → `MyMesh::enterCLIRescue`, `MyMesh.cpp:2064`). In that mode the BLE interface is not serviced (`MyMesh::loop`, `MyMesh.cpp:2594-2606`).
- **Implication for Phase 1:** a MeshUSF serial dump command should read `Serial` itself, in normal mode, from a `meshusf/` poll function. It must not collide with the rescue CLI.

## 12. Memory

- Stock code uses `new` only at startup (`UITask::begin`, `UITask.cpp:903-905`). MeshUSF must follow the same rule.
- The offline queue is `Frame offline_queue[OFFLINE_QUEUE_SIZE]` (`MyMesh.h:254`), 256 entries on both envs. It is the largest RAM user on the T114.
- A 50-message ring buffer at about 200 bytes per entry is about 10 KB. That is about 12% of the T114's 87 KB of free static RAM (baseline table below). The static figure does not include heap or stack, so keep MeshUSF buffers small and report the change after every build.

## 13. Baseline builds (stock, companion-v1.19.0)

| Env | RAM used | Flash used | Date |
|---|---|---|---|
| `Heltec_v3_companion_radio_ble` | 195,092 / 327,680 B (59.5%), 132,588 B free | 1,680,097 / 3,342,336 B (50.3%) | 2026-12-17 |
| `Heltec_t114_companion_radio_ble` | 148,100 / 235,520 B (62.9%), 87,420 B free | 452,304 / 712,704 B (63.5%) | 2026-12-17 |

Hardware check, 2026-12-17: stock V3 firmware flashed; the phone app pairs and the stock screen works. The T114 was built only (no board on hand to flash).

### Build history (MeshUSF envs)

Change is against the previous MeshUSF build (or the stock baseline for Phase 1).

| Phase | Env | RAM used | RAM change | Flash used | Flash change |
|---|---|---|---|---|---|
| 1 | `Heltec_v3_meshusf_ble` | 205,724 B (62.8%) | +10,632 | 1,683,057 B (50.4%) | +2,960 |
| 1 | `Heltec_t114_meshusf_ble` | 158,740 B (67.4%), 76,780 B free | +10,640 | 454,964 B (63.8%) | +2,660 |
| 2 | `Heltec_v3_meshusf_ble` | 206,620 B (63.1%) | +896 | 1,684,329 B (50.4%) | +1,272 |
| 2 | `Heltec_t114_meshusf_ble` | 159,652 B (67.8%), 75,868 B free | +912 | 454,892 B (63.8%) | -72 |
| 3 | `Heltec_v3_meshusf_ble` | 206,828 B (63.1%) | +208 | 1,685,625 B (50.4%) | +1,296 |
| 3 | `Heltec_t114_meshusf_ble` | 159,852 B (67.9%), 75,668 B free | +200 | 455,996 B (64.0%) | +1,104 |
| 4 | `Heltec_v3_meshusf_ble` | 206,836 B (63.1%) | +8 | 1,686,697 B (50.5%) | +1,072 |
| 4 | `Heltec_t114_meshusf_ble` | 159,860 B (67.9%), 75,660 B free | +8 | 457,276 B (64.2%) | +1,280 |
| Boot screen | `Heltec_v3_meshusf_ble` | 206,828 B (63.1%) | -8 | 1,687,673 B (50.5%) | +976 |
| Boot screen | `Heltec_t114_meshusf_ble` | 159,860 B (67.9%), 75,660 B free | +0 | 458,220 B (64.3%) | +944 |
| 5 | `Heltec_v3_meshusf_ble` | 206,852 B (63.1%) | +24 | 1,689,609 B (50.6%) | +1,936 |
| 5 | `Heltec_t114_meshusf_ble` | 159,876 B (67.9%), 75,644 B free | +16 | 460,332 B (64.6%) | +2,112 |
| Bug fixes, battery | `Heltec_v3_meshusf_ble` | 207,188 B (63.2%) | +336 | 1,694,709 B (50.7%) | +5,100 |
| Bug fixes, battery | `Heltec_t114_meshusf_ble` | 160,212 B (68.0%), 75,308 B free | +336 | 465,996 B (65.4%) | +5,664 |
| Other 20 fixes | `Heltec_v3_meshusf_ble` | 208,916 B (63.8%) | +1,728 | 1,713,357 B (51.3%) | +18,648 |
| Other 20 fixes | `Heltec_t114_meshusf_ble` | 161,916 B (68.7%), 73,604 B free | +1,704 | 484,484 B (68.0%) | +18,488 |
| Button as before | `Heltec_v3_meshusf_ble` | 208,916 B (63.8%) | 0 | 1,713,313 B (51.3%) | -44 |
| Button as before | `Heltec_t114_meshusf_ble` | 161,916 B (68.7%), 73,604 B free | 0 | 484,292 B (68.0%) | -192 |
| Channels screen | `Heltec_v3_meshusf_ble` | 208,924 B (63.8%) | +8 | 1,714,133 B (51.3%) | +820 |
| Channels screen | `Heltec_t114_meshusf_ble` | 161,924 B (68.8%), 73,596 B free | +8 | 485,012 B (68.1%) | +720 |

Phase 3 adds 200 B RAM for the per-message "outgoing" flag (StoredMsg grows from 204 to 208 bytes with padding). Phase 1 RAM is almost all the message store: 50 x 204-byte `StoredMsg`, plus 384 bytes of console buffers. Phase 2 adds the UI (about 900 B RAM). Its flash cost is offset by the stock `UITask` code the linker can now drop, because MeshUSF no longer calls it. The other 20 fixes take about 18 KB of flash: about 15 KB is `ScreenText` and `Extras` (the names of about 350 emoji, the tables for accented letters, the app's list for compressed text), the rest mostly `PhoneQueue`. Their 1.7 KB of RAM is mostly text buffers. Stack is not tight: on the T114, whose main loop has 4 KB, MeshUSF's deepest chain of calls (saving a setting) needs about 2.5 KB. MeshCore's own deepest one (storing an advert) needs 3.1 KB, the same as in stock. On a real V3, at least 5.4 of the main loop's 8 KB stayed free. Stock envs rebuilt after each phase's hooks still match the baseline exactly.

## 14. MeshUSF code map

All files are in `examples/companion_radio/meshusf/` and built only by the MeshUSF envs.

| File | What it does |
|---|---|
| `MeshUSF.h/.cpp` | Entry points. For the hooks: `begin()`, `loop()`, `allSaved()` and the `onPhone...()` / `onRoomPoster()` calls. For the rest of `meshusf/`: `addToChat()` (every message for Chat goes through it), `radioName()`, `radioIsNew()`, `stillSending()` for turning off, and `saveBeforePowerOff()`, which writes contacts, location, clock and the phone's messages, unless the radio was erased in recovery mode. Owns all MeshUSF state as static objects. Writes nothing to flash and stays off Serial while CLI Rescue is on. |
| `Config.h` | Every UI timing and layout constant: `SELECT_HOLD_MS` (1000), `BACK_HOLD_MS` (2000), `RECOVERY_HOLD_MS` (5000), cancel window, screen timeouts, 128x64 row positions (`ROW_H`, `ROW_GAP` and `FOOTER_Y` differ on the T114, whose font is a pixel taller). |
| `BoardAdapter.h/.cpp` | The only MeshUSF file that includes `target.h`: user button, display pointer, `drawnText()` (screen text in the board's own font), phone connection, `finishToPhone()` (sends out what the phone was already given, once the mesh has stopped), battery voltage, plugged in, `radioSending()`, power off, restart, last GPS fix and when it was / GPS on / saved location. Move to a new board by changing this file. |
| `Gestures.h/.cpp` | One-button gesture detector: debounce; SHORT (tap, on release); SELECT (held 1 s, then released); BACK (still held after the screen's back time, `setBackAfter()`; fires while held, and only where the screen has a back); DOWN edge for wake and cancel; hold-bar stage and progress. `frozenMs()` is how long the radio was held up just before; that time does not count as holding. (Measured on the V3: a pass of the main loop that draws takes about 30 ms, and the longest seen with the app connected was 222 ms. Both are below `LOOP_FROZEN_MS`, 250.) No double or triple press. |
| `Inbox.h/.cpp` | What happens to a message on its way into the store, in `receive()`: repeats are skipped, Auto locations keep one row per person, reactions go in quietly. Its answer tells the UI what changed. Also `splitSender()`, which finds where the name ends in a channel's "name: text": at the first ": ", unless the radio knows somebody by a longer name. |
| `ScreenText.h/.cpp` | UTF-8 to "screen text", one byte per character (ASCII and Latin-1), so that measuring, cutting and wrapping never split one. Emoji become words, other accented letters lose their accent. Then to each board's font: code page 437 on the V3, Latin-1 as UTF-8 on the T114. |
| `Extras.h/.cpp` | The phone app's extras in words: reactions (this app's and MeshCoreOne's), GIFs, pins, contacts, locations, replies, and text packed with SMAZ. Used when drawing; the store keeps the original. |
| `PhoneQueue.h/.cpp`, `QueueRecord.cpp` | Keeps MeshCore's queue for the phone while the radio is off, in `/musf_queue`: "MUQ1", then per message its length, the message and a 2-byte checksum. On the T114 the file is on ExtraFS, next to the contacts. `roomForFile()` always leaves room for a full contact list (MeshCore deletes the old list before it writes the new one). It leaves no extra room for the adverts MeshCore stores (see Known limits). Written at Power off, at the V3's low-battery shutdown, and every 10 minutes on a T114 that is LOW. Read at power-on. Written again when the phone leaves with only some of the messages, and deleted once it has them all. |
| `Ui.h/.cpp` | The UI controller: Home (with the battery), Chat (list, Load more, full text with scroll), Send, Location, Channels, Settings, cancel window, result messages, screen timeout, message wake, recovery mode, low-battery shutdown, Power off. `keepChatPlace()` keeps the highlighted or open message when a new one arrives. `backAfter()` is how long back takes on each screen. `runShutdown()` turns the radio off in steps (see Power off below), `runRestart()` restarts it from recovery mode, and `checkBattery()` also runs on a radio with a broken screen. `textWidth()` and `drawFit()` replace the display's own measuring, which on the V3 never reports more than one line. |
| `Battery.h/.cpp` | Battery percentage: the middle of the last 5 readings, in steps of at least 3, so it does not flicker. Same formula as the stock UI and the phone app. |
| `Channels.h/.cpp`, `ChannelTag.cpp` | Which channel codes go to: a 24-bit tag made from the channel's key, and the search for the slot that holds that channel now. Also the list on the Channels screen: the channels in the order of their slots, without the empty ones. |
| `Clock.h/.cpp`, `ClockRules.cpp` | Saves the clock in a file of its own, `/musf_clock` (8 bytes, with a check value), and moves the clock forward to it at power-on. Also `uptimeSecs()`. |
| `Format.h/.cpp` | `formatAge()`: "45s", "12m", "2h", "5d". |
| `Settings.h/.cpp`, `SettingsText.cpp` | Settings that survive power-off. Saved as one short text (`c0t30w1a0k2485799` = channel slot, timeout in seconds, cancel window, Auto location, channel tag) under the key `musf` in the `custom` section of MeshCore's `/prefs.json`, written with `MyMesh::savePrefs()`. Damaged or missing fields fall back to the defaults. |
| `CannedCodes.h` | **The file the PD edits**: the 5 code texts, fixed order, with build-time checks (count, non-empty, length <= 100). |
| `SplashBitmap.h` | Boot screen picture: 128x64, 1 bit per pixel, 1,024 bytes in flash, drawn with `DisplayDriver::drawXbm`. Text is part of the picture, so both boards show the same thing. |
| `Send.h/.cpp` | Transmit path. `sendChannelText()` calls `BaseChatMesh::sendGroupMessage` exactly as the phone app path does (MyMesh `CMD_SEND_CHANNEL_TXT_MSG`), with the radio's own unique timestamp. No phone needed. |
| `Location.h/.cpp`, `LocationRules.cpp` | All position logic: live GPS, else live phone, else the more recent of the two, else saved, else none (PLAN.md Addendum 32). Formats and sends "POS lat,lon (source, age)" (5 decimals) through `sendChannelText`; what Auto sends ends in ", auto)". `AutoTimer` decides when Auto posts next and when it tries again. Turns GPS on at boot on GPS boards. Decides which phone locations are written to flash. |
| `MessageStore.h/.cpp` | Fixed 50-message RAM ring buffer, received and own (`outgoing`) messages in arrival order. Index 0 is newest; full means the oldest is overwritten. `arrived` is `uptimeSecs()`, not the clock, so correcting the clock does not change any message's age. `copyUtf8()` truncates on a character boundary. |
| `StoreListener.h/.cpp` | Takes MyMesh's single listener slot and hands plain-text DMs, room and channel messages to `addToChat()`. Finds the name of the person who wrote a room message. Other events fall through to `MeshEventListener`'s empty defaults. |
| `SerialConsole.h/.cpp` | `musf dump / fill / clear / state / press / help` on USB serial. `musf fill` adds test messages as if they had just arrived; `musf state` prints the screen, selected row, settings, battery, location source and clock; `musf press <ms>` (1 to 8000) acts as the button, so a script can test the UI. Writes at most `Serial.availableForWrite()` bytes per loop pass, so it never blocks. |
| `test/gestures_test.cpp` | Host-side test of `Gestures` (run command at the top of the file). Not compiled into firmware. |
| `test/settings_test.cpp`, `battery_test.cpp`, `clock_test.cpp`, `location_test.cpp`, `inbox_test.cpp`, `text_test.cpp`, `queue_test.cpp` | Host-side tests of the saved-settings text (including damaged values) and channel tag, the battery percentage, the clock rules, the location rules and wording, what `receive()` does with a message, text on the screens (including the app's extras), and the `/musf_queue` file (cut short or damaged too). Not compiled into firmware. The files with the rules (`SettingsText`, `ChannelTag`, `Battery`, `ClockRules`, `LocationRules`, `Format`, `Inbox`, `MessageStore`, `ScreenText`, `Extras`, `QueueRecord`) use no Arduino or MeshCore code, so they run on a computer. |

Hooks in stock files (all `#ifdef MESHUSF_UI`, marked `// MESHUSF`):

- `examples/companion_radio/main.cpp`: include `meshusf/MeshUSF.h`. In `setup()`, `meshusf::begin(the_mesh, store, disp, &interface_manager)` runs **instead of** `ui_task.begin(...)` and `setListener(&ui_task)`. In `loop()`, `meshusf::loop()` runs instead of `ui_task.loop()`. `loopCore()` returns at once when `meshusf::allSaved()` says that the radio is about to turn off. With the flag off, the stock lines run unchanged.
- `examples/companion_radio/MyMesh.h`: `isCLIRescue()` accessor, so MeshUSF stays off Serial and flash while CLI Rescue uses them.
- `examples/companion_radio/MyMesh.h`: `getPhoneQueueLen()`, `getPhoneQueueFrame()` and `restorePhoneQueueFrame()`, so `PhoneQueue.cpp` can keep the phone's queue while the radio is off, and `saveContactsNow()`, which writes changed contacts at once instead of about 5 s later. `hasOutbound()` is one half of stock's `hasPendingWork()`, for turning off.
- `examples/companion_radio/MyMesh.cpp`, `onSignedMessageRecv()`: tells `meshusf::onRoomPoster()` who wrote a room message, because the listener that is called next is not told.
- `examples/companion_radio/MyMesh.cpp`, `CMD_SET_ADVERT_LATLON`: hands the location to `meshusf::onPhoneSetLocation()`, which keeps its own copy with the time, and answers whether it is worth a `savePrefs()` now. The reply to the app does not change. (Stock writes every location it is given; the app now sends one at least every 10 minutes.)
- `examples/companion_radio/MyMesh.cpp`, `CMD_SET_DEVICE_TIME`: tells `meshusf::onPhoneTime()` the phone's and the radio's time before stock code decides, so a saved clock that is far ahead is thrown away.
- `examples/companion_radio/MyMesh.cpp`, `CMD_SYNC_NEXT_MESSAGE`: `sentCopyForOlderApp()` turns a queued copy of a radio-sent message into the older frame if the app that collects it needs that. Other frames pass through untouched.
- `examples/companion_radio/MyMesh.cpp`: includes `meshusf/MeshUSF.h`; after a successful phone-app send, `CMD_SEND_TXT_MSG` (plain text) calls `meshusf::onPhoneSentDirect()` and `CMD_SEND_CHANNEL_TXT_MSG` calls `meshusf::onPhoneSentChannel()`, so messages typed in the app also show in the radio's Chat as yours. What the app sends again (same timestamp and text) is stored once (`Inbox.h`).
- `examples/companion_radio/MyMesh.h` + `MyMesh.cpp`: `queueSentChannelCopy()`, which puts a copy of a radio-sent channel message in the phone's offline queue, built like `onChannelMessageRecv()` builds a received one (SNR 0, path_len 0), always as a V3 frame, because the app's version is not known before its first connection. Byte 3 (reserved2) is `0x80` = "sent by this radio" (`MESHUSF_FLAG_SENT_BY_THIS_RADIO`), which the MeshUSF client uses to show the copy as sent from your device. Called from `Send.cpp` when `COPY_SENT_TO_PHONE` is true. PLAN.md Addendum 21-22.

What MeshUSF took over from the stock `UITask` (so nothing is lost when it is replaced):

- `user_btn.begin()` (in `hw::begin`).
- Low-battery shutdown under `AUTO_SHUTDOWN_MILLIVOLTS` (V3: 3400 mV), now without the stock blocking `delay(3000)`.
- CLI Rescue: hold for 5 s, pressed while the boot screen is showing. (Stock: a long press in the first 8 s.)
- Showing the BLE PIN (Home footer).
- The battery level (Home header, next to the page number).
- First press only wakes the screen.
- Shutdown page: now Settings > Power off.

Power off (`Screen::POWER_OFF` in `Ui.cpp`, `hw::powerOff()`), checked on the V3:

- `ESP32Board::enterDeepSleep(0)` clears every wake source, so the PRG button does not wake the V3; RST does. `NRF52Board::powerOff()` sets no button wake either, so the T114 should also need RST (from the code; not tested on a board, nor with USB plugged in).
- It goes in steps (`OffStep`). SAVE: "Saving...", until nothing was left to send (`stillSending()`) for `RADIO_QUIET_MS`, at most `POWER_OFF_MAX_MS` (`LOW_BATT_MAX_MS` on an empty battery), and then `saveBeforePowerOff()`. READ: "To turn back on, press RST" and what was kept, for `POWER_OFF_SHOW_MS` (`LOW_BATT_SHOW_MS`). Then off. Measured on the V3: the save takes 0.7 s with 12 messages waiting and 1.6 s with 256 of the longest; putting them back at power-on takes 0.2 s at most.
- **Nothing is written to flash while "press RST" is up.** The T114 writes its flash in 4 KB pages, and a reset in the middle of one can lose contacts, channels or the radio's own key. MeshCore writes at many moments of its own: changed contacts, each advert it hears, what the phone app sets. So in READ (`allSaved()`) `loopCore()` leaves the mesh, the phone link and the sensors alone. The one thing that still runs is `hw::finishToPhone()`: a message leaves the queue when the phone asks for it, but goes out over Bluetooth a moment later, and would be lost in between.
- **Never restart a T114 with the button down** (`hw::reboot()`): its bootloader reads the same button at reset and goes into update mode. That is why recovery mode restarts only after the button is let go, and `runRestart()` looks at it again after saving.

Phone and radio at the same time: received messages go into the phone's offline queue before MeshUSF's listener is called (`MyMesh.cpp`, `addToOfflineQueue()` then `_listener`), so the radio UI cannot take one from the phone. Both sides change settings through the same `NodePrefs` and `savePrefs()`, so neither overwrites the other.

Not carried over: the stock home pages (radio info, recent adverts, discovery, GPS page) and the buzzer toggle (neither board has a buzzer). The stock `ui_task` object is still constructed by the board's `target.cpp` but never started.

Known limits:

- **Plugged in:** the T114 can tell (`isExternalPowered()` reads the nRF52840's USB power detection), so Home shows a bolt there. For the V3, stock MeshCore has no support for it, and a web search found no documented pin that senses USB power or charging (Heltec's schematic was not checked). The V3 therefore shows only the level.
- **Battery percentage** is a straight line from 3.0 V to 4.2 V, as everywhere in MeshCore, and real batteries do not empty in a straight line. That is why "LOW" goes by the voltage (`BATTERY_LOW_MV`).
- **Clock after power-on:** still behind by the time the radio was off, and after RST or a dead battery by up to an hour more, until a phone or GPS sets it.
- Channel messages: the listener API passes no sender timestamp, so the store uses the radio's clock at arrival for `sender_ts`.
- Channel sender split: a sender name that itself contains `": "` is split at the first one, unless it is this radio's own name or a contact's.
- **Messages for the phone** survive Power off, and on the V3 an empty battery, but not RST or taking the battery out: then only what was already in the file, and the phone has not picked up yet, comes back. RST while the phone is still collecting them hands over some of them twice.
- **T114, long contact list:** `/musf_queue` and MeshCore's file of 100 adverts (`/adv_blobs`, used by "Copy contact" and "Share contact by advert" in the app) share ExtraFS. To change one advert LittleFS needs room for a second copy of what follows it. With more than about 250 contacts and a long `/musf_queue` there may not be enough, and MeshCore then keeps the old advert. Contacts and channels always fit.
- **Broken screen:** the radio still works with the phone app, keeps messages at an empty battery, and the V3 turns itself off. Its menus and Auto location do not run.
- **T114, empty battery:** no automatic turn-off, as in stock (`AUTO_SHUTDOWN_MILLIVOLTS` is not set for it; several other nRF52 companions use 3300). See PLAN.md Addendum 51.
- Messages the radio sends itself (canned codes) would not appear in the phone app's chat history, because the app only records messages it sent. Trial fix: `COPY_SENT_TO_PHONE` hands the phone a copy in the received-channel-message frame (see hooks above). How the app styles that copy is up to the app.
- Opening the V3's USB serial port from macOS restarts the ESP32-S3 (seen as `rst:0x1 (POWERON)`), which empties the RAM store, even with DTR and RTS held off. For bench tests, connect first and keep the port open, then send messages and run `musf dump`.

## 15. Open questions (do not guess, ask)

1. ~~Setting a saved location without a phone.~~ Decided in Phase 4: the phone app sets it (the MeshUSF client does so automatically); no serial command.
2. **T114 pin 37.** The stock T114 env sets `SX126X_POWER_EN=37` (`variants/heltec_t114/platformio.ini:26`), and `T114Board` drives it as an output, HIGH (`T114Board.cpp:51-57`). The same env and `variant.h:132` also use 37 as `PIN_GPS_TX` (GPS to CPU). Still open after Phase 4: check this against the Heltec T114 schematic and a real GPS fix on a T114 (the GPS path is built but untested on hardware).
3. ~~Replace or wrap the stock UI?~~ Decided in Phase 2: MeshUSF replaces `UITask` (section 14).
4. ~~Powering off without a switch.~~ Decided in Phase 5: Settings > Power off. **Still open for the T114 case design:** volunteers need to reach the RST button to turn the radio back on.
5. ~~Clock after power-off.~~ Fixed after the bug report: the radio saves its clock and carries on from there (PLAN.md Addendum 34). Only the time it was off is still missing until a phone or GPS sets it.
