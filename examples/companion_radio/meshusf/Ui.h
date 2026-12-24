#pragma once

// MeshUSF one-button UI (PLAN.md "UI FRAMEWORK", Phase 2).
//
// Replaces the stock UITask on the display and button when MESHUSF_UI is on.
// One controller, one state per screen, fixed memory only.
//
// Gestures: tap = next; hold 1 s and let go = select; keep holding to 2 s = back
// (PLAN.md Addendum 18, replacing double click after the V3 test). The PD likes these
// timings as they are: ask before changing one (Addendum 38).
//
// Home shows the battery level, and a bolt while plugged in (Battery.h).
// Send transmits the canned codes (CannedCodes.h) to the default channel (Phase 3).
// Location posts "POS lat,lon (source)" from GPS, the phone's location, or the saved one (Phase 4).
// Channels lists the radio's channels and picks the one that Send and Location use (Addendum 52).
// Settings are saved to flash (Settings.h), and Settings > Power off turns the radio off (Phase 5).
//
// All text on its way to the display is "screen text", one byte per character (ScreenText.h).

#include <stdint.h>
#include <helpers/BaseChatMesh.h>
#include "Config.h"
#include "Extras.h"
#include "Gestures.h"
#include "Inbox.h"
#include "MessageStore.h"
#include "CannedCodes.h"
#include "Location.h"
#include "PhoneQueue.h"
#include "Send.h"
#include "Settings.h"
#include "Battery.h"

class DisplayDriver;

namespace meshusf {

class Ui {
public:
  Ui() { }

  void begin(MessageStore* store, BaseChatMesh* mesh, uint32_t ble_pin);
  void loop();

  // Called right after receive() changed the store: redraws, keeps the reader's place in Chat,
  // and for a message worth announcing wakes the screen and shows "New: <sender>".
  void onStoreChanged(const StoreChange& change);

  // Nobody is using the button and nothing is about to happen: a good moment for a flash write.
  // Turning off does its own, and at its own moment: see runShutdown().
  bool idle() const { return !_gestures.busy() && _screen != Screen::COUNTDOWN && !turningOff(); }

  bool allSaved() const { return turningOff() && _off_step == OffStep::READ; }   // see MeshUSF.h

  // One line of text about the screen and settings, for the serial console.
  void describeState(char* buf, int len);

private:
  enum class Screen : uint8_t {
    SPLASH, HOME, CHAT_LIST, CHAT_TEXT, SEND, LOCATION, CHANNELS, SETTINGS,
    COUNTDOWN, RESULT, RECOVERY, LOW_BATTERY, POWER_OFF
  };
  enum class Action : uint8_t {
    NONE, SEND_CODE, LOCATION_SEND, TOGGLE_AUTO, SET_CHANNEL, SET_TIMEOUT, SET_CANCEL, POWER_OFF
  };

  static constexpr int HOME_ITEMS = 5;
  static constexpr int SEND_ITEMS = CANNED_CODE_COUNT;
  static constexpr int LOCATION_ITEMS = 2;
  static constexpr int SETTINGS_ITEMS = 3;
  static constexpr int MAX_LINES = 40;   // wrapped lines kept for the full-text view

  MessageStore* _store = NULL;
  BaseChatMesh* _mesh = NULL;
  uint32_t _ble_pin = 0;
  UiSettings _settings;
  Gestures _gestures;

  Screen _screen = Screen::SPLASH;
  Screen _return_screen = Screen::HOME;   // where COUNTDOWN / RESULT go back to

  // Selections
  int _home_sel = 0;
  int _chat_page = 0;        // index of the first message on the current Chat page
  int _chat_sel = 0;         // highlighted row; one past the messages is "Load more"
  int _chat_count = 0;       // messages in the store when Chat last looked
  int _top_new = 0;          // messages that just slid in under a highlight at the top...
  uint32_t _top_new_at = 0;  // ...and when
  int _send_sel = 0;
  int _loc_sel = 0;
  int _chan_slot = 0;        // the highlighted channel's slot (Channels.h), not its row: the phone can
                             // add and delete channels while the list is open
  int _set_sel = 0;

  // Full-text view
  int _open_idx = 0;         // store index of the open message (0 = newest)
  int _scroll = 0;           // first visible wrapped line
  bool _wrap_dirty = true;
  bool _place_on_top = true; // the channel fits next to the sender; if not, it is the first line
  int _line_count = 0;
  uint16_t _line_start[MAX_LINES];
  uint8_t _line_len[MAX_LINES];
  char _disp_text[READABLE_LEN + 48];   // "Channel: <name>\n" and the message

  // Cancel window / result
  Action _action = Action::NONE;
  int _action_arg = 0;
  uint32_t _action_tag = 0;    // the channel the screen named (Channels.h), so only that one is used
  bool _action_is_send = false;
  char _action_label[40];
  char _action_to[40];         // "To: <channel>" when sending, otherwise empty
  uint32_t _countdown_start = 0;
  char _result_title[16];
  char _result_line1[40];
  char _result_line2[40];
  uint32_t _result_until = 0;

  // Auto location
  AutoTimer _auto;
  bool _auto_radio_busy = false;   // that is why the last one did not go out

  // Turning off (POWER_OFF and LOW_BATTERY), see runShutdown(); restarting (RECOVERY), see runRestart()
  enum class OffStep : uint8_t { SAVE, READ };
  OffStep _off_step = OffStep::SAVE;
  uint32_t _off_by = 0;            // do not wait for the radio to finish sending after this
  uint32_t _radio_busy_at = 0;     // when it last had something to send
  QueueSaved _queue_saved;         // what became of the phone's messages
  bool _restart = false;           // asked for: restart once the button is let go,
  bool _restarting = false;        // and it is
  uint32_t _step_at = 0;           // when this step began

  // Timers (millis)
  uint32_t _boot_at = 0;
  uint32_t _off_at = 0;          // screen turns off at this time
  uint32_t _toast_until = 0;
  char _toast[48];
  uint32_t _last_render = 0;
  bool _was_animating = false;
  bool _dirty = true;
  uint32_t _next_status_poll = 0;
  bool _phone_connected = false;
  uint32_t _next_batt_check = 0;
  uint32_t _low_save_at = 0;     // T114: when to save the phone's messages next, if it is LOW
  Battery _battery;
  bool _plugged = false;

  // Input
  void handleGesture(Gesture g, uint32_t now);
  void onShort(uint32_t now);
  void onSelect(uint32_t now);
  void onBack(uint32_t now);
  bool onSendingRow() const;           // the highlighted row sends something
  const char* selectLabel() const;     // what letting go after 1 s does here (NULL: nothing)
  const char* backLabel() const;       // what holding on does here (NULL: no back), and
  uint32_t backAfter() const;          // how long that takes
  void leaveSplash(uint32_t now);
  void enterMenu(int home_item);
  void goHome();
  void keepChatPlace(int before, const StoreChange& change, uint32_t now);

  // Actions
  void startAction(Action a, int arg, bool is_send, uint32_t now);
  void runAction(uint32_t now);
  void cancelAction(uint32_t now);
  void saveAndShow(uint32_t now, const char* line2 = "");
  void showResult(const char* title, const char* line1, const char* line2, uint32_t now,
                  uint32_t for_ms = RESULT_SHOW_MS);
  void showNotSent(SendResult r, uint32_t now);
  void showToast(const char* text, uint32_t now);
  const char* autoProblem();           // why Auto location cannot post now (NULL: it can)
  void autoNextText(char* buf, int len);   // "Next one in 7m"

  // Timers
  void wakeScreen(uint32_t now, uint32_t on_for_ms);
  uint32_t screenTimeoutMs() const;
  void runTimers(uint32_t now);
  void runAutoLocation();
  void checkBattery(uint32_t now);
  bool turningOff() const { return _screen == Screen::POWER_OFF || _screen == Screen::LOW_BATTERY; }
  void startShutdown(Screen s, uint32_t max_ms, uint32_t now);
  void nextOffStep(OffStep step, uint32_t now);
  void runShutdown(uint32_t now);
  void runRestart(uint32_t now);

  // Drawing
  void render(uint32_t now);
  void drawHeader(DisplayDriver& d, const char* left, const char* right);
  void drawTopLine(DisplayDriver& d, const char* text);
  void drawRow(DisplayDriver& d, int row, const char* text, bool selected, int row_h = ROW_H, int indent = 0);
  void drawList(DisplayDriver& d, int count, int sel, int rows = BODY_ROWS, int row_h = ROW_H);
  void drawFooter(DisplayDriver& d, const char* text);
  void drawBar(DisplayDriver& d, float fraction);
  void drawHoldOverlay(DisplayDriver& d, const HoldState& h);
  void drawHome(DisplayDriver& d);
  void drawBattery(DisplayDriver& d, int right);
  void drawLocation(DisplayDriver& d);
  void drawChannels(DisplayDriver& d);
  void drawChatList(DisplayDriver& d);
  void drawChatText(DisplayDriver& d);
  void drawCountdown(DisplayDriver& d, uint32_t now);
  void drawShutdown(DisplayDriver& d);
  void drawCentered(DisplayDriver& d, const char* big, const char* line1, const char* line2);
  void layoutOpenMessage(DisplayDriver& d);

  // Labels
  void itemLabel(Screen s, int i, char* buf, int len);
  void chatRowLabel(const StoredMsg& m, char* buf, int len);
  void writerName(const StoredMsg& m, char* buf, int len);              // "Ana", "Me", "Me > Bob"
  void placeName(const StoredMsg& m, bool long_form, char* buf, int len);   // "Public" or "Channel: Public"
  int chatItemCount() const;
  int chatRows(int count) const;                // messages on the current Chat page, of `count`
  bool newestInView() const;                    // Chat is open with the newest message on screen
  int targetChannel();                          // slot that codes go to now, -1 if it is gone
  void targetName(char* buf, int len);          // its name, or "not set"
  void channelName(int idx, char* buf, int len);
  int highlightedChannel();                     // its row in Channels, -1 if there are no channels
  void describeAction(Action a, int arg, char* buf, int len);
};

}  // namespace meshusf
