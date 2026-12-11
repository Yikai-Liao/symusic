#pragma once

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>

#include "score_impl.h"
#include "symusic/arrow.h"
#include "symusic/detail/event_fields.h"
#include "symusic/soa.h"
#include "utils.h"

namespace symusic::detail::arrow {

template<TType T>
[[nodiscard]] constexpr std::string_view unit_tag_name() noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return "Tick";
    } else if constexpr (std::same_as<T, Quarter>) {
        return "Quarter";
    } else {
        return "Second";
    }
}

template<typename Scalar>
[[nodiscard]] constexpr const char* scalar_format() noexcept {
    if constexpr (std::same_as<Scalar, bool>) {
        return "b";
    } else if constexpr (std::same_as<Scalar, i8>) {
        return "c";
    } else if constexpr (std::same_as<Scalar, u8>) {
        return "C";
    } else if constexpr (std::same_as<Scalar, i16>) {
        return "s";
    } else if constexpr (std::same_as<Scalar, u16>) {
        return "S";
    } else if constexpr (std::same_as<Scalar, i32>) {
        return "i";
    } else if constexpr (std::same_as<Scalar, u32>) {
        return "I";
    } else if constexpr (std::same_as<Scalar, i64>) {
        return "l";
    } else if constexpr (std::same_as<Scalar, u64>) {
        return "L";
    } else if constexpr (std::same_as<Scalar, f32>) {
        return "f";
    } else if constexpr (std::same_as<Scalar, f64>) {
        return "g";
    }
}

[[nodiscard]] inline i32 read_le_i32(const char* p) noexcept {
    return static_cast<i32>(
        static_cast<u32>(static_cast<u8>(p[0])) | (static_cast<u32>(static_cast<u8>(p[1])) << 8u)
        | (static_cast<u32>(static_cast<u8>(p[2])) << 16u)
        | (static_cast<u32>(static_cast<u8>(p[3])) << 24u)
    );
}

[[nodiscard]] inline vec<char> encode_metadata(
    std::initializer_list<std::pair<std::string_view, std::string_view>> pairs
) {
    const auto put_i32 = [](vec<char>& dst, const i32 v) {
        const auto u = static_cast<u32>(v);
        dst.push_back(static_cast<char>(u & 0xFFu));
        dst.push_back(static_cast<char>((u >> 8u) & 0xFFu));
        dst.push_back(static_cast<char>((u >> 16u) & 0xFFu));
        dst.push_back(static_cast<char>((u >> 24u) & 0xFFu));
    };
    vec<char> out;
    if (pairs.size() == 0) { return out; }
    put_i32(out, static_cast<i32>(pairs.size()));
    for (const auto& [k, v] : pairs) {
        put_i32(out, static_cast<i32>(k.size()));
        out.insert(out.end(), k.begin(), k.end());
        put_i32(out, static_cast<i32>(v.size()));
        out.insert(out.end(), v.begin(), v.end());
    }
    return out;
}

[[nodiscard]] inline std::unordered_map<std::string, std::string> decode_metadata(
    const char* const raw, std::size_t* out_bytes = nullptr
) {
    std::unordered_map<std::string, std::string> result;
    if (out_bytes != nullptr) { *out_bytes = 0; }
    if (raw == nullptr) { return result; }
    const i32 count = read_le_i32(raw);
    if (count <= 0 || count > 1024) { return result; }
    const char* cursor = raw + 4;
    for (i32 i = 0; i < count; ++i) {
        const i32 klen = read_le_i32(cursor);
        cursor += 4;
        if (klen < 0 || klen > 1'048'576) { return result; }
        std::string key(cursor, static_cast<std::size_t>(klen));
        cursor += klen;
        const i32 vlen = read_le_i32(cursor);
        cursor += 4;
        if (vlen < 0 || vlen > 1'048'576) { return result; }
        std::string val(cursor, static_cast<std::size_t>(vlen));
        cursor += vlen;
        result.emplace(std::move(key), std::move(val));
    }
    if (out_bytes != nullptr) { *out_bytes = static_cast<std::size_t>(cursor - raw); }
    return result;
}

struct ChildSchemaDeleter {
    void operator()(ArrowSchema* p) const noexcept {
        if (p != nullptr) {
            if (p->release != nullptr) { p->release(p); }
            delete p;
        }
    }
};
using OwnedSchemaPtr = std::unique_ptr<ArrowSchema, ChildSchemaDeleter>;

struct SchemaPrivate {
    std::string         format;
    std::string         name;
    vec<char>           metadata;
    vec<OwnedSchemaPtr> owned;
    vec<ArrowSchema*>   ptrs;
};

inline void release_schema(ArrowSchema* s) noexcept {
    if (s == nullptr || s->release == nullptr) { return; }
    delete static_cast<SchemaPrivate*>(s->private_data);
    s->release      = nullptr;
    s->private_data = nullptr;
}

[[nodiscard]] inline ArrowSchema make_schema_val(
    std::string         format,
    std::string         name,
    vec<OwnedSchemaPtr> children = {},
    vec<char>           metadata = {},
    const i64           flags    = 0
) {
    auto priv      = std::make_unique<SchemaPrivate>();
    priv->format   = std::move(format);
    priv->name     = std::move(name);
    priv->metadata = std::move(metadata);
    priv->ptrs.reserve(children.size());
    for (auto& ch : children) { priv->ptrs.push_back(ch.get()); }
    priv->owned = std::move(children);

    ArrowSchema s{};
    s.format       = priv->format.c_str();
    s.name         = priv->name.c_str();
    s.metadata     = priv->metadata.empty() ? nullptr : priv->metadata.data();
    s.flags        = flags;
    s.n_children   = static_cast<i64>(priv->ptrs.size());
    s.children     = priv->ptrs.empty() ? nullptr : priv->ptrs.data();
    s.release      = &release_schema;
    s.private_data = priv.release();
    return s;
}

[[nodiscard]] inline OwnedSchemaPtr box_schema(ArrowSchema&& s) {
    return OwnedSchemaPtr(new ArrowSchema(std::exchange(s, ArrowSchema{})));
}

[[nodiscard]] inline UniqueArrowSchema clone_schema(const ArrowSchema& src) {
    if (src.dictionary != nullptr) {
        throw std::invalid_argument("Dictionary-encoded Arrow schema is not supported");
    }
    if (src.n_children < 0 || !std::in_range<std::size_t>(src.n_children)
        || (src.n_children > 0 && src.children == nullptr)) {
        throw std::invalid_argument("Malformed Arrow schema children");
    }
    vec<OwnedSchemaPtr> children;
    children.reserve(static_cast<std::size_t>(src.n_children));
    for (i64 i = 0; i < src.n_children; ++i) {
        if (src.children[i] == nullptr) {
            throw std::invalid_argument("Malformed null child in Arrow schema");
        }
        children.push_back(box_schema(clone_schema(*src.children[i]).release()));
    }
    std::size_t meta_len = 0;
    (void)decode_metadata(src.metadata, &meta_len);
    vec<char> meta;
    if (meta_len != 0) { meta.assign(src.metadata, src.metadata + meta_len); }
    return UniqueArrowSchema(make_schema_val(
        src.format ? src.format : "",
        src.name ? src.name : "",
        std::move(children),
        std::move(meta),
        src.flags
    ));
}

struct ChildArrayDeleter {
    void operator()(ArrowArray* p) const noexcept {
        if (p != nullptr) {
            if (p->release != nullptr) { p->release(p); }
            delete p;
        }
    }
};
using OwnedArrayPtr = std::unique_ptr<ArrowArray, ChildArrayDeleter>;

struct ArrayPrivate {
    vec<const void*>            buffers;
    vec<OwnedArrayPtr>          owned;
    vec<ArrowArray*>            ptrs;
    std::shared_ptr<const void> hold_a;
    std::shared_ptr<const void> hold_b;
};

inline void release_array(ArrowArray* a) noexcept {
    if (a == nullptr || a->release == nullptr) { return; }
    delete static_cast<ArrayPrivate*>(a->private_data);
    a->release      = nullptr;
    a->private_data = nullptr;
}

alignas(64) inline constexpr std::array<u8, 64> EMPTY_BUF{};

[[nodiscard]] inline ArrowArray make_array_val(
    const i64                   length,
    vec<const void*>            buffers,
    vec<OwnedArrayPtr>          children = {},
    std::shared_ptr<const void> hold_a   = nullptr,
    std::shared_ptr<const void> hold_b   = nullptr,
    const i64                   nulls    = 0
) {
    auto priv     = std::make_unique<ArrayPrivate>();
    priv->buffers = std::move(buffers);
    priv->hold_a  = std::move(hold_a);
    priv->hold_b  = std::move(hold_b);
    priv->ptrs.reserve(children.size());
    for (auto& ch : children) { priv->ptrs.push_back(ch.get()); }
    priv->owned = std::move(children);

    ArrowArray a{};
    a.length       = length;
    a.null_count   = nulls;
    a.offset       = 0;
    a.n_buffers    = static_cast<i64>(priv->buffers.size());
    a.n_children   = static_cast<i64>(priv->ptrs.size());
    a.buffers      = priv->buffers.empty() ? nullptr : priv->buffers.data();
    a.children     = priv->ptrs.empty() ? nullptr : priv->ptrs.data();
    a.release      = &release_array;
    a.private_data = priv.release();
    return a;
}

[[nodiscard]] inline OwnedArrayPtr box_array(ArrowArray&& a) {
    return OwnedArrayPtr(new ArrowArray(std::exchange(a, ArrowArray{})));
}

template<typename Scalar>
[[nodiscard]] inline OwnedArrayPtr make_primitive_col(vec<Scalar>&& values) {
    const auto  len    = static_cast<i64>(values.size());
    auto        holder = std::make_shared<vec<Scalar>>(std::move(values));
    const void* ptr = holder->empty() ? static_cast<const void*>(EMPTY_BUF.data()) : holder->data();
    return box_array(make_array_val(len, {nullptr, ptr}, {}, std::move(holder)));
}

[[nodiscard]] inline OwnedArrayPtr make_nullable_u8_col(
    const std::span<const std::optional<u8>> values
) {
    auto data  = std::make_shared<vec<u8>>(values.size(), u8{0});
    auto valid = std::make_shared<vec<u8>>((values.size() + 7) / 8, u8{0});
    i64  nulls = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (const auto ch = values[i]; ch.has_value()) {
            (*data)[i]            = *ch;
            const std::size_t idx = i >> 3u;
            (*valid)[idx] = static_cast<u8>(static_cast<u32>((*valid)[idx]) | (1u << (i & 7u)));
        } else {
            ++nulls;
        }
    }
    const void* dptr = data->empty() ? static_cast<const void*>(EMPTY_BUF.data()) : data->data();
    if (nulls == 0) {
        return box_array(
            make_array_val(static_cast<i64>(values.size()), {nullptr, dptr}, {}, std::move(data))
        );
    }
    const void* vptr = valid->empty() ? static_cast<const void*>(EMPTY_BUF.data()) : valid->data();
    return box_array(make_array_val(
        static_cast<i64>(values.size()), {vptr, dptr}, {}, std::move(data), std::move(valid), nulls
    ));
}

[[nodiscard]] inline OwnedArrayPtr make_bool_col(const std::span<const u8> flags) {
    vec<u8> bits((flags.size() + 7) / 8, u8{0});
    for (std::size_t i = 0; i < flags.size(); ++i) {
        if (flags[i] != 0) {
            const std::size_t idx = i >> 3u;
            bits[idx]             = static_cast<u8>(static_cast<u32>(bits[idx]) | (1u << (i & 7u)));
        }
    }
    auto        holder = std::make_shared<vec<u8>>(std::move(bits));
    const void* ptr = holder->empty() ? static_cast<const void*>(EMPTY_BUF.data()) : holder->data();
    return box_array(
        make_array_val(static_cast<i64>(flags.size()), {nullptr, ptr}, {}, std::move(holder))
    );
}

template<typename VisitFn>
[[nodiscard]] inline std::pair<OwnedSchemaPtr, OwnedArrayPtr> make_utf8_col(
    std::string name, const std::size_t count, VisitFn&& visit
) {
    std::size_t total = 0;
    visit([&](const std::string_view s) {
        if (!is_valid_utf8(s)) {
            throw std::invalid_argument("Arrow export: text must be valid UTF-8");
        }
        if (s.size() > std::numeric_limits<std::size_t>::max() - total) {
            throw std::overflow_error("Arrow string column exceeds size_t");
        }
        total += s.size();
    });
    auto chars = std::make_shared<vec<u8>>();
    chars->reserve(total);
    if (total <= static_cast<std::size_t>(std::numeric_limits<i32>::max())) {
        auto offs = std::make_shared<vec<i32>>();
        offs->reserve(count + 1);
        i32 cur = 0;
        offs->push_back(0);
        visit([&](const std::string_view s) {
            chars->insert(
                chars->end(),
                reinterpret_cast<const u8*>(s.data()),
                reinterpret_cast<const u8*>(s.data()) + s.size()
            );
            cur += static_cast<i32>(s.size());
            offs->push_back(cur);
        });
        const void* dptr
            = chars->empty() ? static_cast<const void*>(EMPTY_BUF.data()) : chars->data();
        return {
            box_schema(make_schema_val("u", std::move(name))),
            box_array(make_array_val(
                static_cast<i64>(count), {nullptr, offs->data(), dptr}, {}, offs, chars
            )),
        };
    }
    auto offs = std::make_shared<vec<i64>>();
    offs->reserve(count + 1);
    i64 cur = 0;
    offs->push_back(0);
    visit([&](const std::string_view s) {
        chars->insert(
            chars->end(),
            reinterpret_cast<const u8*>(s.data()),
            reinterpret_cast<const u8*>(s.data()) + s.size()
        );
        cur += static_cast<i64>(s.size());
        offs->push_back(cur);
    });
    const void* dptr = chars->empty() ? static_cast<const void*>(EMPTY_BUF.data()) : chars->data();
    return {
        box_schema(make_schema_val("U", std::move(name))),
        box_array(
            make_array_val(static_cast<i64>(count), {nullptr, offs->data(), dptr}, {}, offs, chars)
        ),
    };
}

[[nodiscard]] inline std::pair<OwnedSchemaPtr, OwnedArrayPtr> wrap_large_list(
    std::string name, vec<i64>&& offsets, ArrowBatch&& items
) {
    const auto list_len = static_cast<i64>(offsets.size() - 1);
    auto       offs     = std::make_shared<vec<i64>>(std::move(offsets));
    auto       item_s   = box_schema(items.schema.release());
    // Arrow List child field is conventionally named "item".
    static_cast<SchemaPrivate*>(item_s->private_data)->name = "item";
    item_s->name = static_cast<SchemaPrivate*>(item_s->private_data)->name.c_str();

    vec<OwnedSchemaPtr> sch_ch;
    sch_ch.push_back(std::move(item_s));
    vec<OwnedArrayPtr> arr_ch;
    arr_ch.push_back(box_array(items.array.release()));
    return {
        box_schema(make_schema_val("+L", std::move(name), std::move(sch_ch))),
        box_array(make_array_val(list_len, {nullptr, offs->data()}, std::move(arr_ch), offs)),
    };
}

template<TimeEvent E, std::ranges::input_range R>
[[nodiscard]] ArrowBatch build_events_arrow(const R& events, const bool include_meta = true) {
    using T                   = typename E::ttype;
    const std::size_t   count = std::ranges::size(events);
    vec<OwnedSchemaPtr> sch_ch;
    vec<OwnedArrayPtr>  arr_ch;

    if constexpr (ColumnEvent<E>) {
        ColumnTuple<E> cols;
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (std::get<I>(cols).reserve(count), ...);
            for (const E& ev : events) {
                (std::get<I>(cols).push_back(
                     static_cast<ColumnValue<E, I>>(
                         checked_event_field<E, I>(ev.*std::get<I>(event_fields<E>).second)
                     )
                 ),
                 ...);
            }
            (
                [&]() {
                    using Field = EventField<E, I>;
                    sch_ch.push_back(box_schema(make_schema_val(
                        scalar_format<Field>(), std::string(std::get<I>(event_fields<E>).first)
                    )));
                    if constexpr (std::same_as<Field, bool>) {
                        arr_ch.push_back(make_bool_col(std::get<I>(cols)));
                    } else {
                        arr_ch.push_back(make_primitive_col(std::move(std::get<I>(cols))));
                    }
                }(),
                ...);
        }(std::make_index_sequence<event_field_count<E>>{});
    } else {
        using unit = typename T::unit;
        vec<unit> times;
        times.reserve(count);
        for (const TextEvent<T>& ev : events) {
            times.push_back(checked_event_field<TextEvent<T>, 0>(ev.time));
        }
        sch_ch.push_back(box_schema(make_schema_val(scalar_format<unit>(), "time")));
        arr_ch.push_back(make_primitive_col(std::move(times)));
        auto [ss, sa] = make_utf8_col("text", count, [&](auto&& fn) {
            for (const TextEvent<T>& ev : events) { fn(std::string_view(ev.text)); }
        });
        sch_ch.push_back(std::move(ss));
        arr_ch.push_back(std::move(sa));
    }

    vec<char> meta = include_meta ? encode_metadata({
                                        {"symusic:event", event_name<E>},
                                        {"symusic:ttype", unit_tag_name<T>()},
                                    }) :
                                    vec<char>{};
    return {
        UniqueArrowSchema(make_schema_val("+s", "", std::move(sch_ch), std::move(meta))),
        UniqueArrowArray(make_array_val(static_cast<i64>(count), {nullptr}, std::move(arr_ch))),
    };
}

template<TType T, typename ScoreLike>
[[nodiscard]] ArrowBatch build_score_notes_arrow(const ScoreLike& score, const i32 tpq) {
    using unit = typename T::unit;
    (void)checked_tpq(tpq);
    const auto&       tracks = stored_range(score.tracks);
    const std::size_t total  = score_note_count(score);

    vec<u32>               track_idx;
    vec<u8>                progs;
    vec<u8>                drums;
    vec<std::optional<u8>> chans;
    vec<unit>              times;
    vec<unit>              durs;
    vec<i8>                pitches;
    vec<i8>                vels;
    track_idx.reserve(total);
    progs.reserve(total);
    drums.reserve(total);
    chans.reserve(total);
    times.reserve(total);
    durs.reserve(total);
    pitches.reserve(total);
    vels.reserve(total);

    for (std::size_t ti = 0; ti < tracks.size(); ++ti) {
        if (ti > static_cast<std::size_t>(std::numeric_limits<u32>::max())) {
            throw std::overflow_error("track_index exceeds uint32 range");
        }
        const auto& tr   = tracks[ti];
        const auto  tu32 = static_cast<u32>(ti);
        const u8    prog = checked_program(tr.program);
        const u8    drum = tr.is_drum ? u8{1} : u8{0};
        const auto  chan = checked_track_channel(tr.channel, tr.is_drum);
        for (const Note<T>& n : stored_range(tr.notes)) {
            times.push_back(checked_event_field<Note<T>, 0>(n.time));
            durs.push_back(checked_event_field<Note<T>, 1>(n.duration));
            pitches.push_back(checked_event_field<Note<T>, 2>(n.pitch));
            vels.push_back(checked_event_field<Note<T>, 3>(n.velocity));
            track_idx.push_back(tu32);
            progs.push_back(prog);
            drums.push_back(drum);
            chans.push_back(chan);
        }
    }

    const std::string   tpq_s = std::to_string(tpq);
    vec<OwnedSchemaPtr> sch_ch;
    sch_ch.push_back(box_schema(make_schema_val("I", "track_index")));
    sch_ch.push_back(box_schema(make_schema_val("C", "program")));
    sch_ch.push_back(box_schema(make_schema_val("b", "is_drum")));
    sch_ch.push_back(box_schema(make_schema_val("C", "channel", {}, {}, ARROW_FLAG_NULLABLE)));
    sch_ch.push_back(box_schema(make_schema_val(scalar_format<unit>(), "time")));
    sch_ch.push_back(box_schema(make_schema_val(scalar_format<unit>(), "duration")));
    sch_ch.push_back(box_schema(make_schema_val("c", "pitch")));
    sch_ch.push_back(box_schema(make_schema_val("c", "velocity")));

    vec<OwnedArrayPtr> arr_ch;
    arr_ch.push_back(make_primitive_col(std::move(track_idx)));
    arr_ch.push_back(make_primitive_col(std::move(progs)));
    arr_ch.push_back(make_bool_col(drums));
    arr_ch.push_back(make_nullable_u8_col(chans));
    arr_ch.push_back(make_primitive_col(std::move(times)));
    arr_ch.push_back(make_primitive_col(std::move(durs)));
    arr_ch.push_back(make_primitive_col(std::move(pitches)));
    arr_ch.push_back(make_primitive_col(std::move(vels)));

    auto meta = encode_metadata({
        {"symusic:table", "score_notes"},
        {"symusic:ttype", unit_tag_name<T>()},
        {"symusic:tpq", tpq_s},
    });
    return {
        UniqueArrowSchema(make_schema_val("+s", "", std::move(sch_ch), std::move(meta))),
        UniqueArrowArray(make_array_val(static_cast<i64>(total), {nullptr}, std::move(arr_ch))),
    };
}

template<TType T, typename ScoreLike>
[[nodiscard]] ArrowBatch build_score_arrow(const ScoreLike& score, const i32 tpq) {
    (void)checked_tpq(tpq);
    const auto&       tracks = stored_range(score.tracks);
    const std::size_t m      = tracks.size();

    vec<u8>                progs;
    vec<u8>                drums;
    vec<std::optional<u8>> chans;
    progs.reserve(m);
    drums.reserve(m);
    chans.reserve(m);
    for (const auto& tr : tracks) {
        progs.push_back(checked_program(tr.program));
        drums.push_back(tr.is_drum ? u8{1} : u8{0});
        chans.push_back(checked_track_channel(tr.channel, tr.is_drum));
    }
    auto [name_s, name_a] = make_utf8_col("name", m, [&](auto&& fn) {
        for (const auto& tr : tracks) { fn(std::string_view(tr.name)); }
    });

    auto flatten_track_events = [&]<TimeEvent E>(const char* col_name, auto get_list) {
        vec<i64>    offs;
        std::size_t total = 0;
        offs.reserve(m + 1);
        offs.push_back(0);
        for (const auto& tr : tracks) {
            const std::size_t n = stored_range(get_list(tr)).size();
            if (n > std::numeric_limits<std::size_t>::max() - total) {
                throw std::overflow_error("Arrow track event list exceeds size_t");
            }
            total += n;
            offs.push_back(static_cast<i64>(total));
        }
        vec<E> flat;
        flat.reserve(total);
        for (const auto& tr : tracks) {
            const auto& lst = stored_range(get_list(tr));
            flat.insert(flat.end(), lst.begin(), lst.end());
        }
        return wrap_large_list(col_name, std::move(offs), build_events_arrow<E>(flat, false));
    };

    auto [notes_s, notes_a] = flatten_track_events.template operator()<Note<T>>(
        "notes", [](const auto& tr) -> const auto& { return tr.notes; }
    );
    auto [cc_s, cc_a] = flatten_track_events.template operator()<ControlChange<T>>(
        "controls", [](const auto& tr) -> const auto& { return tr.controls; }
    );
    auto [pb_s, pb_a] = flatten_track_events.template operator()<PitchBend<T>>(
        "pitch_bends", [](const auto& tr) -> const auto& { return tr.pitch_bends; }
    );
    auto [lyr_s, lyr_a] = flatten_track_events.template operator()<TextEvent<T>>(
        "lyrics", [](const auto& tr) -> const auto& { return tr.lyrics; }
    );

    vec<OwnedSchemaPtr> tr_sch;
    tr_sch.push_back(std::move(name_s));
    tr_sch.push_back(box_schema(make_schema_val("C", "program")));
    tr_sch.push_back(box_schema(make_schema_val("b", "is_drum")));
    tr_sch.push_back(box_schema(make_schema_val("C", "channel", {}, {}, ARROW_FLAG_NULLABLE)));
    tr_sch.push_back(std::move(notes_s));
    tr_sch.push_back(std::move(cc_s));
    tr_sch.push_back(std::move(pb_s));
    tr_sch.push_back(std::move(lyr_s));

    vec<OwnedArrayPtr> tr_arr;
    tr_arr.push_back(std::move(name_a));
    tr_arr.push_back(make_primitive_col(std::move(progs)));
    tr_arr.push_back(make_bool_col(drums));
    tr_arr.push_back(make_nullable_u8_col(chans));
    tr_arr.push_back(std::move(notes_a));
    tr_arr.push_back(std::move(cc_a));
    tr_arr.push_back(std::move(pb_a));
    tr_arr.push_back(std::move(lyr_a));

    ArrowBatch tracks_batch{
        UniqueArrowSchema(make_schema_val("+s", "item", std::move(tr_sch))),
        UniqueArrowArray(make_array_val(static_cast<i64>(m), {nullptr}, std::move(tr_arr))),
    };
    auto [tracks_s, tracks_a]
        = wrap_large_list("tracks", vec<i64>{0, static_cast<i64>(m)}, std::move(tracks_batch));

    auto wrap_single_events = []<TimeEvent E>(const char* name, const auto& list_ref) {
        const auto& rng = stored_range(list_ref);
        return wrap_large_list(
            name, vec<i64>{0, static_cast<i64>(rng.size())}, build_events_arrow<E>(rng, false)
        );
    };
    auto [ts_s, ts_a] = wrap_single_events.template operator()<TimeSignature<T>>(
        "time_signatures", score.time_signatures
    );
    auto [ks_s, ks_a] = wrap_single_events.template operator()<KeySignature<T>>(
        "key_signatures", score.key_signatures
    );
    auto [tm_s, tm_a] = wrap_single_events.template operator()<Tempo<T>>("tempos", score.tempos);
    auto [mk_s, mk_a]
        = wrap_single_events.template operator()<TextEvent<T>>("markers", score.markers);

    vec<OwnedSchemaPtr> root_s;
    root_s.push_back(box_schema(make_schema_val("i", "tpq")));
    root_s.push_back(std::move(tracks_s));
    root_s.push_back(std::move(ts_s));
    root_s.push_back(std::move(ks_s));
    root_s.push_back(std::move(tm_s));
    root_s.push_back(std::move(mk_s));

    vec<OwnedArrayPtr> root_a;
    root_a.push_back(make_primitive_col(vec<i32>{tpq}));
    root_a.push_back(std::move(tracks_a));
    root_a.push_back(std::move(ts_a));
    root_a.push_back(std::move(ks_a));
    root_a.push_back(std::move(tm_a));
    root_a.push_back(std::move(mk_a));

    auto meta = encode_metadata({
        {"symusic:type", "Score"},
        {"symusic:ttype", unit_tag_name<T>()},
    });
    return {
        UniqueArrowSchema(make_schema_val("+s", "", std::move(root_s), std::move(meta))),
        UniqueArrowArray(make_array_val(1, {nullptr}, std::move(root_a))),
    };
}

enum class ArrowUnit : u8 {
    Tick    = 0,
    Quarter = 1,
    Second  = 2,
};

[[nodiscard]] ArrowUnit infer_arrow_unit(const ArrowSchema& schema);

}   // namespace symusic::detail::arrow
