add_executable(slim_tests test_main.cpp)

target_link_libraries(slim_tests PRIVATE
    slim::core
    slim::plugin
    slim::vm
    slim::backend::glsl
    slim::backend::hlsl
    slim::backend::msl
    slim::backend::spirv
    slim::backend::cpp
)

add_test(NAME slim_tests COMMAND slim_tests)
