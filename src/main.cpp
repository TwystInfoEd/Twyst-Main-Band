#include <main.h>

UBYTE flag = 0, flgh = 0;
UWORD x, y, l = 0;

void setup()
{
    initSerial();
    protocolInit();
    LCDInit();
    initTouch();
    
    delay(500);
    scanI2CBus();
    IMU::begin();
    Serial.println("Type 'c' and press Enter to recalibrate gyro while stationary.");

    Paint_NewImage(LCD_WIDTH, LCD_HEIGHT, 0, BLACK);
    Paint_Clear(WHITE);

    Paint_DrawString_EN(35, 90, "Gesture test", &Font20, BLACK, WHITE);
    Paint_DrawString_EN(10, 120, "Complete as prompted", &Font16, BLACK, WHITE);
}

void loop()
{
    static unsigned long lastReadMs = 0;
    unsigned long now = millis();

    while (Serial.available() > 0) {
        char command = (char)Serial.read();
        if (command == 'c' || command == 'C') {
            IMU::recalibrateGyro();
        }
    }
    
    if (now - lastReadMs >= 20) {
        lastReadMs = now;
        IMU::MotionData motion;
        if (IMU::read(motion)) {
            IMU::printSerial(motion);
        }
    }
    
    Touch_Loop();

}