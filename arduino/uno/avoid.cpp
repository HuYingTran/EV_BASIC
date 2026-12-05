// Thuật toán tránh vật cản phản xạ cho xe kiểu Ô TÔ (1 motor kéo 2 bánh sau + đánh lái 2 bánh trước).
// Cảm biến 3 sector: trái 30° / giữa / phải 30°.
// Khác xe lái vi sai: xe này KHÔNG quay tại chỗ được. Khi phía trước bị chặn thì LÙI lấy chỗ rồi
// VỪA TIẾN VỪA ĐÁNH HẾT LÁI về phía trống hơn (kiểu quay đầu nhiều lượt). Cơ cấu lái chỉ có 3 vị trí
// (hết trái / giữa / hết phải) nên mọi lệnh lái đều là đánh hết cỡ hoặc về giữa.
//   Máy trạng thái: Cruise -> Backup -> Pull -> (Cruise | lặp lại) ; quá MAX_RETRIES lần -> Stuck.
#include "avoid.h"

#include "config.h"

namespace {

enum class State : uint8_t { Cruise, Backup, Pull, Stuck };

State state = State::Cruise;
uint32_t since = 0;
int8_t turnDir = 1;  // +1: muốn chuyển hướng sang phải, -1: sang trái
uint8_t retries = 0;

void enter(State s, uint32_t now) {
  state = s;
  since = now;
}

int8_t freerSide(const Ranges& r) { return r.right >= r.left ? 1 : -1; }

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
      // Phía trước bị chặn (hoặc cả hai bên quá sát): xe không quay tại chỗ được -> lùi rồi đánh lái thoát
      if (r.center < D_BLOCK_MM || r.center <= D_BACKUP_MM ||
          (r.left <= D_BACKUP_MM && r.right <= D_BACKUP_MM)) {
        turnDir = freerSide(r);
        enter(State::Backup, now);
        return {0, 0};
      }
      if (dMin > D_CLEAR_MM) retries = 0;
      // Né vật bên hông: đánh hết lái về phía bên trống hơn (cơ cấu chỉ có 3 vị trí)
      int16_t steer = 0;
      if (r.left < D_SIDE_MM && r.left <= r.right) steer = AUTO_STEER_PCT;
      else if (r.right < D_SIDE_MM && r.right < r.left) steer = -(int16_t)AUTO_STEER_PCT;
      return {AUTO_CRUISE_PCT, steer};
    }

    case State::Backup:
      // Lùi lấy chỗ, đồng thời đánh lái ngược hướng đích để khi lùi, mũi xe đã chớm xoay về phía trống.
      // (Lùi + bánh lái trái làm mũi xe xoay sang phải, và ngược lại; đổi dấu nếu xe thật xoay ngược.)
      if (now - since >= BACKUP_MS) enter(State::Pull, now);
      return {-(int16_t)BACKUP_PCT, (int16_t)(-turnDir * (int16_t)AUTO_STEER_PCT)};

    case State::Pull: {
      // Vừa tiến chậm vừa đánh hết lái về phía trống. Lớp an toàn vẫn giới hạn tốc độ theo khoảng cách.
      // Chỉ thoát khi cả ba vùng đều thoáng, tránh vừa ra đã bị chặn lại.
      if (r.center >= D_CLEAR_MM && min(r.left, r.right) >= D_BLOCK_MM) {
        enter(State::Cruise, now);
        return {0, 0};
      }
      if (now - since >= TURN_MAX_MS) {
        if (++retries >= MAX_RETRIES) {
          enter(State::Stuck, now);
          return {0, 0};
        }
        turnDir = -turnDir;  // hướng này không thoát được, lùi rồi thử phía kia
        enter(State::Backup, now);
        return {0, 0};
      }
      return {(int16_t)AUTO_PULL_PCT, (int16_t)(turnDir * (int16_t)AUTO_STEER_PCT)};
    }

    case State::Stuck:
    default:
      return {0, 0};
  }
}
