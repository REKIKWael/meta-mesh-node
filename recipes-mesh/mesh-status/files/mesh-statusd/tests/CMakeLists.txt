# Tests unitaires de mesh-statusd (Qt Test), lancés par ctest
find_package(Qt6 REQUIRED COMPONENTS Test)

function(statusd_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE statuscore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

statusd_add_test(tst_document)
statusd_add_test(tst_identity)
statusd_add_test(tst_toolcache)
