#ifndef TWYST_IMU_H
#define TWYST_IMU_H

#include <Arduino.h>

namespace IMU {

struct MotionData {
    float acc_x, acc_y, acc_z;
    float gyro_x, gyro_y, gyro_z;
    float roll, pitch, yaw;
};

bool begin();
bool recalibrateGyro();
bool read(MotionData &data);
void printSerial(const MotionData &data);

}

#endif
