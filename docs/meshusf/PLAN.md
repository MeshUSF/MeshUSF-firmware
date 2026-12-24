# MeshUSF Plan

The original project prompt is reproduced verbatim below, after a summary of where things stand. Decisions made after it are recorded in the Addendum at the end; where they differ, the Addendum wins.

---

## Where things stand (24 December 2026)

The PD wants the firmware finished by Friday, 25 December.

| Part | State |
|---|---|
| Setup and Phases 1 to 4 | Done, and tried by hand on a V3 |
| Phase 5, saved settings and Power off | Done. Tested on a V3 over USB, not yet by hand on battery alone |
| Fixes from testing ([BUG_REPORT.md](BUG_REPORT.md)) | 34 of 35 done, and number 9 in part. 1 to 8 were checked by hand, the rest by automatic tests |
| Channels screen (52) | Done, on the V3 since 24 December |
| **Phase 6, testing** | **Next. Not started** |
| **Phase 7, release** | Not started |

Everything for the radio is on `meshusf/v2`, in [pull request 1](https://github.com/MeshUSF/MeshUSF-firmware/pull/1) into `main`. The app's part is in five MeshUSF-client pull requests into `dev`: [8](https://github.com/MeshUSF/MeshUSF-client/pull/8), [9](https://github.com/MeshUSF/MeshUSF-client/pull/9), [10](https://github.com/MeshUSF/MeshUSF-client/pull/10), [11](https://github.com/MeshUSF/MeshUSF-client/pull/11) and [12](https://github.com/MeshUSF/MeshUSF-client/pull/12). They merge together without conflicts. Two of their checks (android and analyze) are red, for reasons in the app's own `dev`. Nobody has reviewed or merged any of the six yet.

**Left to build**

1. Phase 6: serial commands that hold the radio in one power state (idle, screen on, GPS on, sending) so that its current can be measured, and `TEST_PLAN.md`. To settle first: the sending state really transmits, so for how long, and on which channel?
2. Phase 7: the script that builds the files to flash for the V3 and the T114, `FLASHING.md`, `USER_CARD.md` (tap, hold and let go, keep holding; the five rows of Home), and a version name.

**Left to do by people**

1. **Get a T114 with GPS and test on it.** It is the board for the final product, and nothing here has ever run on one. To check: flashing it, screen, button, GPS (and pin 37, [ARCHITECTURE.md](ARCHITECTURE.md) section 15), phone, Power off and RST, battery (51), storage.
2. CERT's final words for the five codes. `CannedCodes.h` still has the placeholders.
3. A code from one radio to another and back, over the air, with the current version. The last such test was before the fixes.
4. The current measurements (needs a meter), and the field test with an untrained volunteer.
5. Review and merge the pull requests.

**To decide**

- Is the menu redesign part of this release, or does it come after? The user card describes the menus, so this has to be settled before Phase 7.
- The T114's case has to leave RST reachable: only RST turns the radio back on.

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
11. **Recovery mode is kept:** MeshCore's USB serial setup console (CLI Rescue), as in stock. *(How to open it changed: see 39.)*
12. **Changing a setting:** each select (hold 1 s, let go) on a Settings row steps to the next value, through the "Saving in 3s" cancel window. Screen timeout steps 15s, 30s, 1m, 2m, 5m. ~~Default channel steps through the channels configured on the node.~~ *(The channels have a list of their own since 52.)*
13. **Chat** shows 5 messages on screen at once, with "Load more" below them. "Load more" appears only when there are more than 5 messages.
14. **Phase 2 placeholders:** Send codes and Location "Send now" run the full cancel window but end with "Test only, not sent" (Phase 3 and Phase 4 make them real). Settings changes last until power-off (Phase 5 saves them: item 29).
15. **Home "Chat (N new)"** counts messages that arrived since Chat was last opened, so opening Chat resets it to 0. Each message's own `*` unread marker stays until that message is opened.
16. **Backing out of an open message returns to the Chat list** (changed after the V3 test), with that message still highlighted, so a reader who opened a message, on purpose or by accident, can keep their place. With the two-stage hold (18): hold 1 s and let go in a message to go back to the Chat list; keep holding to 2 s to go Home. Opening a message stays the only way to read text longer than a list row (about 20 characters on the 128x64 screen). A message that fits on one screen shows "Hold: back" at the bottom.
17. ~~**Double-click window is 200 ms** (`DOUBLE_CLICK_MS`), shortened from the spec's "about 350 ms" after the V3 test, so fast taps in Chat are less likely to open a message. Trial value: confirm on hardware, and again with gloves.~~ *(Superseded by 18.)*
18. **Two-stage hold replaces double click and long press** (decided after the V3 test, so fast tapping can never select by accident; 38 and 39 changed how long back and recovery take). Gestures are now:
    - **Tap** (let go before 1 s): next item. Reported the moment the button is released.
    - **Hold 1 s, then let go:** select (`SELECT_HOLD_MS` = 1000). While the bar fills, the bottom line shows just "Open" (or Send, Change, More, Chat) next to it.
    - **Keep holding to 2 s:** back (`BACK_HOLD_MS` = 2000): Home from any menu, and from an open message. At 1 s the bottom label goes away, the bar refills toward back, and the top line says "Keep holding: Home". Fires while still held. Where there is no back (Home), the label stays, inverted, because nothing switches.
    - On Home and the boot screen there is no back, so holding past 1 s and letting go at any point selects. The exception is the boot screen, where holding for 5 s opens recovery mode (39).
    - Any press cancels the cancel window.
    This replaces the original spec's "Long press (about 0.7 s)" and "Double click (about 350 ms)". The user card (Phase 7) must describe tap, hold-and-let-go, and keep-holding.

### Phase 3 decisions (2026-12-20)

19. **Codes go to the default channel only.** The UI has no way to pick a direct-message recipient, so "Delivered" for DMs is not built yet; channel sends show "Sent" (channel messages have no acknowledgement). A DM option (per-code destination in `CannedCodes.h`, or replying to an open message) can be added later.
20. **Send rows show the code text** ("1 Help needed") rather than "Code 1". The order is fixed by `CannedCodes.h` and never re-sorted.
21. **Radio-sent codes also show in the sending radio's phone app** (a trial at first, kept after the phone test on 2026-12-20)**.** The companion protocol has no "sent by the radio" frame, so after sending, the radio queues a copy for its phone in the existing received-channel-message frame, with the same "<node name>: <text>" that went on air. How the app styles it (as "mine" or as incoming with this node's name) is up to the app. Switch: `COPY_SENT_TO_PHONE` in `Config.h`.
22. **Sent-code copies carry a MeshUSF tag** (option 2, 2026-12-20): in the V3 received-channel-message frame, byte 3 (reserved2) bit 7 (`0x80`) means "sent by this radio". Stock firmware always sends 0 there, and apps that do not know the tag ignore the byte. The MeshUSF client (repo MeshUSF-client) shows tagged messages as sent from your device, with no notification. This gives one reserved byte a meaning (a small extension of the phone protocol, approved by the PD); older v2 frames cannot carry it.
23. **Your own messages show in the radio's Chat** (2026-12-20), so the conversation reads in order. Messages typed in the phone app (channel and DM) and codes sent from the radio are stored with an "outgoing" flag. Chat rows start with `>` and read `>Me: text` (channel) or `>Me>Alice: text` (DM); the full-text header says "Me" or "Me > Alice". They are stored as read, never wake the screen, and never count in the Home "N new" count. The screen is black and white, so the label replaces a colour.

### Phase 4 decisions (2026-12-20)

24. **Location priority** (from the team's developer; refined by 32): 1) the radio's own GPS fix (T114); 2) the location the phone app gave the radio over Bluetooth (`CMD_SET_ADVERT_LATLON`) since power-on; 3) the node's saved location from before; 4) none: "No location set", nothing sent. The result screen names the source ("GPS location", "Phone location", "Saved location"), and the Location screen footer shows which one "Send now" would use. On GPS boards, GPS is switched on at boot ("always on for now").
25. **The MeshUSF client sends the phone's location to the radio automatically** while connected (MeshUSF-client#9, separate from #8), so the V3 (no GPS) always has a fresh "Phone location". There is no MeshUSF serial command for setting a location; the phone app covers it.
26. **POS format and Auto** (the source and age were added by 32)**:** "POS <lat>,<lon>" with 5 decimals (fixed-point formatting), sent on the default channel through the canned-code path, so it also shows as yours in Chat and in the app. Auto sends every 10 minutes (`AUTO_LOCATION_SECS`, build-time minimum 5 minutes), counted from the last location that went out (44). No extra advert is sent. (Corrected 2026-12-23: adverts carry the node's location only if that is turned on in the phone app.)

### UI design before Phase 5 (2026-12-22)

27. **Boot screen:** a full-screen picture for 2.5 s: the SCOPE shield, "Mesh USF" and "SCOPE@USF" (option D of four sketches). It replaces the text boot screen, so the firmware version and the PIN no longer show there; the PIN is on Home, which follows.

### Phase 5 decisions (2026-12-22)

28. **Settings > Power off** (asked for by the PD). The last Settings row turns the whole board off with MeshCore's own `board.powerOff()` (ESP32-S3 deep sleep, nRF52840 System OFF): radio, Bluetooth, screen and GPS stop, with the battery still plugged in. It always shows the 3 s cancel countdown, even when Cancel window is Off, then "Power off / Saving..." while messages still go out (up to 15 s) and everything is saved, contacts and messages the phone has not picked up included (43), and then "To turn back on, press RST" for 4 s (50). Only the RST button, or removing and reconnecting power, turns it back on; the main button does not. The chip is off, not disconnected, so the battery still drains very slowly.
29. **Settings are saved the moment they change:** channel, screen timeout, cancel window and Auto location. A factory reset from the phone app puts them back to the defaults. If the saved channel is later deleted in the app, codes are not sent somewhere else (31 makes that hold when a new channel takes its place).
30. **Auto location left on starts again after power-on,** with the first post after a full interval (10 minutes), not straight away. GPS or the phone gets time to give a position, and power cycling cannot post more often than the limit. Home says when it is on, or cannot send (44).

### Fixes after the bug report (2026-12-23)

The PD asked for the 8 serious bugs, number 20, and a battery display. Numbers in brackets are from [BUG_REPORT.md](BUG_REPORT.md).

31. **Codes only go to the channel that was picked** (2; changes 29). MeshCore keeps channels in numbered places, and a new channel takes the place of a deleted one. The radio now also saves a short tag made from the channel's key. If that channel is gone, nothing is sent: the Send screen shows "To: not set", and choosing a code shows "Not sent / No channel set. See Home > Channels". If the app moves the channel to another place, the radio finds it again. After this update a radio keeps the channel it was on.
32. **A location says where it came from and how old it is** (3 and 8; changes 24, 25 and 26). The message reads `POS 28.06410,-82.41330 (GPS)`, or `(GPS, 12m ago)`, `(phone)`, `(phone, 2h ago)`, `(saved, may be old)` (and `, auto)` at the end if Auto sent it: 40); the radio's own screens say the same in words. GPS counts as live for 2 minutes. A phone counts as live for 15 minutes while it is connected, and for 2 minutes once it is not. The order is: live GPS, live phone, the more recent of the two, saved. The client now gives its location to radios with GPS too, so a T114 without a signal has one, and repeats it every 10 minutes when the phone is not moving. The radio writes it to flash only when it has moved, at most every 10 minutes, to spare the flash.
33. **Chat keeps your place** (6). A new message no longer changes which message is highlighted or open. One exception: with the top row highlighted and nobody pressing, the highlight stays on top, on the new message. A press within 0.6 s of that (`CHAT_TOP_GRACE_MS`) still means the message that was there before.
34. **The radio saves its clock** (1): one minute after power-on, every hour, and at Power off. At power-on it carries on from there, so only the time it was switched off is missing (and at most an hour more after RST or a dead battery) until a phone or GPS sets it. The client also notices a channel message whose time cannot be right. It shows and sorts it by a corrected time, or by when it was received, marked "Received".
35. **Codes sent before the phone's first connection reach the app** (5): the copy for the phone always carries the "sent by this radio" tag, and is turned into the older format only if an older app collects it. The client also shows a relayed code once instead of twice (4).
36. **Battery on Home:** a battery picture and a percentage next to the page number, with the same simple formula as the phone app. That formula reads high when a battery is nearly empty (the V3 turns itself off at 3.4 V, which it calls 33%), so below 3.55 V Home shows "LOW" instead. A bolt shows while plugged in, on the T114 only: no documented way to sense it was found for the V3.
37. **The client shows radio locations as map pins** (20): a "POS ..." message appears as the app's own Location button with its source and age, and opens on the map. Other MeshCore apps still show the plain text.

### The other 20 fixes (2026-12-23)

The PD asked for the rest of [BUG_REPORT.md](BUG_REPORT.md) to be fixed. Numbers in brackets are from there. The choices below were made while fixing. The PD tried the button afterwards (38), and decided that the rest is too small to check by hand: own tests are enough for fixes like these.

38. **The button and its timings stay as in 18** (PD, 2026-12-24): tap = next; hold 1 s and let go = select; still holding at 2 s = Home, on every screen; any press cancels the countdown, from its first moment; "Sent" and "Cancelled" show for 1.5 s. **Do not change a gesture, a timing or what a press does without asking the PD first,** not even to fix a problem.
    - What is left of the fix for 9 and 26 is only what the screens say: Home shows "Nothing was sent" after a hold on a row that sends something, and "Cancelled" says what did not happen.
    - Tried and taken back: 4 s to leave such a row, ignoring a press in the first 0.5 s of the countdown, and 4 s of "Cancelled". Leaving Send felt slow, and letting go early started a send. A better way out of Send belongs in the menu redesign.
39. **Recovery mode opens only from the boot screen** (13; changes 11 and 18): press while the picture is showing and hold for 5 s (`RECOVERY_HOLD_MS`). Holding on Home never opens it. To leave, hold for 2 s and let go; the radio saves everything ("Restarting...") and restarts, but only while the button is up. That matters on the T114: its bootloader takes a reset with the button down as "update mode". For the same reason the button must not be down yet at power-on or RST, on either board.
40. **Auto locations get one row per person in Chat** (10). A post by Auto ends in `, auto)`. It replaces that person's last Auto row on the same channel without waking the screen or counting as new. If there was none for 30 minutes (`AUTO_ROW_QUIET_SECS`), it is news again and goes to the top. A location sent by hand is an ordinary message. The phone still gets every post.
41. **The app's extras are shown in words** (12): reactions, GIFs, pins, shared contacts and locations, replies, and text the app compressed. This is done when drawing; the store keeps the original. Reactions come in quietly: already read, and without waking the screen. The two kinds of reaction code (this app's and MeshCoreOne's) are both known.
42. **Repeats are skipped** (16 and 29). A direct, room or own message with the same sender, time and text as one that is still in the store is not added again. Received channel messages are not checked: the mesh itself drops their repeats.
43. **Messages for the phone are kept while the radio is off** (17; changes 28). MeshCore holds up to 256 of them in RAM only. MeshUSF writes them to a file of its own at Power off, and when the V3 turns itself off on an empty battery, and puts them back at power-on. The screen says how many: "Kept for phone: 12", "Kept 89 of 256 msgs" or "Phone msgs not kept".
    - The T114 has no automatic turn-off, so there it saves every 10 minutes from LOW on (`LOW_BATT_SAVE_MS`).
    - The file shares the T114's 100 KB with the contacts. It always leaves room for a full contact list. If that means not all messages fit, the newest are kept. It sets no room aside for the adverts MeshCore stores (for "Copy contact" and "Share contact by advert" in the app), because messages matter more: with more than about 250 contacts and a long file, some adverts are not stored until the phone has the messages.
    - Once the phone has them all the file is deleted. If the phone leaves with only some, the file is written again without those, so RST does not hand them over twice. RST while the phone is still collecting can.
    - After "erase" in recovery mode nothing is written back.
    - RST, or taking the battery out, still loses what came in since power-on.
    - The client leaves the time of kept messages alone, instead of correcting it as it does for codes sent since power-on (34).
44. **Auto says when it cannot send** (18 and 28; changes 26 and 30). Home shows "Location: Auto on" or "Location: can't send". The Location screen shows "Next one in 7m", or "Can't send now:" and the reason. A post that could not go out is tried again every 15 s (`AUTO_RETRY_SECS`). The 10 minutes count from the last location that went out, by Auto or by hand, so turning Auto off and on does not post again. Auto does not post during a countdown or while turning off.
45. **Accents and emoji on both screens** (19 and 35). Text is turned into one byte per character before it is measured or drawn. The V3's font has most accented small letters, but most capitals lose their accent there. The T114's font has all of Latin-1. About 350 emoji become words, like "(siren)", and any other "(emoji)". Names leave emoji out. Other alphabets show as "???". The T114 also has its own line spacing now, so tails of letters are not cut off.
46. **A radio that was never set up says so** (21): "New radio / Set it up in the phone app first" for 8 s after the boot screen, or until a press. "Never set up" means that it still has the name it made from its own key. MeshUSF builds start such a radio on the client's USA/Canada setting (910.525 MHz, SF 7) instead of MeshCore's European one. A radio that was set up keeps its own. Settings shows the radio's name on its bottom line.
47. **Names with `[`, `]` and `:`** (22). In a channel, MeshCore sends "name: text". Both the radio and the client now find where the name ends even if it has such characters in it, with the help of the names they know. The client (MeshUSF-client#11) refuses them in a new name, because other apps still get it wrong.
48. **What the screens say** (23, 25, 27 and 33). A message's age counts from when it came in, not by the clock. An open message shows the sender, the place and the age on the top line if they all fit; if not, the place is the first line of the text. "New: Ana" is on the top line, and does not show when that message is in view already. A room message shows the person who wrote it (or the start of their key), with the room as its place.
49. **Moments when the radio is frozen do not count** (30), while it writes to flash for instance: not for a hold, and not for the countdown.
50. **Power off waits for the radio** (32; changes 28): until nothing was left to send for half a second, at most 15 s in all (6 s on an empty battery). The screen says "Saving..." until then and while everything is written. Only after that does it say "press RST", because a T114 that is reset in the middle of a write can lose its contacts, its channels or its own key. From then on the mesh and the phone stand still (`allSaved()`): nothing more comes in, so nothing is lost and nothing is written, not even by MeshCore itself. What the phone was given just before still goes out to it.
51. **Open: should the T114 turn itself off when its battery is empty?** Stock MeshCore leaves this out for the T114, though it does it on several other nRF52 radios, at 3.3 V. It would give a clear "Low batt" and a last save, but the right voltage, and what it takes to wake up again, need a real T114.

### Channels (2026-12-24)

52. **Radio: a "Channels" screen of its own** (changes 12). Home is now Chat, Send, Location, Channels, Settings, so the first three keep their places. The fifth item scrolls into view, and the PIN line stays. Channels lists every channel on the radio by name, opens on the one in use, and marks it with a check mark. "In use: Public" on the bottom line says it as well, for when that row is out of view. The button works as everywhere else (18): tap = next; hold 1 s and let go = switch, with the usual "Saving in 3s" countdown; 2 s = Home. This replaces Settings > Channel, which stepped through the channels one at a time without showing what came next. The highlight stays on the same channel when the phone adds or deletes others.
53. **App: the channel with the newest message on top,** like in a group chat. The channel list now starts on "Latest messages" instead of "Manual". Someone who has picked a sort keeps it, and so does someone who has dragged channels into an order. Dragging still needs "Manual". When a message moves a channel to the top, the rows change places without fading in again. It is in MeshUSF-client#12.
