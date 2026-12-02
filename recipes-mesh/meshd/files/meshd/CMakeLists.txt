cmake_minimum_required(VERSION 3.22)
project(meshd VERSION 0.4.0 LANGUAGES CXX)

# C++20 strict, sans les extensions GNU
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

# Qt 6.4 au minimum : testé avec Qt 6.4 (Ubuntu 24.04, tests sur le PC)
# et Qt 6.12 (image, version figée dans build.sh)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network)
# Réglages conseillés par Qt (moc automatique, dossiers d'installation standard)
qt_standard_project_setup()

# Logique sans socket ni signal système, partagée par meshd et par les tests
qt_add_library(meshdcore STATIC
    src/config.cpp src/config.h
    src/identity.cpp src/identity.h
    src/message.cpp src/message.h
    src/peertable.cpp src/peertable.h
)
target_include_directories(meshdcore PUBLIC src)
target_link_libraries(meshdcore PUBLIC Qt6::Core Qt6::Network)

# Le démon : réseau (Heartbeat), signaux (SignalWatcher) et main()
qt_add_executable(meshd
    src/main.cpp
    src/heartbeat.cpp src/heartbeat.h
    src/signalwatcher.cpp src/signalwatcher.h
)
target_compile_definitions(meshd PRIVATE MESHD_VERSION="${PROJECT_VERSION}")
target_link_libraries(meshd PRIVATE meshdcore)

install(TARGETS meshd RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Tests unitaires (Qt Test) : cmake -DMESHD_TESTS=ON, puis ctest.
# Désactivés par défaut : la recette Yocto ne les compile pas.
option(MESHD_TESTS "Compiler les tests unitaires" OFF)
if(MESHD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
