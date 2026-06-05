#ifndef TWYST_BACKEND_H
#define TWYST_BACKEND_H

#include <Arduino.h>

namespace TwystBackend {

void begin(const char *ssid, const char *password, const char *baseUrl);
void tick();
bool connected();
bool postTouchSample(uint16_t x, uint16_t y, bool pressing, uint8_t gesture);

}

#endif