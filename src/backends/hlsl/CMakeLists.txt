add_library(slim_backend_hlsl OBJECT
    HLSLBackend.cpp
)

target_link_libraries(slim_backend_hlsl PUBLIC slim::plugin)
target_include_directories(slim_backend_hlsl PUBLIC ${PROJECT_SOURCE_DIR}/include)

add_library(slim::backend::hlsl ALIAS slim_backend_hlsl)
