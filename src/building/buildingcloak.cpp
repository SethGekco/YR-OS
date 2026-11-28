#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"

BSurface * BuildingClass::CloakMask = nullptr; // 0x89DDC0

namespace {

// Leptons to a cell coordinate: by 256 toward zero, kept as 16 bits.
short ToCell(int leptons)
{
	return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
}

// The centre cell of `building` (slot 18).
CellStruct CentreCell(BuildingClass const * building)
{
	CoordStruct where;
	building->GetCoords(&where);
	return CellStruct{ToCell(where.X), ToCell(where.Y)};
}

// Every unit, infantry and aircraft standing on `cell` hears that a sensor
// or a cloak came or went (slot 264).
void TellSensed(CellClass * cell)
{
	for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
		AbstractType const kind = object->WhatAmI(); // slot 11
		if (kind == AbstractType::Unit || kind == AbstractType::Infantry || kind == AbstractType::Aircraft) {
			static_cast<TechnoClass *>(object)->Sensed(); // slot 264
		}
	}
}

// Whether a building of house `house` is centred on `at` (the cell's
// GetBuilding, 0x47C520).
bool OwnBuildingCentredOn(CellClass * cell, unsigned house, CellStruct at)
{
	BuildingClass * const building = static_cast<BuildingClass *>(cell->GetBuilding());
	if (building == nullptr || static_cast<unsigned>(building->Owner->ArrayIndex) != house) { // +0x21C; +0x30
		return false;
	}
	CellStruct const centre = CentreCell(building);
	return centre.X == at.X && centre.Y == at.Y;
}

} // namespace

// gamemd 0x454DB0 BuildingClass::UpdateCloak(bool)
// (from the disassembly; the pseudocode loses the stack slots the walk
// reuses)
void BuildingClass::UpdateCloak(bool force)
{
	if (Type == nullptr) { // +0x520
		return;
	}
	CellStruct const centre = CentreCell(this);

	if (CloakState == 1) { // +0x220, cloaking
		if (static_cast<signed char>(Translucency) < 15) { // +0x6ED
			Translucency = static_cast<char>(Translucency + 1);
			signed char const level = static_cast<signed char>(Translucency);
			if (level == 1 || level == 6 || level == 11) {
				NeedsRedraw = true; // +0x80
			}
			SetAnimsTranslucency(level); // 0x452170 inlined
			if (Translucency == 15) {
				CloakState = 2;
				if (NaturalParticleSystem != nullptr) { // +0x30C
					delete NaturalParticleSystem; // slot 8
					NaturalParticleSystem = nullptr;
				}
			}
		}
	} else if (CloakState == 3 && static_cast<signed char>(Translucency) >= 0) { // uncloaking
		if (Translucency > 0) {
			Translucency = static_cast<char>(Translucency - 1);
		}
		signed char const level = static_cast<signed char>(Translucency);
		if (level == 0 || level == 5 || level == 10) {
			NeedsRedraw = true;
		}
		SetAnimsTranslucency(level);
		if (Translucency == 0) {
			CloakState = 0;
			CoordStruct const offset = Type->NaturalParticleSystemLocation; // +0x768
			// The zero coordinate is the one at 0x89C848.
			if (NaturalParticleSystem == nullptr && (offset.X != 0 || offset.Y != 0 || offset.Z != 0)) {
				CoordStruct const at{Location.X + offset.X, Location.Y + offset.Y, Location.Z + offset.Z}; // +0x9C
				CellClass * const target = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
				// operator new(0x100); a failed allocation leaves none.
				NaturalParticleSystem = GameNew<ParticleSystemClass>(Type->NaturalParticleSystem, at, target, nullptr,
					CoordStruct{0, 0, 0}, nullptr); // +0x764; 0x62DC50
			}
		}
	}
	if (CloakState == 2 && ShouldNotBeCloaked()) { // slot 169
		Uncloak(false); // slot 279
	}
	if (CloakState == 0 && IsReadyToCloak()) { // slot 168
		Cloak(false); // slot 280
	}

	if (HasCloakingData == 0 || !Type->CloakGenerator) { // +0x6EB; +0x16C7
		return;
	}
	BSurface * const mask = CloakMask; // 0x89DDC0, read unchecked
	if constexpr (Fixes::Enabled) {
		// FIX CloakGeneratorNoMask: the executable calls through a missing
		// cloak mask (no scenario start made one: a fault); this skips the
		// generator step then.
		if (mask == nullptr) {
			return;
		}
	}
	unsigned const house = static_cast<unsigned>(Owner->ArrayIndex); // +0x21C; +0x30
	int const size = mask->GetWidth(); // slot 31
	int const half = size / 2;
	RectangleStruct whole;
	if (static_cast<signed char>(HasCloakingData) > 0) {
		// Growing.
		if (CloakRadius == Type->CloakRadiusInCells) { // +0x6EC; +0x1707
			HasCloakingData = 0;
			return;
		}
		++CloakRadius;
		mask->Fill(0); // slot 6
		mask->FillCircle(half, half, static_cast<signed char>(CloakRadius), *mask->GetRect(&whole), 1); // slot 30; 0x7BB920
		unsigned char const * bytes = static_cast<unsigned char const *>(mask->Lock(0, 0)); // slot 23
		CellStruct const origin{static_cast<short>(centre.X - half), static_cast<short>(centre.Y - half)};
		for (int row = 0; row < size; ++row) {
			for (int column = 0; column < size; ++column) {
				if (*bytes++ == 0) {
					continue;
				}
				CellStruct const at{static_cast<short>(column + origin.X), static_cast<short>(origin.Y + row)};
				CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
				if (cell->CloakGen_InclHouse(house)) { // 0x4870B0
					continue;
				}
				cell->CloakGen_AddHouse(house); // 0x487110
				TellSensed(cell);
				if (OwnBuildingCentredOn(cell, house, at)) {
					--CloakRadius;
					return;
				}
			}
		}
		return;
	}

	// Shrinking.
	if (CloakRadius == 0) {
		HasCloakingData = 0;
		return;
	}
	--CloakRadius;
	mask->Fill(2);
	mask->FillCircle(half, half, static_cast<signed char>(Type->CloakRadiusInCells), *mask->GetRect(&whole), 0);
	if (CloakRadius != 0) {
		mask->FillCircle(half, half, static_cast<signed char>(CloakRadius), *mask->GetRect(&whole), 1);
	}
	unsigned char const * bytes = static_cast<unsigned char const *>(mask->Lock(0, 0));
	CellStruct const origin{static_cast<short>(centre.X - half), static_cast<short>(centre.Y - half)};
	for (int row = 0; row < size; ++row) {
		for (int column = 0; column < size; ++column) {
			if (*bytes++ != 0) {
				continue;
			}
			CellStruct const at{static_cast<short>(column + origin.X), static_cast<short>(origin.Y + row)};
			CellClass * const cell = MapClass::Instance.GetCellAt(at);
			if (!cell->CloakGen_InclHouse(house)) {
				continue;
			}
			cell->CloakGen_RemHouse(house); // 0x487130
			TellSensed(cell);
			if (OwnBuildingCentredOn(cell, house, at) && !force) {
				++CloakRadius;
				return;
			}
		}
	}
	if (CloakRadius != 0) {
		return;
	}
	// The circle is gone: the generators near enough grow theirs again.
	for (int i = 0; i < Array.Count; ++i) { // 0xA8EB50, read again each step
		BuildingClass * const other = Array.Items[i]; // 0xA8EB44
		if (!other->IsAlive || other == this || !other->Type->CloakGenerator) { // +0x90
			continue;
		}
		if (!other->IsPowerOnline() || other->HasCloakingData != 0) { // slot 212
			continue;
		}
		CellStruct const there = CentreCell(other);
		int const dx = static_cast<short>(centre.X - there.X);
		int const dy = static_cast<short>(centre.Y - there.Y);
		int const reach = static_cast<signed char>(Type->CloakRadiusInCells) + 2;
		if (dx * dx + dy * dy >= reach * reach * 4) {
			continue;
		}
		if (other->Type->CloakGenerator) {
			other->HasCloakingData = 1;
			if (other->CloakRadius == other->Type->CloakRadiusInCells) {
				other->CloakRadius = 0;
			}
			other->NeedsRedraw = true;
		}
		if (other->CloakRadius != 0) {
			--other->CloakRadius;
		}
	}
}
