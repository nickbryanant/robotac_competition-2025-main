> **About this copy.** Copied with permission from
> [oihv/fire-collector-bot](https://github.com/oihv/fire-collector-bot), with its full
> commit history. STM32 firmware for our team's robot in ROBOTAC 2025. Contributors, as
> they appear in the history: Nikolas Tan (oihv), Stewart (yeboyuu), Samuel Alexander Setiawan,
> Justin, and Nick Bryan Anthony (ZekrBry). The path-planning simulator is in
> [fire-collector-simulation](https://github.com/nickbryanant/fire-collector-simulation).

# Fire Collector Bot — firmware

Firmware for our ROBOTAC 2025 fire-collection robot: an STM32F103C6 on a custom
board, four mecanum wheels, a 7-sensor greyscale line bar, and a CH452 keypad
and display. The robot drives the arena's line grid from crossing to crossing,
picks up 8 flames and places them on two high lookouts.

The route is planned on the robot by the same C planner that the
[fire-collector-simulation](https://github.com/nickbryanant/fire-collector-simulation)
runs in the browser. There it is checked against every one of the 450,450
possible flame layouts.

## Status

| Part | State |
|---|---|
| Path planner (`User/algo.c`) | Shared with the simulator; tested on every layout there |
| Match program (`User/main.c`) | Keypad layout entry → plan → drive. **Not yet run on the robot** |
| Grid moves (`User/movement.c`) | Forward/back with line following, strafing, turning; host-tested with simulated sensors |
| Claw and lookout placing | Not written yet: `collectFlame()` and `placeFlame()` are empty |
| IR distance sensor | Can't work as wired (see below) |

## Running a match

1. Power on. The display shows `00`.
2. Type the layout on the keypad, 15 keys: row 1 first, then rows 2 and 3, each
   from column 0 to 4, in the same orientation as the simulator (start zone at
   the top). **0** empty, **1** blue, **2** red. **\*** deletes the last key.
3. Press **#** to plan and go. The display ends on **d** (done) or **E** (a move
   failed, or the layout isn't 4 blue + 4 red).
4. Any key to enter the next layout.

## Building

**Keil µVision:** open `proj1.uvprojx` and build. The planner files are now part
of the project.

**GCC / CMake** (needs `arm-none-eabi-gcc`):

```bash
cmake -S . -B build && cmake --build build      # build/proj1.elf, .hex, .bin
```

About 10 KB of the 32 KB flash and 3 KB of the 10 KB RAM. The stack is 2 KB:
planning needs up to 784 bytes of it.

**Host tests** for the movement and line-following code. They run the real
`movement.c` and `pid.c` with simulated sensors and a fake clock:

```bash
cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
```

## Code layout

| Path | |
|---|---|
| `User/main.c` | match program: keypad entry, planning, running the plan |
| `User/movement.c` | grid moves, plan executor, claw/lookout hooks |
| `User/algo.c`, `utils.c`, `definitions.h` | path planner (keep identical to the simulator's `wasm/`) |
| `Hardware/pid.c` | line sensors, line-following PID, crossing detection |
| `Hardware/Motor.c` | drive motors (TIM1, TIM3), servo setup (TIM2) |
| `Hardware/Bsp.c` | board init, delays, software I²C, TT motor |
| `Hardware/CH452.c`, `mpu6050.c` | keypad/display, IMU |
| `tests/` | host tests with stub hardware |

## Changes in this copy

- **The planner runs on the robot.** The robot had an older prototype planner
  that wasn't in the Keil build, and nothing called it. It now has the
  simulator's planner. That version scores the best possible result on every
  layout and was reworked to fit this chip (192-byte plan buffers instead of
  9 KB). `main()` used to drive forward forever as a bench test; it now runs a
  match.
- **Moves no longer stop before they start.** Every move begins on a line.
  `moveRight`, `rotateCW` and `rotateCCW` saw that line and stopped at once;
  only `moveLeft` drove off it first. All moves now leave the starting line
  before looking for the next one. `moveForward` stops at the next crossing
  again (its stop check had been commented out).
- **No move can run forever.** Each gives up after 4 s without finding its line,
  stops the motors, and the plan is abandoned.
- **Motor timer setup.** `TIM_OC1Init()` reads TIM1's complementary-output
  settings, which were left uninitialised. With the partial remap, those
  outputs share pins with TIM3's motor 1 and 2 channels. The structs now start
  from `TIM_OCStructInit()`, with outputs off until a speed is set.
- **Line following.** No divide by zero when no sensor sees the line, and the
  test-mat inversion is a named setting (`INVERT_LINE_SENSORS` in `pid.h`).
- **Build.** CMake set the compiler after `project()`, left out `mpu6050.c` (link
  error), and hard-coded a GCC 14.2 include path. The stack was 1 KB.

## Open hardware questions

Things the code can't settle without the robot:

- **Strafing on a horizontal line.** `moveForward` stops with the sensor bar on
  the crossing's horizontal line. A sideways move then slides along that same
  line, so "leave the starting line" may never happen. The move will now time
  out instead of running forever, but strafing may need the bar moved off the
  line first.
- **Turn direction.** With every motor positive = forward, `motorCW()` turns
  the robot *anticlockwise* seen from above. `TURN_LEFT`/`TURN_RIGHT` in
  `movement.c` follow that. Swap them if `rotl` turns the robot right.
- **Map orientation** for keypad entry (the planner's own note: check it on
  the robot).
- **Motor 2** is commented "soldered reversed" but isn't inverted in code;
  motor 1 is.
- **TIM2** is set up for both the claw servos (50 Hz) and the TT motor
  (~100 Hz). Whichever initialisation runs last wins.
- **IR sensor:** PA12 has no ADC input on the STM32F103 (`ADC_Channel_12` is
  PC2, which this 48-pin chip doesn't have), and ADC1's clock is never enabled.
  It needs rewiring to PA0–PA7 or PB0–PB1.

## Original to-do list

- [x] Moves 12v motor x 4
- [ ] 5v motor x2 (both uses pwm/TIM)
- [x] Moves servo
- [x] PID (proportional–integral–derivative controller) mechanism
- [x] Receive input from 7 pin grayscale sensor
- [ ] built in mpu6070 (accelorometernya, perlu banget nanti)
- [ ] how to convert accelerometer output to position
- [ ] low pass filter
- [x] receive flame location from CH4502
    - [x] Simple row by row input (with backspace and enter)
    - [ ] Map each button to the cell in the matrix, hit the button to increment

## Prerequisite Knowledge
GPIO (General Purpose Input Output) - [for setting pin high or low]

TIM (Timer) - [for controlling motor, servo]

ADC (Analog Digital Converter) - [for receiving sensor]

USART (Universal Synchronous Asynchronous Receiver Transmitter) - [for communicating with other device that uses USART bus]

CAN (Controller Area Network) - [for communicating with other device that uses CAN bus]

IT (Interrupt) - [for checking input all types of peripheral]

DMA (DIrect Memory Access) - [for optimizing data transfer all types of peripheral]
