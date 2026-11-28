#pragma once

// The net-util sink's ladder and nick answers (wave 24w,
// wol/sinknetutil.cpp): OnLadderList and OnNewNick, and the columns
// OnLadderList fills.

namespace WOL {

// (?) The columns of the ladder dialog's list (control 0x57F of the
// dialog of value 0xC1) OnLadderList puts a record's cells in: rung,
// name, points, wins, losses and disconnects (0xB779D8, 0xB73E08,
// 0xB76904, 0xB77CE4, 0xB73AB4, 0xB76AEC). The executable never writes
// them (OnLadderList's reads are their only references): all 0. Named by
// behavior.
extern int LadderRungColumn;        // 0xB779D8
extern int LadderNameColumn;        // 0xB73E08
extern int LadderPointsColumn;      // 0xB76904
extern int LadderWinsColumn;        // 0xB77CE4
extern int LadderLossesColumn;      // 0xB73AB4
extern int LadderDisconnectsColumn; // 0xB76AEC

} // namespace WOL
