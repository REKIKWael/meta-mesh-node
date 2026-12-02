cmake_minimum_required(VERSION 3.22)
project(meshd VERSION 0.4.0 LANGUAGES CXX)

# C++20 strict, sans les extensions GNU
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 6.12 au minimum : la version figée dans build.sh (meta-qt6)
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Network)
# Réglages conseillés par Qt (moc automatique, dossiers d'installation standard)
qt_standard_project_setup()

qt_add_executable(meshd
    src/main.cpp
    src/config.cpp src/config.h
    src/heartbeat.cpp src/heartbeat.h
    src/identity.cpp src/identity.h
    src/message.cpp src/message.h
    src/peertable.cpp src/peertable.h
    src/signalwatcher.cpp src/signalwatcher.h
)
target_compile_definitions(meshd PRIVATE MESHD_VERSION="${PROJECT_VERSION}")
target_compile_options(meshd PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(meshd PRIVATE Qt6::Core Qt6::Network)

install(TARGETS meshd RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
