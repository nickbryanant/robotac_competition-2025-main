#ifndef __MOVEMENT_H
#define __MOVEMENT_H
#include "Bsp.h"
#include "definitions.h"
#include "pid.h"
#include <stdbool.h>

#define basespeed 50

// Grid moves: each drives from one line crossing to the next and returns
// false if it gave up (no line found before MOVE_TIMEOUT_MS).
bool moveForward(int rpm);
bool moveBackward(int rpm);
bool moveLeft(int rpm);
bool moveRight(int rpm);
bool rotateCW(int rpm);
bool rotateCCW(int rpm);
void stopMotor(void);

// Raw wheel patterns (no line sensing)
void motorForward(int rpm);
void motorBackward(int rpm);
void motorLeft(int rpm);
void motorRight(int rpm);
void motorCW(int rpm);
void motorCCW(int rpm);

// Carry out a plan from pathFind(), up to its `stop`. Returns false, with the
// motors stopped, if a move fails.
bool runPlan(const BotInstruction *plan);

// Flame handling. The claw and lookout mechanisms aren't in this codebase yet;
// these are where they go (see movement.c).
void collectFlame(void);
void placeFlame(uint8_t slot);

#endif
