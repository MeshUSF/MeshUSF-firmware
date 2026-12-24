#pragma once

// Small text helpers. No Arduino or MeshCore here, so the host tests can use them.

#include <stdint.h>

namespace meshusf {

// "45s", "12m", "2h", "5d"
void formatAge(uint32_t secs, char* buf, int len);

}  // namespace meshusf
