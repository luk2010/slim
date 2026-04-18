add_library(slim_backend_glsl OBJECT
    GLSLBackend.cpp
)

target_link_libraries(slim_backend_glsl PUBLIC slim::plugin)
target_include_directories(slim_backend_glsl PUBLIC ${PROJECT_SOURCE_DIR}/include)

add_library(slim::backend::glsl ALIAS slim_backend_glsl)
