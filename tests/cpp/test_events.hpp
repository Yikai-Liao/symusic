#pragma once

#include <array>
#include <bit>
#include <cmath>
#include <deque>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

#include "symusic.h"

namespace {

struct CustomUnit : symusic::TimeUnit<symusic::i32> {};
struct FakeEvent : symusic::TimeStamp<symusic::Tick> {
    symusic::i32 time{0};
};

// Closed concepts reject custom subclasses and base TimeStamp<T> at compile time.
static_assert(symusic::TType<symusic::Tick>);
static_assert(symusic::TType<symusic::Quarter>);
static_assert(symusic::TType<symusic::Second>);
static_assert(!symusic::TType<CustomUnit>);
static_assert(!symusic::TType<int>);

static_assert(symusic::TimeEvent<symusic::Note<symusic::Tick>>);
static_assert(symusic::TimeEvent<symusic::Pedal<symusic::Quarter>>);
static_assert(symusic::TimeEvent<symusic::ControlChange<symusic::Second>>);
static_assert(symusic::TimeEvent<symusic::TimeSignature<symusic::Tick>>);
static_assert(symusic::TimeEvent<symusic::KeySignature<symusic::Tick>>);
static_assert(symusic::TimeEvent<symusic::Tempo<symusic::Tick>>);
static_assert(symusic::TimeEvent<symusic::PitchBend<symusic::Tick>>);
static_assert(symusic::TimeEvent<symusic::TextEvent<symusic::Tick>>);
static_assert(!symusic::TimeEvent<symusic::TimeStamp<symusic::Tick>>);
static_assert(!symusic::TimeEvent<FakeEvent>);

static_assert(symusic::HasDuration<symusic::Note<symusic::Tick>>);
static_assert(symusic::HasDuration<symusic::Pedal<symusic::Second>>);
static_assert(!symusic::HasDuration<symusic::ControlChange<symusic::Tick>>);
static_assert(!symusic::HasDuration<symusic::Tempo<symusic::Tick>>);

static_assert(symusic::ColumnEvent<symusic::Note<symusic::Tick>>);
static_assert(symusic::ColumnEvent<symusic::KeySignature<symusic::Tick>>);
static_assert(!symusic::ColumnEvent<symusic::TextEvent<symusic::Tick>>);

// Numeric events remain standard-layout and trivially copyable.
static_assert(std::is_standard_layout_v<symusic::Note<symusic::Tick>>);
static_assert(std::is_trivially_copyable_v<symusic::Note<symusic::Tick>>);
static_assert(std::is_standard_layout_v<symusic::KeySignature<symusic::Quarter>>);
static_assert(std::is_trivially_copyable_v<symusic::KeySignature<symusic::Quarter>>);
static_assert(std::is_standard_layout_v<symusic::Tempo<symusic::Second>>);
static_assert(std::is_trivially_copyable_v<symusic::Tempo<symusic::Second>>);

// Tempo rejects two-number aggregate/constructor initialization (Tempo<Tick>{0, 120}).
static_assert(!std::is_constructible_v<symusic::Tempo<symusic::Tick>, int, int>);
static_assert(!std::is_aggregate_v<symusic::Tempo<symusic::Tick>>);

// constexpr mspq_to_qpm works at compile time.
constexpr symusic::f64 DEFAULT_QPM = symusic::Tempo<symusic::Tick>::mspq_to_qpm(500000);
static_assert(DEFAULT_QPM == 120.0);

}   // namespace

TEST_CASE("Event defaults, constructors, and validation", "[core][events]") {
    using namespace symusic;

    SECTION("Note defaults to velocity 64 and validates ranges") {
        Note<> def;
        REQUIRE(def.time == 0);
        REQUIRE(def.duration == 0);
        REQUIRE(def.pitch == 0);
        REQUIRE(def.velocity == 64);
        REQUIRE(def.is_silent());   // duration == 0

        Note<> implicit_vel(100, 240, 60);
        REQUIRE(implicit_vel.velocity == 64);
        REQUIRE(implicit_vel.end() == 340);
        REQUIRE_FALSE(implicit_vel.is_silent());

        Note<> zero_vel(100, 240, 60, 0);
        REQUIRE(zero_vel.is_silent());

        REQUIRE_THROWS_AS(Note<Tick>(0, -1, 60, 64), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Tick>(0, 10, -1, 64), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Tick>(0, 10, 128, 64), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Tick>(0, 10, 60, -1), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Tick>(0, 10, 60, 128), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Tick>(3000000000LL, 10, 60, 64), std::overflow_error);
        REQUIRE_THROWS_AS(Note<Tick>(0, 3000000000LL, 60, 64), std::overflow_error);

        const f64 nan = std::numeric_limits<f64>::quiet_NaN();
        const f64 inf = std::numeric_limits<f64>::infinity();
        REQUIRE_THROWS_AS(Note<Quarter>(nan, 1.0, 60, 64), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Second>(0.0, inf, 60, 64), std::invalid_argument);
        REQUIRE_THROWS_AS(Note<Second>(1e40, 1.0, 60, 64), std::overflow_error);
        REQUIRE_THROWS_AS(Note<Quarter>(0.0, -0.5, 60, 64), std::invalid_argument);
    }

    SECTION("Note shift_pitch and shift_velocity validate [0, 127] and leave unchanged on throw") {
        Note<> n(0, 100, 60, 80);
        n.shift_pitch(12);
        REQUIRE(n.pitch == 72);
        REQUIRE_THROWS_AS(n.shift_pitch(60), std::invalid_argument);
        REQUIRE(n.pitch == 72);

        n.shift_velocity(-20);
        REQUIRE(n.velocity == 60);
        REQUIRE_THROWS_AS(n.shift_velocity(-61), std::invalid_argument);
        REQUIRE(n.velocity == 60);
    }

    SECTION("Pedal, ControlChange, TimeSignature, PitchBend, TextEvent") {
        Pedal<> p(10, 50);
        REQUIRE(p.end() == 60);
        REQUIRE_THROWS_AS(Pedal<Tick>(0, -1), std::invalid_argument);

        ControlChange<> cc(10, 64, 127);
        REQUIRE(cc.number == 64);
        REQUIRE(cc.value == 127);
        REQUIRE_THROWS_AS(ControlChange<Tick>(0, 128, 0), std::invalid_argument);
        REQUIRE_THROWS_AS(ControlChange<Tick>(0, 0, -1), std::invalid_argument);

        TimeSignature<> ts(0, 6, 8);
        REQUIRE(ts.numerator == 6);
        REQUIRE(ts.denominator == 8);
        REQUIRE_THROWS_AS(TimeSignature<Tick>(0, 0, 4), std::invalid_argument);
        REQUIRE_THROWS_AS(TimeSignature<Tick>(0, 256, 4), std::invalid_argument);
        REQUIRE_THROWS_AS(TimeSignature<Tick>(0, 4, 3), std::invalid_argument);
        REQUIRE_THROWS_AS(TimeSignature<Tick>(0, 4, 0), std::invalid_argument);
        REQUIRE_THROWS_AS(TimeSignature<Tick>(0, 4, 256), std::invalid_argument);
        REQUIRE(TimeSignature<Tick>(0, 4, 128).denominator == 128);

        PitchBend<> pb(0, -8192);
        REQUIRE(pb.value == -8192);
        REQUIRE(PitchBend<Tick>(0, 8191).value == 8191);
        REQUIRE_THROWS_AS(PitchBend<Tick>(0, -8193), std::invalid_argument);
        REQUIRE_THROWS_AS(PitchBend<Tick>(0, 8192), std::invalid_argument);

        TextEvent<> te(120, "hello");
        REQUIRE(te.time == 120);
        REQUIRE(te.text == "hello");
    }

    SECTION("KeySignature fifths, minor, and tonic() circle-of-fifths") {
        // C major: fifths=0 -> 0; G major: fifths=1 -> 7; D major: fifths=2 -> 2
        REQUIRE(KeySignature<>(0, 0, false).tonic() == 0);
        REQUIRE(KeySignature<>(0, 1, false).tonic() == 7);
        REQUIRE(KeySignature<>(0, 2, false).tonic() == 2);
        // F major: fifths=-1 -> 5; Bb major: fifths=-2 -> 10
        REQUIRE(KeySignature<>(0, -1, false).tonic() == 5);
        REQUIRE(KeySignature<>(0, -2, false).tonic() == 10);
        // A minor: fifths=0, minor=true -> 9; D minor: fifths=-1, minor=true -> 2
        REQUIRE(KeySignature<>(0, 0, true).tonic() == 9);
        REQUIRE(KeySignature<>(0, -1, true).tonic() == 2);
        // C# minor: fifths=4, minor=true -> (28+9)%12 = 1; Ab minor: fifths=-7, minor=true -> 8
        REQUIRE(KeySignature<>(0, 4, true).tonic() == 1);
        REQUIRE(KeySignature<>(0, -7, true).tonic() == 8);

        REQUIRE_THROWS_AS(KeySignature<Tick>(0, -8, false), std::invalid_argument);
        REQUIRE_THROWS_AS(KeySignature<Tick>(0, 8, false), std::invalid_argument);
    }

    SECTION("Tempo factories, qpm/mspq conversions, and void set_qpm") {
        Tempo<> def;
        REQUIRE(def.time == 0);
        REQUIRE(def.mspq == 500000);
        REQUIRE(def.qpm() == Catch::Approx(120.0));

        auto t1 = Tempo<>::from_qpm(480, 60.0);
        REQUIRE(t1.time == 480);
        REQUIRE(t1.mspq == 1000000);

        auto t2 = Tempo<>::from_mspq(960, 250000);
        REQUIRE(t2.qpm() == Catch::Approx(240.0));

        t2.set_qpm(120.0);
        REQUIRE(t2.mspq == 500000);

        REQUIRE_THROWS_AS(Tempo<>::from_mspq(0, 0), std::invalid_argument);
        REQUIRE_THROWS_AS(Tempo<>::from_mspq(0, -100), std::invalid_argument);
        REQUIRE_THROWS_AS(Tempo<>::from_mspq(0, 3000000000LL), std::invalid_argument);
        REQUIRE_THROWS_AS(Tempo<>::mspq_to_qpm(0), std::invalid_argument);
        REQUIRE_THROWS_AS(Tempo<>::mspq_to_qpm(-1), std::invalid_argument);
    }

    SECTION("Free shift_time on all events") {
        Note<Tick> n(100, 200, 60, 80);
        shift_time(n, 50);
        REQUIRE(n.time == 150);

        TextEvent<Quarter> te(1.5, "abc");
        shift_time(te, -0.5);
        REQUIRE(te.time == Catch::Approx(1.0f));

        REQUIRE_THROWS_AS(
            shift_time(te, std::numeric_limits<f64>::quiet_NaN()), std::invalid_argument
        );
        REQUIRE(te.time == Catch::Approx(1.0f));
    }
}

TEST_CASE("EventColumns and events_from_columns", "[core][soa]") {
    using namespace symusic;

    SECTION("Note<Tick> round-trip and for_each") {
        vec<Note<Tick>>          notes = {Note<Tick>(0, 480, 60, 80), Note<Tick>(480, 240, 64, 90)};
        EventColumns<Note<Tick>> cols(notes);
        REQUIRE(cols.size() == 2);
        REQUIRE(cols.column<0>() == vec<i32>{0, 480});
        REQUIRE(cols.column<1>() == vec<i32>{480, 240});
        REQUIRE(cols.column<2>() == vec<i8>{60, 64});
        REQUIRE(cols.column<3>() == vec<i8>{80, 90});

        vec<std::string_view> names;
        cols.for_each([&](const std::string_view name, const auto& col) {
            names.push_back(name);
            REQUIRE(col.size() == 2);
        });
        REQUIRE(names == vec<std::string_view>{"time", "duration", "pitch", "velocity"});

        // Mutable for_each can modify a column in place.
        cols.column<2>()[1] = 67;
        auto rebuilt        = cols.to_events();
        REQUIRE(rebuilt.size() == 2);
        REQUIRE(rebuilt[1].pitch == 67);
    }

    SECTION("Column extraction reads a sized noncontiguous range") {
        const std::deque<Note<Tick>> notes{{0, 5, 60, 64}, {1, 6, 61, 65}};
        const auto                   cols = detail::extract_event_columns<Note<Tick>>(notes);
        REQUIRE(std::get<0>(cols) == vec<i32>{0, 1});
        REQUIRE(std::get<1>(cols) == vec<i32>{5, 6});
        REQUIRE(std::get<2>(cols) == vec<i8>{60, 61});
        REQUIRE(std::get<3>(cols) == vec<i8>{64, 65});
    }

    SECTION("KeySignature stores minor as u8 and validates 0..1") {
        vec<KeySignature<Tick>> keys
            = {KeySignature<Tick>(0, -1, false), KeySignature<Tick>(480, 3, true)};
        EventColumns<KeySignature<Tick>> cols(keys);
        static_assert(std::same_as<decltype(cols.column<2>()), vec<u8>&>);
        REQUIRE(cols.column<1>() == vec<i8>{-1, 3});
        REQUIRE(cols.column<2>() == vec<u8>{0, 1});
        REQUIRE(cols.to_events() == keys);

        cols.column<2>()[1] = 2;
        REQUIRE_THROWS_AS(cols.to_events(), std::invalid_argument);
    }

    SECTION("Tempo uses from_mspq validation in events_from_columns") {
        const std::array<i32, 2> times{0, 480};
        const std::array<i32, 2> mspqs{500000, 250000};
        auto                     tempos = events_from_columns<Tempo<Tick>>(
            std::span<const i32>(times), std::span<const i32>(mspqs)
        );
        REQUIRE(tempos.size() == 2);
        REQUIRE(tempos[1] == Tempo<Tick>::from_mspq(480, 250000));

        const std::array<i32, 2> bad_mspqs{500000, 0};
        REQUIRE_THROWS_AS(
            events_from_columns<Tempo<Tick>>(
                std::span<const i32>(times), std::span<const i32>(bad_mspqs)
            ),
            std::invalid_argument
        );
    }

    SECTION("Mismatched column lengths and invalid fields throw std::invalid_argument") {
        const std::array<i32, 2> t{0, 100};
        const std::array<i32, 1> d{50};
        const std::array<i8, 2>  p{60, 62};
        const std::array<i8, 2>  v{64, 64};
        REQUIRE_THROWS_AS(
            events_from_columns<Note<Tick>>(
                std::span<const i32>(t),
                std::span<const i32>(d),
                std::span<const i8>(p),
                std::span<const i8>(v)
            ),
            std::invalid_argument
        );

        const std::array<i32, 2> neg_d{50, -1};
        REQUIRE_THROWS_AS(
            events_from_columns<Note<Tick>>(
                std::span<const i32>(t),
                std::span<const i32>(neg_d),
                std::span<const i8>(p),
                std::span<const i8>(v)
            ),
            std::invalid_argument
        );

        const std::array<f32, 2> bad_ft{0.0f, std::numeric_limits<f32>::quiet_NaN()};
        const std::array<f32, 2> fd{1.0f, 1.0f};
        REQUIRE_THROWS_AS(
            events_from_columns<Pedal<Quarter>>(
                std::span<const f32>(bad_ft), std::span<const f32>(fd)
            ),
            std::invalid_argument
        );
    }
}

TEMPLATE_TEST_CASE(
    "Float event column boundary values", "[core][soa]", symusic::Quarter, symusic::Second
) {
    using namespace symusic;
    using Catch::Matchers::Message;

    const auto from_columns = [](const f32 time, const f32 duration) {
        return events_from_columns<Pedal<TestType>>(
            std::span<const f32>(&time, 1), std::span<const f32>(&duration, 1)
        );
    };
    const auto valid_durations = std::array{
        0.0f, -0.0f, std::numeric_limits<f32>::denorm_min(), std::numeric_limits<f32>::max()
    };
    for (const f32 value : valid_durations) {
        const auto events = from_columns(value, value);
        REQUIRE(std::bit_cast<u32>(events.at(0).time) == std::bit_cast<u32>(value));
        REQUIRE(std::bit_cast<u32>(events.at(0).duration) == std::bit_cast<u32>(value));
    }

    const auto negative_times = std::array{-1.0f, std::numeric_limits<f32>::lowest()};
    const f32  inf            = std::numeric_limits<f32>::infinity();
    for (const f32 value : negative_times) {
        REQUIRE(from_columns(value, 0.0f).at(0).time == value);
    }
    for (const f32 value : {-1.0f, std::numeric_limits<f32>::lowest(), -inf}) {
        REQUIRE_THROWS_MATCHES(
            from_columns(0.0f, value),
            std::invalid_argument,
            Message("duration must be non-negative, got " + std::to_string(static_cast<f64>(value)))
        );
    }

    const f32 nan = std::numeric_limits<f32>::quiet_NaN();
    for (const f32 value : {inf, -inf, nan}) {
        REQUIRE_THROWS_MATCHES(
            from_columns(value, 0.0f), std::invalid_argument, Message("time must be finite")
        );
    }
    for (const f32 value : {inf, nan}) {
        REQUIRE_THROWS_MATCHES(
            from_columns(0.0f, value), std::invalid_argument, Message("duration must be finite")
        );
    }
}

TEST_CASE("Time signature denominator column boundary values", "[core][soa]") {
    using namespace symusic;
    using Catch::Matchers::Message;

    const auto from_columns = [](const u8 denominator) {
        const i32 time      = 0;
        const u8  numerator = 4;
        return events_from_columns<TimeSignature<Tick>>(
            std::span<const i32>(&time, 1),
            std::span<const u8>(&numerator, 1),
            std::span<const u8>(&denominator, 1)
        );
    };
    for (const u8 value : std::array<u8, 8>{1, 2, 4, 8, 16, 32, 64, 128}) {
        REQUIRE(from_columns(value).at(0).denominator == value);
    }
    for (const u8 value : std::array<u8, 3>{0, 129, 255}) {
        REQUIRE_THROWS_MATCHES(
            from_columns(value),
            std::invalid_argument,
            Message("denominator must be a power of 2 in [1, 128], got " + std::to_string(value))
        );
    }
}
