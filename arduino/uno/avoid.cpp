// Thuật toán tránh vật cản cho xe kiểu Ô TÔ (1 motor kéo + đánh lái 2 bánh trước, lái 3 vị trí).
// Cảm biến 3 sector: trái 30° / giữa / phải 30°.
//
// Khi gặp vật chắn phía trước, xe chạy một CHUỖI CỐ ĐỊNH (không phụ thuộc bên nào trống):
//   1) Đánh lái HẾT TRÁI + LÙI       (trạng thái BackLeft, trong BACKUP_MS)
//   2) Đánh lái HẾT PHẢI + TIẾN      (trạng thái FwdRight, tới khi thoáng hoặc hết TURN_MAX_MS)
// Thoáng cả 3 hướng thì về Cruise; lặp lại quá MAX_RETRIES lần vẫn không thoát thì Stuck (báo kẹt).
// Khi chỉ có vật bên hông (phía trước còn thoáng) thì Cruise đánh lái né về bên trống hơn, không cần lùi.
#include "avoid.h"

#include "config.h"

namespace {

enum class State : uint8_t { Cruise, BackLeft, FwdRight, Stuck };

State state = State::Cruise;
uint32_t since = 0;
uint8_t retries = 0;

void enter(State s, uint32_t now) {
  state = s;
  since = now;
}

}  // namespace

void avoidReset() {
  state = State::Cruise;
  retries = 0;
}

bool avoidStuck() { return state == State::Stuck; }

Motion avoidStep(const Ranges& r, uint32_t now) {
  if (r.fault) return {0, 0};
  const uint16_t dMin = min(r.center, min(r.left, r.right));

  switch (state) {
    case State::Cruise: {
      // Gặp vật chắn phía trước (hoặc quá sát): bắt đầu chuỗi né cố định -> lái hết TRÁI + lùi
      if (r.center < D_BLOCK_MM || dMin <= D_BACKUP_MM) {
        enter(State::BackLeft, now);
        return {0, 0};
      }
      if (dMin > D_CLEAR_MM) retries = 0;
      // Chỉ có vật bên hông, phía trước còn thoáng: đánh lái né về bên trống hơn, vẫn chạy thẳng
      int16_t steer = 0;
      if (r.left < D_SIDE_MM && r.left <= r.right) steer = AUTO_STEER_PCT;        // vật bên trái -> lái phải
      else if (r.right < D_SIDE_MM && r.right < r.left) steer = -(int16_t)AUTO_STEER_PCT;  // vật phải -> lái trái
      return {AUTO_CRUISE_PCT, steer};
    }

    case State::BackLeft:
      // Bước 1: đánh lái HẾT TRÁI và LÙI trong BACKUP_MS
      if (now - since >= BACKUP_MS) enter(State::FwdRight, now);
      return {-(int16_t)BACKUP_PCT, -(int16_t)AUTO_STEER_PCT};

    case State::FwdRight: {
      // Bước 2: đánh lái HẾT PHẢI và TIẾN. Lớp an toàn vẫn giới hạn tốc độ theo khoảng cách.
      // Chỉ thoát khi cả ba hướng đều thoáng, tránh vừa ra đã bị chặn lại.
      if (r.center >= D_CLEAR_MM && min(r.left, r.right) >= D_BLOCK_MM) {
        enter(State::Cruise, now);
        return {0, 0};
      }
      if (now - since >= TURN_MAX_MS) {
        if (++retries >= MAX_RETRIES) {
          enter(State::Stuck, now);
          return {0, 0};
        }
        enter(State::BackLeft, now);  // chưa thoát: lặp lại chuỗi trái-lùi / phải-tiến
        return {0, 0};
      }
      return {(int16_t)AUTO_PULL_PCT, (int16_t)AUTO_STEER_PCT};
    }

    case State::Stuck:
    default:
      return {0, 0};
  }
}
