cmake_minimum_required(VERSION 3.22)
project(meshview VERSION 0.1.0 LANGUAGES CXX)

# Écran de supervision du maillage, sur le PC (pas dans l'image des nœuds).
# C++20 strict, comme meshd et mesh-statusd.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

# Qt 6.4 : la version d'Ubuntu 24.04
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network Quick QuickControls2)
qt_standard_project_setup()

# Lecture et fusion des documents des nœuds : sans réseau ni affichage,
# partagées par l'écran et par les tests
qt_add_library(meshviewcore STATIC
    src/snapshot.cpp src/snapshot.h
    src/meshstate.cpp src/meshstate.h
)
target_include_directories(meshviewcore PUBLIC src)
target_link_libraries(meshviewcore PUBLIC Qt6::Core)

# Dialogue avec mesh-statusd (une connexion TCP par relevé), testé à part
qt_add_library(meshviewnet STATIC
    src/nodeclient.cpp src/nodeclient.h
)
target_include_directories(meshviewnet PUBLIC src)
target_link_libraries(meshviewnet PUBLIC Qt6::Network)

qt_add_executable(meshview
    src/main.cpp
    src/supervisor.cpp src/supervisor.h
)
# Qt 6.4 n'a pas loadFromModule : main.cpp charge qrc:/MeshView/qml/Main.qml
qt_add_qml_module(meshview
    URI MeshView
    VERSION 1.0
    QML_FILES qml/Main.qml qml/SynopticView.qml qml/NodesView.qml qml/SwitchView.qml qml/AlertsView.qml
)
target_compile_definitions(meshview PRIVATE MESHVIEW_VERSION="${PROJECT_VERSION}")
target_link_libraries(meshview PRIVATE meshviewcore meshviewnet Qt6::Quick Qt6::QuickControls2)

# Tests unitaires (Qt Test) : cmake -DMESHVIEW_TESTS=ON, puis ctest
option(MESHVIEW_TESTS "Compiler les tests unitaires" OFF)
if(MESHVIEW_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
