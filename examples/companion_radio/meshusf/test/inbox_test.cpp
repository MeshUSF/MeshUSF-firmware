// Host-side test of what happens to a message on its way into the store (Inbox.h), and of the
// store itself (MessageStore.h). Not part of the firmware build. Run from the repo root:
//   M=examples/companion_radio/meshusf; c++ -std=c++17 -I $M -o /tmp/inbox_test \
//       $M/test/inbox_test.cpp $M/Inbox.cpp $M/MessageStore.cpp $M/Extras.cpp $M/ScreenText.cpp \
//       $M/LocationRules.cpp $M/Format.cpp && /tmp/inbox_test

#include "Inbox.h"
#include "Config.h"
#include "Location.h"
#include <cstdio>
#include <cstring>
#include <string>
using namespace meshusf;

static int fails = 0;

static void check(const char* what, const std::string& got, const std::string& want) {
  bool ok = got == want;
  if (!ok) fails++;
  printf("%s  %-52s %s%s%s\n", ok ? "pass" : "FAIL", what, got.c_str(), ok ? "" : "  wanted ", ok ? "" : want.c_str());
}
static void check(const char* what, int got, int want) { check(what, std::to_string(got), std::to_string(want)); }

static uint32_t now = 100;   // seconds since power-on
static MessageStore store;

static std::string put(const NewMessage& m) {
  StoreChange c = receive(store, m, now);
  if (c.what == StoreChange::NOTHING) return "nothing";
  std::string s = c.what == StoreChange::ADDED ? "added" : "updated";
  if (c.index >= 0) s += " " + std::to_string(c.index);
  return s + (c.announce ? ", announced" : "");
}
static NewMessage dm(const char* from, const char* text, uint32_t ts) {
  NewMessage m;
  m.sender = from;
  m.text = text;
  m.sender_ts = ts;
  return m;
}
static NewMessage chan(int idx, const char* from, const char* text, uint32_t ts = 0) {
  NewMessage m = dm(from, text, ts);
  m.kind = MsgKind::CHANNEL;
  m.channel_idx = (uint8_t)idx;
  return m;
}
static NewMessage mine(NewMessage m) { m.outgoing = true; return m; }
static NewMessage room(const uint8_t* key, const char* from, const char* text, uint32_t ts) {
  NewMessage m = dm(from, text, ts);
  m.kind = MsgKind::ROOM;
  m.room_key = key;
  return m;
}
// The newest messages, newest first: "*" unread, "n" new, ">" own
static std::string list(int n = 9) {
  std::string s;
  for (int i = 0; i < n && i < store.count(); i++) {
    const StoredMsg* m = store.get(i);
    s += (i ? " | " : "") + std::string(m->outgoing ? ">" : m->read ? "" : "*") + (m->fresh ? "n" : "") + m->sender + ":" + m->text;
  }
  return s;
}

// Splitting "<name>: <message>". The radio in this test knows two people.
static bool known(void*, const char* name, int len) {
  std::string n(name, len);
  return n == "Team 2: Bo" || n == "Ana";
}
static std::string split(const char* text) {
  char sender[MSG_SENDER_LEN];
  const char* rest = splitSender(text, sender, known, nullptr);
  return std::string("[") + sender + "] " + rest;
}

int main() {
  // Whose channel message is it?
  check("name and message", split("Ana: hi"), "[Ana] hi");
  check("somebody unknown", split("Zed: hi"), "[Zed] hi");
  check("a colon in the message", split("Ana: note: bring water"), "[Ana] note: bring water");
  check("and with somebody unknown", split("Zed: note: bring water"), "[Zed] note: bring water");
  check("a known name with a colon in it", split("Team 2: Bo: on our way"), "[Team 2: Bo] on our way");
  check("  and a colon in that message", split("Team 2: Bo: Ana: hi"), "[Team 2: Bo] Ana: hi");
  check("an unknown one: the first part", split("Team 3: Bo: on our way"), "[Team 3] Bo: on our way");
  check("brackets and a colon without a space", split("[CERT] Bo 2:1: hi"), "[[CERT] Bo 2:1] hi");
  check("accents", split("Jos\xC3\xA9: hi"), "[Jos\xC3\xA9] hi");
  check("no name", split("just text"), "[] just text");
  check("no space after it", split("12:30 at the gym"), "[] 12:30 at the gym");
  check("starts with a colon", split(": hi"), "[] : hi");
  check("nothing after it", split("Ana: "), "[Ana] ");
  check("only a colon at the end", split("Ana:"), "[] Ana:");
  check("nothing at all", split(""), "[] ");
  check("the longest name: 31 characters", split("1234567890123456789012345678901: hi"), "[1234567890123456789012345678901] hi");
  check("longer than a name can be", split("12345678901234567890123456789012: hi"), "[] 12345678901234567890123456789012: hi");

  // Repeats
  check("a direct message", put(dm("Ana", "ok", 5)), "added, announced");
  check("the app tries again: skipped", put(dm("Ana", "ok", 5)), "nothing");
  check("and again", put(dm("Ana", "ok", 5)), "nothing");
  check("the same words a second later are new", put(dm("Ana", "ok", 6)), "added, announced");
  check("another text in the same second is new", put(dm("Ana", "ok!", 6)), "added, announced");
  check("the same from somebody else is new", put(dm("Bo", "ok", 5)), "added, announced");
  for (int i = 0; i < 30; i++) put(dm("Cy", std::to_string(i).c_str(), 100 + i));
  check("a retry after 30 others is still skipped", put(dm("Bo", "ok", 5)), "nothing");
  check("own message to Bo is not his", put(mine(dm("Bo", "ok", 5))), "added");
  check("sent again after reconnecting: skipped", put(mine(dm("Bo", "ok", 5))), "nothing");
  check("own channel message", put(mine(chan(1, "", "Help", 7))), "added");
  check("sent again after reconnecting: skipped", put(mine(chan(1, "", "Help", 7))), "nothing");
  check("on another channel: new", put(mine(chan(2, "", "Help", 7))), "added");
  check("two equal ones on a channel are two", put(chan(1, "Ana", "ok", 9)) + ", " + put(chan(1, "Ana", "ok", 9)), "added, announced, added, announced");
  store.clear();

  // Rooms
  const uint8_t key1[] = {1, 2, 3, 4}, key2[] = {9, 9, 9, 9};
  check("room message", put(room(key1, "Ana", "hi", 5)), "added, announced");
  check("the same again: skipped", put(room(key1, "Ana", "hi", 5)), "nothing");
  check("in another room: new", put(room(key2, "Ana", "hi", 5)), "added, announced");
  check("by somebody else: new", put(room(key1, "Bo", "hi", 5)), "added, announced");
  check("the room is remembered", store.get(0)->room_key[0], 1);
  check("a direct message has no room", (put(dm("Bo", "hi", 5)), store.get(0)->room_key[0]), 0);
  store.clear();

  // Unread and new
  put(dm("Ana", "a", 1)); put(dm("Bo", "b", 2)); put(mine(dm("Bo", "c", 3)));
  check("two unread, own does not count", store.unreadCount(), 2);
  check("two new", store.freshCount(), 2);
  store.markRead(1);
  check("opened one: not unread and not new", list(), ">Bo:c | Bo:b | *nAna:a");
  store.markAllSeen();
  check("opened Chat: nothing new, one unread", list(), ">Bo:c | Bo:b | *Ana:a");
  check("a reaction is quiet", put(chan(1, "Ana", "r:3034:00")), "added");
  check("and already read", list(1), "Ana:r:3034:00");
  store.clear();

  // Auto locations
  check("first Auto post", put(chan(1, "Sam", "POS 1.00000,2.00000 (GPS, auto)")), "added, announced");
  check("a message after it", put(chan(1, "Ana", "hi")), "added, announced");
  now += 600;
  check("next Auto post: same row, quietly", put(chan(1, "Sam", "POS 1.10000,2.00000 (GPS, auto)")), "updated 1");
  check("  the list", list(), "*nAna:hi | *nSam:POS 1.10000,2.00000 (GPS, auto)");
  check("  and its time", (int)(now - store.get(1)->arrived), 0);
  store.markRead(1);
  now += 600;
  put(chan(1, "Sam", "POS 1.20000,2.00000 (phone, 5m ago, auto)"));
  check("read stays read", list(), "*nAna:hi | Sam:POS 1.20000,2.00000 (phone, 5m ago, auto)");
  check("sent by hand: a message of its own", put(chan(1, "Sam", "POS 1.30000,2.00000 (GPS)")), "added, announced");
  check("another person has another row", put(chan(1, "Bo", "POS 3.00000,4.00000 (GPS, auto)")), "added, announced");
  check("another channel too", put(chan(2, "Sam", "POS 1.30000,2.00000 (GPS, auto)")), "added, announced");
  now += AUTO_ROW_QUIET_SECS;
  check("exactly 30 minutes: still the same row", put(chan(2, "Sam", "POS 1.40000,2.00000 (GPS, auto)")), "updated 0");
  now += AUTO_ROW_QUIET_SECS + 1;
  check("silent for longer: news again, old row goes", put(chan(1, "Sam", "POS 1.50000,2.00000 (GPS, auto)")), "added 4, announced");
  check("  the list", list(), "*nSam:POS 1.50000,2.00000 (GPS, auto) | *nSam:POS 1.40000,2.00000 (GPS, auto) | *nBo:POS 3.00000,4.00000 (GPS, auto)"
                              " | *nSam:POS 1.30000,2.00000 (GPS) | *nAna:hi");
  check("without a name: ordinary messages", put(chan(1, "", "POS 1.00000,2.00000 (GPS, auto)")) + ", " + put(chan(1, "", "POS 1.00000,2.00000 (GPS, auto)")),
        "added, announced, added, announced");
  check("own Auto post", put(mine(chan(1, "", "POS 5.00000,6.00000 (GPS, auto)", 50))), "added");
  check("own next one: same row", put(mine(chan(1, "", "POS 5.10000,6.00000 (GPS, auto)", 60))), "updated 0");
  store.clear();

  // Ten radios on Auto for a day do not push anything out
  put(chan(1, "Ana", "Need water at the gym"));
  int woke = 0;
  for (int k = 0; k < 24 * 6; k++) {
    for (int r = 0; r < 10; r++) {
      std::string who = "Radio" + std::to_string(r), pos = "POS " + std::to_string(k) + ".00000,2.00000 (GPS, auto)";
      if (put(chan(1, who.c_str(), pos.c_str())).find("announced") != std::string::npos) woke++;
      now += 60;
    }
  }
  check("ten radios, a day of Auto: 11 rows", store.count(), 11);
  check("  each one announced once", woke, 10);
  check("  the real message is still there", std::string(store.get(10)->text), "Need water at the gym");
  store.clear();

  // The ring: full, and taking one out of the middle
  for (int i = 0; i < 75; i++) put(dm("Ana", std::to_string(i).c_str(), 1000 + i));
  check("full", store.count(), MESSAGE_STORE_SIZE);
  check("newest and oldest", std::string(store.get(0)->text) + " " + store.get(MESSAGE_STORE_SIZE - 1)->text, "74 25");
  store.remove(1);
  store.remove(40);
  store.remove(0);
  check("three taken out", store.count(), MESSAGE_STORE_SIZE - 3);
  bool order = true;
  for (int i = 0; i + 1 < store.count(); i++) order = order && atoi(store.get(i)->text) > atoi(store.get(i + 1)->text);
  check("the rest in order", order, true);
  check("newest and oldest now", std::string(store.get(0)->text) + " " + store.get(store.count() - 1)->text, "72 25");
  for (int i = 0; i < 5; i++) put(dm("Bo", std::to_string(100 + i).c_str(), 2000 + i));
  check("and filled up again", std::to_string(store.count()) + " " + store.get(0)->text + " " + store.get(store.count() - 1)->text, "50 104 27");
  store.remove(99);
  store.replace(-1, 0, 0, "x");
  check("places that do not exist are ignored", store.count(), 50);
  store.clear();
  check("cleared", store.count(), 0);

  char longest[MSG_TEXT_LEN + 40];
  memset(longest, 'x', sizeof(longest));
  longest[sizeof(longest) - 1] = 0;
  put(dm("Ana", longest, 1));
  check("too long is cut", (int)strlen(store.get(0)->text), MSG_TEXT_LEN - 1);
  check("size of one message", (int)sizeof(StoredMsg), 208);

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
