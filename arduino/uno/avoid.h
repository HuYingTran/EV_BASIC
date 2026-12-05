#pragma once
#include <stdint.h>

#include "sensors.h"

struct Motion {
  int16_t v;      // %, dương = tiến
  int16_t steer;  // %, dương = lái phải (lệnh cho cơ cấu đánh lái 2 bánh trước)
};

void avoidReset();
Motion avoidStep(const Ranges& r, uint32_t nowMs);
bool avoidStuck();
