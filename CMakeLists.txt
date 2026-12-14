cmake_minimum_required(VERSION 3.21)
project(CircuitRelay VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Network Widgets Multimedia)

add_library(relay_core src/cards.cpp src/match.cpp src/store.cpp)
target_include_directories(relay_core PUBLIC src)
target_link_libraries(relay_core PUBLIC Qt6::Core Qt6::Network)

add_library(relay_widgets src/window.cpp src/arena.cpp src/art.cpp src/audio.cpp)
target_link_libraries(relay_widgets PUBLIC relay_core Qt6::Gui Qt6::Widgets Qt6::Multimedia)

qt_add_resources(relay_art assets/relay.qrc)
add_executable(circuit_relay WIN32 src/main.cpp ${relay_art})
target_link_libraries(circuit_relay PRIVATE relay_widgets)

add_executable(circuit_relay_cli src/cli.cpp)
target_link_libraries(circuit_relay_cli PRIVATE relay_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(relay_tests tests/core_tests.cpp)
    target_link_libraries(relay_tests PRIVATE relay_core)
    add_test(NAME relay_core COMMAND relay_tests)

    add_executable(relay_gui_smoke tests/gui_smoke.cpp ${relay_art})
    target_link_libraries(relay_gui_smoke PRIVATE relay_widgets)
    add_test(NAME relay_gui COMMAND relay_gui_smoke)
    set_tests_properties(relay_gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)
endif()
