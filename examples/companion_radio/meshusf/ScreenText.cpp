#include "ScreenText.h"
#include <string.h>

namespace meshusf {

// ---------------------------------------------------------------- emoji

struct Emoji {
  uint16_t key;       // see emojiKey()
  const char* name;   // in brackets on screen, unless it starts with '=': then exactly what follows
};

// Emoji and symbols live in two ranges. Fold them into 16 bits: U+2764 is 0x2764, U+1F44D is 0xF44D.
static uint16_t emojiKey(uint32_t cp) {
  if (cp >= 0x2000 && cp < 0x3300) return (uint16_t)cp;
  if (cp >= 0x1F000 && cp <= 0x1FFFF) return (uint16_t)(cp - 0x10000);
  return 0;
}

// The ones that matter in an emergency, the ones people use most, and everything the phone app
// offers as a reaction. Anything else shows as "(emoji)".
static const Emoji EMOJI[] = {
  // Emergency
  {0xF6A8, "siren"}, {0xF198, "SOS"}, {0x26A0, "warning"}, {0xF525, "fire"}, {0xF691, "ambulance"},
  {0xF692, "fire truck"}, {0xF693, "police car"}, {0xF694, "police car"}, {0xF681, "helicopter"},
  {0xF3E5, "hospital"}, {0xF9EF, "extinguisher"}, {0xFA79, "bandage"}, {0xF489, "syringe"},
  {0xF48A, "pill"}, {0xFA78, "blood"}, {0xFA7A, "stethoscope"}, {0x2695, "medical"}, {0xF480, "skull"},
  {0xF6D1, "stop"}, {0x26D4, "no entry"}, {0xF6AB, "no"}, {0x2622, "radioactive"}, {0x2623, "biohazard"},
  {0xF46E, "police"}, {0xF477, "worker"}, {0x267F, "wheelchair"}, {0xF9BD, "wheelchair"},
  // Yes, no, and the triage colors
  {0x2705, "check"}, {0x2714, "check"}, {0x2611, "check"}, {0x274C, "X"}, {0x274E, "X"}, {0x2716, "X"},
  {0xF197, "OK"}, {0xF534, "red"}, {0xF7E0, "orange"}, {0xF7E1, "yellow"}, {0xF7E2, "green"},
  {0xF535, "blue"}, {0xF7E3, "purple"}, {0x26AB, "black"}, {0x26AA, "white"}, {0xF7E5, "red"},
  {0xF7E7, "orange"}, {0xF7E8, "yellow"}, {0xF7E9, "green"}, {0xF7E6, "blue"}, {0x2B1B, "black"},
  {0x2B1C, "white"},
  // Hands
  {0xF44D, "thumbs up"}, {0xF44E, "thumbs down"}, {0xF44C, "OK"}, {0xF44A, "fist"}, {0x270A, "fist"},
  {0xF91B, "fist"}, {0xF91C, "fist"}, {0xF91E, "fingers crossed"}, {0x270C, "peace"},
  {0xF91F, "love you"}, {0xF918, "horns up"}, {0xF90C, "pinched fingers"}, {0xF90F, "a little"},
  {0xF448, "left"}, {0xF449, "right"}, {0xF446, "up"}, {0xF447, "down"}, {0x261D, "up"},
  {0xF44B, "waving"}, {0xF91A, "raised hand"}, {0xF590, "raised hand"}, {0x270B, "raised hand"},
  {0xF64B, "raised hand"}, {0xF596, "vulcan salute"}, {0xF44F, "clapping"}, {0xF64C, "hooray"},
  {0xF450, "open hands"}, {0xF932, "open hands"}, {0xF91D, "handshake"}, {0xF64F, "praying"},
  {0x270D, "writing"}, {0xF485, "nail polish"}, {0xF933, "selfie"}, {0xF4AA, "strong"},
  {0xF645, "no"}, {0xF646, "OK"}, {0xF937, "shrug"}, {0xF926, "facepalm"}, {0xFAE1, "salute"},
  // Faces
  {0xF600, "smile"}, {0xF601, "grin"}, {0xF602, "laughing"}, {0xF603, "smile"}, {0xF604, "smile"},
  {0xF605, "nervous smile"}, {0xF606, "laughing"}, {0xF607, "angel"}, {0xF609, "wink"}, {0xF60A, "smile"},
  {0xF60B, "yum"}, {0xF60C, "relieved"}, {0xF60D, "love it"}, {0xF60E, "cool"}, {0xF60F, "smirk"},
  {0xF610, "neutral"}, {0xF611, "neutral"}, {0xF612, "annoyed"}, {0xF613, "sweating"}, {0xF614, "sad"},
  {0xF615, "confused"}, {0xF616, "upset"}, {0xF617, "kiss"}, {0xF618, "kiss"}, {0xF619, "kiss"},
  {0xF61A, "kiss"}, {0xF61B, "tongue out"}, {0xF61C, "tongue out"}, {0xF61D, "tongue out"},
  {0xF61E, "sad"}, {0xF61F, "worried"}, {0xF620, "angry"}, {0xF621, "angry"}, {0xF622, "crying"},
  {0xF623, "struggling"}, {0xF624, "frustrated"}, {0xF625, "sad"}, {0xF626, "worried"},
  {0xF627, "worried"}, {0xF628, "scared"}, {0xF629, "tired"}, {0xF62A, "sleepy"}, {0xF62B, "tired"},
  {0xF62C, "awkward"}, {0xF62D, "crying"}, {0xF62E, "surprised"}, {0xF62F, "surprised"},
  {0xF630, "worried"}, {0xF631, "scared"}, {0xF632, "shocked"}, {0xF633, "embarrassed"},
  {0xF634, "asleep"}, {0xF635, "dizzy"}, {0xF636, "speechless"}, {0xF637, "face mask"},
  {0xF641, "sad"}, {0x2639, "sad"}, {0xF642, "smile"}, {0x263A, "smile"}, {0xF643, "silly"},
  {0xF644, "eye roll"}, {0xF910, "lips sealed"}, {0xF912, "sick"}, {0xF913, "nerd"}, {0xF914, "thinking"},
  {0xF915, "hurt"}, {0xF916, "robot"}, {0xF917, "hug"}, {0xF922, "sick"}, {0xF923, "laughing"},
  {0xF925, "lying"}, {0xF928, "doubtful"}, {0xF929, "amazed"}, {0xF92A, "silly"}, {0xF92B, "shh"},
  {0xF92C, "swearing"}, {0xF92D, "oops"}, {0xF92E, "vomiting"}, {0xF92F, "mind blown"},
  {0xF970, "love it"}, {0xF973, "party"}, {0xF974, "dizzy"}, {0xF975, "too hot"}, {0xF976, "freezing"},
  {0xF978, "disguise"}, {0xF97A, "pleading"}, {0xF9D0, "hmm"}, {0xF440, "eyes"}, {0xF441, "eye"},
  // Hearts and marks
  {0x2764, "heart"}, {0x2763, "heart"}, {0x2665, "heart"}, {0xF9E1, "heart"}, {0xF49B, "heart"},
  {0xF49A, "heart"}, {0xF499, "heart"}, {0xF49C, "heart"}, {0xF5A4, "heart"}, {0xF90D, "heart"},
  {0xF90E, "heart"}, {0xF493, "heart"}, {0xF494, "broken heart"}, {0xF495, "hearts"}, {0xF496, "heart"},
  {0xF497, "heart"}, {0xF498, "heart"}, {0xF49D, "heart"}, {0xF49E, "hearts"}, {0xF49F, "heart"},
  {0xF48C, "love letter"}, {0xF4A2, "angry"}, {0xF4A5, "boom"}, {0xF4AB, "dizzy"}, {0xF4A6, "splash"},
  {0xF4A8, "wind"}, {0xF573, "hole"}, {0xF4AC, "speech"}, {0xF5E8, "speech"}, {0xF5EF, "angry"},
  {0xF4AD, "thought"}, {0xF4AF, "100"}, {0x2757, "=!"}, {0x2755, "=!"}, {0x203C, "=!!"}, {0x2753, "=?"},
  {0x2754, "=?"}, {0x2049, "=!?"}, {0x2795, "=+"}, {0x2796, "=-"}, {0x2B50, "star"}, {0xF31F, "star"},
  {0x2728, "sparkles"},
  // Weather
  {0xF300, "hurricane"}, {0xF32A, "tornado"}, {0xF30A, "wave"}, {0xF327, "rain"}, {0x2614, "rain"},
  {0x26C8, "storm"}, {0xF329, "lightning"}, {0x26A1, "lightning"}, {0xF328, "snow"}, {0x2744, "snow"},
  {0x2600, "sun"}, {0x26C5, "clouds"}, {0x2601, "cloud"}, {0xF32C, "wind"}, {0xF321, "temperature"},
  // People, places, things
  {0xF464, "person"}, {0xF465, "people"}, {0xF468, "man"}, {0xF469, "woman"}, {0xF9D1, "person"},
  {0xF466, "boy"}, {0xF467, "girl"}, {0xF476, "baby"}, {0xF474, "old man"}, {0xF475, "old woman"},
  {0xF46A, "family"}, {0xF6B6, "walking"}, {0xF3C3, "running"}, {0xF415, "dog"}, {0xF436, "dog"},
  {0xF408, "cat"}, {0xF431, "cat"}, {0xF40A, "alligator"}, {0xF40D, "snake"}, {0xF402, "bull"},
  {0xF3E0, "house"}, {0xF3E1, "house"}, {0xF3EB, "school"}, {0xF3E2, "building"}, {0x26FA, "tent"},
  {0xF4CD, "location"}, {0xF4CC, "pin"}, {0xF5FA, "map"}, {0xF9ED, "compass"}, {0xF697, "car"},
  {0xF699, "car"}, {0xF68C, "bus"}, {0xF69A, "truck"}, {0xF69B, "truck"}, {0xF6B2, "bike"},
  {0x2708, "plane"}, {0xF680, "rocket"}, {0xF4A7, "water"}, {0xF6B0, "water"}, {0xF6BB, "toilets"},
  {0xF6BD, "toilet"}, {0xF6BF, "shower"}, {0xF37D, "food"}, {0xF374, "food"}, {0xF355, "pizza"},
  {0xF354, "burger"}, {0x2615, "coffee"}, {0xF964, "drink"}, {0xF9CA, "ice"}, {0xF50B, "battery"},
  {0xFAAB, "low battery"}, {0xF50C, "plug"}, {0xF526, "flashlight"}, {0xF4A1, "light"},
  {0xF56F, "candle"}, {0xF3EE, "lantern"}, {0xFA94, "lamp"}, {0xF4F1, "phone"}, {0xF4DE, "phone"},
  {0x260E, "phone"}, {0xF4FB, "radio"}, {0xF4E1, "antenna"}, {0xF4FA, "TV"}, {0xF4BB, "computer"},
  {0xF4F7, "camera"}, {0xF4F8, "camera"}, {0x231A, "watch"}, {0x23F0, "alarm clock"}, {0x231B, "waiting"},
  {0x23F3, "waiting"}, {0xF527, "wrench"}, {0xF528, "hammer"}, {0xF9F0, "toolbox"}, {0xF511, "key"},
  {0xF512, "locked"}, {0xF513, "unlocked"}, {0xF6AA, "door"}, {0xFA9C, "ladder"}, {0xF4E6, "box"},
  {0xF4E2, "announcement"}, {0xF4E3, "megaphone"}, {0xF514, "bell"}, {0xF4DD, "note"},
  {0xF4CB, "clipboard"}, {0xF6A9, "flag"}, {0xF3F3, "white flag"}, {0xF3F4, "black flag"},
  // The rest of the phone app's reactions
  {0xF389, "party"}, {0xF38A, "party"}, {0xF388, "balloon"}, {0xF381, "gift"}, {0xF380, "ribbon"},
  {0xFA85, "pinata"}, {0xFA86, "nesting dolls"}, {0xF3C6, "trophy"}, {0xF947, "gold medal"},
  {0xF948, "silver medal"}, {0xF949, "bronze medal"}, {0x26BD, "soccer"}, {0x26BE, "baseball"},
  {0xF94E, "softball"}, {0xF3C0, "basketball"}, {0xF3D0, "volleyball"}, {0xF3C8, "football"},
  {0xF3C9, "rugby"}, {0xF3BE, "tennis"}, {0xF94F, "frisbee"}, {0xF3B3, "bowling"}, {0xF3CF, "cricket"},
  {0xF3D1, "hockey"}, {0xF3D2, "ice hockey"}, {0xF94D, "lacrosse"}, {0xF3D3, "ping pong"},
  {0xF3F8, "badminton"}, {0xF94A, "boxing"}, {0xF94B, "martial arts"}, {0xF945, "goal"}, {0x26F3, "golf"},
  {0xF3B5, "music"}, {0xF3B6, "music"},
  // Punctuation and arrows that are not in the fonts, in plain characters
  {0x2010, "=-"}, {0x2011, "=-"}, {0x2012, "=-"}, {0x2013, "=-"}, {0x2014, "=-"}, {0x2015, "=-"},
  {0x2018, "='"}, {0x2019, "='"}, {0x201A, "='"}, {0x201B, "='"}, {0x2032, "='"}, {0x201C, "=\""},
  {0x201D, "=\""}, {0x201E, "=\""}, {0x201F, "=\""}, {0x2033, "=\""}, {0x2022, "=-"}, {0x2023, "=-"},
  {0x2026, "=..."}, {0x2039, "=<"}, {0x203A, "=>"}, {0x2044, "=/"}, {0x20AC, "=EUR"}, {0x2116, "=No."},
  {0x2122, "=TM"}, {0x2212, "=-"}, {0x2215, "=/"}, {0x2248, "=~"}, {0x2260, "=!="}, {0x2264, "=<="},
  {0x2265, "=>="}, {0x2190, "=<-"}, {0x2192, "=->"}, {0x2191, "=^"}, {0x2193, "=v"}, {0x2194, "=<->"},
  {0x21D2, "==>"}, {0x27A1, "=->"}, {0x2794, "=->"}, {0x2B05, "=<-"}, {0x2B06, "=^"}, {0x2B07, "=v"},
};

static const Emoji* findEmoji(uint32_t cp) {
  uint16_t key = emojiKey(cp);
  if (key == 0) return NULL;
  for (const Emoji& e : EMOJI) {
    if (e.key == key) return &e;
  }
  return NULL;
}

const char* emojiName(uint32_t cp) {
  const Emoji* e = findEmoji(cp);
  return e != NULL && e->name[0] != '=' ? e->name : NULL;
}

static bool isSkinTone(uint32_t cp) { return cp >= 0x1F3FB && cp <= 0x1F3FF; }
static bool isFlagLetter(uint32_t cp) { return cp >= 0x1F1E6 && cp <= 0x1F1FF; }

// A picture rather than a letter or punctuation: shown as "(emoji)" if it has no name.
static bool isPicture(uint32_t cp) {
  return (cp >= 0x1F000 && cp <= 0x1FFFF) || (cp >= 0x2300 && cp <= 0x23FF) || (cp >= 0x2600 && cp <= 0x27BF)
      || (cp >= 0x2B00 && cp <= 0x2BFF);
}

// Takes up no room: joiners, direction marks, accents that follow their letter, emoji variants.
static bool isInvisible(uint32_t cp) {
  return cp == 0xAD || (cp >= 0x300 && cp <= 0x36F) || (cp >= 0x200B && cp <= 0x200F)
      || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x206F) || (cp >= 0x20D0 && cp <= 0x20FF)
      || (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0xFEFF || (cp >= 0xE0000 && cp <= 0xE01EF);
}

static bool isSpace(uint32_t cp) {
  return cp <= 0x20 || cp == 0x7F || (cp >= 0x80 && cp <= 0xA0) || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028
      || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
}

// ---------------------------------------------------------------- letters

// The plain letter for each accented one beyond Latin-1 ('.' = none): Polish, Turkish, Czech,
// Vietnamese and so on.
static const char LATIN_0100[] =   // U+0100 to U+024F
  "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
  "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs"
  "bBBb..OCcDD....EEFfG...IKkl..NnOOo..Pp.....tTtTUu.VYyZz........."
  "....DDdLLlNNnAaIiOoUuUuUuUuUueAaAaAaGgGgKkOoOo..jDDdGg..NnAaAaOo"
  "AaAaEeEeIiIiOoOoRrRrUuUuSsTt..Hh.d..ZzAaEeOoOoOoOoYylntj..ACcLTs"
  "z..BU.EeJj..RrYy";
static const char LATIN_1E00[] =   // U+1E00 to U+1EFF
  "AaBbBbBbCcDdDdDdDdDdEeEeEeEeEeFfGgHhHhHhHhHhIiIiKkKkKkLlLlLlLlMm"
  "MmMmNnNnNnNnOoOoOoOoPpPpRrRrRrRrSsSsSsSsSsTtTtTtTtUuUuUuUuUuVvVv"
  "WwWwWwWwWwXxXxYyZzZzZzhtwyasssSdAaAaAaAaAaAaAaAaAaAaAaAaEeEeEeEe"
  "EeEeEeEeIiIiOoOoOoOoOoOoOoOoOoOoOoOoUuUuUuUuUuUuUuYyYyYyYy......";

static char plainLetter(uint32_t cp) {
  char c = '.';
  if (cp >= 0x100 && cp < 0x100 + sizeof(LATIN_0100) - 1) c = LATIN_0100[cp - 0x100];
  else if (cp >= 0x1E00 && cp < 0x1E00 + sizeof(LATIN_1E00) - 1) c = LATIN_1E00[cp - 0x1E00];
  else if (cp >= 0xFF01 && cp <= 0xFF5E) c = (char)(cp - 0xFF01 + 0x21);   // full-width ASCII
  return c == '.' && cp != 0xFF0E ? 0 : c;
}

uint32_t nextCodePoint(const char*& p) {
  const uint8_t* s = (const uint8_t*)p;
  uint8_t c = *s;
  int extra = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
  if (extra <= 0) {
    p++;
    return extra == 0 ? c : 0xFFFD;
  }
  uint32_t cp = c & (0x3F >> extra);
  int i = 1;
  for (; i <= extra && (s[i] & 0xC0) == 0x80; i++) cp = (cp << 6) | (s[i] & 0x3F);
  p += i;   // a damaged character costs only the bytes that belong to it
  static const uint32_t smallest[] = { 0, 0x80, 0x800, 0x10000 };
  return i <= extra || cp < smallest[extra] ? 0xFFFD : cp;
}

// ---------------------------------------------------------------- UTF-8 to screen text

namespace {

class Writer {
  char* _out;
  int _size;
  int _n = 0;
  int _unknown = 0;                // how many "?" in a row for characters that cannot be shown
  const char* _last_word = NULL;   // the emoji word just written, so "(fire)(fire)" is said once
  bool _space_next = false;        // a word was just written: keep the next letter off it

public:
  Writer(char* out, int size) : _out(out), _size(size) { }

  int length() const { return _n; }

  void put(char c) {
    if (_n < _size - 1) _out[_n++] = c;
  }

  void character(char c) {
    if (_space_next && ((uint8_t)c >= 0xA0 || (c >= '0' && c <= '9') || ((c | 0x20) >= 'a' && (c | 0x20) <= 'z'))) put(' ');
    _space_next = false;
    _unknown = 0;
    _last_word = NULL;
    put(c);
  }

  void text(const char* s) {
    while (*s) character(*s++);
  }

  void unknown() {   // three marks are enough for a whole sentence in another alphabet
    int seen = _unknown;
    if (seen < 3) character('?');
    _unknown = seen + 1;
  }

  // An emoji as a word in brackets, or "*" if that would push out the `left` bytes still to come.
  void word(const char* w, int left) {
    if (w == _last_word) return;
    if (_n + (int)strlen(w) + 4 + left > _size - 1) {
      character('*');
      return;
    }
    if (_n > 0 && _out[_n - 1] != ' ' && _out[_n - 1] != '(') put(' ');
    put('(');
    for (const char* s = w; *s; s++) put(*s);
    put(')');
    _last_word = w;
    _unknown = 0;
    _space_next = true;
  }

  void end() { _out[_n] = 0; }
};

}  // namespace

// Skips what belongs to the emoji just read: its skin tone, and any emoji joined to it. Returns
// the last joined one, or 0.
static uint32_t skipJoined(const char*& p) {
  uint32_t joined = 0;
  for (;;) {
    const char* q = p;
    uint32_t cp = nextCodePoint(q);
    if (*p == 0) return joined;
    if (isSkinTone(cp) || (isInvisible(cp) && cp != 0x200D)) {
      p = q;
    } else if (cp == 0x200D && *q) {   // zero-width joiner: the next one is part of this one
      joined = nextCodePoint(q);
      p = q;
    } else {
      return joined;
    }
  }
}

void skipEmojiRest(const char*& p) { skipJoined(p); }

static void convert(const char* utf8, char* out, int size, bool with_emoji) {
  if (size <= 0) return;
  Writer w(out, size);
  const char* p = utf8;
  while (*p) {
    uint32_t cp = nextCodePoint(p);
    if (isInvisible(cp)) continue;
    if (isSpace(cp)) {
      // Line breaks become spaces, or the words around them would join up. One is enough, and the
      // same goes for the two spaces around an emoji that is left out of a name.
      if (w.length() > 0 && ((cp == ' ' && with_emoji) || out[w.length() - 1] != ' ')) w.character(' ');
      continue;
    }
    if (cp < 0x100) {
      w.character((char)cp);
      continue;
    }
    if (isFlagLetter(cp)) {   // flags are two letters each: "US"
      if (with_emoji) w.character((char)('A' + cp - 0x1F1E6));
      continue;
    }
    char plain = plainLetter(cp);
    if (plain) {
      w.character(plain);
      continue;
    }
    const Emoji* e = findEmoji(cp);
    if (e != NULL && e->name[0] == '=') {
      w.text(e->name + 1);
      continue;
    }
    if (e != NULL || isPicture(cp)) {
      if (isSkinTone(cp)) continue;
      uint32_t joined = skipJoined(p);
      const char* name = e != NULL ? e->name : "emoji";
      if (joined == 0x1F692) name = "firefighter";   // a person joined to a fire engine
      if (joined == 0x2695) name = "medic";          // ... or to a medical sign
      if (joined == 0x1F466 || joined == 0x1F467 || joined == 0x1F9D2) name = "family";   // ... or to a child
      if (with_emoji) w.word(name, (int)strlen(p));
      continue;
    }
    w.unknown();
  }
  w.end();
}

void toScreenText(const char* utf8, char* out, int size) { convert(utf8, out, size, true); }

void nameToScreenText(const char* utf8, char* out, int size) {
  if (size <= 0) return;
  convert(utf8, out, size, false);
  int n = (int)strlen(out);
  while (n > 0 && out[n - 1] == ' ') out[--n] = 0;   // the space that was in front of an emoji
  if (n == 0) convert(utf8, out, size, true);
}

// ---------------------------------------------------------------- screen text to the fonts

// Latin-1 0xA0-0xFF in the V3's font (code page 437). It has most small accented letters but few
// capitals, so those lose their accent.
static const uint8_t CP437[96] = {
  0x20, 0xAD, 0x9B, 0x9C, 0x24, 0x9D, 0x7C, 0x15, 0x22, 0x63, 0xA6, 0xAE, 0xAA, 0x2D, 0x52, 0x2D,   // A0
  0xF8, 0xF1, 0xFD, 0x33, 0x27, 0xE6, 0x14, 0xFA, 0x2C, 0x31, 0xA7, 0xAF, 0xAC, 0xAB, 0x33, 0xA8,   // B0
  0x41, 0x41, 0x41, 0x41, 0x8E, 0x8F, 0x92, 0x80, 0x45, 0x90, 0x45, 0x45, 0x49, 0x49, 0x49, 0x49,   // C0
  0x44, 0xA5, 0x4F, 0x4F, 0x4F, 0x4F, 0x99, 0x78, 0x4F, 0x55, 0x55, 0x55, 0x9A, 0x59, 0x50, 0xE1,   // D0
  0x85, 0xA0, 0x83, 0x61, 0x84, 0x86, 0x91, 0x87, 0x8A, 0x82, 0x88, 0x89, 0x8D, 0xA1, 0x8C, 0x8B,   // E0
  0x64, 0xA4, 0x95, 0xA2, 0x93, 0x6F, 0x94, 0xF6, 0x6F, 0x97, 0xA3, 0x96, 0x81, 0x79, 0x70, 0x98,   // F0
};

void toCp437(const char* s, char* out, int size) {
  int n = 0;
  for (; *s && n < size - 1; s++) {
    uint8_t c = (uint8_t)*s;
    out[n++] = c < 0xA0 ? (char)c : (char)CP437[c - 0xA0];
  }
  if (size > 0) out[n] = 0;
}

void toLatin1Utf8(const char* s, char* out, int size) {
  int n = 0;
  for (; *s; s++) {
    uint8_t c = (uint8_t)*s;
    if (n + (c < 0x80 ? 1 : 2) > size - 1) break;
    if (c < 0x80) {
      out[n++] = (char)c;
    } else {
      out[n++] = (char)(0xC0 | (c >> 6));
      out[n++] = (char)(0x80 | (c & 0x3F));
    }
  }
  if (size > 0) out[n] = 0;
}

}  // namespace meshusf
