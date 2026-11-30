#include "symusic/conversion.h"

#include <span>

#include "conversion_impl.h"

namespace symusic {

template<TType To, TType From>
typename To::unit convert_time(const time_input_t<From> time, const Score<From>& context) {
    const auto checked = detail::checked_time_input<From>(time, "time");
    const auto mapper  = detail::make_unit_mapper<To, From>(context.tpq(), context.tempos);
    return mapper(static_cast<f64>(checked));
}

template<TType To, TType From>
vec<typename To::unit> convert_times(
    const std::span<const typename From::unit> times, const Score<From>& context
) {
    const auto mapper = detail::make_unit_mapper<To, From>(context.tpq(), context.tempos);
    vec<typename To::unit> out;
    out.reserve(times.size());
    for (const typename From::unit t : times) {
        if constexpr (std::floating_point<typename From::unit>) {
            if (!std::isfinite(t)) { detail::throw_non_finite("time"); }
        }
        out.push_back(mapper(static_cast<f64>(t)));
    }
    return out;
}

template Tick::unit    convert_time<Tick, Tick>(time_input_t<Tick>, const Score<Tick>&);
template Quarter::unit convert_time<Quarter, Tick>(time_input_t<Tick>, const Score<Tick>&);
template Second::unit  convert_time<Second, Tick>(time_input_t<Tick>, const Score<Tick>&);
template Tick::unit    convert_time<Tick, Quarter>(time_input_t<Quarter>, const Score<Quarter>&);
template Quarter::unit convert_time<Quarter, Quarter>(time_input_t<Quarter>, const Score<Quarter>&);
template Second::unit  convert_time<Second, Quarter>(time_input_t<Quarter>, const Score<Quarter>&);
template Tick::unit    convert_time<Tick, Second>(time_input_t<Second>, const Score<Second>&);
template Quarter::unit convert_time<Quarter, Second>(time_input_t<Second>, const Score<Second>&);
template Second::unit  convert_time<Second, Second>(time_input_t<Second>, const Score<Second>&);

template vec<Tick::unit> convert_times<Tick, Tick>(std::span<const Tick::unit>, const Score<Tick>&);
template vec<Quarter::unit> convert_times<Quarter, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
template vec<Second::unit> convert_times<Second, Tick>(
    std::span<const Tick::unit>, const Score<Tick>&
);
template vec<Tick::unit> convert_times<Tick, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
template vec<Quarter::unit> convert_times<Quarter, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
template vec<Second::unit> convert_times<Second, Quarter>(
    std::span<const Quarter::unit>, const Score<Quarter>&
);
template vec<Tick::unit> convert_times<Tick, Second>(
    std::span<const Second::unit>, const Score<Second>&
);
template vec<Quarter::unit> convert_times<Quarter, Second>(
    std::span<const Second::unit>, const Score<Second>&
);
template vec<Second::unit> convert_times<Second, Second>(
    std::span<const Second::unit>, const Score<Second>&
);

}   // namespace symusic
