#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace slim {
namespace vm {

// Forward declaration — Value is defined in Value.h
struct Value;

/// A garbage-collected heap object representing a class instance.
///
/// All class instances live on the GC heap. Values hold a raw GCObject*
/// pointer, and the GarbageCollector owns the lifetime of every object.
/// A mark-and-sweep algorithm reclaims unreachable objects, including
/// those involved in reference cycles (e.g. parent↔child pointers).
struct GCObject {
    std::string className;
    std::unordered_map<std::string, Value> fields;

    bool marked = false;

    /// Mark this object and recursively mark all reachable objects.
    void mark();
};

/// Mark-and-sweep garbage collector for Slim class instances.
///
/// Usage:
///   GarbageCollector gc;
///   GCObject* obj = gc.allocate("Node");
///   obj->fields["value"] = Value::makeInt(42);
///   ...
///   gc.collectGarbage(roots);   // roots = all Values reachable from VM
///
class GarbageCollector {
public:
    GarbageCollector() = default;
    ~GarbageCollector();

    // Non-copyable, non-movable
    GarbageCollector(const GarbageCollector&) = delete;
    GarbageCollector& operator=(const GarbageCollector&) = delete;

    /// Allocate a new GC-managed object for the given class.
    GCObject* allocate(const std::string& className);

    /// Deep-copy a GCObject and all reachable Instance fields.
    /// Handles reference cycles: objects within the same copy graph
    /// are mapped to their copies so cycles are preserved correctly.
    GCObject* deepCopy(GCObject* src);

    /// Perform a full mark-and-sweep collection.
    /// @param roots  All root Values reachable from the VM (scopes, globals).
    void collectGarbage(const std::vector<Value*>& roots);

    /// Number of live objects on the heap.
    size_t objectCount() const { return m_objects.size(); }

    /// Number of bytes allocated (approximate).
    size_t bytesAllocated() const { return m_bytesAllocated; }

    /// Threshold (in object count) before automatic collection triggers.
    size_t gcThreshold = 256;

    /// Optional callback invoked on each object before it is freed during sweep.
    /// The VM sets this to call deinit chains on instances.
    std::function<void(GCObject*)> onSweep;

private:
    void markValue(Value& val);
    void sweep();

    /// Recursive deep-copy helper that tracks already-copied objects.
    GCObject* deepCopyImpl(GCObject* src, std::unordered_map<GCObject*, GCObject*>& copied);
    /// Deep-copy a Value, recursively copying Instance fields.
    Value deepCopyValue(Value& val, std::unordered_map<GCObject*, GCObject*>& copied);

    std::vector<GCObject*> m_objects;
    size_t m_bytesAllocated = 0;
};

} // namespace vm
} // namespace slim
