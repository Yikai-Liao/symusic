#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

#include "symusic/arrow.h"
#include "symusic/score.h"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, const std::size_t size) {
    if (size > (1u << 20)) { return 0; }
    const std::span<const symusic::u8> bytes(data, size);
    for (const auto mode : {symusic::ByteOverflow::Raise, symusic::ByteOverflow::Clamp}) {
        try {
            const auto score = symusic::Score<symusic::Tick>::from_midi(bytes, {.overflow = mode});
            const auto batch = symusic::to_arrow(score);
            (void)symusic::score_from_arrow<symusic::Tick>(batch.schema.value, batch.array.value);
            (void)score.to_midi();
        } catch (const std::invalid_argument&) {
        } catch (const std::overflow_error&) {
        } catch (const symusic::ParseError&) {
        }
    }
    return 0;
}
