#pragma once

// MeshUSF UI timing and layout constants. Change them here only.

#include <stdint.h>

namespace meshusf {

// --- Button gestures (two-stage hold, PLAN.md Addendum 18) ---
constexpr uint32_t SELECT_HOLD_MS    = 1000;  // hold this long, then let go: select. Shorter = tap (next)
constexpr uint32_t BACK_HOLD_MS      = 2000;  // still holding at this point: back (Home, or Chat from a message)
constexpr uint32_t FILL_BAR_DELAY_MS = 150;   // hold bar appears after this, so quick taps don't flash it
constexpr uint32_t DEBOUNCE_MS       = 25;    // raw pin must be stable this long to count

// --- Screens ---
constexpr uint32_t CANCEL_WINDOW_MS  = 3000;  // "Sending in 3s / Press any to cancel"
constexpr uint32_t RESULT_SHOW_MS    = 1500;  // "Sent", "Saved", "Cancelled" message
constexpr uint32_t PROBLEM_SHOW_MS   = 4000;  // "Not sent", "Not saved": longer, because it says what to do
constexpr uint32_t MESSAGE_WAKE_MS   = 5000;  // a new message turns the screen on this long
constexpr uint32_t TOAST_MS          = 2500;  // "New: <sender>" line when the screen is already on
constexpr uint32_t SPLASH_MS         = 2500;  // boot screen
constexpr uint32_t RECOVERY_WINDOW_MS = 8000; // long press this soon after boot opens recovery mode (stock behaviour)
constexpr uint32_t POWER_OFF_SHOW_MS = 4000;  // "Power off / press RST" stays up this long, then off
constexpr uint32_t POWER_OFF_MAX_MS  = 15000; // longest to wait for pending saves and sends before off
constexpr uint32_t STATUS_POLL_MS    = 500;   // how often to check phone connection for the Home footer

// --- Phone app ---
// true: after the radio sends a code, the phone app also gets a copy, so it shows in that
// channel's history under this radio's name. false: only other radios see it.
// (Trial, PLAN.md Addendum 21.)
constexpr bool COPY_SENT_TO_PHONE = true;

// --- Location ---
constexpr uint32_t AUTO_LOCATION_INTERVAL_MS = 10UL * 60UL * 1000UL;   // Auto: every 10 minutes
static_assert(AUTO_LOCATION_INTERVAL_MS >= 5UL * 60UL * 1000UL, "PLAN.md: Auto location at most every 5 minutes");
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

// --- Chat ---
constexpr int CHAT_PAGE_SIZE = 5;             // messages per Chat page before "Load more"
constexpr uint32_t CHAT_TOP_GRACE_MS = 600;   // a press this soon after a new message was meant for the old one

// --- Settings choices ---
constexpr uint16_t SCREEN_TIMEOUT_SECS[] = { 15, 30, 60, 120, 300 };
constexpr int SCREEN_TIMEOUT_COUNT = sizeof(SCREEN_TIMEOUT_SECS) / sizeof(SCREEN_TIMEOUT_SECS[0]);
constexpr int SCREEN_TIMEOUT_DEFAULT_IDX = 1; // 30 s

// --- 128x64 layout (logical pixels; the T114 driver scales these to 240x135) ---
constexpr int ROW_H       = 11;   // row pitch, same as the stock UI
constexpr int HEADER_H    = 11;   // title row; separator line drawn at y = HEADER_H
constexpr int BODY_Y      = 13;   // first body row
constexpr int BODY_ROWS   = 4;    // body rows at y = 13, 24, 35, 46
constexpr int CHAT_ROWS   = 5;    // Chat list shows 5 messages: rows at y = 13, 23, 33, 43, 53
constexpr int CHAT_ROW_H  = 10;   // tighter pitch so 5 rows fit (Chat has no footer)
constexpr int FOOTER_Y    = 56;   // footer text row
constexpr int FILL_BAR_Y  = 58;   // fill bar / countdown bar
constexpr int FILL_BAR_H  = 6;

}  // namespace meshusf
