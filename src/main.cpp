#include <main.h>

UBYTE flag = 0, flgh = 0;
UWORD x, y, l = 0;

IMU imu;  

namespace {
TwystMode s_mode = TwystMode::Single;
String s_serialBuffer;

void handleSerialLine(const String &line)
{
    if (line.equalsIgnoreCase("c")) {
        Serial.println("Recalibrating IMU. Keep the device still...");
        imu.calibrateAccelGyro();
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

    // keep UWB module deselected 
    pinMode(PIN_UWB_CS, OUTPUT);
    digitalWrite(PIN_UWB_CS, HIGH);

    initBleClient();

    delay(500);
    scanI2CBus();

    if (!imu.init()) {
        Serial.println("[MAIN] IMU init FAILED — check wiring/config blob.");
    } else {
        Serial.println("Keep the device still for calibration...");
        delay(1000);
        imu.calibrateAccelGyro();
        Serial.println("Wave in a figure-eight for magnetometer calibration...");
        imu.calibrateMag();
        Serial.println("Calibration done.");
    }

    Serial.println("Type 'c' to recalibrate, or 'MODE single'/'MODE dual' to switch modes.");

    Paint_NewImage(LCD_WIDTH, LCD_HEIGHT, 0, BLACK);
    Paint_Clear(WHITE);

    Paint_DrawString_EN(35, 90, "Gesture test", &Font20, BLACK, WHITE);
    Paint_DrawString_EN(10, 120, "Complete as prompted", &Font16, BLACK, WHITE);
}

void loop()
{
    pollSerialCommands();

    static uint32_t lastUpdateUs = micros();
    uint32_t nowUs = micros();
    float dt = (nowUs - lastUpdateUs) / 1000000.0f;
    lastUpdateUs = nowUs;

    // guard against oversized dt from any stall 
    if (dt > 0.05f || dt <= 0.0f) dt = 0.02f;

    imu.update(dt);

    static unsigned long lastPrintMs = 0;
    unsigned long nowMs = millis();
    if (nowMs - lastPrintMs >= 20) {
        lastPrintMs = nowMs;

        if (getTwystMode() == TwystMode::Dual) {
            const IMUSensorData &d = imu.getData();
            Serial.printf(
                "MAIN imu2 acc_x=%.3f acc_y=%.3f acc_z=%.3f "
                "gyro_x=%.3f gyro_y=%.3f gyro_z=%.3f "
                "roll=%.2f pitch=%.2f yaw=%.2f\n",
                d.ax, d.ay, d.az,
                d.gx, d.gy, d.gz,
                imu.getRoll(), imu.getPitch(), imu.getYaw());
        }
    }

    bleClientLoop();
    Touch_Loop();
}