#include "slim/vm/GC.h"
#include "slim/vm/Value.h"

#include <algorithm>

namespace slim {
namespace vm {

// ─── GCObject ───────────────────────────────────────────────────────

void GCObject::mark() {
    if (marked) return; // avoid infinite loops on cycles
    marked = true;
    for (auto& [name, val] : fields) {
        if (val.type == ValueType::Instance && val.gcObject) {
            val.gcObject->mark();
        }
        // Also mark through arrays that might contain instances
        if (val.type == ValueType::Array && val.elements) {
            for (auto& elem : *val.elements) {
                if (elem.type == ValueType::Instance && elem.gcObject) {
                    elem.gcObject->mark();
                }
            }
        }
        // And structs
        if (val.type == ValueType::Struct && val.fields) {
            for (auto& [k, v] : *val.fields) {
                if (v.type == ValueType::Instance && v.gcObject) {
                    v.gcObject->mark();
                }
            }
        }
    }
}

// ─── GarbageCollector ───────────────────────────────────────────────

GarbageCollector::~GarbageCollector() {
    for (auto* obj : m_objects) {
        delete obj;
    }
    m_objects.clear();
    m_bytesAllocated = 0;
}

GCObject* GarbageCollector::allocate(const std::string& className) {
    auto* obj = new GCObject();
    obj->className = className;
    obj->marked = false;
    m_objects.push_back(obj);
    m_bytesAllocated += sizeof(GCObject);
    return obj;
}

void GarbageCollector::markValue(Value& val) {
    if (val.type == ValueType::Instance && val.gcObject) {
        val.gcObject->mark();
    }
    if (val.type == ValueType::Array && val.elements) {
        for (auto& elem : *val.elements) {
            markValue(elem);
        }
    }
    if (val.type == ValueType::Struct && val.fields) {
        for (auto& [k, v] : *val.fields) {
            markValue(v);
        }
    }
}

void GarbageCollector::sweep() {
    auto it = std::remove_if(m_objects.begin(), m_objects.end(),
        [this](GCObject* obj) {
            if (!obj->marked) {
                m_bytesAllocated -= sizeof(GCObject);
                delete obj;
                return true;
            }
            obj->marked = false; // reset for next cycle
            return false;
        });
    m_objects.erase(it, m_objects.end());
}

void GarbageCollector::collectGarbage(const std::vector<Value*>& roots) {
    // Mark phase: mark all objects reachable from roots
    for (auto* root : roots) {
        markValue(*root);
    }

    // Sweep phase: free unmarked objects
    sweep();
}

} // namespace vm
} // namespace slim
