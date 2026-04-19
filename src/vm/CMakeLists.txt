add_library(slim_vm STATIC
    Value.cpp
    VMContext.cpp
    IncludeResolver.cpp
    VM.cpp
    JIT.cpp
    GC.cpp
    StdLib.cpp
    FFI.cpp
)

# Link libffi for C interop
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFI REQUIRED libffi)
target_include_directories(slim_vm PRIVATE ${FFI_INCLUDE_DIRS})
target_link_libraries(slim_vm PRIVATE ${FFI_LIBRARIES})

target_include_directories(slim_vm PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(slim_vm PUBLIC slim::core)

target_compile_features(slim_vm PUBLIC cxx_std_20)

add_library(slim::vm ALIAS slim_vm)
