add_executable(slimc main.cpp)

target_link_libraries(slimc PRIVATE
    slim::core
    slim::plugin
    slim::vm
    slim::backend::glsl
    slim::backend::hlsl
    slim::backend::msl
    slim::backend::spirv
    slim::backend::cpp
)
