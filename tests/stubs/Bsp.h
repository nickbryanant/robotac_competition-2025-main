// Host-side stand-in for Hardware/Bsp.h: fake clock and scripted line sensors.
#ifndef __BSP_H
#define __BSP_H
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

void delay_ms(u16 ms);        // advances the fake clock
u8 fake_sensor_raw(int i);    // raw reading of sensor i (0 = left ... 6 = right)

#define Read_IO12 fake_sensor_raw(0)
#define Read_IO11 fake_sensor_raw(1)
#define Read_IO10 fake_sensor_raw(2)
#define Read_IO9 fake_sensor_raw(3)
#define Read_IO8 fake_sensor_raw(4)
#define Read_IO7 fake_sensor_raw(5)
#define Read_IO6 fake_sensor_raw(6)
#endif
