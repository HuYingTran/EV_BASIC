#pragma once
#include <stdint.h>

void driveBegin();
// v: -100..100 % (dương = tiến). brake = true thì hãm ngay (IN = 0, EN = 1: hãm động năng).
// Điều khiển 1 motor KÉO 2 bánh sau qua BTS7960 #1. Gọi mỗi CONTROL_MS.
void driveUpdate(int16_t v, bool brake);
int16_t driveSpeedMmps();  // tốc độ ước lượng, có dấu (dương = tiến)
int8_t drivePwmPct();      // % PWM thực xuất ra motor kéo (dương = tiến)
