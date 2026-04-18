#include "slim/vm/Value.h"
#include "slim/vm/GC.h"

#include <sstream>
#include <cmath>

namespace slim {
namespace vm {

double Value::toNumber() const {
    switch (type) {
        case ValueType::Int:    return static_cast<double>(intVal);
        case ValueType::Float:  return floatVal;
        case ValueType::Bool:   return boolVal ? 1.0 : 0.0;
        default: return 0.0;
    }
}

bool Value::toBool() const {
    switch (type) {
        case ValueType::Bool:   return boolVal;
        case ValueType::Int:    return intVal != 0;
        case ValueType::Float:  return floatVal != 0.0;
        case ValueType::String: return !stringVal.empty();
        case ValueType::Void:   return false;
        default: return true;
    }
}

std::string Value::toString() const {
    std::ostringstream ss;
    switch (type) {
        case ValueType::Void:   ss << "void"; break;
        case ValueType::Int:    ss << intVal; break;
        case ValueType::Float:  ss << floatVal; break;
        case ValueType::Bool:   ss << (boolVal ? "true" : "false"); break;
        case ValueType::String: ss << stringVal; break;
        case ValueType::Vec2:
            ss << "vec2(" << vec[0] << ", " << vec[1] << ")"; break;
        case ValueType::Vec3:
            ss << "vec3(" << vec[0] << ", " << vec[1] << ", " << vec[2] << ")"; break;
        case ValueType::Vec4:
            ss << "vec4(" << vec[0] << ", " << vec[1] << ", " << vec[2] << ", " << vec[3] << ")"; break;
        case ValueType::Mat4:
            ss << "mat4(...)"; break;
        case ValueType::Struct:
            ss << "struct{";
            if (fields) {
                bool first = true;
                for (auto& [k, v] : *fields) {
                    if (!first) ss << ", ";
                    ss << k << ": " << v.toString();
                    first = false;
                }
            }
            ss << "}";
            break;
        case ValueType::Array:
            ss << "[";
            if (elements) {
                for (size_t i = 0; i < elements->size(); i++) {
                    if (i > 0) ss << ", ";
                    ss << (*elements)[i].toString();
                }
            }
            ss << "]";
            break;
        case ValueType::Function:
            ss << "<function:" << functionName << ">"; break;
        case ValueType::NativeFunction:
            ss << "<native-function>"; break;
        case ValueType::Instance:
            ss << "<" << (gcObject ? gcObject->className : "?") << " instance>"; break;
    }
    return ss.str();
}

const char* valueTypeName(ValueType t) {
    switch (t) {
        case ValueType::Void:           return "void";
        case ValueType::Int:            return "int";
        case ValueType::Float:          return "float";
        case ValueType::Bool:           return "bool";
        case ValueType::String:         return "string";
        case ValueType::Vec2:           return "vec2";
        case ValueType::Vec3:           return "vec3";
        case ValueType::Vec4:           return "vec4";
        case ValueType::Mat4:           return "mat4";
        case ValueType::Struct:         return "struct";
        case ValueType::Array:          return "array";
        case ValueType::Function:       return "function";
        case ValueType::NativeFunction: return "native-function";
        case ValueType::Instance:       return "instance";
    }
    return "unknown";
}

} // namespace vm
} // namespace slim
