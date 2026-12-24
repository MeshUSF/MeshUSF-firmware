#pragma once

// The phone app's extras, in words (bug report 12).
//
// The app sends reactions, GIFs, map pins, shared contacts and locations, and compressed text as
// coded text, and draws pictures and buttons from it. The radio cannot, so this puts them in
// words: "r:3034:00" becomes "Reacted: thumbs up". The message store keeps the original.
//
// No Arduino or MeshCore here, so test/text_test.cpp can run it on a computer.

namespace meshusf {

constexpr int READABLE_LEN = 320;   // room for any message after readableText()

// A thumbs-up or similar on someone's message. Shown in Chat, but not worth waking anyone for.
bool isReaction(const char* text);

// The message as a person would want to read it, still UTF-8. Ordinary text comes out as it was.
void readableText(const char* text, char* out, int size);

}  // namespace meshusf
