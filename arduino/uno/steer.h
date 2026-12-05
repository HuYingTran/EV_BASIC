#pragma once
#include <stdint.h>

// Đánh lái 2 bánh trước bằng 1 DC motor qua BTS7960 #2, chạy đến CỮ CƠ KHÍ (hết nấc).
// Chỉ có 3 vị trí: hết trái / giữa / hết phải; KHÔNG có cảm biến góc nên vị trí được ước lượng
// bằng thời gian và tự hiệu chỉnh khi chạm cữ ở hai đầu. Căn thẳng bánh trước trước khi cấp nguồn.
void steerBegin();
// cmd: -100..100 (dương = lái phải). |cmd| < STEER_CMD_THRESH -> đưa về GIỮA.
// release = true: nhả motor lái (PWM 0), không ghì vào cữ. Gọi mỗi CONTROL_MS.
void steerUpdate(int16_t cmd, bool release);
int8_t steerPwmPct();  // % PWM xuất ra motor lái (dương = đang lái phải)
int8_t steerPosPct();  // vị trí lái ước lượng -100..100 (dương = phải)
