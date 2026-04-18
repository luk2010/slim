#include "slim/vm/StdLib.h"
#include "slim/vm/VMContext.h"
#include "slim/vm/Value.h"

#include <iostream>
#include <sstream>

namespace slim {
namespace vm {

void StdLib::registerAll(VMContext& ctx) {

    // ─── Console Output ─────────────────────────────────────────

    ctx.bindFunction("std.print", [](VMContext&, const std::vector<Value>& args) -> Value {
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) std::cout << " ";
            std::cout << args[i].toString();
        }
        std::cout.flush();
        return Value::makeVoid();
    });

    ctx.bindFunction("std.println", [](VMContext&, const std::vector<Value>& args) -> Value {
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) std::cout << " ";
            std::cout << args[i].toString();
        }
        std::cout << "\n";
        return Value::makeVoid();
    });

    // ─── Memory Allocation ──────────────────────────────────────

    ctx.bindFunction("std.alloc", [](VMContext& ctx, const std::vector<Value>& args) -> Value {
        if (args.empty()) {
            ctx.diagnostics().error({}, "std.alloc requires a size argument");
            return Value::makeVoid();
        }
        int64_t size = static_cast<int64_t>(args[0].toNumber());
        if (size < 0) {
            ctx.diagnostics().error({}, "std.alloc: size must be non-negative");
            return Value::makeVoid();
        }
        Value arr = Value::makeArray();
        arr.elements->resize(static_cast<size_t>(size), Value::makeVoid());
        return arr;
    });

    ctx.bindFunction("std.free", [](VMContext&, const std::vector<Value>& args) -> Value {
        if (!args.empty() && args[0].type == ValueType::Array && args[0].elements) {
            args[0].elements->clear();
        }
        return Value::makeVoid();
    });

    // ─── Introspection ──────────────────────────────────────────

    ctx.bindFunction("std.sizeof", [](VMContext&, const std::vector<Value>& args) -> Value {
        if (args.empty()) return Value::makeInt(0);
        auto& val = args[0];
        if (val.type == ValueType::Array && val.elements) {
            return Value::makeInt(static_cast<int64_t>(val.elements->size()));
        }
        if (val.type == ValueType::String) {
            return Value::makeInt(static_cast<int64_t>(val.stringVal.size()));
        }
        return Value::makeInt(0);
    });

    // ─── Assertions ─────────────────────────────────────────────

    ctx.bindFunction("std.assert", [](VMContext& ctx, const std::vector<Value>& args) -> Value {
        if (args.empty()) {
            ctx.diagnostics().error({}, "std.assert requires a condition argument");
            return Value::makeVoid();
        }
        if (!args[0].toBool()) {
            std::string msg = "assertion failed";
            if (args.size() > 1 && args[1].type == ValueType::String) {
                msg = args[1].stringVal;
            }
            ctx.diagnostics().error({}, msg);
        }
        return Value::makeVoid();
    });

    // Mark "std" as a built-in module so import "std" succeeds
    ctx.registerBuiltinModule("std");
}

} // namespace vm
} // namespace slim
