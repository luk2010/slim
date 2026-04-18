add_library(slim_backend_cpp OBJECT
    CppBackend.cpp
)

target_link_libraries(slim_backend_cpp PUBLIC slim::plugin)
target_include_directories(slim_backend_cpp PUBLIC ${PROJECT_SOURCE_DIR}/include)

add_library(slim::backend::cpp ALIAS slim_backend_cpp)
