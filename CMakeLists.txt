cmake_minimum_required(VERSION 3.16)
project(MacBridge C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(MACBRIDGE_ENABLE_SANITIZERS "Enable ASan + UBSan for local test verification" OFF)

add_library(machoretarget STATIC
    Core/MachORetarget/src/mb_compat_db.c
    Core/MachORetarget/src/mb_macho_parser.c
    Core/MachORetarget/src/mb_retarget.c
    Core/MachORetarget/src/mb_verify.c
)
target_include_directories(machoretarget PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/MachORetarget/include
)
target_compile_options(machoretarget PRIVATE -Wall -Wextra -Werror)

add_library(machosign STATIC
    Core/MachOSign/src/mb_sha256.c
    Core/MachOSign/src/mb_codesign.c
)
target_include_directories(machosign PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/MachOSign/include
)
target_link_libraries(machosign PUBLIC machoretarget)
target_compile_options(machosign PRIVATE -Wall -Wextra -Werror)

add_executable(macbridge
    Tools/macbridge-cli/main.c
)
target_link_libraries(macbridge PRIVATE machosign machoretarget)
target_compile_options(macbridge PRIVATE -Wall -Wextra -Werror)

enable_testing()

add_executable(test_retarget
    Tests/test_retarget.c
)
target_link_libraries(test_retarget PRIVATE machoretarget)
target_include_directories(test_retarget PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Tests)
target_compile_options(test_retarget PRIVATE -Wall -Wextra -Werror)

add_executable(test_codesign
    Tests/test_codesign.c
)
target_link_libraries(test_codesign PRIVATE machosign machoretarget)
target_include_directories(test_codesign PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Tests)
target_compile_options(test_codesign PRIVATE -Wall -Wextra -Werror)

if(MACBRIDGE_ENABLE_SANITIZERS)
    foreach(tgt machoretarget machosign macbridge test_retarget test_codesign)
        target_compile_options(${tgt} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(${tgt} PRIVATE -fsanitize=address,undefined)
    endforeach()
endif()

add_test(NAME unit_retarget COMMAND test_retarget)
add_test(NAME unit_codesign COMMAND test_codesign)
