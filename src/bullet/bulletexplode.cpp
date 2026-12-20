// BulletClass: going off. Converted from the disassembly where the
// pseudocode loses the objects of the virtual calls.
#include "bullet/bulletclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletmath.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "trajectory/trajectoryhelper.h"
#include "types/warheadtypeclass.h"

namespace {

// This file's copy of the height of a cell level (0x89DE70, 104 leptons).
int & LevelHeightCopy = InitialValues::g_89de70;

// The zero position at 0x89DE30.
CoordStruct const ZeroCoord{InitialValues::g_89de30, InitialValues::g_89de34, InitialValues::g_89de38};

} // namespace

// gamemd 0x468BB0 BulletClass::ShouldExplode(CoordStruct *) (?)
bool BulletClass::ShouldExplode(CoordStruct * where)
{
	*where = Location; // +0x9C
	// On the global map (0x87F7E8).
	CellClass * cell = MapClass::Instance.GetTargetCell(Point2D{where->X, where->Y}); // 0x565730
	if (Type->SubjectToCliffs || Type->SubjectToWalls) { // +0xAC; +0x296, +0x298
		CellClass * const source = MapClass::Instance.GetTargetCell(Point2D{SourceCoords.X, SourceCoords.Y}); // +0x134
		CellClass * const aim = MapClass::Instance.GetTargetCell(Point2D{TargetCoords.X, TargetCoords.Y});    // +0x140
		CellClass * const last = MapClass::Instance.GetCellAt(LastMapCoords); // +0x14C; 0x5657A0
		HouseClass * const house = Owner != nullptr ? Owner->Owner : nullptr; // +0xB0; +0x21C
		if (TrajectoryHelper::GetObstacle(source, aim, last, *where, Type, house) != nullptr) { // 0x4CC360
			return true;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 SubjectToBuildings=, SolidHeight= (Ares 0.1): a
		// solid building stops it.
		if (Library::Gamma1::Hits_Solid_Building(this, cell)) {
			return true;
		}
		// LIBRARY Delta4 SubjectToLand.Detonate=, SubjectToWater.Detonate=
		// (Phobos 0.4).
		if (Library::Delta4::Surface_Detonates(this, cell)) {
			return true;
		}
	}
	if (GetHeight() <= -4 * LevelHeightCopy) { // slot 114
		return true;
	}
	if (Target != nullptr && Type->FlakScatter) { // +0x10C; +0x2A3
		// The result word is filled with the position first; slot 22
		// overwrites it.
		int const z = Location.Z;
		CoordStruct centre{Location.X, Location.Y, 0};
		if (z < Target->GetCenterCoords(&centre)->Z && GetHeight() < 0) {
			return true;
		}
	}
	// Slot 20 of a cell is CellClass::Tile_Is_NotWater (0x4867E0).
	// LIBRARY Delta4 SubjectToLand= (Phobos 0.4): given, it decides.
	if (Type->Level && cell->Tile_Is_NotWater() && !(Library::Points && Library::Delta4::Level_Land_Set(Type))) { // +0x29D
		return true;
	}
	if (Type->AA && Target != nullptr && Target->IsInAir() // +0x2A4; slot 21
		&& DistanceFrom3D(Target) < 0x80) { // 0x5F6360
		return true;
	}
	return false;
}

// gamemd 0x468D80 BulletClass::Explode(bool)
void BulletClass::Explode(bool destroy)
{
	CoordStruct coords = Location; // +0x9C
	ObjectClass * flying = nullptr;
	if (Target != nullptr && Target->IsInAir()) { // +0x10C; slot 21
		// Only an object answers it.
		flying = static_cast<ObjectClass *>(Target);
	}
	if (!Type->Inaccurate) { // +0xAC; +0x2A2
		if (Target != nullptr) {
			CoordStruct at;
			Target->GetCoords(&at); // slot 18
			Vector3D<int> const offset(coords.X - at.X, coords.Y - at.Y, coords.Z - at.Z); // 0x41C230
			// X^2 + Z^2, then + Y^2.
			int const distance = BulletMath::Distance(offset.X, offset.Z, offset.Y); // 0x4CAC40, 0x7C5F00
			// (The second Inaccurate test cannot fail here.)
			if (distance < 0x20 && !Type->Airburst && !Type->Inaccurate) { // +0x294
				Target->GetCoords(&coords);
			}
		}
		if (!WH->EMEffect && !Type->Airburst) { // +0x128; +0x154
			if (!destroy && !Type->Arcing && Type->ROT <= 0) { // +0x29B, +0x2DC
				CoordStruct const & set = Data.Location; // +0xD0
				if (set.X != ZeroCoord.X || set.Y != ZeroCoord.Y || set.Z != ZeroCoord.Z) {
					coords = set;
				}
			}
			CoordStruct aim;
			if (flying != nullptr && flying->InWhichLayer() != Layer::Ground) { // slot 30
				if (DistanceFrom3D(Target) < 0x80) {
					coords = *flying->GetTargetCoords(&aim); // slot 41
				}
			} else if (Target != nullptr && DistanceFrom3D(Target) < 0x2A) {
				coords = *Target->GetCenterCoords(&aim); // slot 22
				if (Target->WhatAmI() == AbstractType::Building) { // slot 11
					BuildingClass * const building = static_cast<BuildingClass *>(Target);
					CoordStruct const & offset = building->Type->TargetCoordOffset; // +0x520; +0xEBC
					if (offset.X != 0 || offset.Y != 0 || offset.Z != 0) {
						coords = *building->GetTargetCoords(&aim); // slot 41
					}
				}
			}
		}
	}
	if (Type->Airburst) {
		Detonate(coords); // 0x4690B0
		return;
	}
	// Quirk kept: a Cluster of 0 (or less) goes off nowhere.
	CoordStruct const first = coords;
	// LIBRARY Beta4 (NPatch Extended): once when Cluster= counts bomblets.
	for (int i = 0; i < (Library::Points ? Library::Beta4::Detonations(Type) : Type->Cluster); ) { // +0x2AC, read again each time
		Detonate(coords); // 0x4690B0
		if (!IsAlive) { // +0x90
			return;
		}
		// LIBRARY Delta4 ClusterScatter.Min=, .Max= (Phobos 0.4).
		int const distance = Library::Points ? Library::Delta4::Cluster_Distance(Type)
			: ScenarioClass::Instance->Random.RandomRanged(0x100, 0x200); // 0xA8B230 +0x218
		CoordStruct near;
		coords = *MapClass::GetRandomCoordsNear(near, first, distance, false); // 0x49F420
		++i;
	}
}
