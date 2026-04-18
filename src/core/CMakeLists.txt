add_library(slim_core STATIC
    Token.cpp
    Lexer.cpp
    Parser.cpp
    Diagnostics.cpp
    ASTVisitor.cpp
)

target_include_directories(slim_core PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(slim_core PUBLIC cxx_std_20)

add_library(slim::core ALIAS slim_core)
