#include "Settings.h"
#include "../MyMesh.h"

namespace meshusf {

static const char SETTINGS_KEY[] = "musf";
static MyMesh* g_mesh = NULL;

void settingsBegin(MyMesh* mesh) { g_mesh = mesh; }

void loadSettings(UiSettings& s) {
  char text[SETTINGS_TEXT_LEN];
  // getByKey() writes its NUL at text[max_len], so max_len is one less than the buffer.
  if (g_mesh == NULL || !g_mesh->getNodePrefs()->getCustom()->getByKey(SETTINGS_KEY, text, sizeof(text) - 1)) return;
  decodeSettings(text, s);
#ifdef MAX_GROUP_CHANNELS
  if (s.default_channel >= MAX_GROUP_CHANNELS) s.default_channel = 0;
#endif
}

bool saveSettings(const UiSettings& s) {
  char text[SETTINGS_TEXT_LEN];
  encodeSettings(s, text, sizeof(text));
  if (g_mesh == NULL || !g_mesh->getNodePrefs()->getCustom()->setByKey(SETTINGS_KEY, text)) return false;
  g_mesh->savePrefs();   // same call the phone app's settings changes end with
  return true;
}

}  // namespace meshusf
