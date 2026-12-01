#pragma once

#include "symusic/c_score_abi.h"
#include "symusic/score.h"

namespace symusic {

/**
 * Move-only RAII owner for a self-contained copying `SymusicCScore` snapshot.
 *
 * Holds either an owned snapshot (`release != nullptr`) or an empty zeroed state.
 * Snapshots never borrow live `std::vector` storage, so an `OwnedCScore` is safe to
 * transfer across threads or into C / `PyCapsule` boundaries. Destruction and
 * move-assignment invoke `release(&raw_)` when non-empty.
 */
class OwnedCScore {
public:
    OwnedCScore() noexcept = default;

    /**
     * Adopt an owned (`raw.release != nullptr`) `SymusicCScore` and zero `raw`.
     *
     * If `raw.release == nullptr` (empty or borrowed view), returns an empty owner
     * and zeroes `raw` without invoking any release callback.
     */
    [[nodiscard]] static OwnedCScore from_raw(SymusicCScore&& raw) noexcept;

    OwnedCScore(const OwnedCScore&)            = delete;
    OwnedCScore& operator=(const OwnedCScore&) = delete;
    OwnedCScore(OwnedCScore&& other) noexcept;
    OwnedCScore& operator=(OwnedCScore&& other) noexcept;
    ~OwnedCScore() noexcept;

    /** Return `true` iff this owner holds an owned snapshot (`release != nullptr`). */
    [[nodiscard]] explicit operator bool() const noexcept;
    /** Return a borrowed pointer to the owned snapshot, or `nullptr` when empty. */
    [[nodiscard]] const SymusicCScore* get() const& noexcept;
    const SymusicCScore*               get() const&& = delete;

    /**
     * Transfer ownership of the raw `SymusicCScore` to the caller and zero this owner.
     *
     * Returns
     * -------
     * SymusicCScore
     *     Owned snapshot (or zeroed struct if empty). If `release != nullptr`, the caller
     *     is responsible for calling `result.release(&result)` exactly once.
     */
    [[nodiscard]] SymusicCScore release_ownership() && noexcept;

private:
    SymusicCScore raw_{};
};

/**
 * Export `score` into a self-contained single-arena `OwnedCScore` snapshot.
 *
 * Uses a two-pass pack: first validates `markers` and `lyrics` (times, UTF-8, and byte lengths)
 * and computes the aligned arena size; then allocates one arena and validates numeric event
 * fields, track `name` UTF-8, and track `program` during the write pass. If any check throws,
 * the temporary arena is freed automatically.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If any event field or track `program` is out of range, any float time/duration is
 *     non-finite, or any track name, marker, or lyric contains invalid UTF-8.
 * std::overflow_error
 *     If any text event list has `size() == SIZE_MAX` or arena byte counts overflow `size_t`.
 */
template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>& score);

/**
 * Import a `SymusicCScore` into a `Score<T>` by borrowing it without calling `c.release`.
 *
 * Accepts both owned snapshots (`release != nullptr`) and borrowed synchronous views
 * (`release == nullptr && private_data == nullptr`). Validates the header (`struct_size`,
 * `abi_version`, `flags == 0`, `tpq >= 1`, `ttype` matching `T`), ownership invariant,
 * non-null naturally aligned array pointers, monotonic zero-based `utf8_offsets`,
 * per-slice UTF-8 validity, boolean flags (`0` or `1`), and all event field ranges.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If header/ABI/unit checks, ownership invariant, pointer/alignment checks, UTF-8,
 *     or any event/track field validation fails.
 * std::overflow_error
 *     If any text `count == SIZE_MAX` or any array byte size (`count * sizeof(Elem)`)
 *     overflows `size_t`.
 */
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore& c);

/**
 * Consume an `OwnedCScore` and import it into a `Score<T>`.
 *
 * Releases `owned` via RAII exactly once on return or exception.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If `owned` is empty, or if the borrowing overload rejects the snapshot.
 * std::overflow_error
 *     Same size-overflow conditions as the borrowing overload.
 */
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(OwnedCScore&& owned);

extern template OwnedCScore    to_c_score<Tick>(const Score<Tick>&);
extern template OwnedCScore    to_c_score<Quarter>(const Score<Quarter>&);
extern template OwnedCScore    to_c_score<Second>(const Score<Second>&);
extern template Score<Tick>    score_from_c_score<Tick>(const SymusicCScore&);
extern template Score<Quarter> score_from_c_score<Quarter>(const SymusicCScore&);
extern template Score<Second>  score_from_c_score<Second>(const SymusicCScore&);
extern template Score<Tick>    score_from_c_score<Tick>(OwnedCScore&&);
extern template Score<Quarter> score_from_c_score<Quarter>(OwnedCScore&&);
extern template Score<Second>  score_from_c_score<Second>(OwnedCScore&&);

}   // namespace symusic
