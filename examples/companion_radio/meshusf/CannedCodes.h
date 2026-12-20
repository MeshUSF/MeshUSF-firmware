#pragma once

// =====================================================================================
//  MeshUSF CANNED CODES  -  the five messages a volunteer can send from the Send menu.
//
//  PD: this is the only file you need to edit to change them.
//    1. Change the text between the quotes below.
//    2. Rebuild and flash (see docs/meshusf/FLASHING.md once Phase 7 adds it).
//
//  Rules (the build stops with an error if they are broken):
//    - Exactly 5 codes, always in this order. Volunteers learn them by position, so the
//      firmware never re-sorts them.
//    - Each code is at most CANNED_CODE_MAX_LEN characters. The radio adds "<its name>: "
//      in front when it sends, and a mesh message holds 160 characters in total.
//    - Keep them short: the Send screen shows about 18 characters per row.
//
//  Codes go to the default channel (Settings > Channel). Placeholders until CERT
//  finalises the list.
// =====================================================================================

namespace meshusf {

constexpr int CANNED_CODE_COUNT = 5;
constexpr int CANNED_CODE_MAX_LEN = 100;

constexpr const char* CANNED_CODES[CANNED_CODE_COUNT] = {
  "Help needed",     // Code 1
  "All clear",       // Code 2
  "Medical",         // Code 3
  "Need supplies",   // Code 4
  "Checking in",     // Code 5
};

// ---- build-time checks; no need to edit below this line ----
constexpr int cannedCodeLen(const char* s) { return *s ? 1 + cannedCodeLen(s + 1) : 0; }
constexpr bool cannedCodeOk(int i) {
  return CANNED_CODES[i] != nullptr && cannedCodeLen(CANNED_CODES[i]) > 0
      && cannedCodeLen(CANNED_CODES[i]) <= CANNED_CODE_MAX_LEN;
}
static_assert(cannedCodeOk(0), "Code 1 is empty or longer than CANNED_CODE_MAX_LEN");
static_assert(cannedCodeOk(1), "Code 2 is empty or longer than CANNED_CODE_MAX_LEN");
static_assert(cannedCodeOk(2), "Code 3 is empty or longer than CANNED_CODE_MAX_LEN");
static_assert(cannedCodeOk(3), "Code 4 is empty or longer than CANNED_CODE_MAX_LEN");
static_assert(cannedCodeOk(4), "Code 5 is empty or longer than CANNED_CODE_MAX_LEN");

}  // namespace meshusf
