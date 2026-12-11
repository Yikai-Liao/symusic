#pragma once

#include <cerrno>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

#include <nanobind/nanobind.h>

#include "io/arrow_impl.h"
#include "py_model.h"
#include "unit_value.h"

namespace symusic::py {

namespace detail_arrow {

struct SingleStreamPrivate {
    ArrowBatch batch;
    bool       consumed = false;
};

inline void release_single_stream(ArrowArrayStream* s) noexcept {
    if (s == nullptr || s->release == nullptr) { return; }
    delete static_cast<SingleStreamPrivate*>(s->private_data);
    s->release      = nullptr;
    s->private_data = nullptr;
}

inline int stream_get_schema(ArrowArrayStream* s, ArrowSchema* out) noexcept {
    if (s == nullptr || s->release == nullptr || out == nullptr) { return EINVAL; }
    try {
        const auto& src = static_cast<SingleStreamPrivate*>(s->private_data)->batch.schema.value;
        *out            = symusic::detail::arrow::clone_schema(src).release();
        return 0;
    } catch (...) { return ENOMEM; }
}

inline int stream_get_next(ArrowArrayStream* s, ArrowArray* out) noexcept {
    if (s == nullptr || s->release == nullptr || out == nullptr) { return EINVAL; }
    auto* priv = static_cast<SingleStreamPrivate*>(s->private_data);
    if (priv->consumed) {
        std::memset(out, 0, sizeof(ArrowArray));
        return 0;
    }
    *out           = priv->batch.array.release();
    priv->consumed = true;
    return 0;
}

inline const char* stream_get_last_error(ArrowArrayStream*) noexcept { return nullptr; }

[[nodiscard]] inline nb::tuple wrap_arrow_pair(ArrowBatch&& batch) {
    auto s_box = std::unique_ptr<ArrowSchema, symusic::detail::arrow::ChildSchemaDeleter>(
        new ArrowSchema(batch.schema.release())
    );
    auto a_box = std::unique_ptr<ArrowArray, symusic::detail::arrow::ChildArrayDeleter>(
        new ArrowArray(batch.array.release())
    );

    PyObject* s_cap = PyCapsule_New(s_box.get(), "arrow_schema", [](PyObject* cap) {
        symusic::detail::arrow::ChildSchemaDeleter{}(
            static_cast<ArrowSchema*>(PyCapsule_GetPointer(cap, "arrow_schema"))
        );
    });
    if (s_cap == nullptr) { nb::raise_python_error(); }
    s_box.release();
    nb::object py_s = nb::steal<nb::object>(s_cap);

    PyObject* a_cap = PyCapsule_New(a_box.get(), "arrow_array", [](PyObject* cap) {
        symusic::detail::arrow::ChildArrayDeleter{}(
            static_cast<ArrowArray*>(PyCapsule_GetPointer(cap, "arrow_array"))
        );
    });
    if (a_cap == nullptr) { nb::raise_python_error(); }
    a_box.release();
    nb::object py_a = nb::steal<nb::object>(a_cap);

    return nb::make_tuple(std::move(py_s), std::move(py_a));
}

[[nodiscard]] inline nb::object wrap_arrow_stream(ArrowBatch&& batch) {
    auto priv = std::make_unique<SingleStreamPrivate>(SingleStreamPrivate{std::move(batch), false});
    struct StreamDeleter {
        void operator()(ArrowArrayStream* p) const noexcept {
            if (p != nullptr) {
                if (p->release != nullptr) { p->release(p); }
                delete p;
            }
        }
    };
    std::unique_ptr<ArrowArrayStream, StreamDeleter> holder(new ArrowArrayStream{
        &stream_get_schema,
        &stream_get_next,
        &stream_get_last_error,
        &release_single_stream,
        priv.release(),
    });

    PyObject* cap = PyCapsule_New(holder.get(), "arrow_array_stream", [](PyObject* obj) {
        StreamDeleter{}(
            static_cast<ArrowArrayStream*>(PyCapsule_GetPointer(obj, "arrow_array_stream"))
        );
    });
    if (cap == nullptr) { nb::raise_python_error(); }
    holder.release();
    return nb::steal<nb::object>(cap);
}

inline void reject_requested_schema(nb::handle requested_schema) {
    if (!requested_schema.is_none()) {
        PyErr_SetString(
            PyExc_NotImplementedError,
            "symusic Arrow export does not support requested_schema casting; "
            "convert on the consumer side"
        );
        throw nb::python_error();
    }
}

inline void extract_arrow_batches(
    nb::handle             data,
    UniqueArrowSchema&     out_schema,
    vec<UniqueArrowArray>& out_owned,
    vec<ArrowArray>&       out_views
) {
    if (nb::hasattr(data, "__arrow_c_stream__")) {
        nb::object cap = data.attr("__arrow_c_stream__")();
        if (!PyCapsule_IsValid(cap.ptr(), "arrow_array_stream")) {
            throw nb::type_error("__arrow_c_stream__() did not return a valid arrow_array_stream");
        }
        auto* raw
            = static_cast<ArrowArrayStream*>(PyCapsule_GetPointer(cap.ptr(), "arrow_array_stream"));
        UniqueArrowStream stream(std::exchange(*raw, ArrowArrayStream{}));
        if (stream.value.get_schema == nullptr || stream.value.get_next == nullptr) {
            throw std::invalid_argument("Malformed ArrowArrayStream callbacks");
        }
        if (stream.value.get_schema(&stream.value, &out_schema.value) != 0) {
            const char* err = stream.value.get_last_error ?
                                  stream.value.get_last_error(&stream.value) :
                                  nullptr;
            throw std::runtime_error(
                std::string("Arrow stream get_schema failed: ") + (err ? err : "unknown error")
            );
        }
        for (;;) {
            UniqueArrowArray batch;
            if (stream.value.get_next(&stream.value, &batch.value) != 0) {
                const char* err = stream.value.get_last_error ?
                                      stream.value.get_last_error(&stream.value) :
                                      nullptr;
                throw std::runtime_error(
                    std::string("Arrow stream get_next failed: ") + (err ? err : "unknown error")
                );
            }
            if (batch.value.release == nullptr) { break; }
            out_owned.push_back(std::move(batch));
        }
    } else if (nb::hasattr(data, "__arrow_c_array__")) {
        nb::tuple pair = nb::cast<nb::tuple>(data.attr("__arrow_c_array__")());
        if (pair.size() != 2 || !PyCapsule_IsValid(pair[0].ptr(), "arrow_schema")
            || !PyCapsule_IsValid(pair[1].ptr(), "arrow_array")) {
            throw nb::type_error("__arrow_c_array__() did not return valid Arrow PyCapsules");
        }
        auto* raw_s
            = static_cast<ArrowSchema*>(PyCapsule_GetPointer(pair[0].ptr(), "arrow_schema"));
        auto* raw_a = static_cast<ArrowArray*>(PyCapsule_GetPointer(pair[1].ptr(), "arrow_array"));
        out_schema  = UniqueArrowSchema(std::exchange(*raw_s, ArrowSchema{}));
        out_owned.emplace_back(std::exchange(*raw_a, ArrowArray{}));
    } else {
        throw nb::type_error("data must implement __arrow_c_stream__ or __arrow_c_array__");
    }

    out_views.reserve(out_owned.size());
    for (const auto& b : out_owned) {
        ArrowArray view = b.value;
        view.release    = nullptr;
        out_views.push_back(view);
    }
}

[[nodiscard]] inline ArrowBatch event_list_batch(
    const EventListValue& self, nb::handle requested_schema
) {
    reject_requested_schema(requested_schema);
    return self.visit([](const auto& ptr) {
        using E = ElementOf<decltype(ptr)>;
        static_cast<void>(ptr->try_flatten());
        return symusic::detail::arrow::build_events_arrow<E>(*ptr);
    });
}

[[nodiscard]] inline ArrowBatch score_batch(const ScoreValue& self, nb::handle requested_schema) {
    reject_requested_schema(requested_schema);
    return self.visit([](const auto& ptr) {
        using T = UnitOf<decltype(ptr)>;
        ptr->try_flatten();
        return symusic::detail::arrow::build_score_arrow<T>(*ptr, ptr->tpq);
    });
}

}   // namespace detail_arrow

class ArrowScoreNotes {
    ScoreValue score_;

    [[nodiscard]] ArrowBatch batch(nb::handle requested_schema) const {
        detail_arrow::reject_requested_schema(requested_schema);
        return score_.visit([](const auto& ptr) {
            using T = UnitOf<decltype(ptr)>;
            ptr->try_flatten();
            return symusic::detail::arrow::build_score_notes_arrow<T>(*ptr, ptr->tpq);
        });
    }

public:
    explicit ArrowScoreNotes(ScoreValue score) : score_(std::move(score)) {}

    [[nodiscard]] nb::tuple arrow_c_array(nb::handle requested_schema) const {
        return detail_arrow::wrap_arrow_pair(batch(requested_schema));
    }

    [[nodiscard]] nb::object arrow_c_stream(nb::handle requested_schema) const {
        return detail_arrow::wrap_arrow_stream(batch(requested_schema));
    }
};

[[nodiscard]] inline nb::tuple event_list_arrow_c_array(
    const EventListValue& self, nb::handle requested_schema
) {
    return detail_arrow::wrap_arrow_pair(detail_arrow::event_list_batch(self, requested_schema));
}

[[nodiscard]] inline nb::object event_list_arrow_c_stream(
    const EventListValue& self, nb::handle requested_schema
) {
    return detail_arrow::wrap_arrow_stream(detail_arrow::event_list_batch(self, requested_schema));
}

[[nodiscard]] inline EventListValue event_list_from_arrow(
    nb::handle event_cls, nb::handle data, nb::handle ttype
) {
    return with_event_type(event_cls, [&](auto event_tag) -> EventListValue {
        if (!ttype.is_none()) {
            with_unit(ttype, [](auto) {});
        }
        UniqueArrowSchema     schema;
        vec<UniqueArrowArray> owned;
        vec<ArrowArray>       views;
        detail_arrow::extract_arrow_batches(data, schema, owned, views);

        auto build = [&](auto unit_tag) -> EventListValue {
            using T = decltype(unit_tag);
            using E = typename decltype(event_tag)::template type<T>;
            return EventListValue(
                make_pyvec_from_vec(symusic::events_from_arrow<E>(schema.value, views))
            );
        };
        if (!ttype.is_none()) { return with_unit(ttype, build); }
        switch (symusic::detail::arrow::infer_arrow_unit(schema.value)) {
        case symusic::detail::arrow::ArrowUnit::Tick: return build(Tick{});
        case symusic::detail::arrow::ArrowUnit::Quarter: return build(Quarter{});
        case symusic::detail::arrow::ArrowUnit::Second: return build(Second{});
        }
        throw std::invalid_argument("Invalid Arrow unit");
    });
}

[[nodiscard]] inline nb::tuple score_arrow_c_array(
    const ScoreValue& self, nb::handle requested_schema
) {
    return detail_arrow::wrap_arrow_pair(detail_arrow::score_batch(self, requested_schema));
}

[[nodiscard]] inline nb::object score_arrow_c_stream(
    const ScoreValue& self, nb::handle requested_schema
) {
    return detail_arrow::wrap_arrow_stream(detail_arrow::score_batch(self, requested_schema));
}

[[nodiscard]] inline ScoreValue score_from_arrow_py(nb::handle data, nb::handle ttype) {
    if (!ttype.is_none()) {
        with_unit(ttype, [](auto) {});
    }
    UniqueArrowSchema     schema;
    vec<UniqueArrowArray> owned;
    vec<ArrowArray>       views;
    detail_arrow::extract_arrow_batches(data, schema, owned, views);

    auto wrap_core = [](auto&& core) -> ScoreValue {
        using T = typename std::decay_t<decltype(core)>::ttype;
        return ScoreValue(
            std::make_shared<Score<T>>(Score<T>::from_core(std::forward<decltype(core)>(core)))
        );
    };
    if (ttype.is_none()) {
        return std::visit(wrap_core, symusic::score_from_arrow(schema.value, views));
    }
    return with_unit(ttype, [&](auto unit_tag) -> ScoreValue {
        using TargetT = decltype(unit_tag);
        return wrap_core(symusic::score_from_arrow<TargetT>(schema.value, views));
    });
}

}   // namespace symusic::py
