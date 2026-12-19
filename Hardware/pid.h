#ifndef __PID_H
#define __PID_H

#include "Bsp.h"
#include <stdint.h>
#include <stdbool.h>


// 1 = invert the line sensor readings (set for the B1 practice mat)
#ifndef INVERT_LINE_SENSORS
#define INVERT_LINE_SENSORS 1
#endif

int balance_UP(float Angle, float Mechanical_balance, float Gyro);
void readGreyscale();
void invertSensor ();
int PID();
bool FourLineCross();
int LinePositionStatus();
extern uint8_t sensor[7];
#endif
