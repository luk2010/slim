#pragma once

#include <string>

namespace slim {
namespace vm {

class VMContext;

/// Built-in standard library for the Slim language.
/// Registered as module "std" — use `import "std"` to access.
///
/// Provides:
///   std.print(args...)      — print values to stdout (no newline)
///   std.println(args...)    — print values to stdout with newline
///   std.alloc(size)         — allocate an array of `size` void elements
///   std.free(arr)           — clear an array (set length to 0)
///   std.sizeof(val)         — return length of an array or string
///   std.assert(cond, msg?)  — runtime assertion, aborts on false
class StdLib {
public:
    /// Register all std module functions into the given context.
    /// After this call, `import "std"` will be satisfied and
    /// functions like `std.print(...)` become available.
    static void registerAll(VMContext& ctx);
};

} // namespace vm
} // namespace slim
