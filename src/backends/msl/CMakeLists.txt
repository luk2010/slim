add_library(slim_backend_msl OBJECT
    MSLBackend.cpp
)

target_link_libraries(slim_backend_msl PUBLIC slim::plugin)
target_include_directories(slim_backend_msl PUBLIC ${PROJECT_SOURCE_DIR}/include)

add_library(slim::backend::msl ALIAS slim_backend_msl)
