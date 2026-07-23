#pragma once

#include <Arduino.h>

void initBleClient();
void bleClientLoop();
bool bleSecondaryBandConnected();
bool bleSendCommand(const String &command);