cmake_minimum_required(VERSION 3.21)

# THE version. One number, one place. The git tag is v<this>, the exe's file properties,
# QApplication::applicationVersion() and the installer's <Version> are all derived from it
# (build-installer.ps1 reads it back out of the built exe, so a build cannot claim a version
# the binary does not carry).
project(KidsMode VERSION 0.4 LANGUAGES CXX)

# project(VERSION 0.4) leaves PROJECT_VERSION_PATCH empty, so pad before using it: rc.exe
# rejects "FILEVERSION 0,4,,0" and IFW wants a dotted triple.
if(PROJECT_VERSION MATCHES "^[0-9]+\\.[0-9]+$")
    set(APP_VERSION "${PROJECT_VERSION}.0")
else()
    set(APP_VERSION "${PROJECT_VERSION}")
endif()
string(REPLACE "." "," APP_VERSION_QUAD "${APP_VERSION}")
configure_file(resources/version.rc.in ${CMAKE_CURRENT_BINARY_DIR}/version.rc @ONLY)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Widgets Test)
qt_standard_project_setup()

add_library(KidsModeCore STATIC
    src/sessiontimer.cpp
    src/sessiontimer.h
    src/policy.cpp
    src/policy.h
    src/state.cpp
    src/state.h
    src/pin.cpp
    src/pin.h
)
target_include_directories(KidsModeCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(KidsModeCore PUBLIC Qt6::Core Qt6::Network)

qt_add_executable(KidsMode WIN32
    resources/app.rc
    ${CMAKE_CURRENT_BINARY_DIR}/version.rc
    src/main.cpp
    src/appicon.cpp
    src/appicon.h
    src/sessioncontroller.cpp
    src/sessioncontroller.h
    src/launcherwindow.cpp
    src/launcherwindow.h
    src/hudwindow.cpp
    src/hudwindow.h
    src/settingsdialog.cpp
    src/settingsdialog.h
    src/logging.cpp
    src/logging.h
)
target_link_libraries(KidsMode PRIVATE KidsModeCore Qt6::Widgets shell32 comctl32)
target_compile_definitions(KidsMode PRIVATE KIDSMODE_VERSION="${APP_VERSION}")

enable_testing()

foreach(test_name tst_sessiontimer tst_policy tst_state tst_pin)
    qt_add_executable(${test_name} tests/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE KidsModeCore Qt6::Test)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
