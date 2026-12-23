# MeshUSF Plan

The original project prompt is reproduced verbatim below. Decisions made after it are recorded in the Addendum at the end; where they differ, the Addendum wins.

---

This repo is the MeshUSF organization's copy of MeshCore, freshly cloned. Nothing MeshUSF-specific exists in it yet.

CONTEXT
MeshUSF is a phone-free standalone layer on top of stock MeshCore companion firmware, built for USF CERT volunteers. Test hardware is the Heltec WiFi LoRa 32 V3 and V4 (ESP32-S3, SX1262, 0.96" 128x64 OLED, one user button). Keep board-specific code (button pin, display size, GPS) behind a small adapter so we can move to another board later.

SETUP
1. Run git remote -v. If there is no remote for the original MeshCore repo, add it as upstream: https://github.com/meshcore-dev/MeshCore.git. Fetch tags from upstream.
2. Find the latest stable companion release tag and create branch meshusf/v2 from it. Tell me the tag and how far it is behind upstream main.
3. Find the exact companion BLE envs with display for Heltec V3 and V4. Tell me both names.
4. Create docs/meshusf/PLAN.md containing this prompt verbatim, and create CLAUDE.md at the repo root so every session reads PLAN.md and ARCHITECTURE.md first.
5. Write docs/meshusf/ARCHITECTURE.md for these boards with file and line references: where the button is read and whether MomentaryButton already detects double click, the OLED driver and UITask home screen, channel and DM receive callbacks, the send functions the app path uses, how DM acks are reported, where advert lat/lon is set, GPS support for each board, and how prefs are persisted.
6. Build the stock V3 env, record RAM and flash as the baseline, and flash it. STOP so I can confirm the phone app pairs and the stock screen works.
7. Commit to meshusf/v2. Ask me before pushing anything to origin. Never push to main.

HARD RULES
- Do not change the mesh protocol, packet formats, routing, or the BLE companion protocol. The phone app must keep working exactly as stock.
- New code lives in new files under a meshusf/ folder next to the companion firmware. Hooks into existing files are minimal and marked // MESHUSF.
- All MeshUSF UI sits behind a build flag MESHUSF_UI. With the flag off, the firmware builds and behaves exactly as stock.
- New code calls the same send functions the app path uses and taps the same receive callbacks. The phone queue keeps getting every message.
- Fixed-size memory only. No malloc/new after startup. No blocking delays in the main loop.
- After every build, report RAM and flash compared with the previous build.
- Commit at the end of each phase and STOP for my hardware test. Ask before pushing.
- If anything conflicts with how MeshCore actually works, or a pin or hardware detail is unclear, stop and ask. Do not guess.

UI FRAMEWORK (one button)
Gestures:
- Short press: next item. Every list wraps from the last item back to the first.
- Long press: fires the moment an on-screen fill bar completes (about 0.7 s). On home it enters the highlighted menu. Inside any menu or screen it returns to home.
- Double click: selects the highlighted item. Double-click window about 350 ms, kept as a named constant.
- No Back items anywhere. No triple press.
Home: Chat, Send, Location, Settings. Short press moves across, and Settings wraps to Chat.
Chat: the 5 newest messages (newest first, unread marked), then "Load more: next 5". Double click on Load more shows the next 5 older messages, again followed by Load more. When the log runs out, Load more loops back to the newest 5. Double click on a message opens its full text and marks it read. In the full text view, short press scrolls if the text does not fit and long press returns home.
Send: Code 1 to Code 5 in a fixed order, wrapping. Double click on a code starts the cancel window.
Location: Send now, Auto on/off.
Settings: Default channel, Screen timeout, Cancel window on/off.
Cancel window: after a double click on any item that transmits or changes a setting, show "Sending in 3s / Press any to cancel" (or "Saving in 3s" for settings) with a visible countdown. Any press during the 3 s cancels. If Cancel window is off in Settings, the action runs immediately. Opening a message is instant and never uses the cancel window.
Screen: when the screen is off, the first press only wakes it. Screen timeout returns to home. A new message wakes the screen briefly.
Display: design for 128x64. Highlight the selected item with an inverted bar, show position such as 2/5, truncate long rows, and keep the fill bar and countdown clearly visible.

PHASES
Phase 1, message store: fixed RAM ring buffer of 50 messages (timestamp, sender, channel or DM, text, read flag), filled from the receive callbacks, cleared on power loss by design. Add a serial command to dump it. STOP.
Phase 2, UI: implement the framework above behind MESHUSF_UI. STOP.
Phase 3, canned codes: 5 codes compiled in from one header file the PD edits. Placeholders until CERT finalizes: "Help needed", "All clear", "Medical", "Need supplies", "Checking in". Fixed order, never re-sorted, so volunteers build muscle memory. Default destination is the default channel. Show "Sent" after transmit. For DMs, show "Delivered" when the ack arrives. Channel messages only show Sent. STOP.
Phase 4, location: put all GPS handling behind one interface in meshusf/. If the board has MeshCore GPS support, use it with GPS always on for now. If not, Send now uses the node's saved lat/lon (set from the phone app or serial CLI) and says "No GPS, saved location", or "No location set" if there isn't one. Post "POS lat,lon" with 5 decimals on the default channel and update the advert location. Auto sends on an interval with a 5 minute minimum. STOP.
Phase 5, phone coexistence and settings: the standalone UI and the phone app both work while a phone is connected. Persist default channel, screen timeout, cancel window, and auto location to flash using MeshCore's existing pattern. STOP.
Phase 6, testing: serial commands that force each power state (idle, screen on, GPS on, TX) for current measurement. Write docs/meshusf/TEST_PLAN.md with a bench checklist per feature and the field test (an untrained volunteer sends a code and reads replies in under 30 seconds). STOP.
Phase 7, release: a build script that outputs flashable firmware for V3 and V4, docs/meshusf/FLASHING.md (pio upload and the MeshCore web flasher's Custom Firmware option), and docs/meshusf/USER_CARD.md, a one-page card explaining the three gestures and the four home tiles.

Start with SETUP only. Show me your plan before changing anything.

---

## Addendum (decisions after the original prompt)

Recorded 2026-12-17.

1. **Target board is the Heltec Mesh Node T114** (nRF52840, SX1262, 1.14" ST7789 TFT, one user button), fitted with the real GPS module. This is the board for the final product.
2. **The Heltec V3 is the only test board.** The V4 is dropped from scope: no V4 envs, builds, testing or release artifacts. Everywhere the prompt says "V3 and V4", read "V3 (test) and T114 (target)".
3. Because the target is nRF52 and the test board is ESP32-S3, the board adapter must cover both chip families from the start (button, display, GPS, persistence, RAM budget). Anything that builds only for the V3 is not done.
4. The 128x64 design rule stands. MeshCore's T114 display driver presents a 128x64 logical canvas and scales it to the 240x135 panel, so one layout serves both boards.
5. Every build reports RAM and flash for both the V3 and the T114. The T114 has 256 KB RAM and is the tighter budget.
6. Phase 4 must use the T114's MeshCore GPS support (real GPS, always on for now). The V3 has no GPS and takes the saved-location path.
7. Phase 7's release script outputs firmware for the V3 (test) and the T114 (target).
8. Work for all phases goes on branch `meshusf/v2` and reaches `main` only through a pull request. Nothing is ever pushed to `main`.

### Phase 2 UI decisions (2026-12-17)

9. **Bluetooth PIN:** the radio picks a new random PIN at each power-on, and the phone needs it to pair. Home shows "PIN 123456" on its bottom line while no phone is connected, and "Phone connected" once one is. (The boot screen showed it too until item 27.)
10. ~~**No double click on Home** (changed after the first V3 test): only long press enters a menu, so someone tapping quickly through Home can't enter by accident. Screens where double click does nothing (Home, full message text) report each tap instantly instead of waiting `DOUBLE_CLICK_MS` for a possible second press.~~ *(Superseded by 18: there is no double click anywhere.)*
11. **Recovery mode is kept:** a long press in the first 8 s after power-on opens MeshCore's USB serial setup console (CLI Rescue), as stock does. After that, long press works as the UI spec says.
12. **Changing a setting:** each select (hold 1 s, let go) on a Settings row steps to the next value, through the "Saving in 3s" cancel window. Screen timeout steps 15s, 30s, 1m, 2m, 5m. Default channel steps through the channels configured on the node.
13. **Chat** shows 5 messages on screen at once, with "Load more" below them. "Load more" appears only when there are more than 5 messages.
14. **Phase 2 placeholders:** Send codes and Location "Send now" run the full cancel window but end with "Test only, not sent" (Phase 3 and Phase 4 make them real). Settings changes last until power-off (Phase 5 saves them: item 29).
15. **Home "Chat (N new)"** counts messages that arrived since Chat was last opened, so opening Chat resets it to 0. Each message's own `*` unread marker stays until that message is opened.
16. **Backing out of an open message returns to the Chat list** (changed after the V3 test), with that message still highlighted, so a reader who opened a message, on purpose or by accident, can keep their place. With the two-stage hold (18): hold 1 s and let go in a message to go back to the Chat list; keep holding to 2 s to go Home. Opening a message stays the only way to read text longer than a list row (about 20 characters on the 128x64 screen). A message that fits on one screen shows "Hold: back" at the bottom.
17. ~~**Double-click window is 200 ms** (`DOUBLE_CLICK_MS`), shortened from the spec's "about 350 ms" after the V3 test, so fast taps in Chat are less likely to open a message. Trial value: confirm on hardware, and again with gloves.~~ *(Superseded by 18.)*
18. **Two-stage hold replaces double click and long press** (decided after the V3 test, so fast tapping can never select by accident). Gestures are now:
    - **Tap** (let go before 1 s): next item. Reported the moment the button is released.
    - **Hold 1 s, then let go:** select (`SELECT_HOLD_MS` = 1000). While the bar fills, the bottom line shows just "Open" (or Send, Change, More, Chat) next to it.
    - **Keep holding to 2 s:** back (`BACK_HOLD_MS` = 2000): Home from any menu, and from an open message. At 1 s the bottom label goes away, the bar refills toward back, and the top line says "Keep holding: Home". Fires while still held. Where there is no back (Home), the label stays, inverted, because nothing switches.
    - On Home and the boot screen there is no back, so holding past 1 s and letting go at any point selects. The exception is the first 8 s after power-on, when holding to 2 s opens recovery mode (CLI Rescue), as in item 11.
    - The cancel window is unchanged: any press cancels it.
    This replaces the original spec's "Long press (about 0.7 s)" and "Double click (about 350 ms)". The user card (Phase 7) must describe tap, hold-and-let-go, and keep-holding.

### Phase 3 decisions (2026-12-20)

19. **Codes go to the default channel only.** The UI has no way to pick a direct-message recipient, so "Delivered" for DMs is not built yet; channel sends show "Sent" (channel messages have no acknowledgement). A DM option (per-code destination in `CannedCodes.h`, or replying to an open message) can be added later.
20. **Send rows show the code text** ("1 Help needed") rather than "Code 1". The order is fixed by `CannedCodes.h` and never re-sorted.
21. **Trial: radio-sent codes also show in the sending radio's phone app.** The companion protocol has no "sent by the radio" frame, so after sending, the radio queues a copy for its phone in the existing received-channel-message frame, with the same "<node name>: <text>" that went on air. How the app styles it (as "mine" or as incoming with this node's name) is up to the app. Switch: `COPY_SENT_TO_PHONE` in `Config.h`. To be kept or removed after the phone test.
22. **Sent-code copies carry a MeshUSF tag** (option 2, 2026-12-20): in the V3 received-channel-message frame, byte 3 (reserved2) bit 7 (`0x80`) means "sent by this radio". Stock firmware always sends 0 there, and apps that do not know the tag ignore the byte. The MeshUSF client (repo MeshUSF-client) shows tagged messages as sent from your device, with no notification. This gives one reserved byte a meaning (a small extension of the phone protocol, approved by the PD); older v2 frames cannot carry it.
23. **Your own messages show in the radio's Chat** (2026-12-20), so the conversation reads in order. Messages typed in the phone app (channel and DM) and codes sent from the radio are stored with an "outgoing" flag. Chat rows start with `>` and read `>Me: text` (channel) or `>Me>Alice: text` (DM); the full-text header says "Me" or "Me > Alice". They are stored as read, never wake the screen, and never count in the Home "N new" count. The screen is black and white, so the label replaces a colour.

### Phase 4 decisions (2026-12-20)

24. **Location priority** (from the team's developer; refined by 32): 1) the radio's own GPS fix (T114); 2) the location the phone app gave the radio over Bluetooth (`CMD_SET_ADVERT_LATLON`) since power-on; 3) the node's saved location from before; 4) none: "No location set", nothing sent. The result screen names the source ("GPS location", "Phone location", "Saved location"), and the Location screen footer shows which one "Send now" would use. On GPS boards, GPS is switched on at boot ("always on for now").
25. **The MeshUSF client sends the phone's location to the radio automatically** while connected (MeshUSF-client#9, separate from #8), so the V3 (no GPS) always has a fresh "Phone location". There is no MeshUSF serial command for setting a location; the phone app covers it.
26. **POS format and Auto** (the source and age were added by 32)**:** "POS <lat>,<lon>" with 5 decimals (fixed-point formatting), sent on the default channel through the canned-code path, so it also shows as yours in Chat and in the app. Auto sends right away when turned on, then every 10 minutes (`AUTO_LOCATION_INTERVAL_MS`, build-time minimum 5 minutes), quietly, and skips when there is no location. No extra advert is sent. (Corrected 2026-12-23: adverts carry the node's location only if that is turned on in the phone app.)

### UI design before Phase 5 (2026-12-22)

27. **Boot screen:** a full-screen picture for 2.5 s: the SCOPE shield, "Mesh USF" and "SCOPE@USF" (option D of four sketches). It replaces the text boot screen, so the firmware version and the PIN no longer show there; the PIN is on Home, which follows.

### Phase 5 decisions (2026-12-22)

28. **Settings > Power off** (asked for by the PD). The fourth Settings row turns the whole board off with MeshCore's own `board.powerOff()` (ESP32-S3 deep sleep, nRF52840 System OFF): radio, Bluetooth, screen and GPS stop, with the battery still plugged in. It always shows the 3 s cancel countdown, even when Cancel window is Off, then "Power off / To turn back on, press RST" for 4 s, and waits up to 15 s for messages still going out and contacts not yet written. Only the RST button, or removing and reconnecting power, turns it back on; the main button does not. The chip is off, not disconnected, so the battery still drains very slowly.
29. **Settings are saved the moment they change:** channel, screen timeout, cancel window and Auto location. A factory reset from the phone app puts them back to the defaults. If the saved channel is later deleted in the app, codes are not sent somewhere else (31 makes that hold when a new channel takes its place).
30. **Auto location left on starts again after power-on,** with the first post after a full interval (10 minutes), not straight away. GPS or the phone gets time to give a position, and power cycling cannot post more often than the limit.

### Fixes after the bug report (2026-12-23)

The PD asked for the 8 serious bugs, number 20, and a battery display. Numbers in brackets are from [BUG_REPORT.md](BUG_REPORT.md).

31. **Codes only go to the channel that was picked** (2; changes 29). MeshCore keeps channels in numbered places, and a new channel takes the place of a deleted one. The radio now also saves a short tag made from the channel's key. If that channel is gone, nothing is sent: the Send screen shows "To: not set", and choosing a code shows "Not sent / No channel set. See Settings > Channel". If the app moves the channel to another place, the radio finds it again. After this update a radio keeps the channel it was on.
32. **A location says where it came from and how old it is** (3 and 8; changes 24, 25 and 26). The message reads `POS 28.06410,-82.41330 (GPS)`, or `(GPS, 12m ago)`, `(phone)`, `(phone, 2h ago)`, `(saved, may be old)`; the radio's own screens say the same in words. GPS counts as live for 2 minutes. A phone counts as live for 15 minutes while it is connected, and for 2 minutes once it is not. The order is: live GPS, live phone, the more recent of the two, saved. The client now gives its location to radios with GPS too, so a T114 without a signal has one, and repeats it every 10 minutes when the phone is not moving. The radio writes it to flash only when it has moved, at most every 10 minutes, to spare the flash.
33. **Chat keeps your place** (6). A new message no longer changes which message is highlighted or open. One exception: with the top row highlighted and nobody pressing, the highlight stays on top, on the new message. A press within 0.6 s of that (`CHAT_TOP_GRACE_MS`) still means the message that was there before.
34. **The radio saves its clock** (1): one minute after power-on, every hour, and at Power off. At power-on it carries on from there, so only the time it was switched off is missing (and at most an hour more after RST or a dead battery) until a phone or GPS sets it. The client also notices a channel message whose time cannot be right. It shows and sorts it by a corrected time, or by when it was received, marked "Received".
35. **Codes sent before the phone's first connection reach the app** (5): the copy for the phone always carries the "sent by this radio" tag, and is turned into the older format only if an older app collects it. The client also shows a relayed code once instead of twice (4).
36. **Battery on Home:** a battery picture and a percentage next to the page number, with the same simple formula as the phone app. That formula reads high when a battery is nearly empty (the V3 turns itself off at 3.4 V, which it calls 33%), so below 3.55 V Home shows "LOW" instead. A bolt shows while plugged in, on the T114 only: no documented way to sense it was found for the V3.
37. **The client shows radio locations as map pins** (20): a "POS ..." message appears as the app's own Location button with its source and age, and opens on the map. Other MeshCore apps still show the plain text.
