#include "binding_registration.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <new>
#include <numeric>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include <nanobind/stl/tuple.h>

#include "deepcopy.h"
#include "numpy_io.h"
#include "repr.h"
#include "unit_value.h"
#include "zpp_pickle.h"

namespace symusic::py {

namespace {

// Normalize a Python integer index against `size`, raising IndexError if out of bounds.
[[nodiscard]] inline std::size_t wrap_index(Py_ssize_t index, const std::size_t size) {
    const auto ssize = static_cast<Py_ssize_t>(size);
    if (index < 0) { index += ssize; }
    if (index < 0 || index >= ssize) { throw nb::index_error("list index out of range"); }
    return static_cast<std::size_t>(index);
}

// Clamp a Python insert/slice boundary index into [0, size].
[[nodiscard]] inline std::size_t clamp_index(Py_ssize_t index, const std::size_t size) {
    const auto ssize = static_cast<Py_ssize_t>(size);
    if (index < 0) { index += ssize; }
    if (index < 0) { return 0; }
    if (index > ssize) { return size; }
    return static_cast<std::size_t>(index);
}

// Convert a Python slice into a normalized pyvec::Slice. Empty slices clamp `start` into [0, size]
// because nb::slice::compute can leave `start` out of bounds for slice assignment insertion points.
[[nodiscard]] inline pyvec::Slice normalize_slice(
    const nb::slice& py_slice, const std::size_t size
) {
    auto [start, stop, step, length] = py_slice.compute(size);
    return pyvec::Slice{
        static_cast<std::size_t>(length == 0 ? clamp_index(start, size) : start),
        static_cast<std::size_t>(length),
        static_cast<std::ptrdiff_t>(step)
    };
}

template<typename ListValue>
void bind_list_iterator(nb::class_<ListValue>& parent) {
    parent
        .def(
            "__iter__",
            [](nb::handle self) {
                // The sequence iterator uses the same indexing path as direct access.
                auto* iterator = PySeqIter_New(self.ptr());
                if (!iterator) { nb::raise_python_error(); }
                return nb::steal<nb::object>(iterator);
            },
            "Return a forward iterator over the list."
        )
        .def(
            "__reversed__",
            [](nb::handle self) {
                return nb::module_::import_("collections.abc")
                    .attr("Sequence")
                    .attr("__reversed__")(self);
            },
            "Return a reverse iterator over the list."
        );
}

// Evaluate Python key(item) once per slot under a reentrancy guard, then sort or check order.
template<typename Elem>
void sort_with_py_key(PyVec<Elem>& list, const nb::object& key_fn, const bool reverse) {
    const std::size_t n = list.size();
    if (n < 2) {
        // Still invoke key_fn on 1-element lists to match Python list.sort(key=...) semantics.
        if (n == 1) {
            ReentrancyGuard guard(&list);
            using Wrapper = WrapperForT<Elem>;
            static_cast<void>(key_fn(wrap(Wrapper(list.at_shared(0)))));
        }
        return;
    }

    ReentrancyGuard guard(&list);
    using Wrapper = WrapperForT<Elem>;
    vec<nb::object> keys;
    keys.reserve(n);
    for (shared<Elem> h : list.handles()) { keys.push_back(key_fn(wrap(Wrapper(std::move(h))))); }

    vec<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](const std::size_t a, const std::size_t b) {
        const nb::object& lhs = reverse ? keys[b] : keys[a];
        const nb::object& rhs = reverse ? keys[a] : keys[b];
        const int         cmp = PyObject_RichCompareBool(lhs.ptr(), rhs.ptr(), Py_LT);
        if (cmp < 0) { nb::raise_python_error(); }
        return cmp != 0;
    });
    list.permute(order);
}

template<typename Elem>
[[nodiscard]] bool is_sorted_with_py_key(
    PyVec<Elem>& list, const nb::object& key_fn, const bool reverse
) {
    const std::size_t n = list.size();
    if (n == 0) { return true; }
    ReentrancyGuard guard(&list);
    using Wrapper   = WrapperForT<Elem>;
    nb::object prev = key_fn(wrap(Wrapper(list.at_shared(0))));
    for (std::size_t i = 1; i < n; ++i) {
        nb::object cur = key_fn(wrap(Wrapper(list.at_shared(i))));
        const int  cmp = PyObject_RichCompareBool(
            reverse ? prev.ptr() : cur.ptr(), reverse ? cur.ptr() : prev.ptr(), Py_LT
        );
        if (cmp < 0) { nb::raise_python_error(); }
        if (cmp != 0) { return false; }
        prev = std::move(cur);
    }
    return true;
}

template<typename Elem>
[[nodiscard]] shared<PyVec<Elem>> filter_shared_list(PyVec<Elem>& list, const nb::callable& pred) {
    static_cast<void>(list.try_flatten());
    ReentrancyGuard guard(&list);
    using Wrapper = WrapperForT<Elem>;
    vec<shared<Elem>> kept;
    for (shared<Elem> h : list.handles()) {
        nb::object res = pred(wrap(Wrapper(h)));
        const int  ok  = PyObject_IsTrue(res.ptr());
        if (ok < 0) { nb::raise_python_error(); }
        if (ok != 0) { kept.push_back(std::move(h)); }
    }
    auto out = make_empty_pyvec<Elem>();
    if (!kept.empty()) { out->extend_shared(std::span<const shared<Elem>>(kept)); }
    return out;
}

template<typename ListValue, typename Elem>
void collect_handles_from_iterable(
    nb::handle source, vec<shared<Elem>>& out_handles, shared<PyVec<Elem>>& fast_other
) {
    if (nb::isinstance<ListValue>(source)) {
        const auto& other_val = nb::cast<const ListValue&>(source);
        if constexpr (std::same_as<ListValue, EventListValue>) {
            fast_other = other_val.template get<Elem>();
        } else {
            fast_other = other_val.template get<typename Elem::ttype>();
        }
        return;
    }
    using Wrapper = WrapperForT<Elem>;
    using T       = typename Elem::ttype;
    for (nb::handle item : nb::cast<nb::iterable>(source)) {
        if (!nb::isinstance<Wrapper>(item)) {
            throw nb::type_error("Invalid item type for this list");
        }
        out_handles.push_back(nb::cast<const Wrapper&>(item).template get<T>());
    }
}

template<class E>
auto matches_item(nb::handle item) {
    using Wrapper      = WrapperForT<E>;
    const auto* handle = nb::isinstance<Wrapper>(item) ?
                             nb::cast<const Wrapper&>(item).template find<typename E::ttype>() :
                             nullptr;
    const E*    target = handle ? handle->get() : nullptr;
    return [target](const E& element) {
        // Check identity before value equality (matches Python `in` semantics, even for NaN).
        return target && (std::addressof(element) == target || element == *target);
    };
}

template<class E>
std::size_t find_item_index(
    const PyVec<E>& list, nb::handle item, std::size_t first, std::size_t last
) {
    auto match = matches_item<E>(item);
    for (auto i = first; i < last; ++i) {
        if (match(list[i])) { return i; }
    }
    throw std::invalid_argument("item is not in list");
}

template<class ListValue>
void extend_list(const ListValue& list, nb::handle items) {
    list.visit([&](const auto& ptr) {
        ReentrancyRegistry::check_not_locked(ptr.get());
        using E = ElementOf<decltype(ptr)>;
        vec<shared<E>>   handles;
        shared<PyVec<E>> other;
        collect_handles_from_iterable<ListValue, E>(items, handles, other);
        if (other) {
            ptr->extend_shared(*other);
        } else {
            ptr->extend_shared(handles);
        }
    });
}

template<class E>
auto default_list_less(SortOrder order) {
    if constexpr (TimeEvent<E>) {
        return symusic::detail::event_less<E>(order);
    } else {
        return track_less<typename E::ttype>(order);
    }
}

template<class ListValue>
void bind_list_sort(nb::class_<ListValue>& cls, const char* sort_doc, const char* sorted_doc) {
    cls.def(
           "sort",
           [](const ListValue& self, const nb::object& key, nb::handle reverse) {
               const bool rev = read_bool(reverse, "reverse");
               self.visit([&](const auto& ptr) {
                   ReentrancyRegistry::check_not_locked(ptr.get());
                   static_cast<void>(ptr->try_flatten());
                   if (key.is_none()) {
                       const auto order = rev ? SortOrder::Descending : SortOrder::Ascending;
                       ptr->sort(default_list_less<ElementOf<decltype(ptr)>>(order));
                   } else {
                       sort_with_py_key(*ptr, key, rev);
                   }
               });
           },
           "key"_a     = nb::none(),
           "reverse"_a = false,
           nb::sig(
               "def sort(self, key: collections.abc.Callable | None = None, reverse: bool = False) "
               "-> None"
           ),
           sort_doc
    )
        .def(
            "is_sorted",
            [](const ListValue& self, const nb::object& key, nb::handle reverse) {
                const bool rev = read_bool(reverse, "reverse");
                return self.visit([&](const auto& ptr) {
                    static_cast<void>(ptr->try_flatten());
                    if (!key.is_none()) { return is_sorted_with_py_key(*ptr, key, rev); }
                    const auto order = rev ? SortOrder::Descending : SortOrder::Ascending;
                    return symusic::detail::is_sorted_by(
                        *ptr, default_list_less<ElementOf<decltype(ptr)>>(order)
                    );
                });
            },
            "key"_a     = nb::none(),
            "reverse"_a = false,
            nb::sig(
                "def is_sorted(self, key: collections.abc.Callable | None = None, reverse: bool = "
                "False) -> bool"
            ),
            sorted_doc
        );
}

template<typename ListValue>
void bind_sequence_methods(nb::class_<ListValue>& cls) {
    bind_list_iterator(cls);

    const auto shallow_copy = [](const ListValue& self) {
        return self.visit([](const auto& ptr) {
            using E = ElementOf<decltype(ptr)>;
            return wrap(ListValue(std::make_shared<PyVec<E>>(ptr->shallow_copy())));
        });
    };

    cls.def(
           "__len__",
           [](const ListValue& self) {
               return self.visit([](const auto& ptr) { return ptr->size(); });
           }
    )
        .def(
            "__bool__",
            [](const ListValue& self) {
                return self.visit([](const auto& ptr) { return !ptr->empty(); });
            }
        )
        .def(
            "__getitem__",
            [](const ListValue& self, Py_ssize_t index) -> nb::object {
                return self.visit([&](const auto& ptr) -> nb::object {
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    const auto i  = wrap_index(index, ptr->size());
                    return wrap(Wrapper(ptr->at_shared(i)));
                });
            },
            "index"_a
        )
        .def(
            "__getitem__",
            [](const ListValue& self, const nb::slice& py_slice) {
                return self.visit([&](const auto& ptr) {
                    using Elem = ElementOf<decltype(ptr)>;
                    auto sl    = normalize_slice(py_slice, ptr->size());
                    return wrap(ListValue(std::make_shared<PyVec<Elem>>(ptr->slice_shared(sl))));
                });
            },
            "index"_a
        )
        .def(
            "__setitem__",
            [](const ListValue& self, Py_ssize_t index, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    using T       = typename Elem::ttype;
                    if (!nb::isinstance<Wrapper>(value)) {
                        throw nb::type_error("Invalid item type for this list");
                    }
                    const auto& handle = nb::cast<const Wrapper&>(value).template get<T>();
                    const auto  i      = wrap_index(index, ptr->size());
                    ptr->set_shared(i, handle);
                });
            },
            "index"_a,
            "item"_a
        )
        .def(
            "__setitem__",
            [](const ListValue& self, const nb::slice& py_slice, nb::handle values) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using Elem             = ElementOf<decltype(ptr)>;
                    auto                sl = normalize_slice(py_slice, ptr->size());
                    vec<shared<Elem>>   handles;
                    shared<PyVec<Elem>> other;
                    collect_handles_from_iterable<ListValue, Elem>(values, handles, other);
                    if (other) {
                        ptr->replace_slice_shared(sl, *other);
                    } else {
                        ptr->replace_slice_shared(sl, std::span<const shared<Elem>>(handles));
                    }
                });
            },
            "index"_a,
            "items"_a
        )
        .def(
            "__delitem__",
            [](const ListValue& self, Py_ssize_t index) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    ptr->erase(wrap_index(index, ptr->size()));
                });
            },
            "index"_a
        )
        .def(
            "__delitem__",
            [](const ListValue& self, const nb::slice& py_slice) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    ptr->erase_slice(normalize_slice(py_slice, ptr->size()));
                });
            },
            "index"_a
        )
        .def(
            "append",
            [](const ListValue& self, nb::handle item) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    using T       = typename Elem::ttype;
                    if (!nb::isinstance<Wrapper>(item)) {
                        throw nb::type_error("Invalid item type for this list");
                    }
                    ptr->push_back_shared(nb::cast<const Wrapper&>(item).template get<T>());
                });
            },
            "item"_a,
            "Append an item by handle without copying."
        )
        .def(
            "insert",
            [](const ListValue& self, Py_ssize_t index, nb::handle item) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    using T       = typename Elem::ttype;
                    if (!nb::isinstance<Wrapper>(item)) {
                        throw nb::type_error("Invalid item type for this list");
                    }
                    const auto pos = clamp_index(index, ptr->size());
                    ptr->insert_shared(pos, nb::cast<const Wrapper&>(item).template get<T>());
                });
            },
            "index"_a,
            "item"_a,
            "Insert an item before *index* by handle without copying."
        )
        .def(
            "extend", extend_list<ListValue>, "items"_a, "Extend the list with items from *items*."
        )
        .def(
            "__iadd__",
            [](nb::handle py_self, nb::handle items) {
                extend_list(nb::cast<const ListValue&>(py_self), items);
                return nb::borrow(py_self);
            },
            "items"_a
        )
        .def(
            "pop",
            [](const ListValue& self, Py_ssize_t index) -> nb::object {
                return self.visit([&](const auto& ptr) -> nb::object {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    if (ptr->empty()) { throw nb::index_error("pop from empty list"); }
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    const auto i  = wrap_index(index, ptr->size());
                    return wrap(Wrapper(ptr->pop_shared(i)));
                });
            },
            "index"_a = -1,
            "Remove and return item at *index* (default last)."
        )
        .def(
            "clear",
            [](const ListValue& self) {
                self.visit([](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    ptr->clear();
                });
            },
            "Remove all items from the list."
        )
        .def(
            "reverse",
            [](const ListValue& self) {
                self.visit([](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    ptr->reverse();
                });
            },
            "Reverse the list in place."
        )
        .def(
            "__contains__",
            [](const ListValue& self, nb::handle item) {
                return self.visit([&](const auto& ptr) {
                    return std::ranges::any_of(
                        std::as_const(*ptr), matches_item<ElementOf<decltype(ptr)>>(item)
                    );
                });
            },
            "item"_a.none()
        )
        .def(
            "count",
            [](const ListValue& self, nb::handle item) {
                return self.visit([&](const auto& ptr) {
                    return std::ranges::count_if(
                        std::as_const(*ptr), matches_item<ElementOf<decltype(ptr)>>(item)
                    );
                });
            },
            "item"_a.none(),
            "Return number of occurrences of *item*."
        )
        .def(
            "index",
            [](const ListValue& self, nb::handle item, Py_ssize_t start, Py_ssize_t stop) {
                return self.visit([&](const auto& ptr) {
                    return find_item_index(
                        *ptr, item, clamp_index(start, ptr->size()), clamp_index(stop, ptr->size())
                    );
                });
            },
            "item"_a.none(),
            "start"_a = 0,
            "stop"_a  = std::numeric_limits<Py_ssize_t>::max(),
            "Return first index of *item* in ``[start, stop)``."
        )
        .def(
            "remove",
            [](const ListValue& self, nb::handle item) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    ptr->erase(find_item_index(*ptr, item, 0, ptr->size()));
                });
            },
            "item"_a.none(),
            "Remove first occurrence of *item*."
        )
        .def("copy", shallow_copy, "Return a shallow copy sharing the same element handles.")
        .def("__copy__", shallow_copy)
        .def(
            "__eq__",
            [](const ListValue& self, nb::handle other) -> nb::object {
                if (!nb::isinstance<ListValue>(other)) { return nb::borrow(Py_NotImplemented); }
                const auto& rhs = nb::cast<const ListValue&>(other);
                const bool  eq  = self.visit([&](const auto& ptr) {
                    using Elem = ElementOf<decltype(ptr)>;
                    if constexpr (std::same_as<ListValue, EventListValue>) {
                        const auto* match = rhs.template find<Elem>();
                        return match != nullptr && (ptr == *match || *ptr == **match);
                    } else {
                        const auto* match = rhs.template find<typename Elem::ttype>();
                        return match != nullptr && (ptr == *match || *ptr == **match);
                    }
                });
                return nb::bool_(eq);
            },
            "other"_a.none()
        )
        .def(
            "filtered",
            [](const ListValue& self, const nb::callable& predicate) {
                return self.visit([&](const auto& ptr) {
                    return wrap(ListValue(filter_shared_list(*ptr, predicate)));
                });
            },
            "predicate"_a,
            nb::sig("def filtered(self, predicate: collections.abc.Callable) -> typing.Self"),
            "Return a new list sharing handles to items for which *predicate* is true."
        );

    nb::module_::import_("collections.abc").attr("MutableSequence").attr("register")(cls);
}

void bind_event_list(nb::module_& m) {
    auto cls = bind_final_generic<EventListValue>(
        m,
        "EventList",
        "Mutable sequence of homogeneous symusic events with stable element handles.",
        "collections.abc.MutableSequence[_Event]"
    );

    cls.def(
           "__init__",
           [](nb::pointer_and_handle<EventListValue> self,
              nb::handle                             event_type,
              nb::handle                             items,
              nb::handle                             ttype) {
               init_wrapper(
                   self, with_event_type(event_type, [&](auto event_tag) {
                       return with_unit(ttype, [&](auto unit_tag) {
                           using T = decltype(unit_tag);
                           using E = typename decltype(event_tag)::template type<T>;
                           if (nb::isinstance<EventListValue>(items)) {
                               const auto& src
                                   = nb::cast<const EventListValue&>(items).template get<E>();
                               return EventListValue(
                                   std::make_shared<PyVec<E>>(src->shallow_copy())
                               );
                           }
                           return EventListValue(read_event_list_input<E>(items));
                       });
                   })
               );
           },
           "event_type"_a,
           "items"_a = nb::make_tuple(),
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, event_type: type, items: collections.abc.Iterable = (), *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create an EventList for *event_type* and *ttype*."
    )
        .def_prop_ro(
            "ttype",
            [](const EventListValue& self) {
                return self.visit([](const auto& ptr) {
                    return nb::borrow<nb::type_object>(nb::type<UnitOf<decltype(ptr)>>());
                });
            },
            nb::sig("def ttype(self, /) -> type[Tick] | type[Quarter] | type[Second]"),
            "The marker class for this list's time unit."
        )
        .def_prop_ro(
            "event_type",
            [](const EventListValue& self) {
                return self.visit([](const auto& ptr) {
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    return nb::borrow<nb::type_object>(nb::type<Wrapper>());
                });
            },
            "The event class stored in this list."
        )
        .def(
            "__deepcopy__",
            [](nb::handle py_self, nb::handle memo) {
                const auto& self = nb::cast<const EventListValue&>(py_self);
                return deepcopy_event_list_obj(py_self, self, memo);
            },
            "memo"_a = nb::none()
        )
        .def(
            "__repr__",
            [](const EventListValue& self) {
                return self.visit([](const auto& ptr) {
                    using E = ElementOf<decltype(ptr)>;
                    return "EventList(" + std::string(symusic::detail::event_name<E>) + ", "
                           + event_sequence_repr(*ptr)
                           + ", ttype=" + unit_name<UnitOf<decltype(ptr)>>() + ')';
                });
            }
        )
        .def(
            "shift_time",
            [](const EventListValue& self, nb::handle offset) {
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using T          = UnitOf<decltype(ptr)>;
                    const auto delta = read_time<T>(offset, "offset");
                    static_cast<void>(ptr->try_flatten());
                    UniqueFieldUpdates<typename T::unit> updates;
                    symusic::detail::plan_shift_time<T>(*ptr, delta, updates);
                    updates.apply();
                });
            },
            "offset"_a,
            nb::sig("def shift_time(self, offset: int | float) -> None"),
            "Shift every unique event's ``time`` by *offset* in place with atomic rollback."
        )
        .def(
            "shift_pitch",
            [](const EventListValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using Elem = ElementOf<decltype(ptr)>;
                    using T    = typename Elem::ttype;
                    if constexpr (!std::same_as<Elem, Note<T>>) {
                        throw nb::type_error("shift_pitch is only supported on Note EventLists");
                    } else {
                        static_cast<void>(ptr->try_flatten());
                        UniqueFieldUpdates<i8> updates;
                        symusic::detail::plan_shift_pitch(*ptr, delta, updates);
                        updates.apply();
                    }
                });
            },
            "offset"_a,
            nb::sig("def shift_pitch(self, offset: int) -> None"),
            "Shift every unique Note's ``pitch`` by *offset* in place with atomic rollback."
        )
        .def(
            "shift_velocity",
            [](const EventListValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([&](const auto& ptr) {
                    ReentrancyRegistry::check_not_locked(ptr.get());
                    using Elem = ElementOf<decltype(ptr)>;
                    using T    = typename Elem::ttype;
                    if constexpr (!std::same_as<Elem, Note<T>>) {
                        throw nb::type_error("shift_velocity is only supported on Note EventLists");
                    } else {
                        static_cast<void>(ptr->try_flatten());
                        UniqueFieldUpdates<i8> updates;
                        symusic::detail::plan_shift_velocity(*ptr, delta, updates);
                        updates.apply();
                    }
                });
            },
            "offset"_a,
            nb::sig("def shift_velocity(self, offset: int) -> None"),
            "Shift every unique Note's ``velocity`` by *offset* in place with atomic rollback."
        )
        .def(
            "adjust_time",
            [](const EventListValue& self,
               const nb::iterable&   original,
               const nb::iterable&   target) {
                return self.visit([&](const auto& ptr) {
                    using Elem    = ElementOf<decltype(ptr)>;
                    using T       = typename Elem::ttype;
                    const auto o  = read_times<T>(original, "original");
                    const auto tg = read_times<T>(target, "target");
                    symusic::detail::validate_adjust_anchors<T>(o, tg);
                    static_cast<void>(ptr->try_flatten());
                    return wrap(EventListValue(
                        make_pyvec_from_vec(symusic::detail::adjust_time_events<Elem>(*ptr, o, tg))
                    ));
                });
            },
            "original"_a,
            "target"_a,
            nb::sig(
                "def adjust_time(self, original: collections.abc.Iterable[int | float], "
                "target: collections.abc.Iterable[int | float]) -> typing.Self"
            ),
            "Return a new EventList with times warped piecewise-linearly from *original* to "
            "*target*."
        )
        .def(
            "to_numpy",
            [](const EventListValue& self) { return event_list_to_numpy(self); },
            nb::sig("def to_numpy(self) -> dict[str, numpy.ndarray]"),
            "Return a dict of fresh 1-D NumPy column arrays for this event list."
        )
        .def_static(
            "from_numpy",
            [](nb::handle event_type, nb::handle ttype, nb::kwargs columns) {
                return wrap(event_list_from_numpy(event_type, ttype, columns));
            },
            "event_type"_a,
            nb::kw_only(),
            "ttype"_a = nb::type<Tick>(),
            "columns"_a,
            nb::sig(
                "def from_numpy(event_type: type, *, "
                "ttype: type[Tick] | type[Quarter] | type[Second] = Tick, **columns: object) "
                "-> EventList"
            ),
            "Build a flat EventList from equal-length 1-D column arrays."
        )
        .def(
            "__getstate__",
            [](const EventListValue& self) {
                return self.visit([](const auto& ptr) {
                    using Elem    = ElementOf<decltype(ptr)>;
                    using Wrapper = WrapperForT<Elem>;
                    using T       = typename Elem::ttype;
                    return std::make_tuple(
                        nb::borrow<nb::type_object>(nb::type<Wrapper>()),
                        nb::borrow<nb::type_object>(nb::type<T>()),
                        python_bytes(dump_zpp_event_vec(*ptr))
                    );
                });
            }
        )
        .def(
            "__setstate__",
            [](nb::pointer_and_handle<EventListValue>                         self,
               const std::tuple<nb::type_object, nb::type_object, nb::bytes>& state) {
                const auto& [event_cls, unit_cls, data] = state;
                const std::span<const u8> span(
                    reinterpret_cast<const u8*>(data.c_str()), data.size()
                );
                init_wrapper(self, with_event_type(event_cls, [&](auto event_tag) {
                                 return with_unit(unit_cls, [&](auto unit_tag) {
                                     using T = decltype(unit_tag);
                                     using E = typename decltype(event_tag)::template type<T>;
                                     return EventListValue(
                                         std::make_shared<PyVec<E>>(load_zpp_event_vec<E>(span))
                                     );
                                 });
                             }));
            },
            "state"_a
        );

    bind_list_sort(
        cls, "Stably sort the event list in place.", "Return True if the event list is sorted."
    );
    bind_sequence_methods(cls);
}

void bind_track_list(nb::module_& m) {
    auto cls = unit_class<TrackListValue>(
        m,
        "TrackList",
        "Mutable sequence of Track objects with stable element handles.",
        "collections.abc.MutableSequence[Track[_Unit]]"
    );

    cls.def(
           "__init__",
           [](nb::pointer_and_handle<TrackListValue> self, nb::handle items, nb::handle ttype) {
               init_wrapper(self, with_unit(ttype, [&](auto unit_tag) {
                                using T = decltype(unit_tag);
                                if (nb::isinstance<TrackListValue>(items)) {
                                    const auto& src
                                        = nb::cast<const TrackListValue&>(items).template get<T>();
                                    return TrackListValue(
                                        std::make_shared<PyVec<Track<T>>>(src->shallow_copy())
                                    );
                                }
                                return TrackListValue(read_track_list_input<T>(items));
                            }));
           },
           "items"_a = nb::make_tuple(),
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, items: collections.abc.Iterable[Track] = (), *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create a TrackList for *ttype*."
    )
        .def(
            "__deepcopy__",
            [](nb::handle py_self, nb::handle memo) {
                const auto& self = nb::cast<const TrackListValue&>(py_self);
                return deepcopy_track_list_obj(py_self, self, memo);
            },
            "memo"_a = nb::none()
        )
        .def(
            "__repr__",
            [](const TrackListValue& self) {
                return self.visit([](const auto& ptr) {
                    return "TrackList(" + track_sequence_repr(*ptr)
                           + ", ttype=" + unit_name<UnitOf<decltype(ptr)>>() + ')';
                });
            }
        )
        .def(
            "__getstate__",
            [](const TrackListValue& self) {
                return self.visit([](const auto& ptr) {
                    using T = UnitOf<decltype(ptr)>;
                    return std::make_tuple(
                        nb::borrow<nb::type_object>(nb::type<T>()),
                        python_bytes(dump_zpp_track_vec(*ptr))
                    );
                });
            }
        )
        .def(
            "__setstate__",
            [](nb::pointer_and_handle<TrackListValue>        self,
               const std::tuple<nb::type_object, nb::bytes>& state) {
                const auto& [marker, data] = state;
                const std::span<const u8> span(
                    reinterpret_cast<const u8*>(data.c_str()), data.size()
                );
                init_wrapper(self, with_unit(marker, [&](auto unit_tag) {
                                 using T = decltype(unit_tag);
                                 return TrackListValue(
                                     std::make_shared<PyVec<Track<T>>>(load_zpp_track_vec<T>(span))
                                 );
                             }));
            },
            "state"_a
        );

    bind_list_sort(
        cls, "Stably sort the track list in place.", "Return True if the track list is sorted."
    );
    bind_sequence_methods(cls);
}

}   // namespace

void bind_list_types(nb::module_& m) {
    bind_event_list(m);
    bind_track_list(m);
}

}   // namespace symusic::py
