add_library(slim_backend_spirv OBJECT
    SPIRVBackend.cpp
)

target_link_libraries(slim_backend_spirv PUBLIC slim::plugin)
target_include_directories(slim_backend_spirv PUBLIC ${PROJECT_SOURCE_DIR}/include)

add_library(slim::backend::spirv ALIAS slim_backend_spirv)
