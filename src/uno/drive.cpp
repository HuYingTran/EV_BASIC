// Điều khiển 1 motor KÉO 2 bánh sau qua BTS7960 #1 (hai bánh sau trên cùng một trục, chung một tín hiệu).
// R_EN = L_EN luôn = 1, băm xung ở RPWM/LPWM:
//   Tiến: RPWM = PWM, LPWM = 0     Lùi: RPWM = 0, LPWM = PWM
//   Pha nghỉ / PWM = 0: RPWM = LPWM = 0 -> cả hai khóa dưới dẫn, động cơ nối ngắn -> hãm động năng.
//
//   - lệnh đã khởi động mềm `cmd_` (chỉ giới hạn tốc độ TĂNG, giảm thì theo ngay);
//   - tốc độ ước lượng `est_` theo mô hình bậc nhất của chương 2: est' = (v_xl − est) / τ,
//     v_xl là tốc độ xác lập ứng với độ rộng xung đang xuất (đã bù vùng chết nên v_xl = lệnh %).
// Khi est_ lớn hơn lệnh quá BRAKE_HYST_PCT (hoặc lệnh = 0) thì HÃM (PWM = 0) tới khi est_ về lệnh;
// mô hình cho thấy chỉ hạ độ rộng xung thì xe trôi rất chậm (τ ≈ 3,9 s).
#include "drive.h"

#include "config.h"

namespace {

// Tốc độ xác lập (theo % VMAX) khi hãm hoàn toàn (PWM = 0): giá trị âm "ảo" của mô hình tuyến tính
constexpr float BRAKE_SS_PCT = PWM_MIN_PCT * 100.0f / (100 - PWM_MIN_PCT);
constexpr float DT_S = CONTROL_MS / 1000.0f;

float cmd_ = 0;        // lệnh sau khởi động mềm, %
float est_ = 0;        // tốc độ ước lượng, % của VMAX_MMPS
bool braking_ = false;
int16_t pwmOut_ = 0;   // -255..255
int16_t speedMmps_ = 0;

void writeMotor(int16_t pwm) {
  pwm = constrain(pwm, -255, 255);
  pwmOut_ = pwm;
  if (pwm >= 0) {
    analogWrite(PIN_DRIVE_LPWM, 0);
    analogWrite(PIN_DRIVE_RPWM, pwm);
  } else {
    analogWrite(PIN_DRIVE_RPWM, 0);
    analogWrite(PIN_DRIVE_LPWM, -pwm);
  }
}

// Bù vùng chết: lệnh p % tốc độ -> độ rộng xung PWM_MIN + (100 − PWM_MIN)·p (tốc độ gần tuyến tính theo p)
float feedForward(float pct) {
  if (pct == 0) return 0;
  const float duty = PWM_MIN_PCT + (100 - PWM_MIN_PCT) * fabsf(pct) / 100.0f;
  return (pct > 0 ? duty : -duty) * 2.55f;
}

// Cập nhật lệnh khởi động mềm, quyết định hãm và tốc độ ước lượng. Trả về true nếu chu kỳ này phải hãm.
bool updateModel(float tgt) {
  // Khởi động mềm: chỉ hạn chế khi |lệnh| tăng hoặc đổi chiều
  const float step = SOFTSTART_PCT_PER_S * DT_S;
  if (fabsf(tgt) > fabsf(cmd_) || tgt * cmd_ < 0) {
    if (tgt * cmd_ < 0) cmd_ = 0;
    cmd_ = tgt > cmd_ ? min(cmd_ + step, tgt) : max(cmd_ - step, tgt);
  } else {
    cmd_ = tgt;
  }
  const float c = cmd_;
  const float e = est_;

  // Hãm khi tốc độ ước lượng vượt lệnh cùng chiều quá ngưỡng, khi lệnh = 0, hoặc khi đổi chiều
  const bool over = (e > 0 && (c <= 0 || e - c > BRAKE_HYST_PCT)) ||
                    (e < 0 && (c >= 0 || c - e > BRAKE_HYST_PCT));
  if (over) braking_ = true;
  if (braking_) {
    const float stopAt = e > 0 ? max(c, 0.0f) : min(c, 0.0f);
    est_ = e + ((e > 0 ? -BRAKE_SS_PCT : BRAKE_SS_PCT) - e) * DT_S / TAU_S;
    if ((e > 0 && est_ <= stopAt) || (e < 0 && est_ >= stopAt) || e == 0) {
      est_ = stopAt;
      braking_ = false;
    }
    return braking_;
  }
  est_ = e + (c - e) * DT_S / TAU_S;
  return false;
}

}  // namespace

void driveBegin() {
  pinMode(PIN_DRIVE_RPWM, OUTPUT);
  pinMode(PIN_DRIVE_LPWM, OUTPUT);
  writeMotor(0);
  pinMode(PIN_MOTOR_EN, OUTPUT);
  digitalWrite(PIN_MOTOR_EN, HIGH);
}

void driveUpdate(int16_t v, bool brake) {
  const float tgt = brake ? 0 : constrain(v, -100, 100);
  const bool brakeNow = updateModel(tgt);
  writeMotor(brakeNow ? 0 : feedForward(cmd_));
  speedMmps_ = est_ * VMAX_MMPS / 100.0f;  // không có encoder: dùng tốc độ ước lượng
}

int16_t driveSpeedMmps() { return speedMmps_; }

int8_t drivePwmPct() { return (int32_t)pwmOut_ * 100 / 255; }
