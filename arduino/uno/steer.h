#pragma once
#include <stdint.h>

// Đánh lái 2 bánh trước bằng 1 DC motor qua BTS7960 #2, chạy đến CỮ CƠ KHÍ (hết nấc).
// Chỉ có 3 vị trí: hết trái / giữa / hết phải; KHÔNG có cảm biến góc nên vị trí được ước lượng
// bằng thời gian và tự hiệu chỉnh khi chạm cữ ở hai đầu. Căn thẳng bánh trước trước khi cấp nguồn.
void steerBegin();
// cmd: -100..100 (dương = lái phải). release = true: nhả motor lái (PWM 0). Gọi mỗi CONTROL_MS.
// manual = true (LÁI TAY): chạy động cơ lái theo lệnh (jog) — còn lệnh thì quay, hết lệnh thì dừng tại chỗ;
//          web phát xung 0,5 s mỗi lần bấm nên mỗi lần bấm động cơ quay ~0,5 s. Không tự về giữa.
// manual = false (TỰ HÀNH): điều khiển VỊ TRÍ — đánh hết lái tới cữ (|cmd| lớn) hoặc tự về giữa (|cmd| nhỏ).
void steerUpdate(int16_t cmd, bool release, bool manual);
int8_t steerPwmPct();  // % PWM xuất ra motor lái (dương = đang lái phải)
int8_t steerPosPct();  // vị trí lái ước lượng -100..100 (dương = phải)
