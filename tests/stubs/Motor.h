// Host-side stand-in for Hardware/Motor.h: records the last speed per motor.
#ifndef __MOTOR_H
#define __MOTOR_H
extern int motor_rpm[5];
void Set_Motor1_RPM(int rpm);
void Set_Motor2_RPM(int rpm);
void Set_Motor3_RPM(int rpm);
void Set_Motor4_RPM(int rpm);
#endif
