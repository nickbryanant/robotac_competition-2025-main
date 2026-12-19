/* Host tests for User/movement.c and Hardware/pid.c, using the real code with
 * stub hardware: a fake millisecond clock and line sensors that follow a
 * script ("from time t, the sensors read this"). */
#include "movement.h"
#include "Motor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// ---- fake hardware ----------------------------------------------------------
int motor_rpm[5];
void Set_Motor1_RPM(int rpm) { motor_rpm[1] = rpm; }
void Set_Motor2_RPM(int rpm) { motor_rpm[2] = rpm; }
void Set_Motor3_RPM(int rpm) { motor_rpm[3] = rpm; }
void Set_Motor4_RPM(int rpm) { motor_rpm[4] = rpm; }

static long now_ms;
void delay_ms(u16 ms) { now_ms += ms; }

// Sensor patterns: 7 characters, left to right, '#' = on the line, '.' = off.
typedef struct { long from_ms; const char *seen; } Step;
static const Step *script;
static int script_len;

u8 fake_sensor_raw(int i) {
  const char *seen = script[0].seen;
  for (int k = 0; k < script_len; k++)
    if (now_ms >= script[k].from_ms) seen = script[k].seen;
  // readGreyscale() inverts (INVERT_LINE_SENSORS), so on the line = raw 1
  return seen[i] == '#';
}

static void run_script(const Step *s, int n) {
  script = s; script_len = n; now_ms = 0;
  memset(motor_rpm, 0x7f, sizeof motor_rpm);
}

static int stopped(void) {
  return motor_rpm[1] == 0 && motor_rpm[2] == 0 && motor_rpm[3] == 0 && motor_rpm[4] == 0;
}

// ---- tests -------------------------------------------------------------------
static void strafe_leaves_the_starting_line_first(void) {
  // Centred on a line at the start; it slides off, then the next line arrives.
  const Step s[] = {{0, "..###.."}, {300, "......."}, {800, "##....."}, {900, "..###.."}};
  run_script(s, 4);
  assert(moveRight(200));
  assert(now_ms >= 900);   // used to stop at t = 0, still on the starting line
  assert(stopped());
  printf("ok  moveRight leaves its starting line, stops on the next (t=%ld ms)\n", now_ms);
}

static void rotation_leaves_the_starting_line_first(void) {
  const Step s[] = {{0, "..###.."}, {200, "......."}, {600, ".....##"}, {650, "..###.."}};
  run_script(s, 4);
  assert(rotateCW(150));
  assert(now_ms >= 650 && stopped());
  run_script(s, 4);
  assert(rotateCCW(150));
  assert(now_ms >= 650 && stopped());
  printf("ok  rotations leave their starting line, stop on the next\n");
}

static void forward_runs_crossing_to_crossing(void) {
  // On a crossing, then following the line, then the next crossing.
  const Step s[] = {{0, "#######"}, {150, "..###.."}, {1200, "#######"}};
  run_script(s, 3);
  assert(moveForward(200));
  assert(now_ms >= 1200 && stopped());
  printf("ok  moveForward drives from one crossing to the next (t=%ld ms)\n", now_ms);
}

static void forward_steers_toward_the_line(void) {
  // Line under the right-hand sensors: left wheels (1, 2) faster than right (3, 4).
  const Step s[] = {{0, "....###"}};
  run_script(s, 1);
  readGreyscale();
  int c = PID();
  assert(c > 0);
  printf("ok  PID steers toward a line on the right (correction %+d)\n", c);
}

static void lost_line_gives_no_correction(void) {
  const Step s[] = {{0, "......."}};
  run_script(s, 1);
  assert(PID() == 0);       // used to divide by zero
  printf("ok  PID with no line in sight returns 0\n");
}

static void moves_give_up_instead_of_driving_forever(void) {
  const Step never[] = {{0, "......."}};
  run_script(never, 1);
  assert(!moveRight(200));
  assert(stopped() && now_ms > 4000 && now_ms < 4100);
  const Step stuck_on_line[] = {{0, "#######"}};
  run_script(stuck_on_line, 1);
  assert(!moveLeft(200));   // e.g. strafing along a line that never clears
  assert(stopped());
  printf("ok  a move with no line to find stops after %ld ms\n", now_ms);
}

static void plan_stops_at_the_first_failed_move(void) {
  const Step never[] = {{0, "......."}};
  run_script(never, 1);
  const BotInstruction plan[] = {movr, movl, movf, stop};
  assert(!runPlan(plan));
  assert(stopped() && now_ms < 4100);   // only the first move was tried
  printf("ok  runPlan stops the robot at the first failed move\n");
}

static void plan_runs_to_completion(void) {
  // Every move sees: off any line briefly, then a centred line/crossing.
  const Step s[] = {{0, "......."}, {50, "#######"}};
  run_script(s, 2);
  const BotInstruction puts_only[] = {puth0, puth1, puth2, puth3, stop};
  assert(runPlan(puts_only) && stopped());
  printf("ok  runPlan completes and leaves the motors stopped\n");
}

int main(void) {
  strafe_leaves_the_starting_line_first();
  rotation_leaves_the_starting_line_first();
  forward_runs_crossing_to_crossing();
  forward_steers_toward_the_line();
  lost_line_gives_no_correction();
  moves_give_up_instead_of_driving_forever();
  plan_stops_at_the_first_failed_move();
  plan_runs_to_completion();
  printf("Movement tests passed\n");
  return 0;
}
