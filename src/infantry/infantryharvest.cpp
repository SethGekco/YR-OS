// InfantryClass::Mission_Harvest (wave 20b, lower range), read in the
// disassembly of 0x522E70.
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/fpu.h"
#include "runtime/storageclass.h"

namespace {

// Not harvesting: Ready (slot 342, not forced), Guard queued (slot 122, not
// started); come back next frame.
int StopHarvesting(InfantryClass * infantry)
{
	infantry->PlayAnim(Sequence::Ready, false, false);
	infantry->QueueMission(Mission::Guard, false);
	return 1;
}

} // namespace

// gamemd 0x522E70 InfantryClass::Mission_Harvest()
int InfantryClass::Mission_Harvest()
{
	if (Type->Storage == 0) { // +0x6C0, +0x800
		return StopHarvesting(this);
	}
	CellClass * const cell = GetCell(); // slot 111
	if (!cell->IsTiberiumLand()) { // 0x487DF0
		return StopHarvesting(this);
	}
	double const full = GetStoragePercentage(); // slot 173
	// fcomp with 1.0 (0x7E1718) and C3: equal, or unordered (NaN), is full.
	if (!(full < 1.0 || full > 1.0)) {
		return StopHarvesting(this);
	}
	if (SequenceAnim != Sequence::Shovel) { // +0x6C4
		PlayAnim(Sequence::Shovel, false, false);
	}
	int const index = cell->GetContainedTiberiumIndex(); // 0x485010
	// What is left of the room, at most 1.0 (0x7E2AC8): Storage as a float
	// (fild, fstp: chopped) less the load (0x6C9650, asked a second time
	// when the room is not above 1.0; the same answer); C0 or C3 (below,
	// equal or unordered) keep the room.
	double const room
		= FPU::Chop_Subtract(FPU::Chop_To_Float(static_cast<double>(Type->Storage)), Tiberium.GetTotalAmount()); // +0x33C
	double const amount = room > 1.0 ? 1.0 : room;
	int const taken = cell->ReduceTiberium(FPU::Ftol(amount)); // 0x7C5F00; 0x480A80
	if (taken > 0) {
		Tiberium.AddAmount(FPU::Chop_To_Float(static_cast<double>(taken)), index); // 0x6C9690
	}
	return Type->HarvestRate; // +0xEB8
}
