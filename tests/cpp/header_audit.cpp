#include "symusic.h"
#include "symusic/audio.h"
#include "symusic/c_score.h"
#include "symusic/c_score_abi.h"
#include "symusic/conversion.h"
#include "symusic/event.h"
#include "symusic/mtype.h"
#include "symusic/ops.h"
#include "symusic/pianoroll.h"
#include "symusic/score.h"
#include "symusic/soa.h"
#include "symusic/time_unit.h"
#include "symusic/track.h"

#include <type_traits>

static_assert(SYMUSIC_C_ABI_VERSION == 1u);
static_assert(std::is_standard_layout_v<symusic::Note<symusic::Tick>>);
static_assert(std::is_trivially_copyable_v<symusic::Note<symusic::Tick>>);
static_assert(symusic::TType<symusic::Tick>);
static_assert(symusic::TType<symusic::Quarter>);
static_assert(symusic::TType<symusic::Second>);
static_assert(!std::is_copy_constructible_v<symusic::OwnedCScore>);

int main() { return 0; }
