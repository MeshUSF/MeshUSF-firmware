#pragma once

// MeshUSF one-button UI (PLAN.md "UI FRAMEWORK", Phase 2).
//
// Replaces the stock UITask on the display and button when MESHUSF_UI is on.
// One controller, one state per screen, fixed memory only.
//
// Gestures: tap = next; hold 1 s and let go = select; keep holding to 2 s = back
// (PLAN.md Addendum 18, replacing double click after the V3 test).
//
// Send transmits the canned codes (CannedCodes.h) to the default channel (Phase 3).
// Location posts "POS lat,lon" from GPS, the phone's location, or the saved one (Phase 4).
// Settings change in RAM only until Phase 5 saves them.

#include <stdint.h>
#include <helpers/BaseChatMesh.h>
#include "Config.h"
#include "Gestures.h"
#include "MessageStore.h"
#include "CannedCodes.h"

class DisplayDriver;

namespace meshusf {

struct UiSettings {
  uint8_t default_channel = 0;                        // channel index codes go to (Phase 3)
  uint8_t timeout_idx = SCREEN_TIMEOUT_DEFAULT_IDX;   // index into SCREEN_TIMEOUT_SECS
  bool cancel_window = true;
  bool auto_location = false;                         // Phase 4
};

class Ui {
public:
  Ui() { }

  void begin(MessageStore* store, BaseChatMesh* mesh, uint32_t ble_pin, const char* version);
  void loop();

  // Called right after a message is added to the store: incoming = received (wakes the
  // screen, shows "New:"), otherwise one of this node's own messages (just redraws).
  void onMessageAdded(bool incoming);

  const UiSettings& settings() const { return _settings; }

private:
  enum class Screen : uint8_t {
    SPLASH, HOME, CHAT_LIST, CHAT_TEXT, SEND, LOCATION, SETTINGS,
    COUNTDOWN, RESULT, RECOVERY, LOW_BATTERY
  };
  enum class Action : uint8_t {
    NONE, SEND_CODE, LOCATION_SEND, TOGGLE_AUTO, SET_CHANNEL, SET_TIMEOUT, SET_CANCEL
  };

  static constexpr int HOME_ITEMS = 4;
  static constexpr int SEND_ITEMS = CANNED_CODE_COUNT;
  static constexpr int LOCATION_ITEMS = 2;
  static constexpr int SETTINGS_ITEMS = 3;
  static constexpr int MAX_LINES = 40;   // wrapped lines kept for the full-text view

  MessageStore* _store = NULL;
  BaseChatMesh* _mesh = NULL;
  uint32_t _ble_pin = 0;
  const char* _version = "";
  UiSettings _settings;
  Gestures _gestures;

  Screen _screen = Screen::SPLASH;
  Screen _return_screen = Screen::HOME;   // where COUNTDOWN / RESULT go back to

  // Selections
  int _home_sel = 0;
  uint32_t _chat_seen_added = 0;   // store.totalAdded() when Chat was last opened (Home "N new")
  int _chat_page = 0;        // index of the first message on the current Chat page
  int _chat_sel = 0;
  int _send_sel = 0;
  int _loc_sel = 0;
  int _set_sel = 0;

  // Full-text view
  int _open_idx = 0;         // store index of the open message (0 = newest)
  int _scroll = 0;           // first visible wrapped line
  bool _wrap_dirty = true;
  int _line_count = 0;
  uint8_t _line_start[MAX_LINES];
  uint8_t _line_len[MAX_LINES];
  char _disp_text[MSG_TEXT_LEN];

  // Cancel window / result
  Action _action = Action::NONE;
  int _action_arg = 0;
  bool _action_is_send = false;
  char _action_label[40];
  uint32_t _countdown_start = 0;
  char _result_title[16];
  char _result_detail[40];
  uint32_t _result_until = 0;

  // Timers (millis)
  uint32_t _boot_at = 0;
  uint32_t _off_at = 0;          // screen turns off at this time
  uint32_t _toast_until = 0;
  char _toast[40];
  uint32_t _last_render = 0;
  bool _was_animating = false;
  bool _dirty = true;
  uint32_t _next_status_poll = 0;
  bool _phone_connected = false;
  uint32_t _next_batt_check = 0;
  uint32_t _shutdown_at = 0;
  uint32_t _next_auto_location = 0;   // Location > Auto: next send time

  // Input
  void handleGesture(Gesture g, uint32_t now);
  void onShort();
  void onSelect(uint32_t now);
  void onBack(uint32_t now);
  bool inRecoveryWindow(uint32_t now) const;
  const char* selectLabel() const;            // what letting go after 1 s does here (NULL: nothing)
  const char* backLabel(uint32_t now) const;  // what holding to 2 s does here (NULL: no back)
  void enterMenu(int home_item);
  void goHome();

  // Actions
  void startAction(Action a, int arg, bool is_send, uint32_t now);
  void runAction(uint32_t now);
  void showResult(const char* title, const char* detail, uint32_t now);

  // Timers
  void wakeScreen(uint32_t now, uint32_t on_for_ms);
  uint32_t screenTimeoutMs() const;
  void runTimers(uint32_t now);

  // Drawing
  void render(uint32_t now);
  void drawHeader(DisplayDriver& d, const char* left, const char* right);
  void drawRow(DisplayDriver& d, int row, const char* text, bool selected, int row_h = ROW_H);
  void drawList(DisplayDriver& d, int count, int sel, int rows = BODY_ROWS, int row_h = ROW_H);
  void drawFooter(DisplayDriver& d, const char* text);
  void drawBar(DisplayDriver& d, float fraction);
  void drawHoldOverlay(DisplayDriver& d, const HoldState& h, uint32_t now);
  void drawHome(DisplayDriver& d);
  void drawChatList(DisplayDriver& d);
  void drawChatText(DisplayDriver& d, uint32_t now);
  void drawCountdown(DisplayDriver& d, uint32_t now);
  void drawCentered(DisplayDriver& d, const char* big, const char* line1, const char* line2);
  void wrapOpenMessage(DisplayDriver& d);

  // Labels
  void itemLabel(Screen s, int i, char* buf, int len);
  int chatItemCount() const;
  void channelName(int idx, char* buf, int len);
  int nextChannel(int from);
  void describeAction(Action a, int arg, char* buf, int len);
};

}  // namespace meshusf
