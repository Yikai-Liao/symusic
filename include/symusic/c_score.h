#pragma once

#include "symusic/c_score_abi.h"
#include "symusic/score.h"

namespace symusic {

// Move-only RAII owner for a self-contained copying SymusicCScore snapshot.
// Safe across threads and PyCapsule hand-off; never borrows live std::vector storage.
class OwnedCScore {
public:
    OwnedCScore() noexcept = default;

    // Adopts an owned (release != NULL) or zeroed SymusicCScore and zeroes raw.
    // Non-owned inputs (release == NULL) leave the returned owner empty and zero raw.
    [[nodiscard]] static OwnedCScore from_raw(SymusicCScore&& raw) noexcept;

    OwnedCScore(const OwnedCScore&)            = delete;
    OwnedCScore& operator=(const OwnedCScore&) = delete;
    OwnedCScore(OwnedCScore&& other) noexcept;
    OwnedCScore& operator=(OwnedCScore&& other) noexcept;
    ~OwnedCScore() noexcept;

    [[nodiscard]] explicit             operator bool() const noexcept;
    [[nodiscard]] const SymusicCScore* get() const& noexcept;
    const SymusicCScore*               get() const&& = delete;

    // Transfers ownership to C / PyCapsule callers and zeroes this owner.
    [[nodiscard]] SymusicCScore release_ownership() && noexcept;

private:
    SymusicCScore raw_{};
};

// Exports score into a self-contained single-arena copying SymusicCScore snapshot.
// Validates every field and UTF-8 string before writing; throws std::invalid_argument on invalid
// field values or UTF-8, or std::overflow_error if arena byte counts overflow size_t.
template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>& score);

// Imports a SymusicCScore by borrowing without ever invoking c.release().
// Validates header, ownership invariant, alignment, overflow bounds, UTF-8, and all event fields.
// Requires c.ttype to match T; throws std::invalid_argument or std::overflow_error on failure.
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore& c);

// Consumes an OwnedCScore, releasing it via RAII exactly once on return or exception.
// Requires non-empty owned snapshot with c.ttype matching T.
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
