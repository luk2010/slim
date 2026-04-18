#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace slim {
namespace vm {

// Forward declarations
class VMContext;
struct GCObject;

/// The types a Slim runtime value can hold.
enum class ValueType {
    Void,
    Int,
    Float,
    Bool,
    String,
    Vec2,
    Vec3,
    Vec4,
    Mat4,
    Struct,
    Array,
    Function,       // A Slim function (AST-backed)
    NativeFunction, // A C++ native function bound into context
    Instance,       // A class instance (className + fields)
};

/// A runtime value in the Slim VM.
struct Value {
    ValueType type = ValueType::Void;

    // Scalar storage
    int64_t intVal = 0;
    double floatVal = 0.0;
    bool boolVal = false;
    std::string stringVal;

    // Vector/Matrix storage
    std::array<double, 4> vec = {0, 0, 0, 0};   // vec2/3/4
    std::array<double, 16> mat = {};              // mat4 (column-major)

    // Struct storage: field name -> value
    std::shared_ptr<std::unordered_map<std::string, Value>> fields;

    // Array storage
    std::shared_ptr<std::vector<Value>> elements;

    // Native function: takes args, returns a value
    using NativeFn = std::function<Value(VMContext&, const std::vector<Value>&)>;
    NativeFn nativeFn;

    // Slim function reference (name for lookup in the VM)
    std::string functionName;

    // GC-managed class instance (owned by GarbageCollector)
    GCObject* gcObject = nullptr;

    // ─── Constructors ───────────────────────────────────────────

    static Value makeVoid()                   { return Value{ValueType::Void}; }
    static Value makeInt(int64_t v)           { Value r; r.type = ValueType::Int; r.intVal = v; return r; }
    static Value makeFloat(double v)          { Value r; r.type = ValueType::Float; r.floatVal = v; return r; }
    static Value makeBool(bool v)             { Value r; r.type = ValueType::Bool; r.boolVal = v; return r; }
    static Value makeString(std::string v)    { Value r; r.type = ValueType::String; r.stringVal = std::move(v); return r; }

    static Value makeVec2(double x, double y) {
        Value r; r.type = ValueType::Vec2; r.vec = {x, y, 0, 0}; return r;
    }
    static Value makeVec3(double x, double y, double z) {
        Value r; r.type = ValueType::Vec3; r.vec = {x, y, z, 0}; return r;
    }
    static Value makeVec4(double x, double y, double z, double w) {
        Value r; r.type = ValueType::Vec4; r.vec = {x, y, z, w}; return r;
    }

    static Value makeStruct() {
        Value r;
        r.type = ValueType::Struct;
        r.fields = std::make_shared<std::unordered_map<std::string, Value>>();
        return r;
    }

    static Value makeArray() {
        Value r;
        r.type = ValueType::Array;
        r.elements = std::make_shared<std::vector<Value>>();
        return r;
    }

    static Value makeNativeFunction(NativeFn fn) {
        Value r;
        r.type = ValueType::NativeFunction;
        r.nativeFn = std::move(fn);
        return r;
    }

    static Value makeFunction(const std::string& name, const void* = nullptr) {
        Value r;
        r.type = ValueType::Function;
        r.functionName = name;
        return r;
    }

    static Value makeInstance(GCObject* obj) {
        Value r;
        r.type = ValueType::Instance;
        r.gcObject = obj;
        return r;
    }

    // ─── Conversions ────────────────────────────────────────────

    /// Coerce to double for arithmetic.
    double toNumber() const;

    /// Coerce to bool for conditionals.
    bool toBool() const;

    /// Human-readable representation.
    std::string toString() const;
};

const char* valueTypeName(ValueType t);

} // namespace vm
} // namespace slim
