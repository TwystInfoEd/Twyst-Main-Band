#include <main.h>

UBYTE flag = 0, flgh = 0;
UWORD x, y, l = 0;

namespace {
TwystMode s_mode = TwystMode::Single;  
String s_serialBuffer;

void handleSerialLine(const String &line)
{
    if (line.equalsIgnoreCase("c")) {
        IMU::recalibrateGyro();
        return;
    }

    if (line.equalsIgnoreCase("MODE single")) {
        setTwystMode(TwystMode::Single);
        return;
    }

    if (line.equalsIgnoreCase("MODE dual")) {
        setTwystMode(TwystMode::Dual);
        return;
    }

    if (line.length() > 0) {
        Serial.printf("[MODE] Ignored unknown serial command: %s\n", line.c_str());
    }
}

void pollSerialCommands()
{
    while (Serial.available() > 0) {
        const char character = static_cast<char>(Serial.read());
        if (character == '\r' || character == '\n') {
            s_serialBuffer.trim();
            handleSerialLine(s_serialBuffer);
            s_serialBuffer = "";
            continue;
        }
        s_serialBuffer += character;
    }
}
}

void setTwystMode(TwystMode mode)
{
    s_mode = mode;
    Serial.printf("[MODE] Switched to %s\n", mode == TwystMode::Dual ? "dual" : "single");
}

TwystMode getTwystMode()
{
    return s_mode;
}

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
    Serial.println("Type 'c' to recalibrate gyro, or 'MODE single'/'MODE dual' to switch modes.");

    Paint_NewImage(LCD_WIDTH, LCD_HEIGHT, 0, BLACK);
    Paint_Clear(WHITE);

    Paint_DrawString_EN(35, 90, "Gesture test", &Font20, BLACK, WHITE);
    Paint_DrawString_EN(10, 120, "Complete as prompted", &Font16, BLACK, WHITE);
}

void loop()
{
    pollSerialCommands();

    static unsigned long lastReadMs = 0;
    unsigned long now = millis();

    if (now - lastReadMs >= 20) {
        lastReadMs = now;
        IMU::MotionData motion;
        if (IMU::read(motion)) {
            if (getTwystMode() == TwystMode::Dual) {
                Serial.printf(
                    "MAIN imu2 acc_x=%.3f acc_y=%.3f acc_z=%.3f "
                    "gyro_x=%.3f gyro_y=%.3f gyro_z=%.3f "
                    "roll=%.2f pitch=%.2f yaw=%.2f\n",
                    motion.acc_x, motion.acc_y, motion.acc_z,
                    motion.gyro_x, motion.gyro_y, motion.gyro_z,
                    motion.roll, motion.pitch, motion.yaw);
            }
        }
    }

    bleClientLoop();
    Touch_Loop();
}