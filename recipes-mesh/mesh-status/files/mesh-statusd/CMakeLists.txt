cmake_minimum_required(VERSION 3.22)
project(mesh-statusd VERSION 1.0.0 LANGUAGES CXX)

# C++20 strict, sans les extensions GNU (comme meshd)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

# Qt 6.4 au minimum : testé avec Qt 6.4 (Ubuntu 24.04, tests sur le PC)
# et Qt 6.12 (image)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network)
qt_standard_project_setup()

# Logique sans socket ni processus, partagée par le démon et par les tests
qt_add_library(statuscore STATIC
    src/document.cpp src/document.h
    src/identity.cpp src/identity.h
    src/toolcache.cpp src/toolcache.h
)
target_include_directories(statuscore PUBLIC src)
target_link_libraries(statuscore PUBLIC Qt6::Core)

# Le démon : socket transmis par systemd, outils lancés avec QProcess
qt_add_executable(mesh-statusd
    src/main.cpp
    src/statusserver.cpp src/statusserver.h
    src/toolrunner.cpp src/toolrunner.h
)
target_compile_definitions(mesh-statusd PRIVATE STATUSD_VERSION="${PROJECT_VERSION}")
target_link_libraries(mesh-statusd PRIVATE statuscore Qt6::Network)

install(TARGETS mesh-statusd RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Tests unitaires (Qt Test) : cmake -DSTATUSD_TESTS=ON, puis ctest
option(STATUSD_TESTS "Compiler les tests unitaires" OFF)
if(STATUSD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
