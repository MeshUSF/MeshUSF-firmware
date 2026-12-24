// Host-side test of the file that keeps messages for the phone (PhoneQueue.h). Not part of the
// firmware build. Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/queue_test \
//       examples/companion_radio/meshusf/test/queue_test.cpp \
//       examples/companion_radio/meshusf/QueueRecord.cpp && /tmp/queue_test

#include "PhoneQueue.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace meshusf;

static int fails = 0;
static void check(const char* what, bool ok, const std::string& got = "") {
  if (!ok) fails++;
  printf("%s  %s%s%s\n", ok ? "pass" : "FAIL", what, got.empty() ? "" : "   ", got.c_str());
}

typedef std::vector<uint8_t> Bytes;

static Bytes file(const std::vector<Bytes>& frames) {
  Bytes f(QUEUE_MAGIC, QUEUE_MAGIC + QUEUE_MAGIC_LEN);
  uint8_t rec[QUEUE_RECORD_MAX];
  for (const Bytes& b : frames) {
    int n = queueRecord(b.data(), (int)b.size(), rec);
    f.insert(f.end(), rec, rec + n);
  }
  return f;
}
static std::vector<Bytes> read(const Bytes& f) {
  std::vector<Bytes> out;
  QueueReader r;
  for (uint8_t b : f) {
    if (r.feed(b)) out.push_back(Bytes(r.frame(), r.frame() + r.length()));
  }
  return out;
}
static bool startOf(const std::vector<Bytes>& a, const std::vector<Bytes>& all) {   // the first few, unchanged
  if (a.size() > all.size()) return false;
  for (size_t i = 0; i < a.size(); i++) if (a[i] != all[i]) return false;
  return true;
}

int main() {
  srand(5);
  std::vector<Bytes> frames;
  for (int i = 0; i < 256; i++) {
    Bytes b(1 + rand() % QUEUE_FRAME_MAX);
    for (uint8_t& x : b) x = (uint8_t)rand();
    frames.push_back(b);
  }
  frames[3] = Bytes(1, 0);
  frames[4] = Bytes(QUEUE_FRAME_MAX, 0xFF);
  Bytes good = file(frames);

  check("256 messages come back the same", read(good) == frames, std::to_string(good.size()) + " bytes");
  check("no messages", read(file({})).empty());
  check("an empty file", read({}).empty());
  check("not our file", read({'{', '"', 'a', '"', ':', '1', '}'}).empty());

  bool ok = true;
  size_t fewest = 999;
  for (size_t cut = 0; cut < good.size(); cut += 37) {
    std::vector<Bytes> got = read(Bytes(good.begin(), good.begin() + cut));
    ok = ok && startOf(got, frames);
    if (cut > good.size() / 2 && got.size() < fewest) fewest = got.size();
  }
  check("cut short anywhere: the messages before that are good", ok && fewest > 100);

  ok = true;
  for (int k = 0; k < 20000; k++) {   // one damaged byte
    Bytes bad = good;
    size_t at = rand() % bad.size();
    bad[at] ^= (uint8_t)(1 + rand() % 255);
    if (!startOf(read(bad), frames)) ok = false;
  }
  check("a damaged byte: never a wrong message", ok);

  uint8_t rec[QUEUE_RECORD_MAX];
  check("a message that is too long is left out", queueRecord(good.data(), QUEUE_FRAME_MAX + 1, rec) == 0);
  check("text messages", isTextFrame(7) && isTextFrame(8) && isTextFrame(16) && isTextFrame(17) && !isTextFrame(27));

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
