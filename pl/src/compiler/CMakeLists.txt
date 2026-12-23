add_library(pl_compiler INTERFACE)
add_library(pl::compiler ALIAS pl_compiler)

target_link_libraries(pl_compiler INTERFACE
    pl::ir
    Boost::json
)

add_executable(derpy main.cpp)

target_link_libraries(derpy
    PRIVATE
    pl::compiler
    Boost::program_options
)
