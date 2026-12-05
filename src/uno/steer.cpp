// Đánh lái 2 bánh trước bằng 1 DC motor qua BTS7960 #2 (RPWM = lái phải, LPWM = lái trái).
// Cơ cấu chỉ có cữ cơ khí ở hai đầu (hết trái / hết phải), không có cảm biến góc:
//   - Vị trí `pos_` được ước lượng bằng thời gian: xoay hết cỡ (−1..+1) mất STEER_FULL_MS.
//     Khi chạm cữ, `pos_` bão hòa tại ±1 nên sai số không tích lũy ở hai đầu (tự hiệu chỉnh).
//   - Về GIỮA là vị trí duy nhất không có cữ, dựa hoàn toàn vào thời gian -> đo STEER_FULL_MS cho đúng.
// Điều khiển bang-bang 3 trạng thái: xoay về đích ở STEER_PWM_PCT, tới đích thì ghì vào cữ
// (STEER_HOLD_PCT) nếu đích là hết trái/phải, hoặc nhả (0) nếu đích là giữa.
#include "steer.h"

#include "config.h"

namespace {

constexpr float DT_S = CONTROL_MS / 1000.0f;
// Tốc độ đổi vị trí (đơn vị chuẩn hóa / s): hành trình 2.0 (−1..+1) hết trong STEER_FULL_MS
constexpr float POS_RATE = 2.0f / (STEER_FULL_MS / 1000.0f);

float pos_ = 0;       // vị trí ước lượng −1..+1 (+ = phải); khởi động giả định đã căn GIỮA
int16_t pwmOut_ = 0;  // -255..255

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

void steerUpdate(int16_t cmd, bool release) {
  if (release) {
    writeMotor(0);  // nhả, không ghì vào cữ; giữ nguyên ước lượng vị trí
    return;
  }

  // Lệnh -> 1 trong 3 đích: hết phải (+1) / giữa (0) / hết trái (−1)
  const float tgt = cmd > STEER_CMD_THRESH ? 1.0f : (cmd < -(int16_t)STEER_CMD_THRESH ? -1.0f : 0.0f);
  const float err = tgt - pos_;

  int16_t duty = 0;  // %
  if (fabsf(err) > STEER_TOL) {
    duty = err > 0 ? (int16_t)STEER_PWM_PCT : -(int16_t)STEER_PWM_PCT;  // xoay về phía đích
  } else if (tgt > 0.5f) {
    duty = (int16_t)STEER_HOLD_PCT;   // đã tới cữ phải: ghì giữ
  } else if (tgt < -0.5f) {
    duty = -(int16_t)STEER_HOLD_PCT;  // đã tới cữ trái: ghì giữ
  } else {
    duty = 0;  // ở giữa thì nhả
  }

  // Tích phân vị trí chỉ khi đang xoay nhanh (bỏ pha ghì để không trôi số); chạm cữ thì bão hòa ±1
  if (duty >= (int16_t)STEER_PWM_PCT) pos_ += POS_RATE * DT_S;
  else if (duty <= -(int16_t)STEER_PWM_PCT) pos_ -= POS_RATE * DT_S;
  pos_ = constrain(pos_, -1.0f, 1.0f);

  writeMotor((int16_t)(duty * 2.55f));
}

int8_t steerPwmPct() { return (int32_t)pwmOut_ * 100 / 255; }

int8_t steerPosPct() { return (int8_t)(pos_ * 100); }
