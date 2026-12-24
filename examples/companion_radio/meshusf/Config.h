#pragma once

// MeshUSF UI timing and layout constants. Change them here only.

#include <stdint.h>

namespace meshusf {

// --- Button gestures (two-stage hold, PLAN.md Addendum 18) ---
constexpr uint32_t SELECT_HOLD_MS    = 1000;  // hold this long, then let go: select. Shorter = tap (next)
constexpr uint32_t BACK_HOLD_MS      = 2000;  // still holding at this point: back (Home)
constexpr uint32_t SEND_BACK_HOLD_MS = 4000;  // the same on a row that sends something: longer, so that
                                              // somebody who holds on under stress still sends it
constexpr uint32_t RECOVERY_HOLD_MS  = 5000;  // hold this long on the boot screen: recovery mode
constexpr uint32_t FILL_BAR_DELAY_MS = 150;   // hold bar appears after this, so quick taps don't flash it
constexpr uint32_t DEBOUNCE_MS       = 25;    // raw pin must be stable this long to count
constexpr uint32_t LOOP_FROZEN_MS    = 250;   // no look at the button for this long: the radio was held up

// --- Screens ---
constexpr uint32_t CANCEL_WINDOW_MS  = 3000;  // "Sending in 3s / Press any to cancel"
constexpr uint32_t CANCEL_GRACE_MS   = 500;   // a press this soon after the countdown starts is an extra tap
                                              // of the same finger, and does not cancel, unless it lasts
                                              // this long too
constexpr uint32_t RESULT_SHOW_MS    = 1500;  // "Sent", "Saved" message
constexpr uint32_t PROBLEM_SHOW_MS   = 4000;  // "Not sent", "Cancelled": longer, because it did not happen
constexpr uint32_t MESSAGE_WAKE_MS   = 5000;  // a new message turns the screen on this long
constexpr uint32_t TOAST_MS          = 2500;  // "New: <sender>" on the top line
constexpr uint32_t SPLASH_MS         = 2500;  // boot screen
constexpr uint32_t NEW_RADIO_SHOW_MS = 8000;  // "New radio / Set it up in the phone app", after the boot screen
constexpr uint32_t SAVING_SHOW_MS    = 500;   // "Saving..." and "Restarting..." are up this long before the
                                              // radio saves, which can hold it up for a few seconds
constexpr uint32_t RADIO_QUIET_MS    = 500;   // nothing to send for this long: safe to turn off
constexpr uint32_t POWER_OFF_MAX_MS  = 15000; // longest to wait for that,
constexpr uint32_t LOW_BATT_MAX_MS   = 6000;  // and with an empty battery
constexpr uint32_t POWER_OFF_SHOW_MS = 4000;  // once all is saved: "To turn back on, press RST"
constexpr uint32_t LOW_BATT_SHOW_MS  = 3000;  // the same for "Low batt / Shutting down"
constexpr uint32_t STATUS_POLL_MS    = 500;   // how often to check phone connection for the Home footer

// --- Phone app ---
// true: after the radio sends a code, the phone app also gets a copy, so it shows in that
// channel's history under this radio's name. false: only other radios see it.
// (Trial, PLAN.md Addendum 21.)
constexpr bool COPY_SENT_TO_PHONE = true;

// --- Location ---
constexpr uint32_t AUTO_LOCATION_SECS = 10 * 60;   // Auto: every 10 minutes
static_assert(AUTO_LOCATION_SECS >= 5 * 60, "PLAN.md: Auto location at most every 5 minutes");
constexpr uint32_t AUTO_RETRY_SECS    = 15;        // one that could not go out: try again this often
constexpr uint32_t AUTO_ROW_QUIET_SECS = 30 * 60;  // Chat updates a person's Auto row quietly. After
                                                   // this long without one, the next is news again
constexpr uint32_t POSITION_LIVE_SECS = 120;       // a position this recent is "now": no age is shown
constexpr uint32_t PHONE_LIVE_SECS    = 15 * 60;   // the same, for a phone that is still connected
                                                   // (the app repeats its position every 10 minutes)
constexpr uint32_t PHONE_SAVE_EVERY_SECS = 10 * 60;  // write a moving phone's location to flash this often
constexpr double   PHONE_SAVE_MOVED_DEG  = 0.00015;  // and only if it moved this far: about 15 m

// --- Clock (Clock.h) ---
constexpr uint32_t CLOCK_FIRST_SAVE_SECS  = 60;      // first write this long after power-on
constexpr uint32_t CLOCK_SAVE_EVERY_SECS  = 60 * 60; // then this often
constexpr uint32_t CLOCK_AHEAD_LIMIT_SECS = 10 * 60; // further ahead of the phone than this: wrong

// --- Battery ---
constexpr int      BATTERY_EMPTY_MV = 3000;   // 0 %, and
constexpr int      BATTERY_FULL_MV  = 4200;   // 100 %: same as the stock UI and the phone app
constexpr uint16_t BATTERY_LOW_MV   = 3550;   // Home says LOW below this. (The V3 turns itself off
                                              // at 3400 mV; the percentage still says 33 there.)
constexpr uint32_t BATTERY_POLL_MS  = 8000;   // how often to measure, same as the stock UI
constexpr uint32_t LOW_BATT_SAVE_MS = 10 * 60 * 1000;   // T114, from LOW on: save the phone's messages
                                                        // this often (PhoneQueue.h)

// --- Chat ---
constexpr int CHAT_PAGE_SIZE = 5;             // messages per Chat page before "Load more"
constexpr uint32_t CHAT_TOP_GRACE_MS = 600;   // a press this soon after a new message was meant for the old one

// --- Settings choices ---
constexpr uint16_t SCREEN_TIMEOUT_SECS[] = { 15, 30, 60, 120, 300 };
constexpr int SCREEN_TIMEOUT_COUNT = sizeof(SCREEN_TIMEOUT_SECS) / sizeof(SCREEN_TIMEOUT_SECS[0]);
constexpr int SCREEN_TIMEOUT_DEFAULT_IDX = 1; // 30 s

// --- 128x64 layout (logical pixels; the T114 driver scales these to 240x135) ---
#ifdef ST7789   // T114: its font needs 9 pixels, tails of g and y included, and the V3's only 8
constexpr int ROW_H       = 10;   // body rows at y = 13, 23, 33, 43
constexpr int ROW_GAP     = 0;    // dark line under the highlight bar
constexpr int FOOTER_Y    = 54;   // footer text row
#else
constexpr int ROW_H       = 11;   // body rows at y = 13, 24, 35, 46, same as the stock UI
constexpr int ROW_GAP     = 1;
constexpr int FOOTER_Y    = 56;
#endif
constexpr int HEADER_H    = 11;   // title row; separator line drawn at y = HEADER_H
constexpr int BODY_Y      = 13;   // first body row
constexpr int BODY_ROWS   = 4;
constexpr int CHAT_ROWS   = 5;    // Chat list shows 5 messages: rows at y = 13, 23, 33, 43, 53
constexpr int CHAT_ROW_H  = 10;   // tighter pitch so 5 rows fit (Chat has no footer)
constexpr int FILL_BAR_Y  = 58;   // fill bar / countdown bar
constexpr int FILL_BAR_H  = 6;

}  // namespace meshusf
