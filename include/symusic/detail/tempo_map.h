#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <string>

#include "symusic/detail/field_checks.h"
#include "symusic/event.h"

namespace symusic::detail {

inline constexpr i32 DEFAULT_MSPQ = 500000;   // 120 qpm

// Piecewise-linear f64 tempo map integrating outward from time 0 in both directions.
// Works over any input range of Tempo<From> (std::vector or pyvec::PyVec).
template<TType From>
class TempoMap {
public:
    using from_unit = typename From::unit;

    template<std::ranges::input_range R>
        requires std::same_as<std::ranges::range_value_t<R>, Tempo<From>>
    TempoMap(const i32 tpq, const R& tempo_range) : tpq_(static_cast<f64>(tpq)) {
        if (tpq < 1) {
            throw std::invalid_argument("tpq must be >= 1, got " + std::to_string(tpq));
        }

        vec<Tempo<From>> sorted;
        for (const Tempo<From>& t : tempo_range) {
            if constexpr (std::floating_point<from_unit>) {
                if (!std::isfinite(t.time)) {
                    throw std::invalid_argument("tempo time must be finite");
                }
            }
            if (t.mspq <= 0) {
                throw std::invalid_argument(
                    "tempo mspq must be positive, got " + std::to_string(t.mspq)
                );
            }
            sorted.push_back(t);
        }

        std::stable_sort(sorted.begin(), sorted.end(), [](const auto& lhs, const auto& rhs) {
            return lhs.time < rhs.time;
        });

        // Deduplicate equal timestamps keeping the last tempo in list order (semantics.md).
        std::size_t kept = 0;
        for (const Tempo<From>& tempo : sorted) {
            if (kept != 0 && sorted[kept - 1].time == tempo.time) {
                sorted[kept - 1] = tempo;
            } else {
                sorted[kept++] = tempo;
            }
        }
        sorted.resize(kept);

        // Anchor time 0 so 0 maps to 0 in every unit; carry an active negative-time tempo across 0.
        const auto zero_it = std::lower_bound(
            sorted.begin(),
            sorted.end(),
            from_unit{0},
            [](const Tempo<From>& t, const from_unit zero) { return t.time < zero; }
        );
        const auto origin = static_cast<std::size_t>(zero_it - sorted.begin());
        if (zero_it == sorted.end() || zero_it->time != from_unit{0}) {
            const i32 active_mspq
                = (zero_it == sorted.begin()) ? DEFAULT_MSPQ : std::prev(zero_it)->mspq;
            Tempo<From> anchor;
            anchor.time = from_unit{0};
            anchor.mspq = active_mspq;
            sorted.insert(zero_it, anchor);
        }

        const std::size_t count = sorted.size();
        from_times_.reserve(count + 1);
        mspqs_.reserve(count);
        for (const Tempo<From>& t : sorted) {
            from_times_.push_back(static_cast<f64>(t.time));
            mspqs_.push_back(static_cast<f64>(t.mspq));
        }
        // Trailing +infinity sentinel lets upper_bound lookups clamp to [0, count - 1] cleanly.
        from_times_.push_back(std::numeric_limits<f64>::infinity());

        // Integrate seconds and quarters in f64 outward from the origin.
        sec_times_.assign(count, 0.0);
        quarter_times_.assign(count, 0.0);

        if constexpr (std::same_as<From, Tick>) {
            for (std::size_t i = 0; i < count; ++i) { quarter_times_[i] = from_times_[i] / tpq_; }
            for (std::size_t i = origin + 1; i < count; ++i) {
                const f64 sec_per_tick = mspqs_[i - 1] / (1000000.0 * tpq_);
                sec_times_[i]
                    = sec_times_[i - 1] + sec_per_tick * (from_times_[i] - from_times_[i - 1]);
            }
            for (std::size_t i = origin; i > 0; --i) {
                const f64 sec_per_tick = mspqs_[i - 1] / (1000000.0 * tpq_);
                sec_times_[i - 1]
                    = sec_times_[i] + sec_per_tick * (from_times_[i - 1] - from_times_[i]);
            }
        } else if constexpr (std::same_as<From, Quarter>) {
            for (std::size_t i = 0; i < count; ++i) { quarter_times_[i] = from_times_[i]; }
            for (std::size_t i = origin + 1; i < count; ++i) {
                const f64 sec_per_q = mspqs_[i - 1] / 1000000.0;
                sec_times_[i]
                    = sec_times_[i - 1] + sec_per_q * (from_times_[i] - from_times_[i - 1]);
            }
            for (std::size_t i = origin; i > 0; --i) {
                const f64 sec_per_q = mspqs_[i - 1] / 1000000.0;
                sec_times_[i - 1]
                    = sec_times_[i] + sec_per_q * (from_times_[i - 1] - from_times_[i]);
            }
        } else {
            for (std::size_t i = 0; i < count; ++i) { sec_times_[i] = from_times_[i]; }
            for (std::size_t i = origin + 1; i < count; ++i) {
                const f64 q_per_sec = 1000000.0 / mspqs_[i - 1];
                quarter_times_[i]
                    = quarter_times_[i - 1] + q_per_sec * (from_times_[i] - from_times_[i - 1]);
            }
            for (std::size_t i = origin; i > 0; --i) {
                const f64 q_per_sec = 1000000.0 / mspqs_[i - 1];
                quarter_times_[i - 1]
                    = quarter_times_[i] + q_per_sec * (from_times_[i - 1] - from_times_[i]);
            }
        }
        quarter_times_.push_back(std::numeric_limits<f64>::infinity());
    }

    [[nodiscard]] f64 tpq() const noexcept { return tpq_; }

    [[nodiscard]] f64 to_quarters_f64(const f64 time) const {
        if (!std::isfinite(time)) { throw_non_finite("time"); }
        if constexpr (std::same_as<From, Tick>) {
            return time / tpq_;
        } else if constexpr (std::same_as<From, Quarter>) {
            return time;
        } else {
            if (time < from_times_.front()) {
                // Times before the earliest tempo event extrapolate backward at 120 qpm.
                const f64 q_per_sec = 1000000.0 / static_cast<f64>(DEFAULT_MSPQ);
                return quarter_times_.front() + q_per_sec * (time - from_times_.front());
            }
            const std::size_t idx       = from_segment(time);
            const f64         q_per_sec = 1000000.0 / mspqs_[idx];
            return quarter_times_[idx] + q_per_sec * (time - from_times_[idx]);
        }
    }

    [[nodiscard]] f64 to_seconds_f64(const f64 time) const {
        if (!std::isfinite(time)) { throw_non_finite("time"); }
        if constexpr (std::same_as<From, Second>) {
            return time;
        } else {
            if (time < from_times_.front()) {
                const f64 factor = std::same_as<From, Tick> ?
                                       static_cast<f64>(DEFAULT_MSPQ) / (1000000.0 * tpq_) :
                                       static_cast<f64>(DEFAULT_MSPQ) / 1000000.0;
                return sec_times_.front() + factor * (time - from_times_.front());
            }
            const std::size_t idx    = from_segment(time);
            const f64         factor = std::same_as<From, Tick> ? mspqs_[idx] / (1000000.0 * tpq_) :
                                                                  mspqs_[idx] / 1000000.0;
            return sec_times_[idx] + factor * (time - from_times_[idx]);
        }
    }

    // Inverse mapping from f64 quarters to f64 seconds (used by Score<Second>::beats/downbeats).
    [[nodiscard]] f64 quarters_to_seconds_f64(const f64 quarter) const {
        if (!std::isfinite(quarter)) { throw_non_finite("quarter"); }
        if (quarter < quarter_times_.front()) {
            const f64 sec_per_q = static_cast<f64>(DEFAULT_MSPQ) / 1000000.0;
            return sec_times_.front() + sec_per_q * (quarter - quarter_times_.front());
        }
        const auto pos  = std::upper_bound(quarter_times_.begin(), quarter_times_.end(), quarter)
                          - quarter_times_.begin();
        const auto last = static_cast<std::ptrdiff_t>(quarter_times_.size()) - 2;
        const auto idx  = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(pos - 1, 0, last));
        const f64  sec_per_q = mspqs_[idx] / 1000000.0;
        return sec_times_[idx] + sec_per_q * (quarter - quarter_times_[idx]);
    }

    [[nodiscard]] f64 to_ticks_f64(const f64 time, const f64 target_tpq) const {
        if (!std::isfinite(time)) { throw_non_finite("time"); }
        if constexpr (std::same_as<From, Tick>) {
            return time * (target_tpq / tpq_);
        } else {
            return to_quarters_f64(time) * target_tpq;
        }
    }

private:
    [[nodiscard]] std::size_t from_segment(const f64 time) const noexcept {
        const auto pos
            = std::upper_bound(from_times_.begin(), from_times_.end(), time) - from_times_.begin();
        const auto last = static_cast<std::ptrdiff_t>(from_times_.size()) - 2;
        return static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(pos - 1, 0, last));
    }

    f64      tpq_;
    vec<f64> from_times_;
    vec<f64> sec_times_;
    vec<f64> quarter_times_;
    vec<f64> mspqs_;
};

}   // namespace symusic::detail
