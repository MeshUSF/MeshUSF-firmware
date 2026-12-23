# MeshUSF bug report

22 December 2026, updated 23 December. Covers firmware Phases 1 to 5 and the Mac test app (app pull requests [MeshUSF-client #8](https://github.com/MeshUSF/MeshUSF-client/pull/8) and [MeshUSF-client #9](https://github.com/MeshUSF/MeshUSF-client/pull/9) together).

**In short:** testing found 35 problems. All 8 serious ones are now fixed, and 7 of the others.

| | Numbers |
|---|---|
| Fixed | 1 to 8, 11, 14, 15, 20, 24, 31, 34 |
| Better, not gone | 18, 26, 30 |
| Still open | 9, 10, 12, 13, 16, 17, 19, 21, 22, 23, 25, 27, 28, 29, 32, 33, 35 |

**No person has tried the fixes yet, and nothing here has run on a real T114.** The checklist at the end is for that.

Each problem is described as it was on 22 December. "Now" says what happens since the fix. The radio's fixes are on `meshusf/v2`. In the app, 1 and 4 are in #8, 8 and 15 are in #9, and 20 is on its own branch, `meshusf/radio-location-pins`.

**How sure I am** is marked on each one:

| Mark | Meaning |
|---|---|
| Your V3 | Seen on the real V3 over USB |
| Simulator | The radio's real menu code, run on the Mac with each board's real font |
| App code | The app's real code, run with the same data the radio sends |
| Read | Traced in the code, not run |

Pictures of the radio come from the simulator. App pictures are the app's real chat screen. All names and messages in them are made up.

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

**Now:** the radio knows its channel by the channel's key, not by its place in the list. If that channel is gone, it says "not set" and sends nothing until you pick another one in Settings > Channel.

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

**9. Holding too long sends nothing.** *(Radio. Simulator.)* A code goes out only if you let go between 1 and 2 seconds. Past 2 seconds the radio goes Home and never says that nothing was sent. An extra tap during the countdown also cancels. We designed it this way, but people under stress may hold longer.

**10. A team on Auto location drowns out Chat.** *(Radio. Simulator.)* With ten radios on Auto, each screen lights up 54 times an hour, and a real message is pushed out of Chat after 55 minutes. Even one radio alone fills its own Chat in 8.3 hours.

**11. Fixed: The radio never shows its battery level.** *(Radio. Read.)* Stock MeshCore shows a battery icon. Our screens do not. The V3 at least says "Low batt" before it shuts down. The T114 has no warning.

**Now:** Home shows a battery and a percentage, and says LOW when it is nearly empty. The T114 adds a lightning bolt while it is plugged in. The V3 cannot show that: a web search turned up no pin that senses USB power, and I have not checked its circuit diagram. The percentage is the same simple estimate the app uses, and it reads high near the end: a V3 turns itself off at about 33%.

![Battery on the V3](bug-report/battery-v3.png)

![Battery on the T114](bug-report/battery-t114.png)

**12. The app's extras look like code on the radio.** *(Radio. Simulator, with the app's exact text.)* A thumbs-up shows as `r:3034:00`. Pins, GIFs, shared contacts and shared locations are just as hard to read. Each one lights up the screen and counts as new.

![App extras on the radio](bug-report/app-extras.png)

**13. Recovery mode is easy to open by accident.** *(Radio. Your V3.)* Hold for 2 seconds on Home within about 5 seconds of it appearing after power-on, and recovery mode opens. The phone stops working with the radio, and only RST gets you out.

**14. Fixed: V3: labels run into the line below.** *(Radio, V3 only. Simulator.)* Even "Need supplies > Public" does not fit. Same cause as number 7.

**Now:** the message and the channel each have their own line.

| Before | Now |
|---|---|
| ![Labels overlapping on the V3](bug-report/overlapping-labels.png) | ![Labels on their own lines](bug-report/overlapping-labels-fixed.png) |

**15. Fixed: Pressing Save in the app's Settings > Location stops location updates.** *(App, from our pull request [MeshUSF-client #9](https://github.com/MeshUSF/MeshUSF-client/pull/9). App code.)* This happens even if you change nothing. The sharing switch still says on. "Revert" on the map undoes it. **Now:** only a location you really changed counts as set by hand.

**16. One direct message can show up to 5 times on the radio.** *(Radio. Simulator.)* This happens when the delivery receipt gets lost and the sender's app tries again.

**17. Turning the radio off loses messages your phone has not picked up yet.** *(Radio. Read.)* There is no warning.

**18. Auto location can be on and send nothing.** *(Radio. Simulator.)* If there is no location, or its channel was deleted, nothing tells you. It tries again 10 minutes later. **Better now:** the Location screen says "No channel set", but only if you look there.

**19. T114: emoji and accented letters disappear.** *(Radio, T114 only. Simulator.)* "José" shows as "Jos". A message of only emoji looks empty.

![Missing letters and an empty message on the T114](bug-report/t114-emoji.png)

**20. Fixed: Locations from the radio are plain text in the app.** *(App. App code.)* No map pin, and nothing to tap. Bo's was sent from the app, Sam's from a radio.

**Now:** they are buttons. Tapping one opens the map with a pin on that person's latest location.

| Before | Now | On the map |
|---|---|---|
| ![A pin from the app next to plain text from the radio](bug-report/app-location-text.png) | ![Location buttons with source and age](bug-report/app-location-fixed.png) | <img src="bug-report/app-location-map.png" width="260" alt="Sam's pin on the map"> |

**21. A brand-new radio is not ready, but still says "Sent".** *(Radio. Read.)* It starts on a European frequency (869.618 MHz; the app's USA/Canada setting is 910.525), on the Public channel, with a name like "A1B2C3D4". It never shows its own name. Set up every radio in the app before handing it out.

**22. Radio names with `[`, `]` or `:` come out wrong in the app.** *(App. App code.)* "[CERT] Bo" shows as "Unknown". Avoid those characters.

---

## C. Small

| # | Problem | Where | How sure |
|---|---|---|---|
| 23 | After the clock is corrected, a message that just arrived can say "5d" old | Radio | Simulator |
| 24 | **Fixed.** Line breaks vanish, so words join: "gym" and "Bring" become "gymBring" | Radio | Simulator |
| 25 | With a long channel name, an open message shows only "An..." for "Ana Rodriguez" ([picture](bug-report/sender-hidden.png)) | Radio, V3 | Simulator |
| 26 | **Better.** "Not sent" and "Cancelled" show for only 1.5 seconds. "Not sent" now stays for 4 | Radio | Simulator |
| 27 | The "New:" line covers the PIN, or the fifth Chat row, for 2.5 seconds | Radio | Simulator |
| 28 | Turning Auto location off and on posts again right away, every time | Radio | Simulator |
| 29 | A message the app sends again after reconnecting shows twice in the radio's Chat | Radio | Read |
| 30 | **Better.** A quick tap could count as a hold if the radio freezes for over a second while saving. I could only force this. The clock and the phone's location now wait until the button is free before saving | Radio | Simulator |
| 31 | **Fixed.** After a restart with no phone or GPS, the first Auto post can match an earlier one exactly, so other radios ignore it | Radio | Simulator, your V3's clock |
| 32 | Power off can cut off a message that has been waiting more than 4 seconds to go out | Radio | Read |
| 33 | Room messages show the room's name, not the person's | Radio | Read |
| 34 | **Fixed in the plan.** Plan item 26 says adverts carry the radio's location. They do not unless that is turned on in the app. The plan was wrong here, not the radio | Plan | Read |
| 35 | On the bottom line, letters with tails (g, p, y) are slightly cut off | Radio, T114 | Simulator |

---

## What was tested

Before the fixes, on 22 December:

- **Random use:** 34,993 random button actions in the simulator. No crashes, memory errors, or wrong or double sends.
- **Sending:** cancel works, and a message arriving mid-countdown does not disturb it. From a dark screen, "Help needed" goes out in about 7 seconds and "Checking in" in about 10.
- **Settings and Power off (your V3):** settings survive a restart and a power-off. Power off can be cancelled, stays off, and only RST brings it back.
- **Button (your V3):** 12 bouncy taps on the real button line each moved exactly one row.
- **Full message list (your V3):** 200 test messages in, the newest 50 kept, no crashes. All 120 status checks were answered with the app connected.
- **Start-up (your V3):** Home appears about 9 seconds after RST. The app reconnected by itself in about 7 seconds, with no new PIN.

After the fixes, on 23 December:

- **Radio, simulator:** 121 checks passed with each board's code, plus 28,524 more random button actions with no crashes or problems.
- **Radio, your V3:** all 12 checks passed, including the highlight in Chat, the clock after a restart, settings, battery and Power off. Without a phone, the clock came back 20 to 144 seconds behind. Stock MeshCore's came back 5.5 days behind.
- **App:** all 989 tests passed. Six older map tests needed their expected colors and sizes corrected first, because the team changed the pins and not the tests. That is so on the team's version too.
- **App and radio together:** the app's real connection code against a pretend radio on this Mac. First connection, codes relayed by three repeaters, a radio 5 days behind, the phone leaving and coming back, and RST all came out right.
- **Stock firmware:** exactly the same size as before for both boards.

## Not tested

- **A real T114.** Everything about it here is from the simulator or the code.
- The new app with the real V3, because the older test app was connected to it. That includes the phone's location reaching the radio.
- Deleting a channel (2), long messages (7) and the look of the battery on the real V3's screen.
- Anything sent over the air. I sent nothing.
- The app on a phone. Only the Mac app was used.
- Running on battery alone, and range.

---

## In-person checklist

First set **Settings > Channel** on the radio to your test channel. It is on Public now, and these steps send real messages. Use the new test app. You can do all of it alone.

| Step | Do this | You should see | Checks |
|---|---|---|---|
| 1 | Look at Home on the radio | A battery and a percentage at the top | 11 |
| 2 | Connect the app, wait a minute, then open Location on the radio | "Phone location" on the bottom line | 8 |
| 3 | Location > Send now. In the app, tap the location that appears | It says "Phone", and the map opens with a pin where you are | 3, 20 |
| 4 | Send "Checking in" from the radio | Your app shows it once, as yours | 4 |
| 5 | Send a message of about 150 characters from the app. Open it in the radio's Chat and keep pressing | You can read it to the end | 7 |
| 6 | Highlight the second message in Chat and hold for just over 1 second. Send a message from the app before you let go | The message you picked opens | 6 |
| 7 | Quit the app and press RST. When Home is back, send "Help needed". Then open the app and connect | It is there, as yours, with the right time | 1, 5 |
| 8 | Add a channel in the app, pick it on the radio in Settings > Channel, then delete it in the app. Open Send on the radio | "To: not set". Sending says "Not sent". Pick your test channel again afterwards | 2 |
| 9 | Unplug USB and run on battery. Change Timeout, then Settings > Power off. Wait 10 seconds, press the PRG button, then press RST | PRG does nothing. RST turns it on. The new Timeout was kept | Phase 5 |
| 10 | On "Help needed", hold for 3 seconds | Home, and nothing was sent. This one is still open | 9 |
| 11 | Press RST. As soon as Home appears, hold for 3 seconds | Recovery mode. Press RST to leave. Still open too | 13 |

## Every screen, with the fixes

![Every V3 screen](bug-report/all-screens-v3.png)

![Every T114 screen](bug-report/all-screens-t114.png)
