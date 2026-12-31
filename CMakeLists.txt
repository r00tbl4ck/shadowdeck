cmake_minimum_required(VERSION 3.20)
project(ShadowDeck VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets DBus Network Multimedia MultimediaWidgets)

add_library(chromadeck_core STATIC
    src/daemon.cpp
    src/keymap.cpp
    src/profiles.cpp
    src/razerclient.cpp
    src/inputengine.cpp)
target_include_directories(chromadeck_core PUBLIC src)
target_link_libraries(chromadeck_core PUBLIC Qt6::Widgets Qt6::DBus Qt6::Network)
target_compile_options(chromadeck_core PUBLIC -Wall -Wextra)

add_executable(shadowdeck
    src/main.cpp
    src/theme.cpp
    src/widgets.cpp
    src/preview.cpp
    src/camera.cpp
    src/mainwindow.cpp
    src/lightingpage.cpp
    src/keycolorpage.cpp
    src/bindingspage.cpp)
target_link_libraries(shadowdeck PRIVATE chromadeck_core Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets)

enable_testing()
add_executable(test_core tests/test_core.cpp)
target_link_libraries(test_core PRIVATE chromadeck_core)
add_test(NAME core COMMAND test_core)

install(TARGETS shadowdeck RUNTIME DESTINATION bin)
install(FILES packaging/shadowdeck.desktop DESTINATION share/applications)
