#pragma once
#include <Arduino.h>

namespace pwnagotchi {

void begin();
void enter();
void exit();
void loop();
void draw();

uint8_t apCount();
const char* ssid(uint8_t i);
const uint8_t* bssid(uint8_t i);
uint8_t channelOf(uint8_t i);
int8_t rssiOf(uint8_t i);
bool hasHandshake(uint8_t i);
uint8_t eapolCount(uint8_t i);

uint32_t totalHandshakes();
uint32_t totalPmkids();
uint8_t currentChannel();

void toggleDeauth();
bool deauthEnabled();
void toggleHop();
bool hopEnabled();

// attack mode selection (0 deauth,1 probe,2 auth,3 assoc,4 beacon,5 pmkid,6 eviltwin,7 wps,8 karma,9 bcast)
void nextAttack();
void prevAttack();
void toggleAttack();
uint8_t attackMode();
bool attackEnabled(uint8_t m);
const char* attackName(uint8_t m);

}  // namespace pwnagotchi