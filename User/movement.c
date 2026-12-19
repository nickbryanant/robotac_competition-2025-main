#include "movement.h"
#include "Motor.h"

/*
 * Motor map
 *              HEAD
 *               ===
 * front left <= 1 4 => front right
 *  rear left <= 2 3 => rear right
 */

#define MOVE_TIMEOUT_MS 4000  // Give up on a move after this long without a line
#define CREEP_DIVISOR 4       // Approach the target line at rpm / 4

// Which rotate function turns the robot to its LEFT (anticlockwise seen from
// above)? With every motor positive = forward (as in motorForward), motorCW()
// drives the left wheels backward and the right wheels forward, which turns
// the robot to the left. Check on the robot: if `rotl` turns it right, swap
// these two lines.
#define TURN_LEFT(rpm) rotateCW(rpm)
#define TURN_RIGHT(rpm) rotateCCW(rpm)

#define DRIVE_RPM 200
#define STRAFE_RPM 200
#define TURN_RPM 150

// Waits ~1 ms (one control step) and counts it; true once the move has run
// longer than MOVE_TIMEOUT_MS. Every loop below uses it, so the robot can
// never keep driving forever looking for a line that isn't there.
static bool timedOut(uint16_t *elapsedMs) {
  delay_ms(1);
  return ++(*elapsedMs) > MOVE_TIMEOUT_MS;
}

static bool giveUp(void) {
  stopMotor();
  return false;
}

static bool anySensorOnLine(void) {
  readGreyscale();
  for (int i = 0; i < 7; i++) {
    if (sensor[i] == 0) return true;
  }
  return false;
}

// Line following while driving forward, steered by the PID correction
static void followLine(int rpm) {
  int correction = PID();
  Set_Motor1_RPM(rpm + correction);
  Set_Motor2_RPM(rpm + correction);
  Set_Motor3_RPM(rpm - correction);
  Set_Motor4_RPM(rpm - correction);
}

/*
 * Every move starts on a line, so each one first drives until the sensors
 * have left that line, and only then looks for the next one. Without that,
 * a move sees the line it is standing on and stops at once (moveRight and
 * both rotations used to; moveLeft already did it this way).
 */

// Forward to the next crossing (all seven sensors on the line)
bool moveForward(int rpm) {
  uint16_t ms = 0;
  while (FourLineCross()) {           // Leave the crossing we start on
    followLine(rpm);
    if (timedOut(&ms)) return giveUp();
  }
  while (!FourLineCross()) {          // Follow the line to the next one
    followLine(rpm);
    if (timedOut(&ms)) return giveUp();
  }
  stopMotor();
  return true;
}

bool moveBackward(int rpm) {
  uint16_t ms = 0;
  motorBackward(rpm);
  while (FourLineCross()) {
    if (timedOut(&ms)) return giveUp();
  }
  while (!FourLineCross()) {
    if (timedOut(&ms)) return giveUp();
  }
  stopMotor();
  return true;
}

// Strafe or turn until the next line is centred under the sensors
static bool toNextLine(void (*drive)(int), int rpm) {
  uint16_t ms = 0;
  drive(rpm);
  while (anySensorOnLine()) {         // Leave the starting line
    if (timedOut(&ms)) return giveUp();
  }
  delay_ms(50);
  while (1) {
    int status = LinePositionStatus();
    if (status == 1) drive(rpm / CREEP_DIVISOR);  // Line reached the side sensors: slow down
    else if (status == 2) break;                  // Line centred: arrived
    if (timedOut(&ms)) return giveUp();
  }
  stopMotor();
  return true;
}

bool moveLeft(int rpm) { return toNextLine(motorLeft, rpm); }
bool moveRight(int rpm) { return toNextLine(motorRight, rpm); }
bool rotateCW(int rpm) { return toNextLine(motorCW, rpm); }
bool rotateCCW(int rpm) { return toNextLine(motorCCW, rpm); }

// Flame handling -------------------------------------------------------------
// TODO(hardware): close the claw / run the intake once the flame is in front.
void collectFlame(void) {}

// TODO(hardware): lift a flame and drop it into high-lookout slot 0-3. The
// planner leaves the robot on the bottom row, facing the lookout.
void placeFlame(uint8_t slot) { (void)slot; }

// Plan execution -------------------------------------------------------------
bool runPlan(const BotInstruction *plan) {
  for (int i = 0; plan[i] != stop; i++) {
    bool ok = true;
    switch (plan[i]) {
    case movf: ok = moveForward(DRIVE_RPM); break;
    case movb: ok = moveBackward(DRIVE_RPM); break;
    case movl: ok = moveLeft(STRAFE_RPM); break;
    case movr: ok = moveRight(STRAFE_RPM); break;
    case rotl: ok = TURN_LEFT(TURN_RPM); break;
    case rotr: ok = TURN_RIGHT(TURN_RPM); break;
    case rotb: ok = TURN_RIGHT(TURN_RPM) && TURN_RIGHT(TURN_RPM); break;
    case take:                        // Drive into the flame's cell and pick it up
      ok = moveForward(DRIVE_RPM);
      if (ok) collectFlame();
      break;
    case puth0: case puth1: case puth2: case puth3:
      placeFlame((uint8_t)(plan[i] - puth0));
      break;
    default:
      ok = false;                     // Unknown instruction: stop rather than guess
      break;
    }
    if (!ok) {
      stopMotor();
      return false;
    }
  }
  stopMotor();
  return true;
}

// Motor directions -------------------------------------------------------------
void stopMotor(void) {
  Set_Motor1_RPM(0);
  Set_Motor2_RPM(0);
  Set_Motor3_RPM(0);
  Set_Motor4_RPM(0);
}

void motorForward(int rpm) {
  Set_Motor1_RPM(rpm);
  Set_Motor2_RPM(rpm);
  Set_Motor3_RPM(rpm);
  Set_Motor4_RPM(rpm);
}

void motorBackward(int rpm) {
  Set_Motor1_RPM(-rpm);
  Set_Motor2_RPM(-rpm);
  Set_Motor3_RPM(-rpm);
  Set_Motor4_RPM(-rpm);
}

void motorLeft(int rpm) {
  Set_Motor1_RPM(-rpm);
  Set_Motor2_RPM(rpm);
  Set_Motor3_RPM(-rpm);
  Set_Motor4_RPM(rpm);
}

void motorRight(int rpm) {
  Set_Motor1_RPM(rpm);
  Set_Motor2_RPM(-rpm);
  Set_Motor3_RPM(rpm);
  Set_Motor4_RPM(-rpm);
}

void motorCW(int rpm) {
  Set_Motor1_RPM(-rpm);
  Set_Motor2_RPM(-rpm);
  Set_Motor3_RPM(rpm);
  Set_Motor4_RPM(rpm);
}

void motorCCW(int rpm) {
  Set_Motor1_RPM(rpm);
  Set_Motor2_RPM(rpm);
  Set_Motor3_RPM(-rpm);
  Set_Motor4_RPM(-rpm);
}
