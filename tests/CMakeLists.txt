# Host tests for the firmware's movement and line-following code.
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
cmake_minimum_required(VERSION 3.14)
project(FirmwareHostTests C)
set(CMAKE_C_STANDARD 99)
add_compile_options(-Wall -Wextra -UNDEBUG)

set(FW ${CMAKE_CURRENT_SOURCE_DIR}/..)

# pid.h includes "Bsp.h" with quotes, which finds the real header next to it
# first. Copy pid.c/pid.h next to the stubs so they pick up the stubs instead.
set(HW ${CMAKE_CURRENT_BINARY_DIR}/hw)
foreach(f pid.c pid.h)
  configure_file(${FW}/Hardware/${f} ${HW}/${f} COPYONLY)
endforeach()
foreach(f Bsp.h Motor.h)
  configure_file(stubs/${f} ${HW}/${f} COPYONLY)
endforeach()

add_executable(test_movement test_movement.c ${FW}/User/movement.c ${HW}/pid.c)
target_include_directories(test_movement PRIVATE ${HW} ${FW}/User)

enable_testing()
add_test(NAME test_movement COMMAND test_movement)
