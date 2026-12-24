// Host-side test of how text is put on the screen (ScreenText.h) and how the phone app's extras are
// put into words (Extras.h). Not part of the firmware build. Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/text_test \
//       examples/companion_radio/meshusf/test/text_test.cpp \
//       examples/companion_radio/meshusf/ScreenText.cpp \
//       examples/companion_radio/meshusf/Extras.cpp && /tmp/text_test
//
// Screen text is one byte per character (Latin-1). The checks turn it back into UTF-8, so that
// they can be read.

#include "ScreenText.h"
#include "Extras.h"
#include <cstdio>
#include <cstring>
#include <string>
using namespace meshusf;

static int fails = 0;

static void check(const char* what, const std::string& got, const std::string& want) {
  bool ok = got == want;
  if (!ok) fails++;
  printf("%s  %-40s %s%s%s\n", ok ? "pass" : "FAIL", what, got.c_str(), ok ? "" : "  wanted ", ok ? "" : want.c_str());
}
static void check(const char* what, bool got, bool want) { check(what, std::string(got ? "yes" : "no"), std::string(want ? "yes" : "no")); }

static std::string readable(const char* screen_text) {
  char b[1200];
  toLatin1Utf8(screen_text, b, sizeof(b));
  return b;
}
static std::string text(const char* utf8, int size = 400) {
  char b[400];
  toScreenText(utf8, b, size);
  return readable(b);
}
static std::string name(const char* utf8) {
  char b[64];
  nameToScreenText(utf8, b, sizeof(b));
  return readable(b);
}
static std::string words(const char* utf8, int size = READABLE_LEN) {
  char b[READABLE_LEN];
  readableText(utf8, b, size);
  return b;
}

int main() {
  // Letters
  check("plain text", text("Meet at Gate 4, 5:30!"), "Meet at Gate 4, 5:30!");
  check("Spanish", text("José: ¿Dónde está el niño?"), "José: ¿Dónde está el niño?");
  check("French, German", text("Où êtes-vous? Straße, Köln"), "Où êtes-vous? Straße, Köln");
  check("Polish", text("Zażółć gęślą jaźń"), "Zazólc gesla jazn");
  check("Turkish", text("İstanbul ışık ğ ş"), "Istanbul isik g s");
  check("Vietnamese", text("Tôi cần giúp đỡ ở tầng một"), "Tôi can giúp do o tang mot");
  check("accent as a separate character", text("Jose\xCC\x81"), "Jose");
  check("curly quotes and dashes", text("“It’s OK” – yes… 5€"), "\"It's OK\" - yes... 5EUR");
  check("line breaks become one space", text("at the gym\nBring\r\nwater"), "at the gym Bring water");
  check("spaces that were typed stay", text("a  b"), "a  b");
  check("other alphabets", text("Привет Bo"), "??? Bo");
  check("Chinese", text("你好,Bo"), "??,Bo");
  check("damaged bytes", text("a\xFF" "b\xC3"), "a?b?");
  check("cut in the middle of a character", text("ab\xF0\x9F"), "ab?");
  check("empty", text(""), "");

  // Emoji
  check("emoji alone", text("👍"), "(thumbs up)");
  check("with a skin tone", text("👍🏽"), "(thumbs up)");
  check("inside a sentence", text("Fire🔥at gym"), "Fire (fire) at gym");
  check("before punctuation", text("OK 👍."), "OK (thumbs up).");
  check("the same one three times", text("🔥🔥🔥 help"), "(fire) help");
  check("different ones", text("🔥🚑"), "(fire) (ambulance)");
  check("heart with its variation mark", text("❤️ you"), "(heart) you");
  check("a flag", text("🇺🇸 team"), "US team");
  check("joined: firefighter, medic", text("👨‍🚒 and 👩🏽‍⚕️"), "(firefighter) and (medic)");
  check("joined: family", text("👨‍👩‍👧‍👦 safe, 👩‍👧 too"), "(family) safe, (family) too");
  check("one without a name", text("🦤!"), "(emoji)!");
  check("marks", text("❗ Help ➡️ gate"), "! Help -> gate");
  check("triage colors", text("2🔴 1🟡 5🟢"), "2 (red) 1 (yellow) 5 (green)");
  check("a row of emoji does not push out words", text("🔥🚑🚒🚓🚁🏥 now at the gym", 40), "**** (helicopter)* now at the gym");
  check("nothing but emoji, no room", text("🔥🚑🚒🚓", 12), "****");
  check("cut to size", text("abcdefghij", 6), "abcde");

  check("name with an accent", name("José"), "José");
  check("name with an emoji", name("Ana 🚑"), "Ana");
  check("emoji first", name("🚒 Station 3"), "Station 3");
  check("emoji in the middle", name("Ana 🚑 Rodriguez"), "Ana Rodriguez");
  check("nothing but an emoji", name("🚑"), "(ambulance)");
  check("only a flag", name("🇺🇸"), "US");

  // The fonts
  char b[64];
  toCp437("Jos\xE9 \xBF?", b, sizeof(b));
  check("V3 font: é is 0x82, ¿ is 0xA8", std::string(b) == "Jos\x82 \xA8?", true);
  toCp437("\xC1rbol", b, sizeof(b));
  check("V3 font: no Á, so A", std::string(b), "Arbol");
  toCp437("abcdef", b, 4);
  check("V3 font: cut to size", std::string(b), "abc");
  toLatin1Utf8("Jos\xE9", b, 5);
  check("T114 font: no half characters", std::string(b), "Jos");
  for (int c = 1; c < 256; c++) {   // every character must give something each font can draw
    char one[2] = { (char)c, 0 };
    char shown[8];
    toCp437(one, shown, sizeof(shown));
    if (strlen(shown) != 1 || (c >= 0x20 && c != 0xA0 && (uint8_t)shown[0] < 0x14)) { fails++; printf("FAIL  V3 font, character %d\n", c); }
  }

  // The app's extras
  check("reaction", words("r:3034:00"), "Reacted: thumbs up");
  check("reaction: last one", words("r:abcd:b7"), "Reacted: rocket");
  check("reaction: the heart", words("r:0000:01"), "Reacted: heart");
  check("reaction from a newer app", words("r:abcd:f0"), "Reacted to a message");
  check("not a reaction: capitals", words("r:ABCD:00"), "r:ABCD:00");
  check("not a reaction: text after it", words("r:3034:00 ok"), "r:3034:00 ok");
  check("reaction from MeshCoreOne", words("👍\n0a1b2c3d"), "Reacted: thumbs up");
  check("the same, to a person", words("@[Ana]👍\n0a1b2c3d"), "Reacted: thumbs up");
  check("the same, the other way round", words("👍@[Ana]\n0a1b2c3d"), "Reacted: thumbs up");
  check("with a skin tone", words("👍🏽\n0a1b2c3d"), "Reacted: thumbs up");
  check("not a reaction: two lines of text", words("SOS\n0a1b2c3d"), "SOS\n0a1b2c3d");
  check("not a reaction: a word", words("🔥\nHospital"), "🔥\nHospital");
  check("not a reaction: capitals on the second line", words("🚨\nBAY2GATE"), "🚨\nBAY2GATE");
  check("not a reaction: a capital first", words("🚨\nBay2gate"), "🚨\nBay2gate");
  check("isReaction", isReaction("r:3034:00") && isReaction("👍\n0a1b2c3d"), true);
  check("isReaction: ordinary text", isReaction("OK") || isReaction("") || isReaction("r:") || isReaction("\n12345678"), false);

  check("GIF", words("g:3o7TKSjRrfIPjeiVyM"), "Sent a GIF");
  check("GIF link", words("https://media.giphy.com/media/3o7TK/giphy.gif"), "Sent a GIF");
  check("GIF page", words("giphy.com/gifs/cat-3o7TK"), "Sent a GIF");
  check("not a GIF: gate", words("g: gate 4"), "g: gate 4");
  check("not a GIF: text with a link", words("see https://giphy.com/gifs/cat-3o7TK"), "see https://giphy.com/gifs/cat-3o7TK");

  check("pin", words("m:28.064100,-82.413300|Command post|poi"), "Pin: Command post 28.06410,-82.41330");
  check("pin without a label", words("m:28.0641,-82.4133||"), "Pin: 28.0641,-82.4133");
  check("not a pin", words("m:tomorrow, ok | yes | no"), "m:tomorrow, ok | yes | no");

  std::string key(64, 'a');
  check("contact", words(("<" + key + ":1:Ana Rodriguez>").c_str()), "Contact: Ana Rodriguez");
  check("contact inside text", words(("Add <" + key + ":1:Bo> please").c_str()), "Add Contact: Bo please");
  check("not a contact", words("<see note:1:Bo>"), "<see note:1:Bo>");
  check("a contact cut short", words(("<" + key.substr(0, 40)).c_str()), "<" + key.substr(0, 40));

  check("shared location", words("My location: 28.064100,-82.413300\nhttps://meshcore.local/map?lat=28.064100&lon=-82.413300"),
        "My location: 28.064100,-82.413300\n");
  check("only the link", words("https://meshcore.local/map?lat=28.064100&lon=-82.413300"), "Location 28.06410,-82.41330");
  check("Google Maps link", words("Meet here https://maps.google.com/?q=28.064100,-82.413300."), "Meet here Location 28.06410,-82.41330.");
  check("the same, encoded", words("https://www.google.com/maps?q=28.0641%2C-82.4133"), "Location 28.0641,-82.4133");
  check("another link stays", words("https://usf.edu/cert?lat=1"), "https://usf.edu/cert?lat=1");

  check("reply", words("@[Ana] on my way"), "@Ana on my way");
  check("reply to a name with brackets", words("@[[CERT] Bo] on my way"), "@[CERT] Bo on my way");
  check("the same, brackets at the end", words("@[Bo [A]] see [1]"), "@Bo [A] see [1]");
  check("reply to a name with one bracket", words("@[Bo :]] on my way"), "@Bo :] on my way");
  check("the other bracket", words("@[Bo :[] on my way"), "@Bo :[ on my way");
  check("reply with brackets in the text", words("@[Ana] see [1] and [2]"), "@Ana see [1] and [2]");
  check("reply to nobody", words("@[Ana on my way"), "@[Ana on my way");
  check("ordinary text", words("Help needed"), "Help needed");
  check("a radio's location", words("POS 28.06410,-82.41330 (GPS, auto)"), "POS 28.06410,-82.41330 (GPS, auto)");

  // Compressed text: these were made with the app's own code (Smaz.encodeIfSmaller)
  check("compressed", words("s:/kiyPOzrah6HAQA7Uy0kWnJj1rg3hhMsCN0jBO0A/msv"),
        "Help needed at the gym, bring water and the first aid kit");
  check("compressed", words("s:/le8cYcB7CrjYYLkonYTWibwgVR5/lRBYNAGPFfs6x4QFjxu"),
        "We are at the north entrance of the building. Two people need help.");
  check("compressed, two lines", words("s:SAD5i4IUS3QFOgcNoDgXt7m4Tg21EBa4Mf5QVy61Mx6zbK4="),
        "The generator is off and there is no water in the shelter\nPlease send someone");
  {
    std::string s = "s:";                          // 117 times "the": more than the screen's buffer holds
    for (int i = 0; i < 39; i++) s += "AQEB";
    std::string got = words(s.c_str());
    check("very long compressed text ends in ...", got.size() == READABLE_LEN - 1 && got.compare(0, 6, "thethe") == 0
          && got.compare(got.size() - 3, 3, "...") == 0, true);
  }
  check("damaged compressed text stays as it is", words("s:!!!!"), "s:!!!!");
  check("not compressed: a list", words("s: 4 people"), "s: 4 people");
  check("cut to size", words("Help needed at the gym", 8), "Help...");
  check("cut to size, never half a character", words("Jos\xC3\xA9 Mu\xC3\xB1oz", 8), "Jos...");

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
