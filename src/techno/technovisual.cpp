#include "techno/technoclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

namespace {

// The cell under `coords` (each coordinate divided by 256 toward zero:
// cdq, and 0xFF, add, sar 8) on the global map.
CellClass * CellUnder(CoordStruct const & coords)
{
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	return MapClass::Instance.GetCellAt(cell); // 0x5657A0 on 0x87F7E8
}

} // namespace

// gamemd 0x703860 TechnoClass::VisualCharacter(VARIANT_BOOL, HouseClass *) const
int TechnoClass::VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const
{
	// The VARIANT_BOOL's low byte is tested.
	bool const specific = static_cast<unsigned char>(specificOwner) != 0;
	if (GetTechnoType()->Invisible && IsOwnedByCurrentPlayer) { // slot 33, +0xC9A; +0x41A
		return 0;
	}
	if (GetTechnoType()->Invisible && !IsOwnedByCurrentPlayer && !Unsorted::ArmageddonMode) { // 0xA8ED6B
		return 5;
	}
	if (CloakState == 0 || Unsorted::ArmageddonMode) { // +0x220
		return 0;
	}
	if (WhatAmI() == AbstractType::Building) {
		return 0;
	}
	if (CloakState == 2) {
		if (specific) {
			if (whoIsAsking == nullptr) {
				return 5;
			}
			return CellUnder(Location)->IsSensedByHouse(whoIsAsking->ArrayIndex) ? 3 : 5; // +0x9C; +0x30; 0x4870D0
		}
		if (Game::hWnd == nullptr) { // 0xB73550
			return 3;
		}
		if (IsOwnedByCurrentPlayer) {
			return 3;
		}
		// (The player is read without a null check here, as in the
		// executable.)
		if (CellUnder(Location)->IsSensedByHouse(HouseClass::CurrentPlayer->ArrayIndex)) { // 0xA83D4C
			return 3;
		}
		if (SessionClass::Instance.GameMode == 0 || Owner == nullptr || HouseClass::CurrentPlayer == nullptr) { // 0xA8B238; +0x21C
			return 5;
		}
		if (!HouseClass::CurrentPlayer->IsAlliedWith(static_cast<HouseClass const *>(Owner))) { // 0x4F9A50
			return 5;
		}
		if (!Owner->IsAlliedWith(static_cast<HouseClass const *>(HouseClass::CurrentPlayer))) {
			return 5;
		}
		return 3;
	}
	// Cloaking or uncloaking: the stage reached, in 256ths of the stages.
	int const stage = CloakProgress.Value; // +0x224
	if (stage <= 0) {
		return 0;
	}
	int const share = FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Divide(static_cast<double>(stage), static_cast<double>(RulesClass::Instance->CloakingStages)), 256.0)); // +0x628; 0x7E1710
	if (share < 0x40) {
		return 1;
	}
	if (share < 0x80) {
		return 2;
	}
	if (share < 0xC0) {
		return 3;
	}
	if (!specific && IsOwnedByCurrentPlayer) {
		return 3;
	}
	return share >= 0xFF ? 5 : 4;
}
