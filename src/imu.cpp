#include "imu.h"
#include <Wire.h>
#include <math.h>

namespace {

const uint8_t MPU9250_I2C_ADDR = 0x68;
const uint8_t MPU9250_WHO_AM_I = 0x75;
const uint8_t MPU9250_PWR_MGMT_1 = 0x6B;
const uint8_t MPU9250_ACCEL_XOUT_H = 0x3B;
const uint8_t MPU9250_GYRO_XOUT_H = 0x43;
const uint8_t MPU9250_ACCEL_CONFIG = 0x1C;
const uint8_t MPU9250_GYRO_CONFIG = 0x1B;

float accel_scale = 9.81f / 16384.0f;
float gyro_scale = 1.0f / 131.0f;

// calibration + filtering state
float gyro_bx = 0.0f, gyro_by = 0.0f, gyro_bz = 0.0f;
bool gyro_calibrated = false;
float roll_f = 0.0f, pitch_f = 0.0f, yaw_f = 0.0f;
const float G = 9.80665f;
const float EMA_ALPHA = 0.12f;
const float GYRO_DEADZONE = 0.8f; // deg/s
const float STATIONARY_ACC_TOL_G = 0.20f;
const float STATIONARY_GYRO_TOL_DPS = 20.0f;
const float BIAS_ADAPT_ALPHA_STILL = 0.08f;
const float BIAS_ADAPT_ALPHA_MOVE = 0.002f;
const float AXIS_STILL_TOL_G = 0.12f;
bool bias_tracker_initialized = false;

uint8_t readRegister(uint8_t reg) {
    Wire.beginTransmission(MPU9250_I2C_ADDR);
    Wire.write(reg);
    Wire.endTransmission(false);
    Wire.requestFrom((uint8_t)MPU9250_I2C_ADDR, (uint8_t)1);
    return Wire.read();
}

void writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(MPU9250_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
}

int16_t readInt16(uint8_t reg_high) {
    Wire.beginTransmission(MPU9250_I2C_ADDR);
    Wire.write(reg_high);
    Wire.endTransmission(false);
    Wire.requestFrom((uint8_t)MPU9250_I2C_ADDR, (uint8_t)2);  // fixed
    int16_t value = ((int16_t)Wire.read() << 8) | Wire.read();
    return value;
}

bool calibrateGyroBias(int samples = 800, int sampleDelayMs = 10) {
    long sbx = 0, sby = 0, sbz = 0;
    for (int i = 0; i < samples; ++i) {
        int16_t gx = readInt16(MPU9250_GYRO_XOUT_H);
        int16_t gy = readInt16(MPU9250_GYRO_XOUT_H + 2);
        int16_t gz = readInt16(MPU9250_GYRO_XOUT_H + 4);
        sbx += gx;
        sby += gy;
        sbz += gz;
        delay(sampleDelayMs);
    }

    gyro_bx = (sbx / (float)samples) * gyro_scale;
    gyro_by = (sby / (float)samples) * gyro_scale;
    gyro_bz = (sbz / (float)samples) * gyro_scale;
    gyro_calibrated = true;

    Serial.print("Gyro biases (deg/s): ");
    Serial.print(gyro_bx, 3); Serial.print(" ");
    Serial.print(gyro_by, 3); Serial.print(" ");
    Serial.println(gyro_bz, 3);

    return true;
}

}

namespace IMU {

bool begin() {
    Wire.begin(8, 9);  // SDA on GPIO8, SCL on GPIO9
    delay(100);

    uint8_t who = readRegister(MPU9250_WHO_AM_I);
    if (who != 0x71) {
        Serial.print("MPU9250 not found. WHO_AM_I = 0x");
        Serial.println(who, HEX);
        return false;
    }

    writeRegister(MPU9250_PWR_MGMT_1, 0x00);
    delay(50);

    writeRegister(MPU9250_ACCEL_CONFIG, 0x00);
    writeRegister(MPU9250_GYRO_CONFIG, 0x00);
    delay(50);

    Serial.println("MPU9250 initialized successfully.");
    Serial.println("Keep IMU still: calibrating gyro...");
    calibrateGyroBias();
    return true;
}

bool recalibrateGyro() {
    Serial.println("Recalibrating gyro. Keep IMU still...");
    return calibrateGyroBias();
}

bool read(MotionData &data) {
    int16_t ax = readInt16(MPU9250_ACCEL_XOUT_H);
    int16_t ay = readInt16(MPU9250_ACCEL_XOUT_H + 2);
    int16_t az = readInt16(MPU9250_ACCEL_XOUT_H + 4);

    int16_t gx = readInt16(MPU9250_GYRO_XOUT_H);
    int16_t gy = readInt16(MPU9250_GYRO_XOUT_H + 2);
    int16_t gz = readInt16(MPU9250_GYRO_XOUT_H + 4);


    // raw to physical (m/s^2 and deg/s)
    data.acc_x = ax * accel_scale; // m/s^2
    data.acc_y = ay * accel_scale;
    data.acc_z = az * accel_scale;

    float raw_gx_dps = gx * gyro_scale;
    float raw_gy_dps = gy * gyro_scale;
    float raw_gz_dps = gz * gyro_scale;

    data.gyro_x = raw_gx_dps; // deg/s
    data.gyro_y = raw_gy_dps;
    data.gyro_z = raw_gz_dps;

    // subtract gyro bias if calibrated
    if (gyro_calibrated) {
        data.gyro_x -= gyro_bx;
        data.gyro_y -= gyro_by;
        data.gyro_z -= gyro_bz;

        // adapt bias slowly when sensor is stationary to cancel residual offset/drift
        float ax_g = data.acc_x / G;
        float ay_g = data.acc_y / G;
        float az_g = data.acc_z / G;
        float acc_mag = sqrtf(ax_g * ax_g + ay_g * ay_g + az_g * az_g);
        bool accel_stationary = fabsf(acc_mag - 1.0f) < STATIONARY_ACC_TOL_G;
        bool gyro_stationary = fabsf(data.gyro_x) < STATIONARY_GYRO_TOL_DPS &&
                               fabsf(data.gyro_y) < STATIONARY_GYRO_TOL_DPS &&
                               fabsf(data.gyro_z) < STATIONARY_GYRO_TOL_DPS;

        // robust bias tracking: fast when still, very slow while moving
        if (!bias_tracker_initialized) {
            gyro_bx = raw_gx_dps;
            gyro_by = raw_gy_dps;
            gyro_bz = raw_gz_dps;
            bias_tracker_initialized = true;
        }

        float bias_alpha = (accel_stationary && gyro_stationary)
            ? BIAS_ADAPT_ALPHA_STILL
            : BIAS_ADAPT_ALPHA_MOVE;

        gyro_bx = (1.0f - bias_alpha) * gyro_bx + bias_alpha * raw_gx_dps;
        gyro_by = (1.0f - bias_alpha) * gyro_by + bias_alpha * raw_gy_dps;
        gyro_bz = (1.0f - bias_alpha) * gyro_bz + bias_alpha * raw_gz_dps;

        data.gyro_x = raw_gx_dps - gyro_bx;
        data.gyro_y = raw_gy_dps - gyro_by;
        data.gyro_z = raw_gz_dps - gyro_bz;

        // hard clamp when board is truly still to prevent false motion segmentation
        bool axes_still = fabsf(ax_g) < AXIS_STILL_TOL_G &&
                          fabsf(ay_g) < AXIS_STILL_TOL_G &&
                          fabsf(az_g - 1.0f) < AXIS_STILL_TOL_G;
        if (accel_stationary && axes_still) {
            data.gyro_x = 0.0f;
            data.gyro_y = 0.0f;
            data.gyro_z = 0.0f;
        }

        // apply small deadzone to suppress noise
        if (fabsf(data.gyro_x) < GYRO_DEADZONE) data.gyro_x = 0.0f;
        if (fabsf(data.gyro_y) < GYRO_DEADZONE) data.gyro_y = 0.0f;
        if (fabsf(data.gyro_z) < GYRO_DEADZONE) data.gyro_z = 0.0f;
    }

    float ax_norm = data.acc_x;
    float ay_norm = data.acc_y;
    float az_norm = data.acc_z;


    data.roll = atan2f(ay_norm, az_norm) * 180.0f / M_PI;
    data.pitch = atan2f(-ax_norm, sqrtf(ay_norm * ay_norm + az_norm * az_norm)) * 180.0f / M_PI;
    data.yaw = 0.0f;

    // apply EMA smoothing to angles
    roll_f  = EMA_ALPHA * data.roll  + (1.0f - EMA_ALPHA) * roll_f;
    pitch_f = EMA_ALPHA * data.pitch + (1.0f - EMA_ALPHA) * pitch_f;
    yaw_f   = EMA_ALPHA * data.yaw   + (1.0f - EMA_ALPHA) * yaw_f;

    // overwrite with smoothed values for printing/consumers
    data.roll = roll_f;
    data.pitch = pitch_f;
    data.yaw = yaw_f;

    return true;
}

void printSerial(const MotionData &data) {
    // convert accel m/s^2 -> g for output
    float ax_g = data.acc_x / G;
    float ay_g = data.acc_y / G;
    float az_g = data.acc_z / G;

    Serial.print("acc_x:"); Serial.print(ax_g, 3); Serial.print(" ");
    Serial.print("acc_y:"); Serial.print(ay_g, 3); Serial.print(" ");
    Serial.print("acc_z:"); Serial.print(az_g, 3); Serial.print(" ");
    Serial.print("gyro_x:"); Serial.print(data.gyro_x, 3); Serial.print(" ");
    Serial.print("gyro_y:"); Serial.print(data.gyro_y, 3); Serial.print(" ");
    Serial.print("gyro_z:"); Serial.print(data.gyro_z, 3); Serial.print(" ");
    Serial.print("roll:"); Serial.print(data.roll, 2); Serial.print(" ");
    Serial.print("pitch:"); Serial.print(data.pitch, 2); Serial.print(" ");
    Serial.print("yaw:"); Serial.println(data.yaw, 2);
}

}
