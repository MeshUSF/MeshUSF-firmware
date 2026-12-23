#include "Ui.h"
#include "BoardAdapter.h"
#include "CannedCodes.h"
#include "Channels.h"
#include "Format.h"
#include "Send.h"
#include "Location.h"
#include "MeshUSF.h"
#include "SplashBitmap.h"
#include <Arduino.h>
#include <helpers/ui/DisplayDriver.h>
#include <stdio.h>
#include <string.h>

namespace meshusf {

// Scratch buffers for building and translating row text. Static, so drawing does not
// put large arrays on the loop task's stack.
static char s_label[200];
static char s_tr[200];

static bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

static void formatTimeout(uint16_t secs, char* buf, int len) {
  if (secs < 60) snprintf(buf, len, "%us", (unsigned)secs);
  else           snprintf(buf, len, "%um", (unsigned)(secs / 60));
}

// UTF-8 to what the display can draw (non-ASCII becomes a block), like the stock UI.
static const char* tr(DisplayDriver& d, const char* s, char* buf, int len) {
  d.translateUTF8ToBlocks(buf, s, len);
  return buf;
}

// Message text can hold line breaks. Show them as spaces, or the words around them join up.
static void breaksToSpaces(char* s) {
  for (; *s; s++) {
    if ((uint8_t)*s < 0x20) *s = ' ';
  }
}

// Width of text in pixels. The V3's font code wraps at the edge of the screen even while it
// measures, so on its own it never reports more than one full line, however long the text is.
// Measuring in short pieces gets past that.
static int textWidth(DisplayDriver& d, const char* s) {
  int whole = d.getTextWidth(s);
  int sum = 0;
  char piece[9];
  while (*s) {
    int n = 0;
    while (*s && n < (int)sizeof(piece) - 1) piece[n++] = *s++;
    piece[n] = 0;
    sum += d.getTextWidth(piece);
  }
  return sum > whole ? sum : whole;
}

// Text that never takes more than max_w pixels: cut short with "..." if it has to be. (The
// display's own drawTextEllipsized() has the same blind spot on the V3, so it is not used.)
static void drawFit(DisplayDriver& d, int x, int y, int max_w, const char* s) {
  if (textWidth(d, s) > max_w) {
    static char cut[72];
    int n = 0;
    for (; s[n] && n < (int)sizeof(cut) - 5; n++) {   // one more character while it still fits
      cut[n] = s[n];
      strcpy(&cut[n + 1], "...");
      if (textWidth(d, cut) > max_w) break;
    }
    strcpy(&cut[n], "...");
    s = cut;
  }
  d.setCursor(x, y);
  d.print(s);
}

// Centred text that falls back to left-aligned with "..." if it is too wide.
static void drawCenteredFit(DisplayDriver& d, int y, const char* s) {
  if (textWidth(d, s) <= d.width()) d.drawTextCentered(d.width() / 2, y, s);
  else drawFit(d, 0, y, d.width(), s);
}

// ---------------------------------------------------------------- setup and loop

void Ui::begin(MessageStore* store, BaseChatMesh* mesh, uint32_t ble_pin) {
  _store = store;
  _mesh = mesh;
  _ble_pin = ble_pin;
  _toast[0] = 0;
  _action_label[0] = 0;
  _action_to[0] = 0;
  _result_title[0] = 0;
  _result_line1[0] = 0;
  _result_line2[0] = 0;

  uint32_t now = millis();
  loadSettings(_settings);
  // A new radio, or settings saved before the channel's tag was: the channel in that slot now
  // is the one meant. From here on, codes only go to that channel.
  if (_settings.channel_tag == 0) {
    _settings.channel_tag = channelTag(*_mesh, _settings.default_channel);
    if (_settings.channel_tag != 0) saveSettings(_settings);
  }
  // Auto location left on: wait a full interval before the first one. That gives GPS or the
  // phone time to give a position, and power cycling can't post more often than the limit.
  _next_auto_location = now + AUTO_LOCATION_INTERVAL_MS;
  _boot_at = now;
  _screen = Screen::SPLASH;
  _phone_connected = hw::phoneConnected();
  _next_batt_check = now;

  DisplayDriver* d = hw::display();
  if (d) d->turnOn();
  _off_at = now + screenTimeoutMs();
  _dirty = true;
}

void Ui::loop() {
  DisplayDriver* d = hw::display();
  if (d == NULL) return;   // no display: nothing to drive

  uint32_t now = millis();
  // Only stop at the second hold stage where "back" means something on this screen.
  _gestures.setBackEnabled(backLabel(now) != NULL);
  Gesture g = _gestures.update(now, hw::buttonPressed());
  if (g != Gesture::NONE) handleGesture(g, now);

  runTimers(now);

  if (!d->isOn()) return;

  // Redraw on any change, quickly while the fill bar or countdown is moving, and once a
  // second otherwise (message ages in the full-text header).
  bool animating = _gestures.hold(now).stage != 0 || _screen == Screen::COUNTDOWN;
  if (animating != _was_animating) {
    _was_animating = animating;
    _dirty = true;   // also removes the fill bar right after release
  }
  uint32_t interval = animating ? 40 : 1000;
  if (_dirty || (uint32_t)(now - _last_render) >= interval) {
    render(now);
    _last_render = now;
    _dirty = false;
  }
}

// A new message goes in at the top and pushes every other one down a place. Keep the reader on
// the message they were on, at the same height on the screen, so a hold always opens the one
// they were looking at. One exception: with the top message highlighted and nobody pressing,
// the highlight stays at the top, on the new message.
void Ui::keepChatPlace(int before, uint32_t now) {
  int count = _store->count();

  if (_screen == Screen::CHAT_TEXT) {
    _open_idx++;
    if (_open_idx >= count) {   // it was the oldest, and the new message took its place
      goHome();
      return;
    }
    if (_chat_page > 0) _chat_page++;
    if (_open_idx >= _chat_page + CHAT_PAGE_SIZE) _chat_page = _open_idx - CHAT_PAGE_SIZE + 1;
    return;
  }

  if (_chat_page == 0 && _chat_sel == 0 && !_gestures.busy()) {
    if ((uint32_t)(now - _top_new_at) >= CHAT_TOP_GRACE_MS) _top_new = 0;
    _top_new++;                 // see handleGesture(): a press right after this meant the old one
    _top_new_at = now;
    return;
  }

  bool on_more = before > CHAT_PAGE_SIZE && _chat_sel >= chatRows(before);
  int idx = _chat_page + _chat_sel + 1;        // where the highlighted message is now
  if (idx >= count) idx = count - 1;           // it was the oldest, and is gone
  if (_chat_page > 0) _chat_page++;            // the same messages stay in view

  if (on_more) {                               // "Load more" stays highlighted
    if (_chat_page >= count) _chat_page = 0;
    _chat_sel = chatRows(count);
    return;
  }
  if (_chat_page > idx) _chat_page = idx;
  if (idx >= _chat_page + CHAT_PAGE_SIZE) _chat_page = idx - CHAT_PAGE_SIZE + 1;
  _chat_sel = idx - _chat_page;
}

void Ui::onMessageAdded(bool incoming) {
  uint32_t now = millis();

  int before = _chat_count;
  _chat_count = _store->count();
  if (_screen == Screen::CHAT_LIST || _screen == Screen::CHAT_TEXT) keepChatPlace(before, now);
  _dirty = true;
  if (!incoming) return;   // our own message: no wake, no "New:"

  const StoredMsg* m = _store->get(0);
  if (m) {
    const char* who = m->sender[0] ? m->sender : "message";
    snprintf(_toast, sizeof(_toast), "New: %s", who);
    _toast_until = now + TOAST_MS;
  }

  if (_screen != Screen::LOW_BATTERY && _screen != Screen::POWER_OFF) wakeScreen(now, MESSAGE_WAKE_MS);
}

// ---------------------------------------------------------------- input

void Ui::handleGesture(Gesture g, uint32_t now) {
  DisplayDriver* d = hw::display();
  _dirty = true;

  if (g == Gesture::DOWN) {
    if (!d->isOn()) {                 // the first press only wakes the screen
      wakeScreen(now, screenTimeoutMs());
      _gestures.swallow();
      return;
    }
    _off_at = now + screenTimeoutMs();
    if (_screen == Screen::COUNTDOWN) {   // any press cancels
      _gestures.swallow();
      _action = Action::NONE;
      showResult("Cancelled", "", "", now);
      return;
    }
    if (_screen == Screen::RESULT) {      // any press dismisses
      _gestures.swallow();
      _screen = _return_screen;
      return;
    }
    // Pressed just as a new message took the top place in Chat: nobody can react that fast, so
    // they meant the message that was there.
    if (_screen == Screen::CHAT_LIST && _chat_page == 0 && _chat_sel == 0 && _top_new > 0
        && (uint32_t)(now - _top_new_at) < CHAT_TOP_GRACE_MS) {
      int last = chatRows(_store->count()) - 1;
      if (last > 0) _chat_sel = _top_new < last ? _top_new : last;
    }
    _top_new = 0;
    return;
  }

  _off_at = now + screenTimeoutMs();
  switch (g) {
    case Gesture::SHORT:  onShort(); break;
    case Gesture::SELECT: onSelect(now); break;
    case Gesture::BACK:   onBack(now); break;
    default: break;
  }
}

void Ui::onShort() {
  switch (_screen) {
    case Screen::SPLASH:   goHome(); break;
    case Screen::HOME:     _home_sel = (_home_sel + 1) % HOME_ITEMS; break;
    case Screen::CHAT_LIST: {
      int n = chatItemCount();
      if (n > 0) _chat_sel = (_chat_sel + 1) % n;
      break;
    }
    case Screen::CHAT_TEXT:
      if (_line_count > BODY_ROWS) {
        if (_scroll + BODY_ROWS >= _line_count) _scroll = 0;   // at the end: back to the top
        else _scroll += BODY_ROWS - 1;                         // keep one line for context
      }
      break;
    case Screen::SEND:     _send_sel = (_send_sel + 1) % SEND_ITEMS; break;
    case Screen::LOCATION: _loc_sel = (_loc_sel + 1) % LOCATION_ITEMS; break;
    case Screen::SETTINGS: _set_sel = (_set_sel + 1) % SETTINGS_ITEMS; break;
    default: break;
  }
}

bool Ui::inRecoveryWindow(uint32_t now) const {
  return (uint32_t)(now - _boot_at) < RECOVERY_WINDOW_MS;
}

// Hold 1 s and let go. What it does depends on the screen; selectLabel() names it.
void Ui::onSelect(uint32_t now) {
  switch (_screen) {
    case Screen::SPLASH: goHome(); break;
    case Screen::HOME:   enterMenu(_home_sel); break;

    case Screen::CHAT_LIST: {
      int count = _store->count();
      if (count == 0) break;
      if (_chat_sel < chatRows(count)) {         // open a message (instant, no cancel window)
        _open_idx = _chat_page + _chat_sel;
        _store->markRead(_open_idx);
        _scroll = 0;
        _wrap_dirty = true;
        _screen = Screen::CHAT_TEXT;
      } else {                                   // "Load more": next 5 older, then wrap
        _chat_page += CHAT_PAGE_SIZE;
        if (_chat_page >= count) _chat_page = 0;
        _chat_sel = 0;
      }
      break;
    }

    case Screen::CHAT_TEXT:
      // Nothing to select in a message, so this stage goes back to the Chat list with the
      // message still highlighted (the reader keeps their place). Holding on goes Home.
      if (_open_idx < _chat_page || _open_idx >= _chat_page + CHAT_PAGE_SIZE) {
        _chat_page = (_open_idx / CHAT_PAGE_SIZE) * CHAT_PAGE_SIZE;
      }
      _chat_sel = _open_idx - _chat_page;
      _screen = Screen::CHAT_LIST;
      break;

    case Screen::SEND:
    case Screen::LOCATION: {
      bool send = _screen == Screen::SEND || _loc_sel == 0;
      if (send && targetChannel() < 0) {   // say so now, not after a countdown
        _return_screen = _screen;
        showNotSent(SendResult::NO_CHANNEL, now);
      }
      else if (_screen == Screen::SEND) startAction(Action::SEND_CODE, _send_sel, true, now);
      else if (_loc_sel == 0) startAction(Action::LOCATION_SEND, 0, true, now);
      else startAction(Action::TOGGLE_AUTO, _settings.auto_location ? 0 : 1, false, now);
      break;
    }

    case Screen::SETTINGS:
      if (_set_sel == 0) {
        int current = targetChannel();
        int next = nextChannel(current >= 0 ? current : _settings.default_channel);
        if (next < 0) {
          _return_screen = Screen::SETTINGS;
          showResult("No channel", "Add one in the", "phone app", now, PROBLEM_SHOW_MS);
        } else if (next == current) {
          _return_screen = Screen::SETTINGS;
          showResult("No change", "Only one channel", "", now);
        } else {
          startAction(Action::SET_CHANNEL, next, false, now);
        }
      } else if (_set_sel == 1) {
        startAction(Action::SET_TIMEOUT, (_settings.timeout_idx + 1) % SCREEN_TIMEOUT_COUNT, false, now);
      } else if (_set_sel == 2) {
        startAction(Action::SET_CANCEL, _settings.cancel_window ? 0 : 1, false, now);
      } else {
        startAction(Action::POWER_OFF, 0, false, now);
      }
      break;

    default: break;
  }
}

// Still holding at 2 s. backLabel() names it; it is NULL where there is no back.
void Ui::onBack(uint32_t now) {
  if ((_screen == Screen::SPLASH || _screen == Screen::HOME) && inRecoveryWindow(now)) {
    // Stock MeshCore behaviour, kept on purpose: a long hold soon after power-on opens
    // the USB serial setup console (CLI Rescue).
    _mesh->enterCLIRescue();
    _screen = Screen::RECOVERY;
    return;
  }
  switch (_screen) {
    case Screen::CHAT_LIST: case Screen::CHAT_TEXT:
    case Screen::SEND: case Screen::LOCATION: case Screen::SETTINGS:
      goHome();
      break;
    default:
      break;
  }
}

const char* Ui::selectLabel() const {
  switch (_screen) {
    case Screen::SPLASH:    return "Home";
    case Screen::HOME:      return "Open";
    case Screen::CHAT_LIST: {
      int count = _store->count();
      if (count == 0) return NULL;
      return _chat_sel < chatRows(count) ? "Open" : "More";
    }
    case Screen::CHAT_TEXT: return "Chat";
    case Screen::SEND:      return "Send";
    case Screen::LOCATION:  return _loc_sel == 0 ? "Send" : "Change";
    case Screen::SETTINGS:  return _set_sel == SETTINGS_ITEMS - 1 ? "Turn off" : "Change";
    default:                return NULL;
  }
}

const char* Ui::backLabel(uint32_t now) const {
  switch (_screen) {
    case Screen::SPLASH: case Screen::HOME:
      return inRecoveryWindow(now) ? "Recovery" : NULL;
    case Screen::CHAT_LIST: case Screen::CHAT_TEXT:
    case Screen::SEND: case Screen::LOCATION: case Screen::SETTINGS:
      return "Home";
    default:
      return NULL;
  }
}

void Ui::enterMenu(int home_item) {
  _home_sel = home_item;
  switch (home_item) {
    case 0:
      _chat_page = 0;
      _chat_sel = 0;
      _chat_count = _store->count();
      _top_new = 0;
      _chat_seen_added = _store->totalAdded();   // opening Chat clears the Home "N new" count
      _screen = Screen::CHAT_LIST;
      break;
    case 1: _send_sel = 0; _screen = Screen::SEND; break;
    case 2: _loc_sel = 0; _screen = Screen::LOCATION; break;
    default: _set_sel = 0; _screen = Screen::SETTINGS; break;
  }
}

void Ui::goHome() {
  _screen = Screen::HOME;   // _home_sel stays on the tile we came from
  _dirty = true;
}

// ---------------------------------------------------------------- actions

void Ui::startAction(Action a, int arg, bool is_send, uint32_t now) {
  _action = a;
  _action_arg = arg;
  _action_tag = a == Action::SET_CHANNEL ? channelTag(*_mesh, arg) : _settings.channel_tag;
  _action_is_send = is_send;
  describeAction(a, arg, _action_label, sizeof(_action_label));
  _action_to[0] = 0;
  if (is_send) {
    char name[32];
    targetName(name, sizeof(name));
    snprintf(_action_to, sizeof(_action_to), "To: %s", name);
  }
  _return_screen = _screen;

  // Settings > Cancel window: Off. Power off always gets the countdown: turning the radio
  // back on takes the RST button, so it must never happen by accident.
  if (!_settings.cancel_window && a != Action::POWER_OFF) {
    runAction(now);
    return;
  }
  _countdown_start = now;
  _screen = Screen::COUNTDOWN;
}

void Ui::runAction(uint32_t now) {
  // The phone app can change the channels during the countdown, so look the channel up again:
  // the code goes to the one the screen named, or nowhere.
  int to = findChannel(*_mesh, _action_tag, _settings.default_channel);
  switch (_action) {
    case Action::SEND_CODE: {   // to the default channel, like the phone app would
      SendResult r = sendChannelText(to, CANNED_CODES[_action_arg]);
      if (r == SendResult::SENT) showResult("Sent", _action_label, _action_to, now);   // channel messages have no ack
      else showNotSent(r, now);
      break;
    }
    case Action::LOCATION_SEND: {   // GPS, else phone, else saved location
      Position used;
      SendResult r = sendPosition(to, used);
      if (r == SendResult::SENT) {
        char from[24];
        describePosition(used, from, sizeof(from));
        showResult("Sent", from, _action_to, now);
      } else {
        showNotSent(r, now);
      }
      break;
    }
    case Action::TOGGLE_AUTO:
      _settings.auto_location = _action_arg != 0;
      if (_settings.auto_location) _next_auto_location = now;   // first one goes right away
      saveAndShow(now);
      break;
    case Action::SET_CHANNEL:
      if (_action_tag == 0 || channelTag(*_mesh, _action_arg) != _action_tag) {
        showResult("Not saved", "The phone changed", "the channels", now, PROBLEM_SHOW_MS);
        break;
      }
      _settings.default_channel = (uint8_t)_action_arg;
      _settings.channel_tag = _action_tag;
      saveAndShow(now);
      break;
    case Action::SET_TIMEOUT:
      _settings.timeout_idx = (uint8_t)_action_arg;
      _off_at = now + screenTimeoutMs();
      saveAndShow(now);
      break;
    case Action::SET_CANCEL:
      _settings.cancel_window = _action_arg != 0;
      saveAndShow(now);
      break;
    case Action::POWER_OFF:   // runTimers() turns it off once this has been on screen
      _screen = Screen::POWER_OFF;
      _shutdown_at = now + POWER_OFF_SHOW_MS;
      wakeScreen(now, POWER_OFF_MAX_MS);
      break;
    default:
      _screen = _return_screen;
      break;
  }
  _action = Action::NONE;
}

// The setting is already in use; keep it for the next power-on too.
void Ui::saveAndShow(uint32_t now) {
  showResult(saveSettings(_settings) ? "Saved" : "Not saved", _action_label, "", now);
}

void Ui::showResult(const char* title, const char* line1, const char* line2, uint32_t now,
                    uint32_t for_ms) {
  copyUtf8(_result_title, sizeof(_result_title), title);
  copyUtf8(_result_line1, sizeof(_result_line1), line1);
  copyUtf8(_result_line2, sizeof(_result_line2), line2);
  _result_until = now + for_ms;
  if ((int32_t)(_result_until - _off_at) > 0) _off_at = _result_until;   // stays on to be read
  _screen = Screen::RESULT;
  _dirty = true;
}

void Ui::showNotSent(SendResult r, uint32_t now) {
  if (r == SendResult::NO_CHANNEL) {
    showResult("Not sent", "No channel set. See", "Settings > Channel", now, PROBLEM_SHOW_MS);
  } else if (r == SendResult::NO_LOCATION) {
    showResult("Not sent", "No location set", "", now, PROBLEM_SHOW_MS);
  } else {
    showResult("Not sent", "Radio busy, try again", "", now, PROBLEM_SHOW_MS);
  }
}

// ---------------------------------------------------------------- timers

uint32_t Ui::screenTimeoutMs() const {
  return (uint32_t)SCREEN_TIMEOUT_SECS[_settings.timeout_idx] * 1000UL;
}

void Ui::wakeScreen(uint32_t now, uint32_t on_for_ms) {
  DisplayDriver* d = hw::display();
  uint32_t until = now + on_for_ms;
  if (!d->isOn()) {
    d->turnOn();
    _off_at = until;
  } else if ((int32_t)(until - _off_at) > 0) {
    _off_at = until;   // only ever extend
  }
  _dirty = true;
}

void Ui::runTimers(uint32_t now) {
  DisplayDriver* d = hw::display();

  if (_screen == Screen::SPLASH && (uint32_t)(now - _boot_at) >= SPLASH_MS) {
    _screen = Screen::HOME;
    _dirty = true;
  }
  if (_screen == Screen::COUNTDOWN && (uint32_t)(now - _countdown_start) >= CANCEL_WINDOW_MS) {
    runAction(now);
  }
  if (_screen == Screen::RESULT && reached(now, _result_until)) {
    _screen = _return_screen;
    _dirty = true;
  }
  // Location > Auto: post the position every AUTO_LOCATION_INTERVAL_MS, quietly (it shows in
  // Chat as yours). Skipped when there is no location yet.
  if (_settings.auto_location && reached(now, _next_auto_location)) {
    Position used;
    sendPosition(targetChannel(), used);
    _next_auto_location = now + AUTO_LOCATION_INTERVAL_MS;
  }
  if (_toast[0] && reached(now, _toast_until)) {
    _toast[0] = 0;
    _dirty = true;
  }
  if (reached(now, _next_status_poll)) {
    bool c = hw::phoneConnected();
    if (c != _phone_connected) {
      _phone_connected = c;
      _dirty = true;
    }
    bool plugged = hw::externalPower();
    if (plugged != _plugged) {
      _plugged = plugged;
      _battery.reset();          // charging changes the voltage at once: show the new level soon
      _next_batt_check = now;
      _dirty = true;
    }
    _next_status_poll = now + STATUS_POLL_MS;
  }

  if (_screen != Screen::LOW_BATTERY && _screen != Screen::POWER_OFF && reached(now, _next_batt_check)) {
    _next_batt_check = now + BATTERY_POLL_MS;
    uint16_t mv = hw::battMilliVolts();
    _battery.add(mv);
#ifdef AUTO_SHUTDOWN_MILLIVOLTS
    // Same rule as the stock UI: shut down below the threshold unless on external power.
    if (mv > 0 && mv < AUTO_SHUTDOWN_MILLIVOLTS && !hw::externalPower()) {
      _screen = Screen::LOW_BATTERY;
      _shutdown_at = now + 3000;   // show the warning, without blocking the loop
      wakeScreen(now, 10000);
    }
#endif
  }
  if (_screen == Screen::LOW_BATTERY && reached(now, _shutdown_at)) {
    d->turnOff();
    saveBeforePowerOff();
    hw::powerOff();
  }

  // Settings > Power off. Wait for messages still going out and contacts not yet written
  // (MeshCore writes those a few seconds late), so nothing is lost.
  if (_screen == Screen::POWER_OFF && reached(now, _shutdown_at)
      && (!hasPendingWork() || reached(now, _shutdown_at + POWER_OFF_MAX_MS - POWER_OFF_SHOW_MS))) {
    d->turnOff();
    saveBeforePowerOff();
    hw::powerOff();   // does not return
  }

  // Screen timeout: turn off and return to Home. Never during a countdown or a press.
  if (d->isOn() && _screen != Screen::COUNTDOWN && _screen != Screen::LOW_BATTERY
      && _screen != Screen::POWER_OFF && !_gestures.busy() && reached(now, _off_at)) {
    d->turnOff();
    if (_screen != Screen::RECOVERY) {
      _screen = Screen::HOME;
      _home_sel = 0;
    }
    _toast[0] = 0;
  }
}

// ---------------------------------------------------------------- drawing

void Ui::render(uint32_t now) {
  DisplayDriver& d = *hw::display();
  d.startFrame();
  d.setTextSize(1);
  d.setColor(UIColor::primary_txt);

  char right[16];
  char footer[48];
  footer[0] = 0;

  switch (_screen) {
    case Screen::SPLASH:   // SCOPE shield; the pairing PIN is on Home, which follows
      d.drawXbm(0, 0, SPLASH_BITMAP, SPLASH_W, SPLASH_H);
      break;
    case Screen::HOME:
      drawHome(d);
      break;
    case Screen::CHAT_LIST:
      drawChatList(d);
      break;
    case Screen::CHAT_TEXT:
      drawChatText(d, now);
      break;
    case Screen::SEND: {
      snprintf(right, sizeof(right), "%d/%d", _send_sel + 1, SEND_ITEMS);
      drawHeader(d, "Send", right);
      drawList(d, SEND_ITEMS, _send_sel);
      char ch[32];
      targetName(ch, sizeof(ch));
      snprintf(footer, sizeof(footer), "To: %s", ch);
      drawFooter(d, footer);
      break;
    }
    case Screen::LOCATION:
      snprintf(right, sizeof(right), "%d/%d", _loc_sel + 1, LOCATION_ITEMS);
      drawHeader(d, "Location", right);
      drawList(d, LOCATION_ITEMS, _loc_sel);
      if (targetChannel() < 0) snprintf(footer, sizeof(footer), "No channel set");
      else describePosition(currentPosition(), footer, sizeof(footer));   // what "Send now" would send
      drawFooter(d, footer);
      break;
    case Screen::SETTINGS:
      snprintf(right, sizeof(right), "%d/%d", _set_sel + 1, SETTINGS_ITEMS);
      drawHeader(d, "Settings", right);
      drawList(d, SETTINGS_ITEMS, _set_sel);
      break;
    case Screen::COUNTDOWN:
      drawCountdown(d, now);
      break;
    case Screen::RESULT:
      drawCentered(d, _result_title, _result_line1, _result_line2);
      break;
    case Screen::RECOVERY:
      drawHeader(d, "Recovery mode", "");
      drawRow(d, 0, "USB serial console", false);
      drawRow(d, 1, "Phone app paused", false);
      drawRow(d, 2, "Restart to exit", false);
      break;
    case Screen::LOW_BATTERY:
      drawCentered(d, "Low batt", "Shutting down", "");
      break;
    case Screen::POWER_OFF:
      drawCentered(d, "Power off", "To turn back on,", "press RST");
      break;
  }

  // Overlays on the bottom line: the long-press fill bar wins over a "New:" toast.
  bool menu = _screen == Screen::HOME || _screen == Screen::CHAT_LIST || _screen == Screen::CHAT_TEXT
           || _screen == Screen::SEND || _screen == Screen::LOCATION || _screen == Screen::SETTINGS;
  HoldState h = _gestures.hold(now);
  if (h.stage != 0 && (menu || _screen == Screen::SPLASH)) {
    drawHoldOverlay(d, h, now);
  } else if (_toast[0] && menu) {
    d.setColor(UIColor::primary_txt);
    d.fillRect(0, FOOTER_Y, d.width(), d.height() - FOOTER_Y);
    d.setColor(UIColor::window_bkg);
    drawFit(d, 1, FOOTER_Y, d.width() - 2, tr(d, _toast, s_tr, sizeof(s_tr)));
    d.setColor(UIColor::primary_txt);
  }

  d.endFrame();
}

void Ui::drawHeader(DisplayDriver& d, const char* left, const char* right) {
  char rbuf[40];
  d.setColor(UIColor::primary_txt);
  int rw = 0;
  if (right && right[0]) {
    tr(d, right, rbuf, sizeof(rbuf));
    rw = d.getTextWidth(rbuf);
    d.setCursor(d.width() - rw, 1);
    d.print(rbuf);
  }
  drawFit(d, 0, 1, d.width() - rw - 4, tr(d, left, s_tr, sizeof(s_tr)));
  d.fillRect(0, HEADER_H, d.width(), 1);
}

void Ui::drawRow(DisplayDriver& d, int row, const char* text, bool selected, int row_h) {
  int y = BODY_Y + row * row_h;
  if (selected) {   // inverted bar
    d.setColor(UIColor::primary_txt);
    d.fillRect(0, y, d.width(), row_h - 1);
    d.setColor(UIColor::window_bkg);
  } else {
    d.setColor(UIColor::primary_txt);
  }
  drawFit(d, 2, y + 1, d.width() - 4, tr(d, text, s_tr, sizeof(s_tr)));
  d.setColor(UIColor::primary_txt);
}

void Ui::drawList(DisplayDriver& d, int count, int sel, int rows, int row_h) {
  int top = (sel < rows) ? 0 : sel - rows + 1;   // keep the selection visible
  for (int row = 0; row < rows && top + row < count; row++) {
    itemLabel(_screen, top + row, s_label, sizeof(s_label));
    drawRow(d, row, s_label, top + row == sel, row_h);
  }
}

void Ui::drawFooter(DisplayDriver& d, const char* text) {
  d.setColor(UIColor::primary_txt);
  drawFit(d, 0, FOOTER_Y, d.width(), tr(d, text, s_tr, sizeof(s_tr)));
}

void Ui::drawBar(DisplayDriver& d, float fraction) {
  int w = d.width();
  d.setColor(UIColor::window_bkg);
  d.fillRect(0, FOOTER_Y, w, d.height() - FOOTER_Y);   // clear the footer line
  d.setColor(UIColor::primary_txt);
  d.drawRect(0, FILL_BAR_Y, w, FILL_BAR_H);
  if (fraction > 1.0f) fraction = 1.0f;
  int fw = (int)(fraction * (w - 4));
  if (fw > 0) d.fillRect(2, FILL_BAR_Y + 2, fw, FILL_BAR_H - 4);
}

// Bottom line while the button is held (simplified after the V3 test):
//   stage 1: "Open" and a bar filling toward select (1 s).
//   stage 2: the label goes; the bar refills toward back (2 s) and the top line says
//            "Keep holding: Home". Where there is no back (Home), "Open" stays, inverted,
//            because nothing switches.
void Ui::drawHoldOverlay(DisplayDriver& d, const HoldState& h, uint32_t now) {
  const char* sel = selectLabel();
  const char* back = backLabel(now);
  int w = d.width();

  const char* text = "";
  if (h.stage == 1 || !back) text = sel ? sel : "";

  d.setColor(UIColor::window_bkg);
  d.fillRect(0, FOOTER_Y, w, d.height() - FOOTER_Y);   // clear the bottom line
  int tw = 0;
  if (text[0]) {
    tw = d.getTextWidth(text) + 4;
    if (h.stage == 2) {                                  // ready, nothing to switch to: inverted
      d.setColor(UIColor::primary_txt);
      d.fillRect(0, FOOTER_Y, tw, d.height() - FOOTER_Y);
      d.setColor(UIColor::window_bkg);
    } else {
      d.setColor(UIColor::primary_txt);
    }
    d.setCursor(2, FOOTER_Y);
    d.print(text);
    tw += 3;
  }

  d.setColor(UIColor::primary_txt);
  int bx = tw;
  int bw = w - bx;
  if (bw > 8) {
    d.drawRect(bx, FOOTER_Y, bw, d.height() - FOOTER_Y);
    float f = h.fraction > 1.0f ? 1.0f : h.fraction;
    int fw = (int)(f * (bw - 4));
    if (fw > 0) d.fillRect(bx + 2, FOOTER_Y + 2, fw, d.height() - FOOTER_Y - 4);
  }

  if (h.stage == 2 && back) {                            // say what holding on will do
    char top[28];
    snprintf(top, sizeof(top), "Keep holding: %s", back);
    if (textWidth(d, top) > w - 2) snprintf(top, sizeof(top), "Hold more: %s", back);   // "Recovery" on the V3
    d.setColor(UIColor::primary_txt);
    d.fillRect(0, 0, w, HEADER_H);
    d.setColor(UIColor::window_bkg);
    drawFit(d, 1, 1, w - 2, top);
    d.setColor(UIColor::primary_txt);
  }
}

void Ui::drawCentered(DisplayDriver& d, const char* big, const char* line1, const char* line2) {
  d.setColor(UIColor::primary_txt);
  d.setTextSize(2);
  drawCenteredFit(d, 12, tr(d, big, s_tr, sizeof(s_tr)));
  d.setTextSize(1);
  if (line1 && line1[0]) drawCenteredFit(d, 36, tr(d, line1, s_tr, sizeof(s_tr)));
  if (line2 && line2[0]) drawCenteredFit(d, 48, tr(d, line2, s_tr, sizeof(s_tr)));
}

void Ui::drawHome(DisplayDriver& d) {
  char right[8];
  snprintf(right, sizeof(right), "%d/%d", _home_sel + 1, HOME_ITEMS);
  drawHeader(d, "MeshUSF", right);
  drawBattery(d, d.width() - (int)d.getTextWidth(right) - 7);
  drawList(d, HOME_ITEMS, _home_sel);

  char footer[24] = "";
  if (_phone_connected) snprintf(footer, sizeof(footer), "Phone connected");
  else if (_ble_pin != 0) snprintf(footer, sizeof(footer), "PIN %06lu", (unsigned long)_ble_pin);
  if (footer[0]) drawFooter(d, footer);
}

static const uint8_t BOLT_ICON[] = { 0x10, 0x20, 0x60, 0xF8, 0x30, 0x20, 0x40 };   // 5x7: plugged in

// Battery on Home, ending at x = right: a bolt while plugged in, a battery picture, and "87%",
// or "LOW" in inverse when it is close to giving out.
void Ui::drawBattery(DisplayDriver& d, int right) {
  if (!_battery.known()) return;
  bool low = _battery.low() && !_plugged;
  char text[8];
  if (low) snprintf(text, sizeof(text), "LOW");
  else snprintf(text, sizeof(text), "%d%%", _battery.percent());

  d.setColor(UIColor::primary_txt);
  int x = right - (int)d.getTextWidth(text);
  if (low) {
    d.fillRect(x - 1, 0, right - x + 2, HEADER_H - 1);
    d.setColor(UIColor::window_bkg);
  }
  d.setCursor(x, 1);
  d.print(text);
  d.setColor(UIColor::primary_txt);

  const int W = 13, H = 7;                       // outline, without the 1-pixel tip
  x -= W + 4;
  d.drawRect(x, 1, W, H);
  d.fillRect(x + W, 3, 1, H - 4);
  int fill = low ? 1 : (_battery.percent() * (W - 4) + 50) / 100;
  if (fill > 0) d.fillRect(x + 2, 3, fill, H - 4);
  if (_plugged) d.drawXbm(x - 7, 1, BOLT_ICON, 8, sizeof(BOLT_ICON));
}

void Ui::drawChatList(DisplayDriver& d) {
  int count = _store->count();
  _chat_count = count;
  if (count == 0) {
    _chat_page = 0;
    _chat_sel = 0;
    drawHeader(d, "Chat", "0/0");
    d.setColor(UIColor::primary_txt);
    drawCenteredFit(d, 30, "No messages yet");
    return;
  }
  if (_chat_page >= count) _chat_page = 0;   // the store may have been cleared
  int n = chatItemCount();
  if (_chat_sel >= n) _chat_sel = 0;

  int last = _chat_page + CHAT_PAGE_SIZE;
  if (last > count) last = count;
  char left[24], right[12];
  snprintf(left, sizeof(left), "Chat %d-%d/%d", _chat_page + 1, last, count);
  snprintf(right, sizeof(right), "%d/%d", _chat_sel + 1, n);
  drawHeader(d, left, right);
  // While the hold bar covers the bottom line, show 4 rows so the highlighted one stays visible.
  int rows = _gestures.hold(millis()).stage != 0 ? CHAT_ROWS - 1 : CHAT_ROWS;
  drawList(d, n, _chat_sel, rows, CHAT_ROW_H);
}

void Ui::drawChatText(DisplayDriver& d, uint32_t now) {
  const StoredMsg* m = _store->get(_open_idx);
  if (m == NULL) {
    drawHeader(d, "Chat", "");
    drawCenteredFit(d, 30, "Message gone");
    return;
  }

  char where[12];
  if (m->kind == MsgKind::CHANNEL) {
    char ch[32];
    channelName(m->channel_idx, ch, sizeof(ch));
    copyUtf8(where, sizeof(where), ch);
  } else {
    snprintf(where, sizeof(where), "%s", m->kind == MsgKind::ROOM ? "Room" : "DM");
  }
  char age[8] = "";
  uint32_t rtc_now = _mesh->getRTCClock()->getCurrentTime();
  if (m->recv_ts != 0 && rtc_now >= m->recv_ts) formatAge(rtc_now - m->recv_ts, age, sizeof(age));
  char right[24];
  snprintf(right, sizeof(right), "%s %s", where, age);
  char who[MSG_SENDER_LEN + 8];
  if (m->outgoing) {
    if (m->kind == MsgKind::CHANNEL) snprintf(who, sizeof(who), "Me");
    else snprintf(who, sizeof(who), "Me > %s", m->sender);
  } else {
    snprintf(who, sizeof(who), "%s", m->sender[0] ? m->sender : "Unknown");
  }
  drawHeader(d, who, right);

  if (_wrap_dirty) wrapOpenMessage(d);

  d.setColor(UIColor::primary_txt);
  for (int row = 0; row < BODY_ROWS; row++) {
    int line = _scroll + row;
    if (line >= _line_count) break;
    memcpy(s_label, &_disp_text[_line_start[line]], _line_len[line]);
    s_label[_line_len[line]] = 0;
    d.setCursor(1, BODY_Y + row * ROW_H + 1);
    d.print(s_label);
  }

  if (_line_count > BODY_ROWS) {   // more text than fits: say how to see it
    int last = _scroll + BODY_ROWS;
    if (last > _line_count) last = _line_count;
    bool at_end = last >= _line_count;
    char pos[12];
    snprintf(pos, sizeof(pos), "%d-%d/%d", _scroll + 1, last, _line_count);
    int pw = d.getTextWidth(pos);
    d.setCursor(d.width() - pw, FOOTER_Y);
    d.print(pos);
    drawFit(d, 0, FOOTER_Y, d.width() - pw - 4, at_end ? "Press: top" : "Press: more");
  } else {
    drawFit(d, 0, FOOTER_Y, d.width(), "Hold: back");
  }
}

void Ui::wrapOpenMessage(DisplayDriver& d) {
  _wrap_dirty = false;
  _line_count = 0;
  const StoredMsg* m = _store->get(_open_idx);
  if (m == NULL) return;
  snprintf(s_tr, sizeof(s_tr), "%s", m->text);
  breaksToSpaces(s_tr);
  d.translateUTF8ToBlocks(_disp_text, s_tr, sizeof(_disp_text));

  const int max_w = d.width() - 2;
  int pos = 0;
  while (_disp_text[pos] && _line_count < MAX_LINES) {
    while (_disp_text[pos] == ' ') pos++;          // no leading spaces on a line
    if (!_disp_text[pos]) break;

    int end = pos;            // grow the line one character at a time while it fits
    int last_space = -1;
    while (_disp_text[end]) {
      int len = end - pos + 1;
      memcpy(s_label, &_disp_text[pos], len);
      s_label[len] = 0;
      if (textWidth(d, s_label) > max_w) break;
      if (_disp_text[end] == ' ') last_space = end;
      end++;
    }

    int len;
    if (!_disp_text[end]) {                  // rest of the text fits
      len = end - pos;
    } else if (last_space > pos) {           // break at the last space that fit
      len = last_space - pos;
    } else {                                 // one long word: hard break
      len = end - pos;
      if (len < 1) len = 1;
    }
    _line_start[_line_count] = (uint8_t)pos;
    _line_len[_line_count] = (uint8_t)len;
    _line_count++;
    pos += len;
  }
}

void Ui::drawCountdown(DisplayDriver& d, uint32_t now) {
  uint32_t elapsed = now - _countdown_start;
  uint32_t remaining = elapsed < CANCEL_WINDOW_MS ? CANCEL_WINDOW_MS - elapsed : 0;
  int secs = (int)((remaining + 999) / 1000);

  char title[24], big[4];
  const char* doing = _action == Action::POWER_OFF ? "Turning off" : (_action_is_send ? "Sending" : "Saving");
  snprintf(title, sizeof(title), "%s in %ds", doing, secs);
  snprintf(big, sizeof(big), "%d", secs);

  // Sending also says where to, on a line of its own so that neither gets cut off.
  bool two = _action_to[0] != 0;
  d.setColor(UIColor::primary_txt);
  drawCenteredFit(d, 1, title);
  drawCenteredFit(d, two ? 12 : 14, tr(d, _action_label, s_tr, sizeof(s_tr)));
  if (two) drawCenteredFit(d, 22, tr(d, _action_to, s_tr, sizeof(s_tr)));
  d.setTextSize(2);
  drawCenteredFit(d, two ? 32 : 26, big);
  d.setTextSize(1);
  drawCenteredFit(d, two ? 48 : 45, "Press any to cancel");
  drawBar(d, (float)remaining / (float)CANCEL_WINDOW_MS);   // drains to empty
}

// ---------------------------------------------------------------- labels

int Ui::chatRows(int count) const {
  int n = count - _chat_page;
  return n > CHAT_PAGE_SIZE ? CHAT_PAGE_SIZE : (n < 0 ? 0 : n);
}

int Ui::chatItemCount() const {
  int count = _store->count();
  return chatRows(count) + (count > CHAT_PAGE_SIZE ? 1 : 0);   // "Load more" only when there is more
}

void Ui::itemLabel(Screen s, int i, char* buf, int len) {
  buf[0] = 0;
  char tmp[24];
  switch (s) {
    case Screen::HOME: {
      static const char* const names[HOME_ITEMS] = { "Chat", "Send", "Location", "Settings" };
      // "New" means arrived since Chat was last opened. (Each message's own * marker
      // stays until that message is opened.)
      uint32_t added = _store->totalAdded() - _chat_seen_added;
      if (added > (uint32_t)_store->count()) added = _store->count();
      int fresh = 0;
      for (uint32_t k = 0; k < added; k++) {   // your own messages are never "new"
        const StoredMsg* m = _store->get((int)k);
        if (m && !m->outgoing) fresh++;
      }
      if (i == 0 && fresh > 0) snprintf(buf, len, "Chat (%d new)", fresh);
      else snprintf(buf, len, "%s", names[i]);
      break;
    }
    case Screen::CHAT_LIST: {
      if (i < chatRows(_store->count())) {
        const StoredMsg* m = _store->get(_chat_page + i);
        if (m && m->outgoing) {          // yours: ">" marker and "Me" (">Me>Bob" for a DM)
          if (m->kind == MsgKind::CHANNEL) snprintf(buf, len, ">Me: %s", m->text);
          else snprintf(buf, len, ">Me>%s: %s", m->sender, m->text);
        } else if (m) {                  // received: "*" while unread
          snprintf(buf, len, "%c%s%s%s", m->read ? ' ' : '*', m->sender,
                   m->sender[0] ? ": " : "", m->text);
        }
        breaksToSpaces(buf);
      } else {
        snprintf(buf, len, "Load more: next %d", CHAT_PAGE_SIZE);
      }
      break;
    }
    case Screen::SEND:
      snprintf(buf, len, "%d %s", i + 1, CANNED_CODES[i]);   // fixed order, from CannedCodes.h
      break;
    case Screen::LOCATION:
      if (i == 0) snprintf(buf, len, "Send now");
      else snprintf(buf, len, "Auto: %s", _settings.auto_location ? "On" : "Off");
      break;
    case Screen::SETTINGS:
      if (i == 0) {
        char ch[32];
        targetName(ch, sizeof(ch));
        snprintf(buf, len, "Channel: %s", ch);
      } else if (i == 1) {
        formatTimeout(SCREEN_TIMEOUT_SECS[_settings.timeout_idx], tmp, sizeof(tmp));
        snprintf(buf, len, "Timeout: %s", tmp);
      } else if (i == 2) {
        snprintf(buf, len, "Cancel window: %s", _settings.cancel_window ? "On" : "Off");
      } else {
        snprintf(buf, len, "Power off");
      }
      break;
    default:
      break;
  }
}

int Ui::targetChannel() {
  return findChannel(*_mesh, _settings.channel_tag, _settings.default_channel);
}

void Ui::targetName(char* buf, int len) {
  int idx = targetChannel();
  if (idx >= 0) channelName(idx, buf, len);
  else snprintf(buf, len, "not set");
}

void Ui::channelName(int idx, char* buf, int len) {
  ChannelDetails ch;
  if (idx >= 0 && idx != NO_CHANNEL && _mesh->getChannel(idx, ch) && ch.name[0]) {
    copyUtf8(buf, len, ch.name);
  } else {
    snprintf(buf, len, "Ch %d", idx);
  }
}

int Ui::nextChannel(int from) {
#ifdef MAX_GROUP_CHANNELS
  ChannelDetails ch;
  for (int k = 1; k <= MAX_GROUP_CHANNELS; k++) {
    int i = (from + k) % MAX_GROUP_CHANNELS;
    if (_mesh->getChannel(i, ch) && ch.name[0]) return i;   // empty slots have no name
  }
#endif
  return -1;
}

void Ui::describeAction(Action a, int arg, char* buf, int len) {
  char tmp[32];
  switch (a) {
    case Action::SEND_CODE:
      snprintf(buf, len, "%s", CANNED_CODES[arg]);
      break;
    case Action::LOCATION_SEND:
      snprintf(buf, len, "Location");
      break;
    case Action::TOGGLE_AUTO:
      snprintf(buf, len, "Auto: %s", arg ? "On" : "Off");
      break;
    case Action::SET_CHANNEL:
      channelName(arg, tmp, sizeof(tmp));
      snprintf(buf, len, "Channel: %s", tmp);
      break;
    case Action::SET_TIMEOUT:
      formatTimeout(SCREEN_TIMEOUT_SECS[arg], tmp, sizeof(tmp));
      snprintf(buf, len, "Timeout: %s", tmp);
      break;
    case Action::SET_CANCEL:
      snprintf(buf, len, "Cancel window: %s", arg ? "On" : "Off");
      break;
    case Action::POWER_OFF:
      snprintf(buf, len, "Power off");
      break;
    default:
      buf[0] = 0;
      break;
  }
}

void Ui::describeState(char* buf, int len) {
  static const char* const names[] = { "splash", "home", "chat", "message", "send", "location", "settings",
                                       "countdown", "result", "recovery", "low-battery", "power-off" };
  char item[40] = "";
  int sel = _screen == Screen::HOME ? _home_sel : _screen == Screen::CHAT_LIST ? _chat_sel
          : _screen == Screen::SEND ? _send_sel : _screen == Screen::LOCATION ? _loc_sel
          : _screen == Screen::SETTINGS ? _set_sel : -1;
  if (sel >= 0) itemLabel(_screen, sel, item, sizeof(item));
  else if (_screen == Screen::COUNTDOWN) snprintf(item, sizeof(item), "%s", _action_label);
  else if (_screen == Screen::RESULT) snprintf(item, sizeof(item), "%s", _result_title);
  char saved[SETTINGS_TEXT_LEN], pos[24];
  encodeSettings(_settings, saved, sizeof(saved));
  describePosition(currentPosition(), pos, sizeof(pos));
  snprintf(buf, len, "screen %s \"%s\" display %s phone %s settings %s battery %umV %d%% plugged %s location \"%s\" clock %lu",
           names[(int)_screen], item, hw::display() && hw::display()->isOn() ? "on" : "off",
           _phone_connected ? "yes" : "no", saved, (unsigned)_battery.milliVolts(), _battery.percent(),
           _plugged ? "yes" : "no", pos, (unsigned long)_mesh->getRTCClock()->getCurrentTime());
}

}  // namespace meshusf
