#pragma once

#include <span>

#include "symusic/score.h"

namespace symusic {

// Point and batch time conversion through a score's tempo map without copying the score.
template<TType To, TType From>
[[nodiscard]] typename To::unit convert_time(time_input_t<From> time, const Score<From>& context);

template<TType To, TType From>
[[nodiscard]] vec<typename To::unit> convert_times(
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

extern template vec<Tick::unit> convert_times<Tick, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
extern template vec<Quarter::unit> convert_times<Quarter, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
extern template vec<Second::unit> convert_times<Second, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
extern template vec<Tick::unit> convert_times<Tick, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
extern template vec<Quarter::unit> convert_times<Quarter, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
extern template vec<Second::unit> convert_times<Second, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
extern template vec<Tick::unit> convert_times<Tick, Second>(
    std::span<const Second::unit>, const Score<Second>&
);
extern template vec<Quarter::unit> convert_times<Quarter, Second>(
    std::span<const Second::unit>, const Score<Second>&
);
extern template vec<Second::unit> convert_times<Second, Second>(
    std::span<const Second::unit>, const Score<Second>&
);

}   // namespace symusic
