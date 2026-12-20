#include "techno/technoclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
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
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the observer sees it.
			if (Library::Delta4::Observer_Watching()) {
				return 3;
			}
		}
		// (The player is read without a null check here, as in the
		// executable.)
		if (CellUnder(Location)->IsSensedByHouse(HouseClass::CurrentPlayer->ArrayIndex)) { // 0xA83D4C
			return 3;
		}
		// LIBRARY Delta4 (Phobos 0.4): allies' in a campaign too.
		if ((SessionClass::Instance.GameMode == 0 && !(Library::Points && Library::Delta4::Campaign_Allies()))
			|| Owner == nullptr || HouseClass::CurrentPlayer == nullptr) { // 0xA8B238; +0x21C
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
	int share = FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Divide(static_cast<double>(stage), static_cast<double>(RulesClass::Instance->CloakingStages)), 256.0)); // +0x628; 0x7E1710
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 Cloakable.Stages= (Ares 0.5): the type's stages.
		share = Library::Gamma5::Stage_Share(this, stage, share);
	}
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

// gamemd 0x43B150 TechnoClass::IsPsychicSensed() const (?)
bool TechnoClass::IsPsychicSensed() const
{
	if constexpr (Library::Points) {
		// LIBRARY Beta6 CanBeDetected=no (NPSE 2.0): no line.
		if (Library::Beta4::Undetectable(this)) {
			return false;
		}
	}
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C, read again each time
	if (player->IsAlliedWith(Owner)) { // 0x4F9A50; +0x21C
		return false;
	}
	int const count = player->PsychicDetectionBuildings.Count; // +0x138, read once
	for (int i = 0; i < count; ++i) {
		BuildingClass * const detector = HouseClass::CurrentPlayer->PsychicDetectionBuildings.Items[i]; // +0x12C
		if (!detector->IsPowerOnline()) { // slot 212
			continue;
		}
		int const reach = detector->Type->PsychicDetectionRadius * 256; // +0x520, +0x170C
		CoordStruct from{};
		CoordStruct to{};
		// The target: a techno, else a cell (no other kind).
		AbstractClass const * const target = Target; // +0x2B4
		if (target != nullptr) {
			if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
				detector->GetCoords(&from); // slot 18
				target->GetCoords(&to);
				Vector3D<int> const gap(from.X - to.X, from.Y - to.Y, from.Z - to.Z); // 0x41C230
				if (Math::Length(gap) <= reach) { // 0x41C380
					return true;
				}
			} else if (target->WhatAmI() == AbstractType::Cell) { // slot 11
				detector->GetCoords(&from);
				static_cast<CellClass const *>(target)->GetCellCoords(&to); // 0x480A30
				Vector3D<int> const gap(from.X - to.X, from.Y - to.Y, from.Z - to.Z);
				if (Math::Length(gap) <= reach) {
					return true;
				}
			}
		}
		if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			continue;
		}
		auto const * const foot = static_cast<FootClass const *>(this);
		int const queued = foot->unknown_abstract_array_588.Count; // +0x598
		AbstractClass const * const going = queued == 0 ? foot->Destination // +0x5A4
			: foot->unknown_abstract_array_588.Items[queued - 1]; // +0x58C
		if (going == nullptr) {
			continue;
		}
		// Where it is going: a cell first, then a techno.
		if (going->WhatAmI() == AbstractType::Cell) {
			detector->GetCoords(&from);
			static_cast<CellClass const *>(going)->GetCellCoords(&to);
			Vector3D<int> const gap(from.X - to.X, from.Y - to.Y, from.Z - to.Z);
			// The length inline: the x87 sum x * x + z * z + y * y (exact
			// for map coordinates), the table square root, rounded toward
			// zero (0x7C5F00).
			double const x = gap.X;
			double const y = gap.Y;
			double const z = gap.Z;
			if (FPU::Ftol(Math::sqrt(x * x + z * z + y * y)) <= reach) { // 0x4CAC40
				return true;
			}
		} else if ((going->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			detector->GetCoords(&from);
			going->GetCoords(&to);
			Vector3D<int> const gap(from.X - to.X, from.Y - to.Y, from.Z - to.Z);
			if (Math::Length(gap) <= reach) {
				return true;
			}
		}
	}
	return false;
}
