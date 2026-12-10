#pragma once

#include <cstdint>
#include <span>
#include <utility>
#include <variant>

#include "symusic/event.h"
#include "symusic/score.h"

// Official Apache Arrow C Data Interface & C Stream Interface ABI (public-domain C99 spec;
// official include guards allow coexistence with <arrow/c/abi.h> in the same translation unit).
#ifndef ARROW_C_DATA_INTERFACE
#define ARROW_C_DATA_INTERFACE

#define ARROW_FLAG_DICTIONARY_ORDERED 1
#define ARROW_FLAG_NULLABLE           2
#define ARROW_FLAG_MAP_KEYS_SORTED    4

extern "C" {

struct ArrowSchema {
    const char*          format;
    const char*          name;
    const char*          metadata;
    int64_t              flags;
    int64_t              n_children;
    struct ArrowSchema** children;
    struct ArrowSchema*  dictionary;
    void (*release)(struct ArrowSchema*);
    void* private_data;
};

struct ArrowArray {
    int64_t             length;
    int64_t             null_count;
    int64_t             offset;
    int64_t             n_buffers;
    int64_t             n_children;
    const void**        buffers;
    struct ArrowArray** children;
    struct ArrowArray*  dictionary;
    void (*release)(struct ArrowArray*);
    void* private_data;
};

}   // extern "C"
#endif

#ifndef ARROW_C_STREAM_INTERFACE
#define ARROW_C_STREAM_INTERFACE

extern "C" {

struct ArrowArrayStream {
    int (*get_schema)(struct ArrowArrayStream*, struct ArrowSchema* out);
    int (*get_next)(struct ArrowArrayStream*, struct ArrowArray* out);
    const char* (*get_last_error)(struct ArrowArrayStream*);
    void (*release)(struct ArrowArrayStream*);
    void* private_data;
};

}   // extern "C"
#endif

namespace symusic {

/** Move-only RAII owner for an `ArrowSchema`, `ArrowArray`, or `ArrowArrayStream` C struct. */
template<typename ArrowStruct>
struct UniqueArrow {
    ArrowStruct value{};

    UniqueArrow() = default;
    explicit UniqueArrow(ArrowStruct raw) noexcept : value(raw) {}
    UniqueArrow(const UniqueArrow&)            = delete;
    UniqueArrow& operator=(const UniqueArrow&) = delete;

    UniqueArrow(UniqueArrow&& other) noexcept :
        value(std::exchange(other.value, ArrowStruct{})) {}

    UniqueArrow& operator=(UniqueArrow&& other) noexcept {
        if (this != &other) {
            if (value.release != nullptr) { value.release(&value); }
            value = std::exchange(other.value, ArrowStruct{});
        }
        return *this;
    }

    ~UniqueArrow() noexcept {
        if (value.release != nullptr) { value.release(&value); }
    }

    /** Detach and return the underlying C struct without invoking `release`. */
    [[nodiscard]] ArrowStruct release() noexcept { return std::exchange(value, ArrowStruct{}); }
};

using UniqueArrowSchema = UniqueArrow<ArrowSchema>;
using UniqueArrowArray  = UniqueArrow<ArrowArray>;
using UniqueArrowStream = UniqueArrow<ArrowArrayStream>;

/** Owned `(ArrowSchema, ArrowArray)` RecordBatch pair following the Arrow C Data Interface. */
struct ArrowBatch {
    UniqueArrowSchema schema;
    UniqueArrowArray  array;
};

/** Variant holding a decoded `Score` in its stored `Tick`, `Quarter`, or `Second` unit. */
using AnyScore = std::variant<Score<Tick>, Score<Quarter>, Score<Second>>;

/** Export `events` as a struct `ArrowBatch` with columns in `detail::event_fields<E>` order. */
template<TimeEvent E>
[[nodiscard]] ArrowBatch to_arrow(std::span<const E> events);

/** Reconstruct and validate a `vec<E>` from one or more struct `ArrowArray` batches. */
template<TimeEvent E>
[[nodiscard]] vec<E> events_from_arrow(
    const ArrowSchema& schema, std::span<const ArrowArray> batches
);

/** Reconstruct and validate a `vec<E>` from a single struct `ArrowArray` batch. */
template<TimeEvent E>
[[nodiscard]] inline vec<E> events_from_arrow(
    const ArrowSchema& schema, const ArrowArray& batch
) {
    return events_from_arrow<E>(schema, std::span<const ArrowArray>(&batch, 1));
}

/** Export all notes across `score` as a flat `(track_index, program, is_drum, ...)` batch. */
template<TType T>
[[nodiscard]] ArrowBatch score_notes_to_arrow(const Score<T>& score);

/** Export `score` losslessly as a 1-row nested `ArrowBatch`. */
template<TType T>
[[nodiscard]] ArrowBatch to_arrow(const Score<T>& score);

/** Decode a 1-row nested `Score` from `batches` in its stored time unit. */
[[nodiscard]] AnyScore score_from_arrow(
    const ArrowSchema& schema, std::span<const ArrowArray> batches
);

/** Decode a 1-row nested `Score` from `batch` in its stored time unit. */
[[nodiscard]] inline AnyScore score_from_arrow(
    const ArrowSchema& schema, const ArrowArray& batch
) {
    return score_from_arrow(schema, std::span<const ArrowArray>(&batch, 1));
}

/** Decode a 1-row nested `Score` from `batches`, converting units via `Score::to<T>()` if needed. */
template<TType T>
[[nodiscard]] Score<T> score_from_arrow(
    const ArrowSchema& schema, std::span<const ArrowArray> batches
);

/** Decode a 1-row nested `Score` from `batch`, converting units via `Score::to<T>()` if needed. */
template<TType T>
[[nodiscard]] inline Score<T> score_from_arrow(
    const ArrowSchema& schema, const ArrowArray& batch
) {
    return score_from_arrow<T>(schema, std::span<const ArrowArray>(&batch, 1));
}

}   // namespace symusic
