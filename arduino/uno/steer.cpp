// Đánh lái 2 bánh trước bằng 1 DC motor qua BTS7960 #2 (RPWM = lái phải, LPWM = lái trái).
// Cơ cấu chỉ có cữ cơ khí ở HAI ĐẦU (hết trái / hết phải), KHÔNG có cữ ở giữa và không có cảm biến góc.
//
// Chiến lược (vòng hở, theo thời gian):
//   - Lệnh đánh HẾT LÁI (trái/phải): chạy FULL PWM về phía cữ trong trọn STEER_FULL_MS rồi mới hạ xuống
//     STEER_HOLD_PCT để ghì giữ. Vì có cữ cơ khí, chạy dư thời gian chỉ là tì thêm vào cữ (vô hại), nên
//     luôn chạm hết cỡ dù xuất phát từ bất kỳ vị trí nào. Đặt STEER_FULL_MS >= thời gian lock-to-lock thật.
//   - Lệnh về GIỮA: không có cữ nên chạy ngược lại nửa hành trình (STEER_FULL_MS/2) kể từ phía đang khóa
//     rồi dừng. Độ chính xác vị trí giữa phụ thuộc STEER_FULL_MS -> đo cho đúng. Căn thẳng bánh khi cấp nguồn.
#include "steer.h"

#include "config.h"

namespace {

int8_t tgtState = 0;   // đích hiện tại: -1 hết trái / 0 giữa / +1 hết phải
int8_t fromSide = 0;   // đang rời khỏi phía khóa nào (-1/+1) khi về giữa; 0 = chưa biết
uint32_t elapsed = 0;  // ms kể từ lúc đích thay đổi
int16_t pwmOut_ = 0;   // -255..255

void writeMotor(int16_t pwm) {
  pwm = constrain(pwm, -255, 255);
  pwmOut_ = pwm;
  if (pwm >= 0) {
    analogWrite(PIN_STEER_LPWM, 0);
    analogWrite(PIN_STEER_RPWM, pwm);  // dương = lái phải
  } else {
    analogWrite(PIN_STEER_RPWM, 0);
    analogWrite(PIN_STEER_LPWM, -pwm);
  }
}

}  // namespace

void steerBegin() {
  pinMode(PIN_STEER_RPWM, OUTPUT);
  pinMode(PIN_STEER_LPWM, OUTPUT);
  writeMotor(0);
  // D9/D10 = Timer1: Fast PWM 8 bit ~980 Hz cho giống Timer0 (D5/D6)
  TCCR1A = (TCCR1A & ~_BV(WGM11)) | _BV(WGM10);
  TCCR1B = (TCCR1B & ~_BV(WGM13)) | _BV(WGM12);
}

void steerUpdate(int16_t cmd, bool release, bool manual) {
  if (release) {
    writeMotor(0);  // nhả, không ghì vào cữ; giữ nguyên trạng thái đích
    return;
  }

  if (manual) {
    // LÁI TAY (jog): còn lệnh thì quay về hướng đó, hết lệnh thì dừng tại chỗ (giữ góc bằng ma sát).
    // Web phát xung 0,5 s mỗi lần bấm -> động cơ quay ~0,5 s; về giữa bằng cách bấm nút ngược lại.
    tgtState = 0;  // xóa trạng thái điều khiển vị trí để lần sau vào TỰ HÀNH bắt đầu sạch (giả định đã ở giữa)
    fromSide = 0;
    elapsed = 0;
    const int16_t duty = cmd > STEER_CMD_THRESH ? (int16_t)STEER_PWM_PCT
                       : (cmd < -(int16_t)STEER_CMD_THRESH ? -(int16_t)STEER_PWM_PCT : 0);
    writeMotor((int16_t)(duty * 2.55f));
    return;
  }

  // TỰ HÀNH — điều khiển VỊ TRÍ. Lệnh -> 1 trong 3 đích: hết phải (+1) / giữa (0) / hết trái (-1)
  const int8_t tgt = cmd > STEER_CMD_THRESH ? 1 : (cmd < -(int16_t)STEER_CMD_THRESH ? -1 : 0);
  if (tgt != tgtState) {
    if (tgtState != 0) fromSide = tgtState;  // ghi nhớ phía khóa vừa rời (để biết chiều về giữa)
    tgtState = tgt;
    elapsed = 0;
  } else if (elapsed < 60000) {
    elapsed += CONTROL_MS;
  }

  int16_t duty = 0;  // %
  if (tgt != 0) {
    // Đánh hết lái: chạy full về phía cữ suốt STEER_FULL_MS, sau đó ghì giữ
    const int16_t drive = elapsed < STEER_FULL_MS ? (int16_t)STEER_PWM_PCT : (int16_t)STEER_HOLD_PCT;
    duty = tgt > 0 ? drive : -drive;
  } else if (fromSide != 0 && elapsed < (uint32_t)STEER_FULL_MS / 2) {
    // Về giữa: chạy ngược phía đang khóa, đúng nửa hành trình rồi dừng
    duty = fromSide > 0 ? -(int16_t)STEER_PWM_PCT : (int16_t)STEER_PWM_PCT;
  } else {
    duty = 0;  // đã ở giữa (hoặc chưa biết phía khóa): nhả
  }

  writeMotor((int16_t)(duty * 2.55f));
}

int8_t steerPwmPct() { return (int32_t)pwmOut_ * 100 / 255; }

int8_t steerPosPct() { return (int8_t)(tgtState * 100); }  // vị trí đích thô (-100/0/+100)
