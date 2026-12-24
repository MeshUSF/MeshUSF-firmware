# MeshUSF bug report

22 December 2026, updated 24 December. Covers firmware Phases 1 to 5 and the Mac test app (app pull requests [MeshUSF-client #8](https://github.com/MeshUSF/MeshUSF-client/pull/8), [MeshUSF-client #9](https://github.com/MeshUSF/MeshUSF-client/pull/9) and [MeshUSF-client #10](https://github.com/MeshUSF/MeshUSF-client/pull/10) together).

**In short:** testing found 35 problems, and 34 are fixed. Number 9 is fixed in part, because you want the button to stay as it was. Since 24 December everything is in the pull requests, on your V3 and in the test app. You checked the 8 serious ones by hand. The other 20 were tested in the simulator and over the cable.

| | Numbers | Your check |
|---|---|---|
| First round, 23 December | 1 to 8, 11, 14, 15, 20, 24, 31, 34 | Steps 1 to 8 [below](#what-you-checked-the-first-round) passed on 23 December |
| Second round, 24 December | 9, 10, 12, 13, 16 to 19, 21 to 23, 25 to 30, 32, 33, 35 | Only how the button feels. You decided that the rest is too small to check by hand |

**On 24 December you tried the button, and it was worse than before:** leaving Send took 4 seconds instead of 2, and letting go early started a send. The button and its timings are back to how they were. Nothing here has run on a real T114. The fix for 17 has limits, which are listed there.

Each problem is described as it was on 22 December. "Now" says what happens since the fix. Everything for the radio is on `meshusf/v2`, in [pull request 1](https://github.com/MeshUSF/MeshUSF-firmware/pull/1). In the app, 1, 4 and a part of 17 are in #8, 8 and 15 are in #9, 20 is in #10, and 22 is in [MeshUSF-client #11](https://github.com/MeshUSF/MeshUSF-client/pull/11).

**How sure I am** is marked on each one:

| Mark | Meaning |
|---|---|
| Your V3 | Seen on the real V3 over USB |
| Simulator | The radio's real menu code, run on the Mac with each board's real font |
| App code | The app's real code, run with the same data the radio sends |
| Read | Traced in the code, not run |

Pictures of the radio come from the simulator. App pictures are the app's real chat screen. All people and messages in them are made up. "testers guys" is your own test channel.

---

## A. Serious, all fixed

### 1. Fixed: A new code can be filed under an old date

**Radio and app. Your V3 + app code.**

- **What people see:** a new "Help needed" appears in the app above older messages, under a date from days ago. The alert still comes, but the bottom of the chat shows nothing new.
- **When:** the sender's radio was turned off and on with no phone nearby. The radio cannot keep time while off, so it starts from the last time it heard a contact. Your V3 came back 5.0 days behind, three times out of three.
- **On the T114:** it corrects itself once GPS gets a signal. Indoors it may not.
- Chat on the radios is not affected. It lists messages as they arrive.

**Now:** the radio saves its clock and carries on from there, so only the time it was off is missing, plus up to an hour if the power was cut. The app also works out the right time for your own codes. When it cannot know the time of someone else's, it says when the message arrived.

| Before: newest message under December 17 | Now | Now, when the real time is unknown |
|---|---|---|
| ![App chat with a new message under an old date](bug-report/app-old-date.png) | ![The same message last, at 10:31](bug-report/app-old-date-fixed.png) | ![A message marked Received 10:31](bug-report/app-received.png) |

### 2. Fixed: Codes can go to the wrong channel

**Radio. Simulator + app code.**

- **When:** the radio is set to one channel, someone deletes that channel in the app, then adds a different one. The new channel takes the old one's place, and the radio sends there.
- **What people see:** no warning. The only clue is the new name on the Send screen. Auto location gives no clue at all.
- Plan item 29 says codes will not go somewhere else. That only holds until a new channel is added.

**Now:** the radio knows its channel by the channel's key, not by its place in the list. If that channel is gone, it says "not set" and sends nothing until you pick another one in Channels.

| Before | Now |
|---|---|
| ![Send screen now pointing at a different channel](bug-report/wrong-channel.png) | ![To: not set, then Not sent](bug-report/wrong-channel-fixed.png) |

### 3. Fixed: An old location looks like a live one

**Radio. Read.**

- **What people see:** only "POS 28.06410,-82.41330". Nothing says whether it is from GPS right now or was saved weeks ago somewhere else.
- **When:** a T114 with no GPS signal, or a V3 with no phone since power-on, sends its "Saved location". "Phone location" can also be hours old, because the radio keeps calling it that until it is turned off.
- **Not tested:** phones probably stop giving the app their location once it is in the background.

**Now:** the radio's screen and the message both say where the location came from and how old it is: "(GPS)", "(phone, 12m ago)" or "(saved, may be old)".

![The four kinds of location on the radio](bug-report/location-source.png)

### 4. Fixed: Your own code shows up twice in your app

**App, from our pull request [MeshUSF-client #8](https://github.com/MeshUSF/MeshUSF-client/pull/8). App code.**

- **When:** your phone is connected and a repeater relays your code.
- **What you see:** the code once as yours, then again as a new, unread message from yourself.
- Messages typed in the app do not do this.

**Now:** it shows once, as yours, with the number of repeats that were heard.

| Before | Now |
|---|---|
| ![The same code shown twice](bug-report/app-shown-twice.png) | ![The code once, with 2 repeats](bug-report/app-shown-twice-fixed.png) |

**Merge #8 only with this fix in it.** Without it, everyone near a repeater sees their codes twice.

### 5. Fixed: Codes sent before your phone connects never reach your app

**Radio and app. App code + read.**

- **When:** turn the radio on, send a code, connect the phone later.
- **What you see:** everyone else got the code and the radio's Chat shows it, but your app never does.
- Once the phone has connected one time since power-on, later codes do reach it.

**Now:** they arrive as soon as the app connects, as yours and at the right time.

### 6. Fixed: Chat can open the wrong message

**Radio, both boards. Simulator.**

- **When:** a message arrives while you are holding the button on another one. The list moves down but the highlight stays put.
- **What you see:** a different message opens and is marked read.

![Dee was highlighted, Bo opened](bug-report/wrong-message.png)

**Now:** the highlight stays on the message you picked, and that one opens. Also checked on your V3.

### 7. Fixed: V3: long messages cannot be read to the end

**Radio, V3 only. Simulator.**

- **When:** a message is longer than 105 characters. The longest possible is about 155.
- **What you see:** the text runs into "Hold: back" and the rest cannot be reached. Pressing for more does nothing.

**Now:** every press shows the next lines, to the end. The T114 already did this right.

| Before | Now |
|---|---|
| ![V3, text runs off the screen](bug-report/long-message-v3.png) | ![V3, pressing shows the next lines](bug-report/long-message-v3-fixed.png) |

### 8. Fixed: The T114 never gets the phone's location

**App. App code.**

- You asked for GPS first, then the phone. The app does not share the phone's location with any radio whose GPS is switched on, and the T114's always is, even with no signal.
- **What you see:** indoors with the phone connected, the T114 says "No location set" or sends an old saved one.

**Now:** every radio gets the phone's location, and the T114's own GPS wins as soon as it has a signal. A phone that stays put repeats it every 10 minutes, so the radio knows it is still right.

---

## B. Things people will trip over

**9. Fixed in part: Holding too long sends nothing.** *(Radio. Simulator.)* A code goes out only if you let go between 1 and 2 seconds. Past 2 seconds the radio goes Home and never says that nothing was sent. An extra tap during the countdown also cancels. We designed it this way, but people under stress may hold longer.

**Now:** when you hold on and end up on Home, its top line says "Nothing was sent". The button itself works as it always did, because you like it that way: Home after 2 seconds, and any press cancels the countdown. I had first made Home take 4 seconds here, which made leaving Send slow. A better way out of Send belongs in the menu redesign.

![Still holding, then Home with Nothing was sent](bug-report/hold-too-long-fixed.png)

**10. Fixed: A team on Auto location drowns out Chat.** *(Radio. Simulator.)* With ten radios on Auto, each screen lights up 54 times an hour, and a real message is pushed out of Chat after 55 minutes. Even one radio alone fills its own Chat in 8.3 hours.

**Now:** each person on Auto has one row in Chat. New locations update that row quietly, without lighting up the screen or counting as new. After half an hour without one, the next is news again. A location that somebody sends by hand is an ordinary message. The phone app still gets every one.

![Two people on Auto take one row each](bug-report/auto-in-chat-fixed.png)

**11. Fixed: The radio never shows its battery level.** *(Radio. Read.)* Stock MeshCore shows a battery icon. Our screens do not. The V3 at least says "Low batt" before it shuts down. The T114 has no warning.

**Now:** Home shows a battery and a percentage, and says LOW when it is nearly empty. The T114 adds a lightning bolt while it is plugged in. The V3 cannot show that: a web search turned up no pin that senses USB power, and I have not checked its circuit diagram. The percentage is the same simple estimate the app uses, and it reads high near the end: a V3 turns itself off at about 33%.

![Battery on the V3](bug-report/battery-v3.png)

![Battery on the T114](bug-report/battery-t114.png)

**12. Fixed: The app's extras look like code on the radio.** *(Radio. Simulator, with the app's exact text.)* A thumbs-up shows as `r:3034:00`. Pins, GIFs, shared contacts and shared locations are just as hard to read. Each one lights up the screen and counts as new.

![App extras as code on the radio](bug-report/app-extras.png)

**Now:** Chat says in words what each one is. A reaction no longer lights up the screen or counts as new.

![The same extras in words](bug-report/app-extras-fixed.png)

![The same extras in words on the T114](bug-report/app-extras-fixed-t114.png)

**13. Fixed: Recovery mode is easy to open by accident.** *(Radio. Your V3.)* Hold for 2 seconds on Home within about 5 seconds of it appearing after power-on, and recovery mode opens. The phone stops working with the radio, and only RST gets you out.

**Now:** it opens only if you hold the button for 5 seconds while the start-up picture is showing. On Home, holding never opens it. To get out, hold for 2 seconds and let go.

![Holding at start-up, recovery mode, and letting go to restart](bug-report/recovery-fixed.png)

**14. Fixed: V3: labels run into the line below.** *(Radio, V3 only. Simulator.)* Even "Need supplies > Public" does not fit. Same cause as number 7.

**Now:** the message and the channel each have their own line.

| Before | Now |
|---|---|
| ![Labels overlapping on the V3](bug-report/overlapping-labels.png) | ![Labels on their own lines](bug-report/overlapping-labels-fixed.png) |

**15. Fixed: Pressing Save in the app's Settings > Location stops location updates.** *(App, from our pull request [MeshUSF-client #9](https://github.com/MeshUSF/MeshUSF-client/pull/9). App code.)* This happens even if you change nothing. The sharing switch still says on. "Revert" on the map undoes it. **Now:** only a location you really changed counts as set by hand.

**16. Fixed: One direct message can show up to 5 times on the radio.** *(Radio. Simulator.)* This happens when the delivery receipt gets lost and the sender's app tries again. **Now:** it shows once.

**17. Fixed: Turning the radio off loses messages your phone has not picked up yet.** *(Radio. Read.)* There is no warning.

**Now:** Power off saves them first ("Saving..."), and then says "Kept for phone: 13". The app gets them the next time it connects, with the time they were sent. The V3 does the same when it turns itself off on an empty battery.

![Power off while it saves, with 13 messages kept, and when they could not be saved](bug-report/power-off-kept.png)

What this cannot do:

- **RST, or pulling the battery,** still loses what came in since power-on. The radio gets no chance to save. If you press RST while the app is still collecting kept messages, some can come a second time.
- **The T114 never turns itself off** on an empty battery. It just stops, as it does with stock MeshCore. So once Home says LOW, it saves every 10 minutes instead.
- **The T114 has little room.** With more than about 70 very long messages waiting, or about 170 ordinary ones, it keeps the newest and says so: "Kept 89 of 256 msgs". If it also has more than about 250 contacts, the app may not be able to copy or share a contact it hears in that time, until it has the messages and hears that contact again.
- **A wrong clock:** if the radio's clock was wrong when it sent a code, and it was then turned off and on before the phone connected, the app shows the wrong time for that code.
- Until the phone has them, these messages are in the radio's storage. Someone with your radio and a computer could read them, as they already could its keys.

**18. Fixed: Auto location can be on and send nothing.** *(Radio. Simulator.)* If there is no location, or its channel was deleted, nothing tells you. It tries again 10 minutes later.

**Now:** Home says "Location: Auto on", or "Location: can't send" when something is wrong. The Location screen says when the next one goes out, or why it cannot. After a problem the radio tries again every 15 seconds.

![Home and Location, when all is well and when it is stuck](bug-report/auto-says-so.png)

**19. Fixed: T114: emoji and accented letters disappear.** *(Radio, T114 only. Simulator.)* "José" shows as "Jos". A message of only emoji looks empty.

**Now:** accented letters show as they should, and emoji are put into words, like "(siren)". The V3 does this too, where they used to be solid blocks. Names leave emoji out, to save room. Other alphabets show as "???".

| Before | Now |
|---|---|
| ![Missing letters and an empty message on the T114](bug-report/t114-emoji.png) | ![Accents and emoji in words on the T114](bug-report/t114-emoji-fixed.png) |

**20. Fixed: Locations from the radio are plain text in the app.** *(App. App code.)* No map pin, and nothing to tap. Bo's was sent from the app, Sam's from a radio.

**Now:** they are buttons. Tapping one opens the map with a pin on that person's latest location.

| Before | Now | On the map |
|---|---|---|
| ![A pin from the app next to plain text from the radio](bug-report/app-location-text.png) | ![Location buttons with source and age](bug-report/app-location-fixed.png) | <img src="bug-report/app-location-map.png" width="260" alt="Sam's pin on the map"> |

**21. Fixed: A brand-new radio is not ready, but still says "Sent".** *(Radio. Read.)* It starts on a European frequency (869.618 MHz; the app's USA/Canada setting is 910.525), on the Public channel, with a name like "A1B2C3D4". It never shows its own name.

**Now:** a radio that was never set up says so after the start-up picture, and it starts on the app's USA/Canada setting. Settings shows the radio's name on the bottom line. It can still send, on Public, so keep setting up every radio in the app before you hand it out.

![New radio, and its name in Settings](bug-report/new-radio.png)

**22. Fixed: Radio names with `[`, `]` or `:` come out wrong in the app.** *(App. App code.)* "[CERT] Bo" shows as "Unknown".

**Now:** the app and the radio both read such names right. The app no longer lets you give a radio one, because other MeshCore apps still read them wrong. Messages that were already saved as "Unknown" stay that way.

| Before | Now | Setting such a name |
|---|---|---|
| ![Two senders shown as Unknown](bug-report/app-names.png) | ![The same senders with their names](bug-report/app-names-fixed.png) | ![The app refuses a name with brackets](bug-report/app-name-refused.png) |

---

## C. Small

| # | Problem | Where | How sure |
|---|---|---|---|
| 23 | **Fixed.** After the clock is corrected, a message that just arrived can say "5d" old. Its age now counts from when it came in, whatever the clock does | Radio | Simulator |
| 24 | **Fixed.** Line breaks vanish, so words join: "gym" and "Bring" become "gymBring" | Radio | Simulator |
| 25 | **Fixed.** With a long channel name, an open message shows only "An..." for "Ana Rodriguez" ([before](bug-report/sender-hidden.png)). The person now gets the top line, and the channel the line below ([now](bug-report/sender-hidden-fixed.png)) | Radio, V3 | Simulator |
| 26 | **Fixed.** "Not sent" and "Cancelled" show for only 1.5 seconds. "Not sent" now stays for 4. "Cancelled" is as short as before, because you like the timings, but it adds "Nothing was sent" ([picture](bug-report/cancelled-fixed.png)) | Radio | Simulator |
| 27 | **Fixed.** The "New:" line covers the PIN, or the fifth Chat row, for 2.5 seconds. It is on the top line now ([picture](bug-report/new-line-fixed.png)) | Radio | Simulator |
| 28 | **Fixed.** Turning Auto location off and on posts again right away, every time. The next one now comes 10 minutes after the last | Radio | Simulator |
| 29 | **Fixed.** A message the app sends again after reconnecting shows twice in the radio's Chat. It now shows once | Radio | Read |
| 30 | **Fixed.** A quick tap could count as a hold if the radio freezes for over a second while saving. I could only force this. The time it is frozen no longer counts, for a hold or for the countdown | Radio | Simulator |
| 31 | **Fixed.** After a restart with no phone or GPS, the first Auto post can match an earlier one exactly, so other radios ignore it | Radio | Simulator, your V3's clock |
| 32 | **Fixed.** Power off can cut off a message that has been waiting more than 4 seconds to go out. It now waits until the radio has finished sending, for up to 15 seconds. It says "press RST" only once everything is saved and nothing more can come in | Radio | Read |
| 33 | **Fixed.** Room messages show the room's name, not the person's. They now show the person, and the room where the channel goes ([picture](bug-report/room-names-fixed.png)) | Radio | Read |
| 34 | **Fixed in the plan.** Plan item 26 says adverts carry the radio's location. They do not unless that is turned on in the app. The plan was wrong here, not the radio | Plan | Read |
| 35 | **Fixed.** On the bottom line, letters with tails (g, p, y) are slightly cut off. The T114 now has line spacing of its own | Radio, T114 | Simulator |

Noticed on the way, and not fixed: the app cuts a radio's name after 31 bytes. An accented letter takes 2 of them and an emoji 4, so a long name can end in half a letter.

---

## What was tested

Before the fixes, on 22 December:

- **Random use:** 34,993 random button actions in the simulator. No crashes, memory errors, or wrong or double sends.
- **Sending:** cancel works, and a message arriving mid-countdown does not disturb it. From a dark screen, "Help needed" goes out in about 7 seconds and "Checking in" in about 10.
- **Settings and Power off (your V3):** settings survive a restart and a power-off. Power off can be cancelled, stays off, and only RST brings it back.
- **Button (your V3):** 12 bouncy taps on the real button line each moved exactly one row.
- **Full message list (your V3):** 200 test messages in, the newest 50 kept, no crashes. All 120 status checks were answered with the app connected.
- **Start-up (your V3):** Home appears about 9 seconds after RST. The app reconnected by itself in about 7 seconds, with no new PIN.

After the first round of fixes, on 23 December:

- **Radio, simulator:** 121 checks passed with each board's code, plus 28,524 more random button actions with no crashes or problems.
- **Radio, your V3:** all 12 checks passed, including the highlight in Chat, the clock after a restart, settings, battery and Power off. Without a phone, the clock came back 20 to 144 seconds behind. Stock MeshCore's came back 5.5 days behind.
- **App:** all 989 tests passed. Six older map tests needed their expected colors and sizes corrected first, because the team changed the pins and not the tests. That is so on the team's version too.
- **App and radio together:** the app's real connection code against a pretend radio on this Mac. First connection, codes relayed by three repeaters, a radio 5 days behind, the phone leaving and coming back, and RST all came out right.
- **Stock firmware:** exactly the same size as before for both boards.

After the second round, later on 23 December:

- **The button, next to the version you liked** (24 December): the same 1,782 holds, 230 presses in the countdown and 850 random sessions of 40 presses on both, with each board's code. In 50 of those sessions the screen kept going dark: 373 presses and 184 messages woke it. The screens and their times came out the same every time, and so did the bar, checked every 10 ms on every row. The one difference is a message: turning on Auto location with no channel picked now says why it cannot send.
- **Radio, your V3:** with an app connected over Bluetooth and presses on the real button line, holding went Home after 2 seconds, 10 times out of 10 (24 December). Before that, with a test version that cannot send: 256 of the longest messages were all kept over Power off, RST at 14 moments while it said "Saving..." never hurt the settings, contacts, channels or the radio's own key, and five minutes of random use did not crash it.
- **Radio, simulator:** 468 checks passed with the V3's code and 459 with the T114's, plus 310 checks of single parts on their own.
- **Do the tests notice?** I took 43 pieces of the fixes out again and put 3 of the longer times back, one at a time. The tests noticed 45 of these 46. The last piece is a spare lock: another one does the same job, so nothing changes without it.
- **Random use:** 171,096 random presses and messages with each board's code, with restarts, full storage, flat batteries and a phone that comes and goes. No crashes or wrong sends, and no message for the phone was lost or handed over twice.
- **The T114's storage:** the real file system code, run on this Mac with 44 mixes of contacts, channels and waiting messages. A full contact list and all channels fitted every time. The one thing that can run out of room is named under 17.
- **A second opinion:** another Claude, which had not seen my work, went through all of it three times with tests of its own. It found 18 problems that mine had missed, most of them on the T114. Each is fixed or listed here as a limit. The worst two: the T114 never saved waiting messages when its battery ran out, and a radio could still write to its memory while the screen said "press RST".
- **App:** 929 tests passed with the fix for 22, 950 with the one for 17, and 1,009 with all our app changes together. The same six map tests needed correcting first. The new test app starts on this Mac and shows its first screen.
- **App and radio together:** messages kept while the radio was off came out right against the pretend radio, also from a radio with a wrong clock and from one with older firmware.
- **Stock firmware:** still exactly the same size as before for both boards.

With the Channels screen, on 24 December:

- **Radio, simulator:** all 1,115 checks passed, 94 of them on each board for the new screen, plus the 310 checks of single parts.
- **Next to the version before it:** the same 1,716 holds, 230 presses in the countdown and 330 random sessions on both, with each board's code. The only differences are the ones intended: rows that moved on Home and in Settings, and "Not sent" now says "Home > Channels".
- **Do the tests notice?** I put 21 mistakes into the new screen, one at a time. The tests noticed all of them.
- **Random use:** about 59,000 more random presses and messages with each board's code. No crashes or wrong sends.
- **A fresh copy from Git** builds for both boards, and the stock firmware is still exactly the same size as before.
- **App:** 921 tests passed with the new order of the channel list alone, and 1,016 with all our app changes together.
- **Your V3:** it starts with this version and kept its settings. I pressed nothing on it.

## Not tested

- **How the second round and the Channels screen look on the V3's screen.** I cannot see it, only what the radio says over the cable.
- **The new test app with your V3.** I only checked that the app starts.
- **A real T114.** Everything about it here is from the simulator or the code.
- Real messages from other people with the second round: 10, 12, 16 and 33 need them.
- Anything sent over the air since the first round. I sent nothing.
- The app on a phone. Only the Mac app was used.
- Running on battery alone, and range.

---

## What you checked: the first round

**Done: you said on 23 December that 1 to 8 passed.** Steps 10 and 11 show two problems that the second round deals with.

| Step | Do this | You should see | Checks |
|---|---|---|---|
| 1 | Look at Home on the radio | A battery and a percentage at the top | 11 |
| 2 | Connect the app, wait a minute, then open Location on the radio | "Phone location" on the bottom line | 8 |
| 3 | Location > Send now. In the app, tap the location that appears | It says "Phone", and the map opens with a pin where you are | 3, 20 |
| 4 | Send "Checking in" from the radio | Your app shows it once, as yours | 4 |
| 5 | Send a message of about 150 characters from the app. Open it in the radio's Chat and keep pressing | You can read it to the end | 7 |
| 6 | Highlight the second message in Chat and hold for just over 1 second. Send a message from the app before you let go | The message you picked opens | 6 |
| 7 | Quit the app and press RST. When Home is back, send "Help needed". Then open the app and connect | It is there, as yours, with the right time | 1, 5 |
| 8 | Add a channel in the app, pick it on the radio in Channels, then delete it in the app. Open Send on the radio | "To: not set". Sending says "Not sent". Pick your test channel again afterwards | 2 |
| 9 | Unplug USB and run on battery. Change Timeout, then Settings > Power off. Wait 10 seconds, press the PRG button, then press RST | PRG does nothing. RST turns it on. The new Timeout was kept | Phase 5 |
| 10 | On "Help needed", hold for 3 seconds | Home, and nothing was sent. The second round adds a line that says so | 9 |
| 11 | Press RST. As soon as Home appears, hold for 3 seconds | Recovery mode. Press RST to leave. The second round fixes this too | 13 |

## Every screen after the first round

![Every V3 screen, first round](bug-report/all-screens-v3.png)

![Every T114 screen, first round](bug-report/all-screens-t114.png)

## Every screen on your V3 now

![Every V3 screen, 24 December](bug-report/all-screens-v3-latest.png)

![Every T114 screen, 24 December](bug-report/all-screens-t114-latest.png)
