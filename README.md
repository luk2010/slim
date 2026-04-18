# Slim

**Slim** is a multipurpose language designed to be easy, fast, and compilable to multiple targets:

- **Shader languages**: GLSL, SPIR-V, MSL (Metal), HLSL
- **System languages**: C++

Write once in Slim, then emit to any supported backend. The compiler parses Slim source into an AST, which is then processed by pluggable backend modules.

## Architecture

```
┌─────────────┐    ┌────────┐    ┌────────┐    ┌──────────────────┐
│ Source (.slim)│───▶│ Lexer  │───▶│ Parser │───▶│       AST        │
└─────────────┘    └────────┘    └────────┘    └────────┬─────────┘
                                                        │
                                           ┌────────────┼────────────┐
                                           ▼            ▼            ▼
                                       ┌──────┐   ┌──────────┐  ┌──────┐
                                       │ GLSL │   │  SPIR-V  │  │ C++  │
                                       └──────┘   └──────────┘  └──────┘
                                       ┌──────┐   ┌──────────┐
                                       │ HLSL │   │   MSL    │
                                       └──────┘   └──────────┘
```

### Project Layout

```
slim/
├── include/slim/
│   ├── core/           # Token, Lexer, Parser, AST, ASTVisitor, Diagnostics
│   ├── plugin/         # Backend interface and PluginRegistry
│   └── backends/       # Backend headers (GLSL, HLSL, MSL, SPIR-V, C++)
├── src/
│   ├── core/           # Core library implementation
│   ├── plugin/         # Plugin registry implementation
│   ├── backends/       # Backend implementations (each in its own directory)
│   └── cli/            # slimc command-line driver
├── tests/              # Test suite
├── examples/           # Example .slim files
└── CMakeLists.txt      # Root build file
```

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Build Options

| Option | Default | Description |
|---|---|---|
| `SLIM_BUILD_TESTS` | `ON` | Build the test suite |
| `SLIM_BUILD_BACKENDS` | `ON` | Build all backend modules |
| `SLIM_BUILD_CLI` | `ON` | Build the `slimc` CLI tool |

## Usage

```bash
# Compile a Slim shader to GLSL
./build/bin/slimc examples/shader.slim --backend glsl -o output.glsl

# Compile to Metal
./build/bin/slimc examples/shader.slim --backend msl -o output.metal

# Compile to C++
./build/bin/slimc examples/program.slim --backend cpp -o output.cpp

# Compile to HLSL
./build/bin/slimc examples/shader.slim --backend hlsl -o output.hlsl

# List available backends
./build/bin/slimc --list-backends
```

## Language Overview

### Types

| Slim Type | Description |
|---|---|
| `int` | 32-bit integer |
| `float` | 32-bit float |
| `bool` | Boolean |
| `string` | String (C++ backend only) |
| `vec2`, `vec3`, `vec4` | Float vectors |
| `mat2`, `mat3`, `mat4` | Float matrices |
| `void` | No return value |

### Functions

```slim
func add(a: int, b: int) -> int {
    return a + b;
}
```

### Structs

```slim
struct Vertex {
    position: vec3;
    color: vec4;
}
```

### Attributes

Shader stage attributes mark entry points:

```slim
@vertex
func vertexMain() -> vec4 { ... }

@fragment
func fragmentMain() -> vec4 { ... }

@compute
func computeMain() { ... }
```

### Parameter Qualifiers

```slim
func process(in data: vec4, out result: vec4, uniform mvp: mat4) { ... }
```

### Modules

```slim
module math {
    func lerp(a: float, b: float, t: float) -> float {
        return a + (b - a) * t;
    }
}
```

## Extending Slim

Backends are registered as plugins. To add a new backend:

1. Create a class inheriting from `Backend` and `ast::ASTVisitor`
2. Implement the `emit()` method
3. Use `SLIM_REGISTER_BACKEND("name", YourBackend)` for auto-registration
4. Add a CMake target and link against `slim::plugin`

```cpp
#include "slim/plugin/Backend.h"
#include "slim/plugin/PluginRegistry.h"
#include "slim/core/ASTVisitor.h"

class MyBackend : public slim::Backend, private slim::ast::ASTVisitor {
public:
    const char* name() const override { return "MyLang"; }
    const char* fileExtension() const override { return ".mylang"; }
    bool emit(const slim::ast::TranslationUnit& unit, std::ostream& out) override {
        // Walk the AST and emit your target language
        return true;
    }
};

SLIM_REGISTER_BACKEND("mylang", MyBackend);
```

## Running Tests

```bash
cmake --build build
cd build && ctest --output-on-failure
```

## License

MIT
