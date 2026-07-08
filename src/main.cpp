#include <main.h>

UBYTE flag = 0, flgh = 0;
UWORD x, y, l = 0;

void setup()
{
    initSerial();
    protocolInit();
    LCDInit();
    initTouch();
    initBLE();
    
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
    static unsigned long lastBleSampleMs = 0;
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
           // IMU::printSerial(motion);

            // "imu2" prefix distinguishes a full-frame dual-band payload from
            // the old angle-only format, so the secondary band
            // (and eventually the backend) can tell them apart unambiguously.
            if (bleIsConnected() && now - lastBleSampleMs >= 75) {
                lastBleSampleMs = now;
                bleSendText("imu2 acc_x=" + String(motion.acc_x, 3) +
                            " acc_y=" + String(motion.acc_y, 3) +
                            " acc_z=" + String(motion.acc_z, 3) +
                            " gyro_x=" + String(motion.gyro_x, 3) +
                            " gyro_y=" + String(motion.gyro_y, 3) +
                            " gyro_z=" + String(motion.gyro_z, 3) +
                            " roll=" + String(motion.roll, 2) +
                            " pitch=" + String(motion.pitch, 2) +
                            " yaw=" + String(motion.yaw, 2));
            }
        }
    }
    
    bleLoop();
    Touch_Loop();

}