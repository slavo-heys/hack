cmake_minimum_required(VERSION 3.16)
project(qt_wifi_scanner LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Enable AUTOMOC/AUTOUIC so Q_OBJECT gets moc'ed automatically
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

add_executable(qt_wifi_scanner
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
)

# Try to find Qt6, fall back to Qt5 if needed
find_package(Qt6 COMPONENTS Widgets PrintSupport QUIET)
if (Qt6_FOUND)
    set(QT_LIB Qt6::Widgets Qt6::PrintSupport)
else()
    find_package(Qt5 COMPONENTS Widgets PrintSupport QUIET)
    if (Qt5_FOUND)
        set(QT_LIB Qt5::Widgets Qt5::PrintSupport)
    endif()
endif()

if (NOT DEFINED QT_LIB)
    message(FATAL_ERROR "Qt6 or Qt5 not found. Install Qt dev packages or set CMAKE_PREFIX_PATH to your Qt installation (e.g. -DCMAKE_PREFIX_PATH=/opt/Qt/6.5.2/gcc_64/lib/cmake).")
endif()

target_link_libraries(qt_wifi_scanner PRIVATE ${QT_LIB})
