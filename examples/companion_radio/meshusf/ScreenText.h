#pragma once

// Message text and names in a form the screens can draw (bug report 19).
//
// Text arrives as UTF-8. The V3's font has ASCII and some accented letters, the T114's has ASCII
// and all of Latin-1, and neither has emoji. So text is first turned into "screen text": one byte
// per character, ASCII plus Latin-1 (0xA1-0xFF: ñ é ü ¿ and so on). Everything else becomes the
// nearest thing that can be read: other accented letters lose their accent, curly quotes become
// straight ones, and emoji become words, like "(thumbs up)".
//
// One byte per character means the screen code can measure, cut and wrap text without ever
// splitting a character. hw::drawnText() (BoardAdapter) then turns it into the bytes that the
// board's own font uses, right before measuring or drawing.
//
// No Arduino or MeshCore here, so test/text_test.cpp can run it on a computer.

#include <stdint.h>

namespace meshusf {

// UTF-8 to screen text, cut to fit `size`. Emoji only turn into words while there is room for them
// and for all of the text that follows; after that each one is a "*", so no words are ever lost to
// a row of emoji.
void toScreenText(const char* utf8, char* out, int size);

// The same for a person's or channel's name. Emoji are left out, because rows are short and the
// rest of the name says enough. A name with nothing else in it keeps them, as words.
void nameToScreenText(const char* utf8, char* out, int size);

// "thumbs up" for U+1F44D. NULL if this emoji has no name here.
const char* emojiName(uint32_t code_point);

// Reads the character at *p and moves past it. A damaged character gives U+FFFD.
uint32_t nextCodePoint(const char*& p);

// Moves past what belongs to the emoji just read: a skin tone, or more emoji joined to it.
void skipEmojiRest(const char*& p);

// Screen text to what each board's font takes. `out` needs strlen(s) + 1 bytes for the V3 and
// twice that for the T114.
void toCp437(const char* s, char* out, int size);        // V3: one byte per character
void toLatin1Utf8(const char* s, char* out, int size);   // T114: UTF-8 again, but only Latin-1

}  // namespace meshusf
