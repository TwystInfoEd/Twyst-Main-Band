#include "i2c_scanner.h"
#include <Wire.h>

void scanI2CBus() {
    Serial.println("\n=== I2C Bus Scan ===");
    int count = 0;
    for (uint8_t i = 1; i < 127; i++) {
        Wire.beginTransmission(i);
        if (Wire.endTransmission() == 0) {
            Serial.print("Found device at 0x");
            if (i < 16) Serial.print("0");
            Serial.print(i, HEX);
            Serial.print(" (");
            Serial.print(i);
            Serial.println(")");
            count++;
        }
    }
    Serial.print("Total: ");
    Serial.print(count);
    Serial.println(" device(s)\n");
}
