# Tests unitaires de meshview (Qt Test), lancés par ctest. Les documents réels
# relevés sur les nœuds sont dans data/echantillons.jsonl.
find_package(Qt6 REQUIRED COMPONENTS Test)

function(meshview_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE meshviewcore Qt6::Test)
    target_compile_definitions(${name} PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

meshview_add_test(tst_snapshot)
meshview_add_test(tst_meshstate)
meshview_add_test(tst_nodeclient)
target_link_libraries(tst_nodeclient PRIVATE meshviewnet)
