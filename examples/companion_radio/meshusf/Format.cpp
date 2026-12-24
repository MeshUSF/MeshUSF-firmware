#include "Format.h"
#include <stdio.h>

namespace meshusf {

void formatAge(uint32_t secs, char* buf, int len) {
  if (secs < 60)          snprintf(buf, len, "%lus", (unsigned long)secs);
  else if (secs < 3600)   snprintf(buf, len, "%lum", (unsigned long)(secs / 60));
  else if (secs < 86400)  snprintf(buf, len, "%luh", (unsigned long)(secs / 3600));
  else                    snprintf(buf, len, "%lud", (unsigned long)(secs / 86400));
}

}  // namespace meshusf
