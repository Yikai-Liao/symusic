#pragma once

#include <memory>
#include <mutex>
#include <new>
#include <unordered_map>
#include <utility>

#include <nanobind/nanobind.h>

#if defined(Py_GIL_DISABLED) && PY_VERSION_HEX < 0x030E00A5
// Free-threaded Python before 3.14a5 lacks PyUnstable_TryIncRef; use nanobind's helper.
extern bool nb_try_inc_ref(PyObject*) noexcept;
#endif

namespace symusic::py {

namespace nb = nanobind;

// Maps (raw_cpp_ptr, py_type_ptr) to a borrowed live wrapper so repeated lookups of the same
// underlying handle preserve Python `is` identity.
class WrapperCache {
public:
    using Key = std::pair<const void*, const void*>;

    static nb::object find(const Key& key) {
        std::lock_guard lock(mutex_);
        return find_locked(key);
    }

    static nb::object publish(const Key& key, nb::object wrapper) {
        auto entry = std::make_unique<Entry>(Entry{key, wrapper.ptr()});
        nb::keep_alive_cb(wrapper, entry.release(), [](void* payload) noexcept {
            const std::unique_ptr<Entry> entry(static_cast<Entry*>(payload));
            std::lock_guard              lock(mutex_);
            const auto                   it = wrappers_.find(entry->key);
            // Pointer check prevents a dying wrapper from erasing a newer wrapper for the same key.
            if (it != wrappers_.end() && it->second == entry->wrapper) { wrappers_.erase(it); }
        });

        std::lock_guard lock(mutex_);
        // Re-check under the lock in case another thread published for this key concurrently.
        if (auto existing = find_locked(key); existing.is_valid()) { return existing; }
        wrappers_.insert_or_assign(key, wrapper.ptr());
        return wrapper;
    }

private:
    struct Entry {
        Key       key;
        PyObject* wrapper;
    };

    struct Hash {
        std::size_t operator()(const Key& key) const noexcept {
            return std::hash<const void*>{}(key.first) ^ std::hash<const void*>{}(key.second);
        }
    };

    static nb::object find_locked(const Key& key) {
        const auto it = wrappers_.find(key);
        if (it == wrappers_.end()) { return {}; }
        PyObject* wrapper = it->second;
#if defined(Py_GIL_DISABLED) && PY_VERSION_HEX >= 0x030E00A5
        if (!PyUnstable_TryIncRef(wrapper)) { return {}; }
#elif defined(Py_GIL_DISABLED)
        if (!nb_try_inc_ref(wrapper)) { return {}; }
#else
        if (Py_REFCNT(wrapper) == 0) { return {}; }
        Py_INCREF(wrapper);
#endif
        return nb::steal(wrapper);
    }

    // Entries borrow live wrappers, and teardown removes an entry before its wrapper is freed.
    inline static std::mutex                               mutex_;
    inline static std::unordered_map<Key, PyObject*, Hash> wrappers_;
};

template<class Wrapper>
nb::typed<nb::object, Wrapper> wrap(Wrapper value, nb::pointer_and_handle<Wrapper> self = {}) {
    const WrapperCache::Key key{value.raw_ptr(), nb::type<Wrapper>().ptr()};
    if (self.h.is_valid()) {
        // __init__ / __setstate__ path: placement-construct into nanobind's pre-allocated instance.
        new (self.p) Wrapper(std::move(value));
        nb::inst_mark_ready(self.h);
        return WrapperCache::publish(key, nb::borrow(self.h));
    }
    if (auto existing = WrapperCache::find(key); existing.is_valid()) { return existing; }
    return WrapperCache::publish(key, nb::cast(std::move(value)));
}

template<class Wrapper>
void init_wrapper(nb::pointer_and_handle<Wrapper> self, Wrapper value) {
    static_cast<void>(wrap(std::move(value), self));
}

}   // namespace symusic::py
