#include "settings.h"

#include <Preferences.h>

namespace settings {

Data data{85, 1, 1, 1, 0};

namespace {
Preferences prefs;
}

void begin() {
  prefs.begin("tembed", false);
  data.brightness = prefs.getUChar("bright", 85);
  data.bandIdx = prefs.getUChar("band", 1);
  data.ledMode = prefs.getUChar("led", 1);
  data.sound = prefs.getUChar("sound", 1);
  data.autoOff = prefs.getUChar("autooff", 0);

  if (data.brightness < 10 || data.brightness > 100) data.brightness = 85;
  if (data.bandIdx > 2) data.bandIdx = 1;
  if (data.ledMode > 3) data.ledMode = 1;
  if (data.sound > 1) data.sound = 1;
  if (data.autoOff >= AUTO_OFF_COUNT) data.autoOff = 0;
}

void save() {
  prefs.putUChar("bright", data.brightness);
  prefs.putUChar("band", data.bandIdx);
  prefs.putUChar("led", data.ledMode);
  prefs.putUChar("sound", data.sound);
  prefs.putUChar("autooff", data.autoOff);
}

}  // namespace settings
