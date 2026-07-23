#include <main.h>

UBYTE flag = 0, flgh = 0;
UWORD x, y, l = 0;

void setup()
{
    initSerial();
    protocolInit();
    LCDInit();
    initTouch();
    initBleClient();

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
            Serial.printf(
                "MAIN imu2 ts=%lu acc_x=%.3f acc_y=%.3f acc_z=%.3f "
                "gyro_x=%.3f gyro_y=%.3f gyro_z=%.3f "
                "roll=%.2f pitch=%.2f yaw=%.2f\n",
                now,
                motion.acc_x, motion.acc_y, motion.acc_z,
                motion.gyro_x, motion.gyro_y, motion.gyro_z,
                motion.roll, motion.pitch, motion.yaw
            );
        }
    }

    bleClientLoop();
    Touch_Loop();
}