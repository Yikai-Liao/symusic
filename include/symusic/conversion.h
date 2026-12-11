#pragma once

#include <span>

#include "symusic/score.h"

namespace symusic {

/**
 * Convert a timestamp from unit `From` to unit `To` using `context`'s tempo map.
 *
 * Time `0` maps to `0` in every unit, and other times integrate outward from `0` in `f64`.
 * Before the first tempo event, 120 qpm (`mspq = 500000`) applies; at equal timestamps,
 * the last tempo in `context.tempos` list order wins. Results targeting `Tick` round half
 * away from zero. Does not copy `context`.
 *
 * Parameters
 * ----------
 * time : time_input_t<From>
 *     Timestamp in `From` units (`i64` for `Tick`, `f64` for `Quarter`/`Second`), range-checked
 *     and narrowed to `From::unit` before conversion.
 * context : const Score<From>&
 *     Supplies `tpq()` (when `To != From`) and `tempos` (only when `To != From` and either
 *     unit is `Second`). Same-unit conversion (`To == From`) is identity and ignores both.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If `time` is non-finite, `context.tpq() < 1` (`To != From`), or a consulted tempo has
 *     non-finite `time` or `mspq <= 0`.
 * std::overflow_error
 *     If `time` leaves `From::unit` range or the converted value leaves `To::unit` range.
 */
template<TType To, TType From>
[[nodiscard]] typename To::unit convert_time(time_input_t<From> time, const Score<From>& context);

/**
 * Convert a batch of timestamps from unit `From` to unit `To`, building the tempo map once.
 *
 * Applies the same tempo-map, rounding, and validation rules as the scalar overload.
 *
 * Returns
 * -------
 * vec<typename To::unit>
 *     Newly allocated vector of converted timestamps in input order.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If any element of `times` is non-finite, or `context` fails the scalar overload's checks.
 * std::overflow_error
 *     If any converted value leaves `To::unit` range.
 */
template<TType To, TType From>
[[nodiscard]] vec<typename To::unit> convert_time(
    std::span<const typename From::unit> times, const Score<From>& context
);

extern template Tick::unit    convert_time<Tick, Tick>(time_input_t<Tick>, const Score<Tick>&);
extern template Quarter::unit convert_time<Quarter, Tick>(time_input_t<Tick>, const Score<Tick>&);
extern template Second::unit  convert_time<Second, Tick>(time_input_t<Tick>, const Score<Tick>&);
extern template Tick::unit    convert_time<Tick, Quarter>(
    time_input_t<Quarter>, const Score<Quarter>&
);
extern template Quarter::unit convert_time<Quarter, Quarter>(
    time_input_t<Quarter>, const Score<Quarter>&
);
extern template Second::unit convert_time<Second, Quarter>(
    time_input_t<Quarter>, const Score<Quarter>&
);
extern template Tick::unit convert_time<Tick, Second>(time_input_t<Second>, const Score<Second>&);
extern template Quarter::unit convert_time<Quarter, Second>(
    time_input_t<Second>, const Score<Second>&
);
extern template Second::unit convert_time<Second, Second>(
    time_input_t<Second>, const Score<Second>&
);

extern template vec<Tick::unit> convert_time<Tick, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
extern template vec<Quarter::unit> convert_time<Quarter, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
extern template vec<Second::unit> convert_time<Second, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
extern template vec<Tick::unit> convert_time<Tick, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
extern template vec<Quarter::unit> convert_time<Quarter, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
extern template vec<Second::unit> convert_time<Second, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
extern template vec<Tick::unit> convert_time<Tick, Second>(
    std::span<const Second::unit>, const Score<Second>&
);
extern template vec<Quarter::unit> convert_time<Quarter, Second>(
    std::span<const Second::unit>, const Score<Second>&
);
extern template vec<Second::unit> convert_time<Second, Second>(
    std::span<const Second::unit>, const Score<Second>&
);

}   // namespace symusic
