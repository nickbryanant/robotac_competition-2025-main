> Copied with permission from
> [oihv/fire-collector-bot](https://github.com/oihv/fire-collector-bot), with the full
> commit history. This is the STM32 firmware for our team's robot in ROBOTAC 2025.
> Contributors, as they appear in the history: Nikolas Tan (oihv), Stewart (yeboyuu),
> Samuel Alexander Setiawan, Justin, and Nick Bryan Anthony (ZekrBry). The path-planning
> simulator is in
> [robotac_competition-2025-simulator](https://github.com/nickbryanant/robotac_competition-2025-simulator).

# ROBOTAC 2025 robot firmware

Firmware for our fire-collecting robot for ROBOTAC 2025. The robot uses an
STM32F103C6 on a custom board, four mecanum wheels, a 7-sensor greyscale line
bar, and a CH452 keypad + display. It follows the line grid on the arena from
crossing to crossing, picks up 8 flames and puts them on the two high lookouts.

The route is planned on the robot itself, using the same C planner as the
[simulator](https://github.com/nickbryanant/robotac_competition-2025-simulator)
(where it's tested on all 450,450 possible flame layouts).

## Status

- Path planner (`User/algo.c`): done, same code as the simulator
- Match program (`User/main.c`): enter the layout on the keypad, plan, drive.
  Not tested on the real robot yet
- Grid moves (`User/movement.c`): forward/back with line following, strafing,
  turning. Tested on the PC with simulated sensors
- Claw and placing flames on the lookout: not written yet
  (`collectFlame()` and `placeFlame()` are empty)
- IR distance sensor: can't work as it's wired right now (see the hardware
  notes below)

## Running a match

1. Turn it on. The display shows `00`.
2. Type the layout on the keypad, 15 keys: row 1, then row 2, then row 3, each
   from column 0 to 4, same orientation as the simulator (start zone at the
   top). 0 = empty, 1 = blue, 2 = red. `*` deletes the last key.
3. Press `#` to plan and start. At the end the display shows `d` (done) or `E`
   (a move failed, or the layout isn't 4 blue + 4 red).
4. Press any key to enter the next layout.

## Building

Keil µVision: open `proj1.uvprojx` and build.

GCC / CMake (needs `arm-none-eabi-gcc`):

```bash
cmake -S . -B build && cmake --build build      # build/proj1.elf, .hex, .bin
```

It uses about 10 KB of the 32 KB flash and 3 KB of the 10 KB RAM. The stack is
2 KB because planning needs up to 784 bytes.

Tests for the movement and line-following code run on a PC, with fake sensors
and a fake clock:

```bash
cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
```

## Code layout

- `User/main.c`: match program (keypad input, planning, running the plan)
- `User/movement.c`: grid moves, running a plan, claw/lookout functions
- `User/algo.c`, `utils.c`, `definitions.h`: path planner (keep these the same
  as the simulator's `wasm/` folder)
- `Hardware/pid.c`: line sensors, line-following PID, crossing detection
- `Hardware/Motor.c`: drive motors (TIM1, TIM3) and servo setup (TIM2)
- `Hardware/Bsp.c`: board init, delays, software I2C, TT motor
- `Hardware/CH452.c`, `mpu6050.c`: keypad/display and IMU
- `tests/`: PC tests with stubbed hardware

## Changes in this copy

- The planner now actually runs on the robot. Before, the robot had an older
  prototype planner that wasn't in the Keil build and nothing called it, and
  `main()` just drove forward forever as a bench test. Now it uses the
  simulator's planner (shrunk to fit the chip: 192-byte plan buffers instead
  of 9 KB) and runs a full match.
- Moves don't stop before they start anymore. Every move starts on a line, and
  `moveRight`, `rotateCW` and `rotateCCW` saw that line and stopped right
  away. Now every move leaves its starting line first. `moveForward` stops at
  the next crossing again (its stop check was commented out).
- Every move gives up after 4 s if it can't find its line, and stops the
  motors.
- Motor timers: `TIM_OC1Init()` reads TIM1's complementary output settings,
  which were never set. With the partial remap those outputs share pins with
  TIM3's motor 1 and 2, so the structs now start from `TIM_OCStructInit()`
  with outputs off.
- Line following: no more divide by zero when no sensor sees the line, and
  the test-mat inversion is a setting (`INVERT_LINE_SENSORS` in `pid.h`).
- Build: CMake set the compiler after `project()`, missed `mpu6050.c`, and
  had a hard-coded GCC 14.2 path. The stack was 1 KB.

## Hardware notes (still to check on the robot)

- Strafing on a horizontal line: `moveForward` stops with the sensor bar on the
  crossing's horizontal line, so a sideways move might slide along that same
  line and never "leave" it. It will time out instead of running forever, but
  the bar may need to be moved off the line first.
- Turn direction: with every motor positive = forward, `motorCW()` turns the
  robot anticlockwise (seen from above). `TURN_LEFT`/`TURN_RIGHT` in
  `movement.c` follow that; swap them if `rotl` turns right.
- Map orientation for the keypad input needs checking on the robot.
- Motor 2 is commented as "soldered reversed" but isn't inverted in the code
  (motor 1 is).
- TIM2 is set up for both the claw servos (50 Hz) and the TT motor (~100 Hz),
  so whichever runs last wins.
- IR sensor: PA12 has no ADC input on the STM32F103 (`ADC_Channel_12` is PC2,
  which this 48-pin chip doesn't have), and the ADC1 clock is never enabled.
  It has to be moved to PA0-PA7 or PB0-PB1.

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
