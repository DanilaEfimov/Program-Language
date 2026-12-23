add_library(plpp INTERFACE)
target_include_directories(plpp INTERFACE
    $CMAKE_CURRENT_SOURCE_DIR/../include
)
target_link_libraries(plpp PRIVATE)
enable_testing()

add_executable(plpp_test plpp_test.cpp)
add_executable(tokenizer_test tokenizer_test.cpp)
add_executable(parser_decl_test parser_decl_test.cpp)
add_executable(bnf_walker_test bnf_walker_test.cpp)
add_executable(bnf_test bnf_test.cpp)
add_executable(parser_operation_test parser_operation_test.cpp)

add_test(NAME plpp_test COMMAND plpp_test)
add_test(NAME tokenizer_test COMMAND tokenizer_test)

target_link_libraries(parser_decl_test
    PRIVATE
    pl::compiler
    GTest::gtest_main
)

target_link_libraries(parser_operation_test
    PRIVATE
    pl::compiler
    GTest::gtest_main
)

target_link_libraries(bnf_test
    PRIVATE
    pl::compiler
    GTest::gtest_main
)

target_link_libraries(bnf_walker_test
    PRIVATE
    pl::compiler
    GTest::gtest_main
)

target_link_libraries(tokenizer_test
    PRIVATE
    Boost::json
)

include(GoogleTest)

gtest_discover_tests(parser_decl_test)
gtest_discover_tests(bnf_test)
gtest_discover_tests(bnf_walker_test)
gtest_discover_tests(parser_operation_test)

