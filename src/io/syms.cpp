#include "syms.h"

namespace symusic::detail::syms {

std::size_t checked_add_size(const std::size_t a, const std::size_t b, const char* const context) {
    if (a > std::numeric_limits<std::size_t>::max() - b) [[unlikely]] {
        throw std::overflow_error(std::string("SYMS ") + context + " size overflows size_t");
    }
    return a + b;
}

SectionLayout plan_sections(
    const std::span<const SectionKind> kinds, const std::span<const u64> counts
) {
    SectionLayout layout{};
    layout.section_count = static_cast<u16>(kinds.size());
    std::size_t cursor   = HEADER_SIZE + kinds.size() * DIR_ENTRY_SIZE;
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const SectionKind kind     = kinds[i];
        const u16         rec_size = record_size_for(kind);
        const u64         count    = counts[i];
        u64               offset   = 0;
        if (count > 0) {
            if (count > std::numeric_limits<std::size_t>::max() / rec_size) [[unlikely]] {
                throw std::overflow_error(
                    std::string("SYMS ") + section_name(kind) + " byte size overflows size_t"
                );
            }
            const auto start = checked_align8(cursor, section_name(kind));
            offset           = start;
            cursor           = checked_add_size(
                start, static_cast<std::size_t>(count) * rec_size, section_name(kind)
            );
        }
        layout.entries[i] = SectionEntry{kind, rec_size, offset, count};
    }
    layout.total_size = cursor;
    return layout;
}

void write_header_and_directory(
    u8* const            dst,
    const i32            tpq,
    const WireTType      ttype,
    const RootKind       root_kind,
    const SectionLayout& layout
) noexcept {
    const std::size_t dir_end
        = HEADER_SIZE + static_cast<std::size_t>(layout.section_count) * DIR_ENTRY_SIZE;
    std::memset(dst, 0, dir_end);
    std::memcpy(dst, MAGIC.data(), MAGIC.size());
    store_le<u32>(dst + HEADER_VERSION, SYMS_VERSION);
    store_le<u64>(dst + HEADER_TOTAL_SIZE, static_cast<u64>(layout.total_size));
    store_le<i32>(dst + HEADER_TPQ, tpq);
    dst[HEADER_TTYPE] = static_cast<u8>(ttype);
    dst[HEADER_ROOT]  = static_cast<u8>(root_kind);
    store_le<u16>(dst + HEADER_SECTION_COUNT, layout.section_count);

    std::size_t cursor = dir_end;
    for (u16 i = 0; i < layout.section_count; ++i) {
        const auto& e   = layout.entries[i];
        u8* const   row = dst + HEADER_SIZE + static_cast<std::size_t>(i) * DIR_ENTRY_SIZE;
        store_le<u16>(row, static_cast<u16>(e.kind));
        store_le<u16>(row + DIRECTORY_RECORD_SIZE, e.record_size);
        store_le<u64>(row + DIRECTORY_OFFSET, e.offset);
        store_le<u64>(row + DIRECTORY_COUNT, e.count);
        if (e.count > 0) {
            const auto start = static_cast<std::size_t>(e.offset);
            if (start > cursor) { std::memset(dst + cursor, 0, start - cursor); }
            cursor = start
                     + static_cast<std::size_t>(e.count) * static_cast<std::size_t>(e.record_size);
        }
    }
}

ParsedHeader parse_header(const std::span<const u8> bytes, std::optional<RootKind> expected_root) {
    if (bytes.size() < HEADER_SIZE) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS header is truncated: expected at least 32 bytes, got "
            + std::to_string(bytes.size())
        );
    }
    const u8* const data = bytes.data();
    if (std::memcmp(data, MAGIC.data(), MAGIC.size()) != 0) [[unlikely]] {
        throw std::invalid_argument("SYMS magic mismatch: expected 'SYMS'");
    }
    const u32 version = load_le<u32>(data + HEADER_VERSION);
    if (version != SYMS_VERSION) [[unlikely]] {
        throw std::invalid_argument(
            "incompatible SYMS version: expected " + std::to_string(SYMS_VERSION) + ", got "
            + std::to_string(version)
        );
    }
    const u64 total_size = load_le<u64>(data + HEADER_TOTAL_SIZE);
    if (total_size != static_cast<u64>(bytes.size())) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS total_size mismatch: header says " + std::to_string(total_size) + ", buffer has "
            + std::to_string(bytes.size())
        );
    }
    require_zero_bytes(data + HEADER_PAD, 8, "header");

    const u8 raw_ttype = data[HEADER_TTYPE];
    if (raw_ttype > static_cast<u8>(WireTType::Second)) [[unlikely]] {
        throw std::invalid_argument("SYMS ttype must be in 0..2, got " + std::to_string(raw_ttype));
    }
    const u8 raw_root = data[HEADER_ROOT];
    if (raw_root > static_cast<u8>(RootKind::TextEventList)) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS root_kind must be in 0..4, got " + std::to_string(raw_root)
        );
    }
    const auto root_kind = static_cast<RootKind>(raw_root);
    if (expected_root && root_kind != *expected_root) [[unlikely]] {
        throw std::invalid_argument("SYMS root_kind mismatch");
    }
    const i32 tpq = load_le<i32>(data + HEADER_TPQ);
    if (root_kind == RootKind::Score) {
        static_cast<void>(checked_tpq(tpq));
    } else if (tpq != 0) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS ticks_per_quarter must be 0 for non-Score root, got " + std::to_string(tpq)
        );
    }

    const u16 sec_count      = load_le<u16>(data + HEADER_SECTION_COUNT);
    const u16 expected_count = expected_section_count(root_kind);
    if (sec_count != expected_count) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS section_count mismatch: expected " + std::to_string(expected_count) + ", got "
            + std::to_string(sec_count)
        );
    }
    const std::size_t dir_end = HEADER_SIZE + static_cast<std::size_t>(sec_count) * DIR_ENTRY_SIZE;
    if (dir_end > bytes.size()) [[unlikely]] {
        throw std::invalid_argument("SYMS section directory is truncated");
    }

    return ParsedHeader{tpq, static_cast<WireTType>(raw_ttype), root_kind, sec_count};
}

ParsedDirectory parse_directory(
    const std::span<const u8> bytes, const std::span<const SectionKind> expected_kinds
) {
    ParsedDirectory dir{};
    dir.section_count         = static_cast<u16>(expected_kinds.size());
    const u8* const   data    = bytes.data();
    const std::size_t dir_end = HEADER_SIZE + expected_kinds.size() * DIR_ENTRY_SIZE;
    std::size_t       cursor  = dir_end;

    for (std::size_t i = 0; i < expected_kinds.size(); ++i) {
        const u8* const   row      = data + HEADER_SIZE + i * DIR_ENTRY_SIZE;
        const u16         raw_kind = load_le<u16>(row);
        const SectionKind expected = expected_kinds[i];
        if (raw_kind != static_cast<u16>(expected)) [[unlikely]] {
            throw std::invalid_argument(
                std::string("SYMS directory[") + std::to_string(i) + "] kind mismatch: expected "
                + section_name(expected)
            );
        }
        const u16 rec_size     = load_le<u16>(row + DIRECTORY_RECORD_SIZE);
        const u16 expected_rec = record_size_for(expected);
        if (rec_size != expected_rec) [[unlikely]] {
            throw std::invalid_argument(
                std::string("SYMS ") + section_name(expected) + " record_size mismatch: expected "
                + std::to_string(expected_rec) + ", got " + std::to_string(rec_size)
            );
        }
        require_zero_bytes(row + DIRECTORY_PAD, 4, "directory entry");

        const u64 offset = load_le<u64>(row + DIRECTORY_OFFSET);
        const u64 count  = load_le<u64>(row + DIRECTORY_COUNT);
        if (count == 0) {
            if (offset != 0) [[unlikely]] {
                throw std::invalid_argument(
                    std::string("SYMS empty ") + section_name(expected) + " offset must be 0, got "
                    + std::to_string(offset)
                );
            }
        } else {
            const std::size_t expected_offset = checked_align8(cursor, section_name(expected));
            if (offset != static_cast<u64>(expected_offset)) [[unlikely]] {
                throw std::invalid_argument(
                    std::string("SYMS ") + section_name(expected)
                    + " offset is not canonical: expected " + std::to_string(expected_offset)
                    + ", got " + std::to_string(offset)
                );
            }
            if (expected_offset > bytes.size()
                || count > (bytes.size() - expected_offset) / rec_size) [[unlikely]] {
                throw std::invalid_argument(
                    std::string("SYMS ") + section_name(expected) + " extends past buffer"
                );
            }
            if (expected_offset > cursor) {
                require_zero_bytes(data + cursor, expected_offset - cursor, "alignment gap");
            }
            cursor = expected_offset + static_cast<std::size_t>(count) * rec_size;
        }
        dir.entries[i] = SectionEntry{expected, rec_size, offset, count};
    }

    if (cursor != bytes.size()) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS trailing bytes after last section: expected " + std::to_string(cursor)
            + " bytes, buffer has " + std::to_string(bytes.size())
        );
    }
    return dir;
}

u64 consume_canonical_range(
    const u8* const src, u64& running, const u64 section_count, const char* const field_name
) {
    const u64 first = load_le<u64>(src);
    const u64 count = load_le<u64>(src + RANGE_COUNT);
    if (first != running) [[unlikely]] {
        throw std::invalid_argument(
            std::string("SYMS ") + field_name + " range.first is not canonical: expected "
            + std::to_string(running) + ", got " + std::to_string(first)
        );
    }
    if (count > section_count - first) [[unlikely]] {
        throw std::invalid_argument(
            std::string("SYMS ") + field_name + " range exceeds section count"
        );
    }
    running += count;
    return count;
}

void consume_canonical_string_ref(
    const u8* const   src,
    const u8* const   blob_data,
    const u64         blob_count,
    u64&              running_blob,
    const char* const field_name
) {
    const u64 offset = load_le<u64>(src);
    const u64 length = load_le<u64>(src + RANGE_COUNT);
    if (offset != running_blob) [[unlikely]] {
        throw std::invalid_argument(
            std::string("SYMS ") + field_name + " string offset is not canonical: expected "
            + std::to_string(running_blob) + ", got " + std::to_string(offset)
        );
    }
    if (length > blob_count - offset) [[unlikely]] {
        throw std::invalid_argument(
            std::string("SYMS ") + field_name + " string slice exceeds SEC_STRING_BLOB"
        );
    }
    if (length > 0) {
        const u64 end = offset + length;
        if (is_utf8_continuation(blob_data[offset])
            || (end < blob_count && is_utf8_continuation(blob_data[end]))) [[unlikely]] {
            throw std::invalid_argument(
                std::string("SYMS ") + field_name + " string slice straddles a UTF-8 code point"
            );
        }
    }
    running_blob += length;
}

void validate_whole_blob_utf8(const u8* const blob_data, const u64 blob_count) {
    if (blob_count == 0) { return; }
    const std::string_view view(
        reinterpret_cast<const char*>(blob_data), static_cast<std::size_t>(blob_count)
    );
    if (!is_valid_utf8(view)) [[unlikely]] {
        throw std::invalid_argument("SYMS SEC_STRING_BLOB is not valid UTF-8");
    }
}

}   // namespace symusic::detail::syms

namespace symusic {

template<TType T>
vec<u8> Score<T>::to_bytes() const {
    const auto layout = detail::syms::plan_score<T>(*this);
    vec<u8>    out(layout.total_size);
    detail::syms::write_score<T>(*this, tpq_, layout, out);
    return out;
}

template<TType T>
Score<T> Score<T>::from_bytes(const std::span<const u8> bytes) {
    return detail::syms::decode_score<T>(bytes);
}

template vec<u8>        Score<Tick>::to_bytes() const;
template vec<u8>        Score<Quarter>::to_bytes() const;
template vec<u8>        Score<Second>::to_bytes() const;
template Score<Tick>    Score<Tick>::from_bytes(std::span<const u8>);
template Score<Quarter> Score<Quarter>::from_bytes(std::span<const u8>);
template Score<Second>  Score<Second>::from_bytes(std::span<const u8>);

}   // namespace symusic
