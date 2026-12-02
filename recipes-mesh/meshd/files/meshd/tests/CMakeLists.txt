# Tests unitaires de meshd (Qt Test), lancés par ctest
find_package(Qt6 REQUIRED COMPONENTS Test)

# Un exécutable de test par fichier tst_<nom>.cpp
function(meshd_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE meshdcore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

meshd_add_test(tst_config)
meshd_add_test(tst_message)
meshd_add_test(tst_peertable)
