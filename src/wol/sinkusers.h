#pragma once

// The chat sink's user, squad and buddy answers (wave 24w,
// wol/sinkusers.cpp): OnGameStart, OnUserFlags, OnSquadInfo,
// OnUserLocale, OnUserTeam and OnBuddyList, and the timer OnGameStart and
// OnPaged restart.
#include "runtime/timer.h"

namespace WOL {

// (?) A timer of the system clock (0xB76478, 0xC bytes) the chat sink
// restarts: OnGameStart with no time left, OnPaged with 300 ticks. The
// executable reads it nowhere by its address. Named by behavior.
extern CDTimerClass PagedTimer; // 0xB76478

} // namespace WOL
