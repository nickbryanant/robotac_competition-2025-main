#pragma once
#include <stdint.h>

// This planner is shared with the robot firmware (robotac_competition-2025-main, User/):
// keep the two copies identical. On the microcontroller there is no console,
// so diagnostic messages compile to nothing there.
#if defined(__arm__) && !defined(ALGO_LOG_ON_ARM)
#define ALGO_LOG(...) ((void)0)
#else
#include <stdio.h>
#define ALGO_LOG(...) printf(__VA_ARGS__)
#endif

// Constants
#define Q_SIZE 20
#define MAP_SIZE 5

// How many flames go on each high lookout. The robot fills two lookouts, so
// 4 places all 8 flames. 3 leaves two flames on the field (the earlier
// experiment); the high lookout has 4 slots, so 4 is the maximum.
#ifndef FLAMES_PER_LOOKOUT
#define FLAMES_PER_LOOKOUT 4
#endif

#define PHASES 6                               // Collection patterns per lookout
#define NUM_STRATEGIES (PHASES * PHASES)       // Pattern pairs tried (lookout 1, lookout 2)

// Upper bound on instructions for one strategy. The longest plan over every
// legal starting layout is 58 instructions (checked by test_exhaustive.c),
// so 96 leaves a wide margin.
#define MAX_INSTRUCTIONS 96

// Basic enums
typedef enum { Empty, Blue, Red } FlameColor;

typedef enum {
  // Move right, forward, left, back
  movr, movf, movl, movb,
  // Rotate to left, right, or back (180 degrees)
  rotl, rotr, rotb,
  // Take ore in the front grid
  take,
  // Put flame on HIGH lookout on index [0 - 3]
  puth0, puth1, puth2, puth3,
  stop,
} BotInstruction;

typedef enum { Right, Bottom, Left, Top } BotOrientation;

// Core data structures
typedef struct {
  int8_t x;
  int8_t y;
} Node;

typedef struct {
  Node arr[Q_SIZE];
  uint8_t size;
  uint8_t popIndex;
  uint8_t pushIndex;
} Queue, Stack;

typedef struct {
  uint8_t x;
  uint8_t y;
  BotOrientation orientation;
} Bot;
