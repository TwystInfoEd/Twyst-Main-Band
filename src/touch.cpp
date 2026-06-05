#include "touch.h"

bool touchFlag = false;

bool pressing = false;

void initTouch()
{
    XY.mode = 0;
    XY.x_point = 0;
    XY.y_point = 0;

    if (Touch_1IN28_init(XY.mode) == true)
    {
        Serial.println("Touch initialized successfully.");
    }
    else
    {
        Serial.println("Touch initialization failed.");
    }

    delay(100);

    pinMode(TP_INT_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(TP_INT_PIN), Touch_INT_callback, FALLING);
}

void Touch_INT_callback()
{
    touchFlag = true;
}

void Touch_Loop()
{
    if (pressing) {
        Update_Coords();
        On_Move();
    }

    if (!touchFlag)
        return;

    byte isPressing = DEV_I2C_Read_Byte(address, 0x02);

    if (isPressing == 0x00) {
        if (pressing) {
            On_Release();
            pressing = false;
        }
    } else if (!pressing) {
        pressing = true;
        Update_Coords();
        On_Press();
    }

   

    touchFlag = false;
}

void Update_Coords()
{
    Touch_1IN28_Get_Point();
}

void On_Press()
{
    Serial.print("Screen Pressed at: X=");
    Serial.print(XY.x_point);
    Serial.print(" Y=");
    Serial.println(XY.y_point);
}

void On_Release()
{
    Serial.print("Screen Released at: X=");
    Serial.print(XY.x_point);
    Serial.print(" Y=");
    Serial.println(XY.y_point);
}

void On_Move()
{
    Serial.print("Touch Move to: X=");
    Serial.print(XY.x_point);
    Serial.print(" Y=");
    Serial.println(XY.y_point);
}
