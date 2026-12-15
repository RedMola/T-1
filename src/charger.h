#pragma once
#include <Arduino.h>

// Charger status from the TI BQ25896 on the shared I2C bus (address 0x6B).

namespace charger {

bool present();
// Short text for the Info screen: "charging", "done", "not charging", "no input".
String statusText();

}  // namespace charger
