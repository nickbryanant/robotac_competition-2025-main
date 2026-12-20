#include "Bsp.h"
#include "CH452.h"
#include "algo.h"
#include "movement.h"

/*
 * Match program
 *  1. Type in the flame layout on the CH452 keypad.
 *  2. pathFind() plans the run (the same planner as robotac_competition-2025-simulator).
 *  3. runPlan() drives it, one grid move at a time.
 *
 * Not yet tested on the robot: see the README.
 */

#define KEY_NONE 16    // CH452_GetKey(): nothing pressed
#define KEY_DELETE 14  // '*'
#define KEY_START 15   // '#'
#define SHOW_DONE 0x0D // "d"
#define SHOW_ERROR 0x0E // "E"

// Static so they live in RAM, not on the stack
static FlameColor map[MAP_SIZE * MAP_SIZE];
static BotInstruction plan[MAX_INSTRUCTIONS + 1];

// Wait for one key press and its release
static uint8_t waitKey(void) {
  uint8_t key;
  while ((key = CH452_GetKey()) == KEY_NONE) delay_ms(10);
  delay_ms(20);  // debounce
  while (CH452_GetKey() != KEY_NONE) delay_ms(10);
  delay_ms(20);
  return key;
}

/*
 * Flames can only be in rows 1-3, so the layout is 15 keys: row 1 first,
 * each row from column 0 to 4, in the same orientation as the simulator
 * (start zone at the top, lookouts at the bottom). 0 = empty, 1 = blue,
 * 2 = red. '*' deletes the last entry, '#' starts once all 15 are in.
 * Display: digits 0-1 count the entries, digit 7 shows the last one.
 */
static void enterMap(void) {
  int n = 0;
  for (int i = 0; i < MAP_SIZE * MAP_SIZE; i++) map[i] = Empty;
  CH452_Clear();
  while (1) {
    CH452_SetDigit(0, (u8)(n / 10));
    CH452_SetDigit(1, (u8)(n % 10));
    uint8_t key = waitKey();
    if (key == KEY_DELETE && n > 0) {
      n--;
      map[(n % 5) * MAP_SIZE + 1 + n / 5] = Empty;
    } else if (key == KEY_START && n == 15) {
      return;
    } else if (n < 15 && key <= Red) {
      map[(n % 5) * MAP_SIZE + 1 + n / 5] = (FlameColor)key;  // 0/1/2 = Empty/Blue/Red
      CH452_SetDigit(7, key);
      n++;
    }
  }
}

int main(void) {
  BSP_Init();
  stopMotor();

  while (1) {
    enterMap();
    pathFind(plan, map);
    if (plan[0] == stop) {        // No plan: wrong layout (needs 4 blue + 4 red)
      CH452_SetDigit(7, SHOW_ERROR);
      waitKey();
      continue;
    }
    CH452_Clear();
    bool ok = runPlan(plan);
    CH452_SetDigit(7, ok ? SHOW_DONE : SHOW_ERROR);
    waitKey();                    // Any key: enter the next layout
  }
}
