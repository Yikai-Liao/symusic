#include "io/arrow_impl.h"

namespace symusic {

namespace detail::arrow {
namespace {

constexpr std::size_t MAX_ARROW_INDEX = static_cast<std::size_t>(std::min<u64>(
    static_cast<u64>(std::numeric_limits<i64>::max()),
    static_cast<u64>(std::numeric_limits<std::size_t>::max())
));

[[nodiscard]] std::size_t checked_arrow_len(const i64 v, const char* what) {
    if (v < 0 || static_cast<u64>(v) > MAX_ARROW_INDEX) {
        throw std::invalid_argument(std::string("Invalid Arrow ") + what);
    }
    return static_cast<std::size_t>(v);
}

[[nodiscard]] std::pair<std::size_t, std::size_t> checked_col_bounds(const ArrowArray& col) {
    if (col.null_count < -1) { throw std::invalid_argument("Invalid Arrow null_count"); }
    const std::size_t off = checked_arrow_len(col.offset, "offset");
    const std::size_t len = checked_arrow_len(col.length, "length");
    if (len > MAX_ARROW_INDEX - off) {
        throw std::invalid_argument("Arrow offset + length overflows index range");
    }
    return {off, len};
}

[[nodiscard]] bool bit_is_set(const u8* bm, const std::size_t bit) noexcept {
    return ((static_cast<u32>(bm[bit >> 3u]) >> (bit & 7u)) & 1u) != 0u;
}

void check_no_nulls(
    const ArrowArray& col, const std::size_t off, const std::size_t len, const std::string_view name
) {
    if (col.null_count < -1) { throw std::invalid_argument("Invalid Arrow null_count"); }
    if (len == 0) { return; }
    if (col.n_buffers >= 1 && col.buffers != nullptr && col.buffers[0] != nullptr
        && col.null_count != 0) {
        const auto* bm = static_cast<const u8*>(col.buffers[0]);
        for (std::size_t r = 0; r < len; ++r) {
            if (!bit_is_set(bm, off + r)) {
                throw std::invalid_argument(
                    "from_arrow does not accept null values in column '" + std::string(name) + "'"
                );
            }
        }
        return;
    }
    if (col.null_count > 0) {
        throw std::invalid_argument(
            "from_arrow does not accept null values in column '" + std::string(name) + "'"
        );
    }
}

void check_plain_column(
    const ArrowSchema&     s,
    const ArrowArray&      col,
    const std::size_t      off,
    const std::size_t      len,
    const std::string_view name
) {
    if (s.dictionary != nullptr || col.dictionary != nullptr) {
        throw std::invalid_argument(
            "Dictionary-encoded Arrow column '" + std::string(name) + "' is not supported"
        );
    }
    check_no_nulls(col, off, len, name);
}

[[nodiscard]] std::size_t find_child(const ArrowSchema& s, const std::string_view wanted) {
    if (s.n_children < 0 || !std::in_range<std::size_t>(s.n_children)
        || (s.n_children > 0 && s.children == nullptr)) {
        throw std::invalid_argument("Malformed Arrow struct schema");
    }
    std::optional<std::size_t> found;
    for (i64 c = 0; c < s.n_children; ++c) {
        if (s.children[c] == nullptr) {
            throw std::invalid_argument("Malformed null child in Arrow schema");
        }
        const char* cname = s.children[c]->name;
        if (cname != nullptr && std::string_view(cname) == wanted) {
            if (found.has_value()) {
                throw std::invalid_argument(
                    "Duplicate column '" + std::string(wanted) + "' in Arrow schema"
                );
            }
            found = static_cast<std::size_t>(c);
        }
    }
    if (!found.has_value()) {
        throw std::invalid_argument("Missing required Arrow column '" + std::string(wanted) + "'");
    }
    return *found;
}

[[nodiscard]] ArrowArray slice_child(
    const ArrowArray& child, const std::size_t off_add, const std::size_t len
) {
    const auto [child_off, child_len] = checked_col_bounds(child);
    if (off_add > child_len || len > child_len - off_add) {
        throw std::invalid_argument("Arrow slice exceeds child array bounds");
    }
    ArrowArray out = child;
    out.offset     = static_cast<i64>(child_off) + static_cast<i64>(off_add);
    out.length     = static_cast<i64>(len);
    out.release    = nullptr;
    return out;
}

void append_strings(
    vec<std::string>& out, const ArrowSchema& s, const ArrowArray& col, const std::string_view name
) {
    const auto [off, len] = checked_col_bounds(col);
    check_plain_column(s, col, off, len, name);
    if (len == 0) { return; }
    const std::string_view fmt(s.format ? s.format : "");
    out.reserve(out.size() + len);

    auto read_offsets = [&]<typename OffT>() {
        if (col.n_buffers < 3 || col.buffers == nullptr || col.buffers[1] == nullptr) {
            throw std::invalid_argument("Malformed Arrow utf8 buffers");
        }
        const auto* offs  = static_cast<const OffT*>(col.buffers[1]);
        const auto* chars = static_cast<const char*>(col.buffers[2]);
        for (std::size_t r = 0; r < len; ++r) {
            const OffT lo = offs[off + r];
            const OffT hi = offs[off + r + 1];
            if (lo < 0 || hi < lo || !std::in_range<std::size_t>(hi)
                || (hi > lo && chars == nullptr)) {
                throw std::invalid_argument("Invalid Arrow utf8 offsets");
            }
            const auto             lo_sz = static_cast<std::size_t>(lo);
            const auto             n_sz  = static_cast<std::size_t>(hi - lo);
            const std::string_view sv(n_sz != 0 ? chars + lo_sz : "", n_sz);
            if (!is_valid_utf8(sv)) {
                throw std::invalid_argument("Arrow text column contains invalid UTF-8");
            }
            out.emplace_back(sv);
        }
    };

    if (fmt == "u") { return read_offsets.template operator()<i32>(); }
    if (fmt == "U") { return read_offsets.template operator()<i64>(); }
    if (fmt == "vu") {
        if (col.n_buffers < 2 || col.buffers == nullptr || col.buffers[1] == nullptr) {
            throw std::invalid_argument("Malformed Arrow utf8_view buffers");
        }
        const auto* views = static_cast<const u8*>(col.buffers[1]);
        for (std::size_t r = 0; r < len; ++r) {
            const u8* v = views + (off + r) * 16;
            i32       slen{};
            std::memcpy(&slen, v, sizeof(i32));
            if (slen < 0) { throw std::invalid_argument("Negative Arrow utf8_view length"); }
            std::string_view sv;
            if (slen <= 12) {
                sv = std::string_view(
                    reinterpret_cast<const char*>(v + 4), static_cast<std::size_t>(slen)
                );
            } else {
                i32 bidx{};
                i32 boff{};
                std::memcpy(&bidx, v + 8, sizeof(i32));
                std::memcpy(&boff, v + 12, sizeof(i32));
                // Arrow C Data Interface utf8_view layout: buffers[0]=validity, buffers[1]=views,
                // buffers[2..2+K-1]=variadic data buffers, buffers[2+K]=int64_t[K] buffer sizes.
                if (col.n_buffers < 4 || bidx < 0 || boff < 0
                    || static_cast<i64>(bidx) >= col.n_buffers - 3
                    || col.buffers[2 + bidx] == nullptr
                    || col.buffers[col.n_buffers - 1] == nullptr) {
                    throw std::invalid_argument("Out-of-bounds Arrow utf8_view buffer index");
                }
                const auto* sizes    = static_cast<const i64*>(col.buffers[col.n_buffers - 1]);
                const i64   buf_size = sizes[bidx];
                if (buf_size < 0 || static_cast<i64>(boff) + static_cast<i64>(slen) > buf_size) {
                    throw std::invalid_argument("Out-of-bounds Arrow utf8_view slice");
                }
                const auto* data = static_cast<const char*>(col.buffers[2 + bidx]);
                sv               = std::string_view(data + boff, static_cast<std::size_t>(slen));
            }
            if (!is_valid_utf8(sv)) {
                throw std::invalid_argument("Arrow text column contains invalid UTF-8");
            }
            out.emplace_back(sv);
        }
        return;
    }
    throw std::invalid_argument(
        "Arrow column '" + std::string(name) + "' must have utf8 string type"
    );
}

void append_bools(
    vec<bool>& out, const ArrowSchema& s, const ArrowArray& col, const std::string_view name
) {
    const auto [off, len] = checked_col_bounds(col);
    check_plain_column(s, col, off, len, name);
    if (len == 0) { return; }
    if (std::string_view(s.format ? s.format : "") != "b") {
        throw std::invalid_argument("Arrow column '" + std::string(name) + "' must have bool type");
    }
    if (col.n_buffers < 2 || col.buffers == nullptr || col.buffers[1] == nullptr) {
        throw std::invalid_argument("Malformed Arrow bool buffer");
    }
    const auto* bits = static_cast<const u8*>(col.buffers[1]);
    out.reserve(out.size() + len);
    for (std::size_t r = 0; r < len; ++r) { out.push_back(bit_is_set(bits, off + r)); }
}

template<typename ValidFn, typename EmitFn>
void scan_int_buffer(
    const ArrowSchema&     s,
    const ArrowArray&      col,
    const std::string_view name,
    const bool             is_tick_time,
    ValidFn&&              is_valid,
    EmitFn&&               emit
) {
    const auto [off, len] = checked_col_bounds(col);
    if (len == 0) { return; }
    if (col.n_buffers < 2 || col.buffers == nullptr || col.buffers[1] == nullptr) {
        throw std::invalid_argument("Malformed Arrow integer buffer");
    }
    const void*            buf = col.buffers[1];
    const std::string_view fmt(s.format ? s.format : "");
    auto                   run_s = [&]<typename Src>() {
        const auto* p = static_cast<const Src*>(buf) + off;
        for (std::size_t r = 0; r < len; ++r) {
            if (is_valid(r)) { emit(r, static_cast<i64>(p[r])); }
        }
    };
    auto run_u = [&]<typename Src>() {
        const auto* p = static_cast<const Src*>(buf) + off;
        for (std::size_t r = 0; r < len; ++r) {
            if (!is_valid(r)) { continue; }
            if constexpr (sizeof(Src) >= sizeof(u64)) {
                if (p[r] > static_cast<u64>(std::numeric_limits<i64>::max())) {
                    if (is_tick_time) {
                        throw std::overflow_error(std::string(name) + " exceeds 32-bit Tick range");
                    }
                    throw std::invalid_argument(std::string(name) + " is out of range");
                }
            }
            emit(r, static_cast<i64>(p[r]));
        }
    };
    if (fmt == "c") { return run_s.template operator()<i8>(); }
    if (fmt == "s") { return run_s.template operator()<i16>(); }
    if (fmt == "i") { return run_s.template operator()<i32>(); }
    if (fmt == "l") { return run_s.template operator()<i64>(); }
    if (fmt == "C") { return run_u.template operator()<u8>(); }
    if (fmt == "S") { return run_u.template operator()<u16>(); }
    if (fmt == "I") { return run_u.template operator()<u32>(); }
    if (fmt == "L") { return run_u.template operator()<u64>(); }
    throw std::invalid_argument("Arrow column '" + std::string(name) + "' must have integer type");
}

template<typename Fn>
void visit_ints(
    const ArrowSchema&     s,
    const ArrowArray&      col,
    const std::string_view name,
    const bool             is_tick_time,
    Fn&&                   fn
) {
    const auto [off, len] = checked_col_bounds(col);
    check_plain_column(s, col, off, len, name);
    scan_int_buffer(
        s,
        col,
        name,
        is_tick_time,
        [](std::size_t) { return true; },
        [&](std::size_t, const i64 v) { fn(v); }
    );
}

[[nodiscard]] vec<std::optional<u8>> read_nullable_channels(
    const ArrowSchema& s, const ArrowArray& col, const vec<bool>& drums
) {
    if (s.dictionary != nullptr || col.dictionary != nullptr) {
        throw std::invalid_argument("Dictionary-encoded Arrow column 'channel' is not supported");
    }
    const auto [off, len] = checked_col_bounds(col);
    vec<std::optional<u8>> out(len, std::nullopt);
    if (len == 0 || std::string_view(s.format ? s.format : "") == "n") { return out; }
    const u8* bm = (col.n_buffers >= 1 && col.buffers != nullptr) ?
                       static_cast<const u8*>(col.buffers[0]) :
                       nullptr;
    if (col.null_count > 0 && bm == nullptr) {
        throw std::invalid_argument("Malformed Arrow null bitmap in column 'channel'");
    }
    scan_int_buffer(
        s,
        col,
        "channel",
        false,
        [&](const std::size_t r) noexcept {
            return bm == nullptr || col.null_count == 0 || bit_is_set(bm, off + r);
        },
        [&](const std::size_t r, const i64 v) { out[r] = checked_track_channel(v, drums[r]); }
    );
    return out;
}

template<typename Fn>
void visit_floats(
    const ArrowSchema& s, const ArrowArray& col, const std::string_view name, Fn&& fn
) {
    const auto [off, len] = checked_col_bounds(col);
    check_plain_column(s, col, off, len, name);
    if (len == 0) { return; }
    if (col.n_buffers < 2 || col.buffers == nullptr || col.buffers[1] == nullptr) {
        throw std::invalid_argument("Malformed Arrow numeric buffer");
    }
    const void*            buf = col.buffers[1];
    const std::string_view fmt(s.format ? s.format : "");
    auto                   run = [&]<typename Src>() {
        const auto* p = static_cast<const Src*>(buf) + off;
        for (std::size_t r = 0; r < len; ++r) { fn(static_cast<f64>(p[r])); }
    };
    if (fmt == "f") { return run.template operator()<f32>(); }
    if (fmt == "g") { return run.template operator()<f64>(); }
    if (fmt == "c") { return run.template operator()<i8>(); }
    if (fmt == "s") { return run.template operator()<i16>(); }
    if (fmt == "i") { return run.template operator()<i32>(); }
    if (fmt == "l") { return run.template operator()<i64>(); }
    if (fmt == "C") { return run.template operator()<u8>(); }
    if (fmt == "S") { return run.template operator()<u16>(); }
    if (fmt == "I") { return run.template operator()<u32>(); }
    if (fmt == "L") { return run.template operator()<u64>(); }
    throw std::invalid_argument("Arrow column '" + std::string(name) + "' must have numeric type");
}

[[nodiscard]] std::pair<const ArrowSchema&, ArrowArray> slice_list_row(
    const ArrowSchema& ls, const ArrowArray& la, const std::size_t row, const std::string_view name
) {
    const std::string_view fmt(ls.format ? ls.format : "");
    if (ls.dictionary != nullptr || la.dictionary != nullptr || (fmt != "+l" && fmt != "+L")
        || ls.n_children != 1 || ls.children == nullptr || ls.children[0] == nullptr
        || la.n_children != 1 || la.children == nullptr || la.children[0] == nullptr
        || la.n_buffers < 2 || la.buffers == nullptr || la.buffers[1] == nullptr) {
        throw std::invalid_argument("Arrow column '" + std::string(name) + "' must be a list");
    }
    const auto [la_off, la_len] = checked_col_bounds(la);
    if (row >= la_len) { throw std::invalid_argument("Arrow list row out of bounds"); }
    const std::size_t idx = la_off + row;
    check_no_nulls(la, idx, 1, name);
    i64 lo = 0;
    i64 hi = 0;
    if (fmt == "+l") {
        const auto* offs = static_cast<const i32*>(la.buffers[1]);
        lo               = offs[idx];
        hi               = offs[idx + 1];
    } else {
        const auto* offs = static_cast<const i64*>(la.buffers[1]);
        lo               = offs[idx];
        hi               = offs[idx + 1];
    }
    if (lo < 0 || hi < lo) { throw std::invalid_argument("Invalid Arrow list offsets"); }
    return {
        *ls.children[0],
        slice_child(
            *la.children[0],
            checked_arrow_len(lo, "list offset"),
            checked_arrow_len(hi - lo, "list length")
        ),
    };
}

[[nodiscard]] bool is_int_format(const std::string_view fmt) noexcept {
    return fmt == "c" || fmt == "s" || fmt == "i" || fmt == "l" || fmt == "C" || fmt == "S"
           || fmt == "I" || fmt == "L";
}

[[nodiscard]] ArrowUnit infer_unit_from_time_fmt(const std::string_view fmt) {
    if (is_int_format(fmt)) { return ArrowUnit::Tick; }
    if (fmt == "f" || fmt == "g") {
        throw std::invalid_argument(
            "Cannot infer Quarter vs Second from float 'time' column without symusic:ttype "
            "metadata; pass ttype=Quarter or ttype=Second explicitly"
        );
    }
    throw std::invalid_argument("Arrow 'time' column must have numeric type");
}

template<TType T>
[[nodiscard]] Score<T> decode_score_raw(
    const ArrowSchema& root_s, const std::span<const ArrowArray> batches
) {
    if (root_s.dictionary != nullptr || std::string_view(root_s.format ? root_s.format : "") != "+s"
        || root_s.n_children != 6) {
        throw std::invalid_argument("Score.from_arrow expects a 6-column Score struct schema");
    }
    const std::size_t i_tpq = find_child(root_s, "tpq");
    const std::size_t i_tr  = find_child(root_s, "tracks");
    const std::size_t i_ts  = find_child(root_s, "time_signatures");
    const std::size_t i_ks  = find_child(root_s, "key_signatures");
    const std::size_t i_tm  = find_child(root_s, "tempos");
    const std::size_t i_mk  = find_child(root_s, "markers");

    const ArrowArray* target = nullptr;
    for (const ArrowArray& b : batches) {
        if (b.dictionary != nullptr) { throw std::invalid_argument("Invalid Arrow batch"); }
        const auto [boff, blen] = checked_col_bounds(b);
        (void)boff;
        if (blen > 0) {
            if (blen > 1 || target != nullptr) {
                throw std::invalid_argument("Score.from_arrow expects a 1-row Score batch");
            }
            target = &b;
        }
    }
    if (target == nullptr) {
        throw std::invalid_argument("Score.from_arrow expects a 1-row Score batch, got 0 rows");
    }
    if (target->n_children != root_s.n_children || target->children == nullptr) {
        throw std::invalid_argument("Arrow Score batch child count mismatch");
    }
    const auto row = static_cast<std::size_t>(target->offset);
    check_no_nulls(*target, row, 1, "Score");

    i32 tpq_val = 960;
    visit_ints(
        *root_s.children[i_tpq],
        slice_child(*target->children[i_tpq], row, 1),
        "tpq",
        false,
        [&](const i64 v) { tpq_val = checked_tpq(v); }
    );

    auto [tr_s, tr_a]
        = slice_list_row(*root_s.children[i_tr], *target->children[i_tr], row, "tracks");
    if (tr_s.dictionary != nullptr || std::string_view(tr_s.format ? tr_s.format : "") != "+s"
        || (tr_s.n_children != 7 && tr_s.n_children != 8)) {
        throw std::invalid_argument("Arrow tracks item must be a 7- or 8-field Track struct");
    }
    if (tr_a.dictionary != nullptr || tr_a.n_children != tr_s.n_children
        || tr_a.children == nullptr) {
        throw std::invalid_argument("Arrow Track struct child count mismatch");
    }
    const auto m      = static_cast<std::size_t>(tr_a.length);
    const auto tr_off = static_cast<std::size_t>(tr_a.offset);
    check_no_nulls(tr_a, tr_off, m, "Track");

    const std::size_t                t_name = find_child(tr_s, "name");
    const std::size_t                t_prog = find_child(tr_s, "program");
    const std::size_t                t_drum = find_child(tr_s, "is_drum");
    const std::size_t                t_note = find_child(tr_s, "notes");
    const std::size_t                t_cc   = find_child(tr_s, "controls");
    const std::size_t                t_pb   = find_child(tr_s, "pitch_bends");
    const std::size_t                t_lyr  = find_child(tr_s, "lyrics");
    const std::optional<std::size_t> t_chan
        = (tr_s.n_children == 8) ? std::optional<std::size_t>(find_child(tr_s, "channel")) :
                                   std::nullopt;

    vec<std::string> names;
    append_strings(
        names, *tr_s.children[t_name], slice_child(*tr_a.children[t_name], tr_off, m), "name"
    );
    vec<u8> progs;
    progs.reserve(m);
    visit_ints(
        *tr_s.children[t_prog],
        slice_child(*tr_a.children[t_prog], tr_off, m),
        "program",
        false,
        [&](const i64 v) { progs.push_back(checked_program(v)); }
    );
    vec<bool> drums;
    append_bools(
        drums, *tr_s.children[t_drum], slice_child(*tr_a.children[t_drum], tr_off, m), "is_drum"
    );
    vec<std::optional<u8>> chans
        = t_chan.has_value() ?
              read_nullable_channels(
                  *tr_s.children[*t_chan], slice_child(*tr_a.children[*t_chan], tr_off, m), drums
              ) :
              vec<std::optional<u8>>(m, std::nullopt);

    const ArrowArray tr_notes_col = slice_child(*tr_a.children[t_note], tr_off, m);
    const ArrowArray tr_cc_col    = slice_child(*tr_a.children[t_cc], tr_off, m);
    const ArrowArray tr_pb_col    = slice_child(*tr_a.children[t_pb], tr_off, m);
    const ArrowArray tr_lyr_col   = slice_child(*tr_a.children[t_lyr], tr_off, m);

    vec<Track<T>> tracks;
    tracks.reserve(m);
    for (std::size_t r = 0; r < m; ++r) {
        auto [ns, na] = slice_list_row(*tr_s.children[t_note], tr_notes_col, r, "notes");
        auto [cs, ca] = slice_list_row(*tr_s.children[t_cc], tr_cc_col, r, "controls");
        auto [ps, pa] = slice_list_row(*tr_s.children[t_pb], tr_pb_col, r, "pitch_bends");
        auto [ls, la] = slice_list_row(*tr_s.children[t_lyr], tr_lyr_col, r, "lyrics");
        tracks.emplace_back(
            std::move(names[r]),
            static_cast<i64>(progs[r]),
            drums[r],
            events_from_arrow<Note<T>>(ns, na),
            events_from_arrow<ControlChange<T>>(cs, ca),
            events_from_arrow<PitchBend<T>>(ps, pa),
            events_from_arrow<TextEvent<T>>(ls, la),
            chans[r]
        );
    }

    auto read_meta_events = [&]<TimeEvent E>(const std::size_t idx, const std::string_view cname) {
        auto [es, ea] = slice_list_row(*root_s.children[idx], *target->children[idx], row, cname);
        return events_from_arrow<E>(es, ea);
    };
    return Score<T>(
        static_cast<i64>(tpq_val),
        std::move(tracks),
        read_meta_events.template operator()<TimeSignature<T>>(i_ts, "time_signatures"),
        read_meta_events.template operator()<KeySignature<T>>(i_ks, "key_signatures"),
        read_meta_events.template operator()<Tempo<T>>(i_tm, "tempos"),
        read_meta_events.template operator()<TextEvent<T>>(i_mk, "markers")
    );
}

}   // namespace

ArrowUnit infer_arrow_unit(const ArrowSchema& schema) {
    const auto meta = decode_metadata(schema.metadata);
    if (const auto it = meta.find("symusic:ttype"); it != meta.end()) {
        if (it->second == "Tick") { return ArrowUnit::Tick; }
        if (it->second == "Quarter") { return ArrowUnit::Quarter; }
        if (it->second == "Second") { return ArrowUnit::Second; }
        throw std::invalid_argument("Unsupported symusic:ttype metadata '" + it->second + "'");
    }
    for (i64 c = 0; c < schema.n_children; ++c) {
        const ArrowSchema* ch = schema.children ? schema.children[c] : nullptr;
        if (ch != nullptr && ch->name != nullptr && std::string_view(ch->name) == "time") {
            if (ch->dictionary != nullptr) {
                throw std::invalid_argument(
                    "Dictionary-encoded Arrow column 'time' is not supported"
                );
            }
            return infer_unit_from_time_fmt(ch->format ? ch->format : "");
        }
    }
    for (i64 c = 0; c < schema.n_children; ++c) {
        const ArrowSchema* ch = schema.children ? schema.children[c] : nullptr;
        if (ch != nullptr && ch->name != nullptr && std::string_view(ch->name) == "tempos"
            && ch->n_children == 1 && ch->children != nullptr && ch->children[0] != nullptr) {
            const ArrowSchema& item = *ch->children[0];
            for (i64 k = 0; k < item.n_children; ++k) {
                const ArrowSchema* f = item.children ? item.children[k] : nullptr;
                if (f != nullptr && f->name != nullptr && std::string_view(f->name) == "time") {
                    if (f->dictionary != nullptr) {
                        throw std::invalid_argument(
                            "Dictionary-encoded Arrow column 'time' is not supported"
                        );
                    }
                    return infer_unit_from_time_fmt(f->format ? f->format : "");
                }
            }
        }
    }
    throw std::invalid_argument("Arrow schema missing 'time' column or symusic:ttype metadata");
}

}   // namespace detail::arrow

template<TimeEvent E>
ArrowBatch to_arrow(const std::span<const E> events) {
    return detail::arrow::build_events_arrow<E>(events, true);
}

template<TimeEvent E>
vec<E> events_from_arrow(const ArrowSchema& schema, const std::span<const ArrowArray> batches) {
    namespace da = detail::arrow;
    if (schema.dictionary != nullptr
        || std::string_view(schema.format ? schema.format : "") != "+s") {
        throw std::invalid_argument("from_arrow expects a struct/RecordBatch Arrow schema ('+s')");
    }
    constexpr std::size_t FIELDS = detail::event_field_count<E>;
    if (schema.n_children != static_cast<i64>(FIELDS)) {
        throw std::invalid_argument(
            "from_arrow expected " + std::to_string(FIELDS) + " columns for "
            + std::string(detail::event_name<E>) + ", got " + std::to_string(schema.n_children)
        );
    }
    std::array<std::size_t, FIELDS> cidx{};
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        ((cidx[I] = da::find_child(schema, std::get<I>(detail::event_fields<E>).first)), ...);
    }(std::make_index_sequence<FIELDS>{});

    return [&]<std::size_t... I>(std::index_sequence<I...>) {
        std::tuple<vec<detail::EventField<E, I>>...> cols;
        std::size_t                                  total = 0;
        for (const ArrowArray& b : batches) {
            if (b.dictionary != nullptr) {
                throw std::invalid_argument("Invalid Arrow batch length, offset, or dictionary");
            }
            const auto [boff, blen] = da::checked_col_bounds(b);
            da::check_no_nulls(b, boff, blen, "struct");
            if (b.n_children != schema.n_children || (blen > 0 && b.children == nullptr)) {
                throw std::invalid_argument("Arrow batch child count does not match schema");
            }
            if (blen == 0) { continue; }
            if (blen > std::numeric_limits<std::size_t>::max() - total) {
                throw std::overflow_error("Arrow event stream exceeds size_t");
            }
            total += blen;
            (
                [&]() {
                    using Field                  = detail::EventField<E, I>;
                    const std::size_t      c     = cidx[I];
                    const ArrowSchema&     cs    = *schema.children[c];
                    const ArrowArray       ca    = da::slice_child(*b.children[c], boff, blen);
                    const std::string_view fname = std::get<I>(detail::event_fields<E>).first;
                    auto&                  dst   = std::get<I>(cols);
                    if constexpr (std::same_as<Field, std::string>) {
                        da::append_strings(dst, cs, ca, fname);
                    } else if constexpr (std::same_as<Field, bool>) {
                        da::append_bools(dst, cs, ca, fname);
                    } else if constexpr (std::integral<Field>) {
                        constexpr bool is_tick_time = (I == 0) || (HasDuration<E> && I == 1);
                        dst.reserve(dst.size() + blen);
                        da::visit_ints(cs, ca, fname, is_tick_time, [&](const i64 v) {
                            dst.push_back(detail::checked_event_field<E, I>(v));
                        });
                    } else {
                        dst.reserve(dst.size() + blen);
                        da::visit_floats(cs, ca, fname, [&](const f64 v) {
                            dst.push_back(detail::checked_event_field<E, I>(v));
                        });
                    }
                }(),
                ...);
        }
        vec<E> out;
        out.reserve(total);
        for (std::size_t r = 0; r < total; ++r) {
            out.push_back(detail::make_event_from_validated<E>(std::move(std::get<I>(cols)[r])...));
        }
        return out;
    }(std::make_index_sequence<FIELDS>{});
}

template<TType T>
ArrowBatch score_notes_to_arrow(const Score<T>& score) {
    return detail::arrow::build_score_notes_arrow<T>(score, score.tpq());
}

template<TType T>
ArrowBatch to_arrow(const Score<T>& score) {
    return detail::arrow::build_score_arrow<T>(score, score.tpq());
}

AnyScore score_from_arrow(const ArrowSchema& schema, const std::span<const ArrowArray> batches) {
    namespace da = detail::arrow;
    switch (da::infer_arrow_unit(schema)) {
    case da::ArrowUnit::Tick: return AnyScore{da::decode_score_raw<Tick>(schema, batches)};
    case da::ArrowUnit::Quarter: return AnyScore{da::decode_score_raw<Quarter>(schema, batches)};
    case da::ArrowUnit::Second: return AnyScore{da::decode_score_raw<Second>(schema, batches)};
    }
    throw std::invalid_argument("Invalid Arrow time unit");
}

template<TType T>
Score<T> score_from_arrow(const ArrowSchema& schema, const std::span<const ArrowArray> batches) {
    namespace da    = detail::arrow;
    const auto meta = da::decode_metadata(schema.metadata);
    if (meta.contains("symusic:ttype")) {
        return std::visit(
            [](auto&& sc) -> Score<T> {
                using Stored = typename std::decay_t<decltype(sc)>::ttype;
                if constexpr (std::same_as<Stored, T>) {
                    return std::forward<decltype(sc)>(sc);
                } else {
                    return sc.template to<T>();
                }
            },
            score_from_arrow(schema, batches)
        );
    }
    return da::decode_score_raw<T>(schema, batches);
}

#define SYMUSIC_INST_ARROW_EVENT(E)                                          \
    template ArrowBatch   to_arrow<E<Tick>>(std::span<const E<Tick>>);       \
    template ArrowBatch   to_arrow<E<Quarter>>(std::span<const E<Quarter>>); \
    template ArrowBatch   to_arrow<E<Second>>(std::span<const E<Second>>);   \
    template vec<E<Tick>> events_from_arrow<E<Tick>>(                        \
        const ArrowSchema&, std::span<const ArrowArray>                      \
    );                                                                       \
    template vec<E<Quarter>> events_from_arrow<E<Quarter>>(                  \
        const ArrowSchema&, std::span<const ArrowArray>                      \
    );                                                                       \
    template vec<E<Second>> events_from_arrow<E<Second>>(                    \
        const ArrowSchema&, std::span<const ArrowArray>                      \
    );

SYMUSIC_INST_ARROW_EVENT(Note)
SYMUSIC_INST_ARROW_EVENT(Pedal)
SYMUSIC_INST_ARROW_EVENT(ControlChange)
SYMUSIC_INST_ARROW_EVENT(TimeSignature)
SYMUSIC_INST_ARROW_EVENT(KeySignature)
SYMUSIC_INST_ARROW_EVENT(Tempo)
SYMUSIC_INST_ARROW_EVENT(PitchBend)
SYMUSIC_INST_ARROW_EVENT(TextEvent)
#undef SYMUSIC_INST_ARROW_EVENT

template ArrowBatch     score_notes_to_arrow<Tick>(const Score<Tick>&);
template ArrowBatch     score_notes_to_arrow<Quarter>(const Score<Quarter>&);
template ArrowBatch     score_notes_to_arrow<Second>(const Score<Second>&);
template ArrowBatch     to_arrow<Tick>(const Score<Tick>&);
template ArrowBatch     to_arrow<Quarter>(const Score<Quarter>&);
template ArrowBatch     to_arrow<Second>(const Score<Second>&);
template Score<Tick>    score_from_arrow<Tick>(const ArrowSchema&, std::span<const ArrowArray>);
template Score<Quarter> score_from_arrow<Quarter>(const ArrowSchema&, std::span<const ArrowArray>);
template Score<Second>  score_from_arrow<Second>(const ArrowSchema&, std::span<const ArrowArray>);

}   // namespace symusic
