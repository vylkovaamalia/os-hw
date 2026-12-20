cmake_minimum_required(VERSION 3.15)
project(bridge LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
find_package(Threads REQUIRED)
option(BRIDGE_SANITIZE "Enable AddressSanitizer and UBSan" OFF)

set(BRIDGE_SOURCES
    src/main.c
    src/config.c
    src/sync.c
    src/operator.c
    src/mechanism.c
    src/transport.c
    src/sim.c
)

foreach(target bridge bridge_cond)
    add_executable(${target} ${BRIDGE_SOURCES})
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_link_libraries(${target} PRIVATE Threads::Threads m)
    if(BRIDGE_SANITIZE)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined -no-pie)
    endif()
endforeach()
target_compile_definitions(bridge_cond PRIVATE USE_COND)
add_custom_target(run COMMAND bridge DEPENDS bridge USES_TERMINAL)
add_custom_target(clean-log COMMAND ${CMAKE_COMMAND} -E remove -f sim.log)
