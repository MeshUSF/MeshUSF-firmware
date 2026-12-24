#include "Extras.h"
#include "ScreenText.h"
#include <stdint.h>
#include <string.h>

namespace meshusf {

namespace {

// Text into a buffer of fixed size. What does not fit is dropped, and "..." says so.
class Out {
  char* _buf;
  int _size;
  int _n = 0;
  bool _full = false;

public:
  Out(char* buf, int size) : _buf(buf), _size(size) { }

  void bytes(const char* s, int len) {
    for (int i = 0; i < len; i++) {
      if (_n >= _size - 1) {
        _full = true;
        return;
      }
      _buf[_n++] = s[i];
    }
  }
  void text(const char* s) { bytes(s, (int)strlen(s)); }

  void end() {
    if (_size <= 0) return;
    if (_full && _size > 4) {   // only compressed text ever gets this long
      _n = _size - 4;
      while (_n > 0 && ((uint8_t)_buf[_n] & 0xC0) == 0x80) _n--;   // never cut a character in half
      memcpy(&_buf[_n], "...", 3);
      _n += 3;
    }
    _buf[_n] = 0;
  }
};

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isLowerHex(char c) { return isDigit(c) || (c >= 'a' && c <= 'f'); }
bool isHex(char c) { return isLowerHex(c) || (c >= 'A' && c <= 'F'); }
bool isBreak(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }

bool startsWith(const char* s, const char* prefix) { return strncmp(s, prefix, strlen(prefix)) == 0; }

const char* skipBreaks(const char* s) {
  while (isBreak(*s)) s++;
  return s;
}

int trimmedLength(const char* s) {
  int n = (int)strlen(s);
  while (n > 0 && isBreak(s[n - 1])) n--;
  return n;
}

// ---------------------------------------------------------------- reactions

// The app sends a reaction as "r:<message>:<number>", where the number counts through its emoji
// picker (lib/widgets/emoji_picker.dart, in this order). U+1F44D is written 0xF44D here.
const uint16_t REACTIONS[] = {
  0xF44D, 0x2764, 0xF602, 0xF389, 0xF44F, 0xF525, 0xF600, 0xF603, 0xF604, 0xF601, 0xF605, 0xF602, 0xF923,
  0xF60A, 0xF607, 0xF642, 0xF643, 0xF609, 0xF60C, 0xF60D, 0xF970, 0xF618, 0xF617, 0xF619, 0xF61A, 0xF60B,
  0xF61B, 0xF61D, 0xF61C, 0xF92A, 0xF928, 0xF9D0, 0xF913, 0xF60E, 0xF978, 0xF929, 0xF973, 0xF60F, 0xF612,
  0xF61E, 0xF614, 0xF61F, 0xF615, 0xF641, 0xF623, 0xF616, 0xF62B, 0xF629, 0xF97A, 0xF622, 0xF62D, 0xF624,
  0xF620, 0xF621, 0xF92C, 0xF92F, 0xF633, 0xF975, 0xF976, 0xF631, 0xF628, 0xF630, 0xF625, 0xF613, 0xF917,
  0xF914, 0xF92D, 0xF92B, 0xF925, 0xF636, 0xF44D, 0xF44E, 0xF44A, 0x270A, 0xF91B, 0xF91C, 0xF91E, 0x270C,
  0xF91F, 0xF918, 0xF44C, 0xF90C, 0xF90F, 0xF448, 0xF449, 0xF446, 0xF447, 0x261D, 0xF44B, 0xF91A, 0xF590,
  0x270B, 0xF596, 0xF44F, 0xF64C, 0xF450, 0xF932, 0xF91D, 0xF64F, 0x270D, 0xF485, 0xF933, 0xF4AA, 0x2764,
  0xF9E1, 0xF49B, 0xF49A, 0xF499, 0xF49C, 0xF5A4, 0xF90D, 0xF90E, 0xF494, 0x2764, 0x2764, 0xF495, 0xF49E,
  0xF493, 0xF497, 0xF496, 0xF498, 0xF49D, 0xF49F, 0xF48C, 0xF4A2, 0xF4A5, 0xF4AB, 0xF4A6, 0xF4A8, 0xF573,
  0xF4AC, 0xF441, 0xF5E8, 0xF5EF, 0xF4AD, 0xF389, 0xF38A, 0xF388, 0xF381, 0xF380, 0xFA85, 0xFA86, 0xF3C6,
  0xF947, 0xF948, 0xF949, 0x26BD, 0x26BE, 0xF94E, 0xF3C0, 0xF3D0, 0xF3C8, 0xF3C9, 0xF3BE, 0xF94F, 0xF3B3,
  0xF3CF, 0xF3D1, 0xF3D2, 0xF94D, 0xF3D3, 0xF3F8, 0xF94A, 0xF94B, 0xF945, 0x26F3, 0xF525, 0x2B50, 0xF31F,
  0x2728, 0x26A1, 0xF4A1, 0xF526, 0xF3EE, 0xFA94, 0xF4F1, 0xF4BB, 0x231A, 0xF4F7, 0xF4FA, 0xF4FB, 0xF3B5,
  0xF3B6, 0xF680,
};
constexpr int REACTION_COUNT = sizeof(REACTIONS) / sizeof(REACTIONS[0]);

// Reads one emoji at p, with everything that belongs to it. NULL if it is something else.
const char* readEmoji(const char* p, uint32_t& cp) {
  if (*p == 0) return NULL;
  cp = nextCodePoint(p);
  if (cp == 0xFFFD) return NULL;
  const char* first = p;
  if (cp >= 0x1F1E6 && cp <= 0x1F1FF) {   // a flag is two of these
    const char* q = p;
    uint32_t second = nextCodePoint(q);
    if (second >= 0x1F1E6 && second <= 0x1F1FF) p = q;
  }
  skipEmojiRest(p);
  return cp >= 0x2000 || p != first ? p : NULL;
}

// Past "@[name]", or s itself if it does not start with that.
const char* skipMention(const char* s) {
  if (!startsWith(s, "@[")) return s;
  const char* close = strrchr(s, ']');
  return close != NULL ? close + 1 : s;
}

// The "]" that ends the "@[name]" which s starts with. The name can have brackets of its own.
const char* mentionEnd(const char* s) {
  int open = 0;
  for (const char* p = s + 2; *p; p++) {
    if (*p == '[') open++;
    else if (*p == ']' && open-- == 0) return p;
  }
  return strchr(s, ']');
}

// Another MeshCore app (MeshCoreOne) sends the emoji itself, then "\n" and an 8-character code for
// the message. A real message can look like that too (an emoji, then "Hospital" or "BAY2GATE" on the
// next line), so be strict: the code is in small letters, never has i, l, o or u in it, and nearly
// always a digit.
bool isMessageCode(const char* s) {
  int n = 0;
  bool digit = false;
  for (; s[n]; n++) {
    char c = s[n];
    if (n >= 8 || !(isDigit(c) || (c >= 'a' && c <= 'z')) || strchr("ilou", c)) return false;
    if (isDigit(c)) digit = true;
  }
  return n == 8 && digit;
}

// If the text is a reaction, `emoji` is its code point (0 if the number means nothing here).
bool parseReaction(const char* text, uint32_t& emoji) {
  if (startsWith(text, "r:") && strlen(text) == 9 && text[6] == ':') {
    for (int i = 2; i < 9; i++) {
      if (i != 6 && !isLowerHex(text[i])) return false;
    }
    int n = 0;
    for (int i = 7; i < 9; i++) n = n * 16 + (isDigit(text[i]) ? text[i] - '0' : text[i] - 'a' + 10);
    emoji = n >= REACTION_COUNT ? 0 : REACTIONS[n] >= 0xF000 ? 0x10000UL + REACTIONS[n] : REACTIONS[n];
    return true;
  }

  const char* line = strrchr(text, '\n');
  if (line == NULL || !isMessageCode(line + 1)) return false;
  const char* end = readEmoji(skipMention(text), emoji);   // "@[Ana]<emoji>" or "<emoji>@[Ana]"
  return end != NULL && skipMention(end) == line;
}

// ---------------------------------------------------------------- GIFs, pins, contacts, places

bool isGif(const char* s) {
  int len = trimmedLength(s);
  if (startsWith(s, "g:")) {
    for (int i = 2; i < len; i++) {
      if (!isDigit(s[i]) && !isLetter(s[i]) && s[i] != '_' && s[i] != '-') return false;
    }
    return len > 2;
  }
  if (memchr(s, ' ', len) || memchr(s, '\n', len)) return false;   // more than a link
  if (startsWith(s, "https://")) s += 8;
  else if (startsWith(s, "http://")) s += 7;
  return startsWith(s, "media.giphy.com/media/") || startsWith(s, "giphy.com/gifs/");
}

int coordinateLength(const char* s) {
  int n = 0;
  while (isDigit(s[n]) || s[n] == '-' || s[n] == '.') n++;
  return n;
}

// "28.064100" as "28.06410": 5 decimals are about a metre, as in the radio's own "POS" messages.
void coordinate(Out& out, const char* s, int len) {
  const char* dot = (const char*)memchr(s, '.', len);
  if (dot != NULL && len > dot - s + 6) len = (int)(dot - s) + 6;
  out.bytes(s, len);
}

// "m:<lat>,<lon>|<label>|<kind>": a pin somebody put on the app's map.
bool pin(const char* s, Out& out) {
  if (!startsWith(s, "m:")) return false;
  const char* lat = s + 2;
  int lat_len = coordinateLength(lat);
  if (lat_len == 0 || lat[lat_len] != ',') return false;
  const char* lon = lat + lat_len + 1;
  int lon_len = coordinateLength(lon);
  if (lon_len == 0 || lon[lon_len] != '|') return false;
  const char* label = skipBreaks(lon + lon_len + 1);
  const char* label_end = strchr(label, '|');
  if (label_end == NULL) return false;
  while (label_end > label && isBreak(label_end[-1])) label_end--;

  out.text("Pin: ");
  out.bytes(label, (int)(label_end - label));
  if (label_end > label) out.text(" ");
  coordinate(out, lat, lat_len);
  out.text(",");
  coordinate(out, lon, lon_len);
  return true;
}

// "<" 64 digits of a key ":" type ":" name ">": a shared contact. Returns where it ends.
const char* contact(const char* s, Out& out) {
  if (*s != '<') return NULL;
  for (int i = 1; i <= 64; i++) {
    if (!isHex(s[i])) return NULL;   // also stops at the end of the text
  }
  if (s[65] != ':') return NULL;
  const char* type = s + 66;
  const char* name = strchr(type, ':');
  const char* end = strchr(type, '>');
  if (name == NULL || end == NULL || name == type || name + 1 >= end) return NULL;
  out.text("Contact: ");
  out.bytes(name + 1, (int)(end - name - 1));
  return end + 1;
}

// The value of "lat" in "...?lat=28.064100&lon=-82.413300", or NULL.
const char* linkValue(const char* link, int len, const char* key, int& value_len) {
  int key_len = (int)strlen(key);
  for (int i = 1; i + key_len < len; i++) {
    if ((link[i - 1] == '?' || link[i - 1] == '&') && strncmp(link + i, key, key_len) == 0 && link[i + key_len] == '=') {
      const char* v = link + i + key_len + 1;
      value_len = coordinateLength(v);
      return value_len > 0 ? v : NULL;
    }
  }
  return NULL;
}

bool contains(const char* from, const char* to, const char* what, int len) {
  for (; from + len <= to; from++) {
    if (strncmp(from, what, len) == 0) return true;
  }
  return false;
}

// A location the app shared: "My location: <lat>,<lon>" and a link with the same numbers. The link
// is no use on the radio, so leave it out, or put the numbers in its place if they are only there.
const char* locationLink(const char* text, const char* s, Out& out) {
  if (!startsWith(s, "https://")) return NULL;
  int len = 0;
  while (s[len] && !isBreak(s[len])) len++;
  while (strchr(".,;:!?)]}", s[len - 1])) len--;   // belongs to the sentence, not to the link

  const char* lat = NULL;
  const char* lon = NULL;
  int lat_len = 0, lon_len = 0;
  if (startsWith(s, "https://meshcore.local/map?")) {
    lat = linkValue(s, len, "lat", lat_len);
    lon = linkValue(s, len, "lon", lon_len);
  } else if (startsWith(s, "https://maps.google.com/") || startsWith(s, "https://www.google.com/")) {
    lat = linkValue(s, len, "q", lat_len);
    if (lat != NULL) {
      lon = lat + lat_len;
      if (*lon == ',') lon++;
      else if (startsWith(lon, "%2C") || startsWith(lon, "%2c")) lon += 3;
      else return NULL;
      lon_len = coordinateLength(lon);
    }
  }
  if (lat == NULL || lon == NULL || lon_len == 0) return NULL;
  if (lon + lon_len > s + len) lon_len = (int)(s + len - lon);   // the same, right after a number
  if (!(contains(text, s, lat, lat_len) && contains(text, s, lon, lon_len))) {
    out.text("Location ");
    coordinate(out, lat, lat_len);
    out.text(",");
    coordinate(out, lon, lon_len);
  }
  return s + len;
}

// ---------------------------------------------------------------- compressed text

// With "SMAZ compression" on for a chat, the app sends "s:" and the text packed with this fixed
// list of common letter groups (lib/helpers/smaz.dart), in base64.
const char* const SMAZ[] = {
  " ", "the", "e", "t", "a", "of", "o", "and", "i", "n", "s", "e ", "r", " th", " t", "in", "he", "th", "h",
  "he ", "to", "\r\n", "l", "s ", "d", " a", "an", "er", "c", " o", "d ", "on", " of", "re", "of ", "t ", ", ",
  "is", "u", "at", "   ", "n ", "or", "which", "f", "m", "as", "it", "that", "\n", "was", "en", "  ", " w",
  "es", " an", " i", "\r", "f ", "g", "p", "nd", " s", "nd ", "ed ", "w", "ed", "http://", "for", "te", "ing",
  "y ", "The", " c", "ti", "r ", "his", "st", " in", "ar", "nt", ",", " to", "y", "ng", " h", "with", "le",
  "al", "to ", "b", "ou", "be", "were", " b", "se", "o ", "ent", "ha", "ng ", "their", "\"", "hi", "from",
  " f", "in ", "de", "ion", "me", "v", ".", "ve", "all", "re ", "ri", "ro", "is ", "co", "f t", "are", "ea",
  ". ", "her", " m", "er ", " p", "es ", "by", "they", "di", "ra", "ic", "not", "s, ", "d t", "at ", "ce",
  "la", "h ", "ne", "as ", "tio", "on ", "n t", "io", "we", " a ", "om", ", a", "s o", "ur", "li", "ll", "ch",
  "had", "this", "e t", "g ", "e\r\n", " wh", "ere", " co", "e o", "a ", "us", " d", "ss", "\n\r\n", "\r\n\r",
  "=\"", " be", " e", "s a", "ma", "one", "t t", "or ", "but", "el", "so", "l ", "e s", "s,", "no", "ter",
  " wa", "iv", "ho", "e a", " r", "hat", "s t", "ns", "ch ", "wh", "tr", "ut", "/", "have", "ly ", "ta", " ha",
  " on", "tha", "-", " l", "ati", "en ", "pe", " re", "there", "ass", "si", " fo", "wa", "ec", "our", "who",
  "its", "z", "fo", "rs", ">", "ot", "un", "<", "im", "th ", "nc", "ate", "><", "ver", "ad", " we", "ly", "ee",
  " n", "id", " cl", "ac", "il", "</", "rt", " wi", "div", "e, ", " it", "whi", " ma", "ge", "x", "e c", "men",
  ".com",
};
constexpr int SMAZ_COUNT = sizeof(SMAZ) / sizeof(SMAZ[0]);

int base64Value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (isDigit(c)) return c - '0' + 52;
  if (c == '+' || c == '-') return 62;
  if (c == '/' || c == '_') return 63;
  return -1;
}

// False if `text` is not compressed text, or is damaged.
bool unpack(const char* text, char* out, int size) {
  if (!startsWith(text, "s:")) return false;
  static uint8_t packed[128];   // the longest message holds 158 base64 characters: 118 bytes
  int count = 0, bits = 0;
  uint32_t acc = 0;
  const char* p = text + 2;
  int len = trimmedLength(p);
  while (len > 0 && p[len - 1] == '=') len--;
  if (len < 2 || len % 4 == 1) return false;
  for (int i = 0; i < len; i++) {
    int v = base64Value(p[i]);
    if (v < 0) return false;
    acc = (acc << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (count >= (int)sizeof(packed)) return false;
      packed[count++] = (uint8_t)(acc >> bits);
    }
  }

  Out o(out, size);
  for (int i = 0; i < count;) {
    int code = packed[i++];
    if (code < SMAZ_COUNT) {
      o.text(SMAZ[code]);
    } else {   // 254: one byte as it is; 255: a count, then that many and one more
      if (code == 255 && i >= count) return false;
      int n = code == 254 ? 1 : packed[i++] + 1;
      if (i + n > count || memchr(&packed[i], 0, n)) return false;
      o.bytes((const char*)&packed[i], n);
      i += n;
    }
  }
  o.end();
  return true;
}
static_assert(SMAZ_COUNT == 254, "smaz.dart has 254 entries; 254 and 255 mean something else");

}  // namespace

// ----------------------------------------------------------------

bool isReaction(const char* text) {
  uint32_t emoji;
  return parseReaction(text, emoji);
}

void readableText(const char* text, char* out, int size) {
  static char unpacked[READABLE_LEN];
  if (unpack(text, unpacked, sizeof(unpacked))) text = unpacked;

  Out o(out, size);
  const char* s = skipBreaks(text);
  uint32_t emoji;
  if (parseReaction(text, emoji)) {
    const char* name = emojiName(emoji);
    o.text(name != NULL ? "Reacted: " : "Reacted to a message");
    if (name != NULL) o.text(name);
  } else if (isGif(s)) {
    o.text("Sent a GIF");
  } else if (!pin(s, o)) {
    s = text;
    if (startsWith(s, "@[")) {   // a reply: "@[Ana] on my way" as "@Ana on my way"
      const char* close = mentionEnd(s);
      if (close != NULL) {
        o.text("@");
        o.bytes(s + 2, (int)(close - s) - 2);
        s = close + 1;
      }
    }
    while (*s) {
      const char* next = contact(s, o);
      if (next == NULL) next = locationLink(text, s, o);
      if (next == NULL) {
        o.bytes(s, 1);
        next = s + 1;
      }
      s = next;
    }
  }
  o.end();
}

}  // namespace meshusf
