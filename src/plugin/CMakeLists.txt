add_library(slim_plugin STATIC
    PluginRegistry.cpp
)

target_include_directories(slim_plugin PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(slim_plugin PUBLIC slim::core)
target_compile_features(slim_plugin PUBLIC cxx_std_20)

add_library(slim::plugin ALIAS slim_plugin)
