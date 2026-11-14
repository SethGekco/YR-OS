#include "buildingtype/buildingtypeclass.h"

#include "game/globals.h"
#include "platform/stricmp.h"
#include "types/technotypeclass.h"  // ClassID

DynamicVectorClass<BuildingTypeClass *> BuildingTypeClass::Array;
BuildingTypeClass **& BuildingTypeClass::ArrayItems = BuildingTypeClass::Array.Items;
int & BuildingTypeClass::ArrayCount = BuildingTypeClass::Array.Count;

namespace {

// The executable's tables, one entry per Foundation value, read from
// re/gamemd-spawn.exe at the addresses given.
int const FoundationWidths[22] = { // 0x8192B8
	1, 2, 1, 2, 2, 3, 3, 3, 4, 3, 1, 3, 4, 1, 1, 2, 2, 5, 4, 3, 6, 0,
};
int const FoundationHeights[22] = { // 0x819310
	1, 1, 2, 2, 3, 2, 3, 5, 2, 3, 3, 1, 3, 4, 5, 6, 5, 3, 4, 4, 4, 0,
};

} // namespace

// gamemd 0x45EC90 BuildingTypeClass::GetFoundationWidth() const
int BuildingTypeClass::GetFoundationWidth() const
{
	// The index is not checked; the parser only ever stores a listed value.
	return FoundationWidths[static_cast<int>(Shape)];
}

// gamemd 0x45ECA0 BuildingTypeClass::GetFoundationHeight(bool) const
int BuildingTypeClass::GetFoundationHeight(bool includeBib) const
{
	if (includeBib && Bib) {
		return FoundationHeights[static_cast<int>(Shape)] + 1;
	}
	return FoundationHeights[static_cast<int>(Shape)];
}

// gamemd 0x45E7B0 BuildingTypeClass::FindIndex(char const *)
int BuildingTypeClass::FindIndex(char const * id)
{
	if (id != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			if (Platform_Stricmp(ArrayItems[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x465AF0 BuildingTypeClass::ClearBuildUp()
void BuildingTypeClass::ClearBuildUp()
{
	// The shape block goes back to operator delete.
	if (FreeBuildup && Buildup != nullptr) {
		::operator delete(static_cast<void *>(Buildup));
		Buildup = nullptr;
		BuildupLoaded = false;
	}
}

// gamemd 0x465D40 BuildingTypeClass::IsVehicle()
bool BuildingTypeClass::IsVehicle() const
{
	// A building that unpacks into a vehicle and sits on one cell (both
	// foundation tables read 1 for its Foundation).
	if (UndeploysInto != nullptr && FoundationWidths[static_cast<int>(Shape)] == 1
		&& FoundationHeights[static_cast<int>(Shape)] == 1) {
		return true;
	}
	return false;
}

// gamemd 0x45EC20 BuildingTypeClass::GetFoundationData(bool) const
CellStruct * BuildingTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib; // the executable's body ignores it
	// The fallback is a function-local static of the executable at
	// 0x89C8E8, initialized on the first call to the terminator alone.
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	if (FoundationData == nullptr) {
		return terminator;
	}
	return FoundationData;
}

// gamemd 0x464AF0 BuildingTypeClass::Dimension2(CoordStruct *) const
CoordStruct * BuildingTypeClass::Dimension2(CoordStruct * result) const
{
	// The foundation tables are read directly, without the bib (the
	// LevelHeight the executable multiplies with is its third copy, at
	// 0x89DDB8, set by 0x45B070 from the same cell geometry).
	result->X = FoundationWidths[static_cast<int>(Shape)] << 8;
	result->Y = FoundationHeights[static_cast<int>(Shape)] << 8;
	result->Z = Height * Unsorted::LevelHeight;
	return result;
}

#include "aircrafttype/aircrafttypeclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x45EDD0 BuildingTypeClass::GetActualCost(HouseClass *) const
int BuildingTypeClass::GetActualCost(HouseClass * house) const
{
	int cost = TechnoTypeClass::GetActualCost(house);
	RulesClass const & rules = *RulesClass::Instance;
	// PadAircraft.Items[0] and [1] and the first aircraft's Dock.Items[0]
	// are read without a count check in the original.
	AircraftTypeClass const * const first = rules.PadAircraft.Count > 0 ? rules.PadAircraft.Items[0] : nullptr;
	if (first != nullptr && first->Dock.Count > 0 && first->Dock.Items[0] == this && !rules.SeparateAircraft) {
		int const second = rules.PadAircraft.Count > 1 ? rules.PadAircraft.Items[1]->GetActualCost(house) : 0;
		int const firstCost = first->GetActualCost(house);
		cost += (second + firstCost) / 2; // cdq / sub / sar: toward zero
	}
	if (FreeUnit != nullptr) {
		cost += FreeUnit->GetActualCost(house);
		if (cost <= 0) {
			cost = 0;
		}
	}
	return cost;
}

// gamemd 0x45ED50 BuildingTypeClass::GetCost() const
int BuildingTypeClass::GetCost() const
{
	int cost = TechnoTypeClass::GetCost();
	RulesClass const & rules = *RulesClass::Instance;
	// The same unchecked reads as GetActualCost; here the aircraft that
	// come with the pad are taken off the price, and so is the free unit.
	AircraftTypeClass const * const first = rules.PadAircraft.Count > 0 ? rules.PadAircraft.Items[0] : nullptr;
	if (first != nullptr && first->Dock.Count > 0 && first->Dock.Items[0] == this && !rules.SeparateAircraft) {
		int const second = rules.PadAircraft.Count > 1 ? rules.PadAircraft.Items[1]->GetCost() : 0;
		int const firstCost = first->GetCost();
		cost -= (firstCost + second) / 2; // cdq / sub / sar: toward zero
	}
	if (FreeUnit != nullptr) {
		cost -= FreeUnit->GetCost();
		if (cost <= 0) {
			cost = 0;
		}
	}
	return cost;
}

// gamemd 0x465380 BuildingTypeClass::GetClassID(ClassID *) const
long BuildingTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33DB, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33DB, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/crc.h"

// gamemd 0x464B30 BuildingTypeClass::ComputeCRC(CRCEngine &) const
void BuildingTypeClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoTypeClass::ComputeCRC(crc); // 0x7171A0
	crc(GateCloseDelay);                 // +0xE28  the double overload
	crc(LightVisibility);                // +0xE30
	crc(LightIntensity);                 // +0xE34
	crc(LightRedTint);                   // +0xE38
	crc(LightGreenTint);                 // +0xE3C
	crc(LightBlueTint);                  // +0xE40
	crc(static_cast<char const *>(BuildupFile));      // +0xE5C  the string overload (0x4A1DB0)
	crc(static_cast<char const *>(PowersUpBuilding)); // +0xE88
	crc(Adjacent);                       // +0xEB4
	crc(static_cast<int>(Factory));      // +0xEB8
	crc(Power);                          // +0xEE0
	crc(Drain);                          // +0xEE4
	crc(ExtraPowerBonus);                // +0xEE8
	crc(ExtraPowerDrain);                // +0xEEC
	crc(static_cast<int>(Shape));        // +0xEF0
	crc(Height);                         // +0xEF4
	crc(OccupyHeight);                   // +0xEF8
	crc(MidPoint);                       // +0xEFC
	crc(DoorStages);                     // +0xF00
	crc(BuildingAnimFrame, 0x48);        // +0xF04  the bytes (0x4A1DE0)
	crc(BuildingAnim, 0x594);            // +0xF4C  the bytes
	crc(Upgrades);                       // +0x14E0
	crc(SpecialZOverlayZAdjust);         // +0x1514
	crc(HoverPad);                       // +0x154E
	crc(IsPlug);                         // +0x154D
	crc(IsTemple);                       // +0x154C
	crc(HasSpotlight);                   // +0x154B
	crc(BaseNormal);                     // +0x154F
	crc(EligibileForAllyBuilding);       // +0x1550
	crc(NeedsEngineer);                  // +0x1552
	crc(Bib);                            // +0x1570
	crc(Wall);                           // +0x1571
	crc(Capturable);                     // +0x1572
	crc(Powered);                        // +0x1573
	crc(Unsellable);                     // +0x1579
	crc(Radar);                          // +0x16A4
	crc(SpySat);                         // +0x16A5
	crc(ChargeAnim);                     // +0x16A6
	crc(IsAnimDelayedFire);              // +0x16A7
	crc(DelayedFireDelay);               // +0x16EC
	crc(SiloDamage);                     // +0x16A8
	crc(UnitRepair);                     // +0x16A9
	crc(UnitReload);                     // +0x16AA
	crc(Cloning);                        // +0x16AC
	crc(Grinding);                       // +0x16AD
	crc(UnitAbsorb);                     // +0x16AE
	crc(InfantryAbsorb);                 // +0x16AF
	crc(SecretLab);                      // +0x16B0
	crc(Flat);                           // +0x16B2
	crc(DockUnload);                     // +0x16B3
	crc(Recoilless);                     // +0x16B4
	crc(BridgeRepairHut);                // +0x16B6
	crc(Gate);                           // +0x16B7
	crc(SAM);                            // +0x16B8
	crc(ConstructionYard);               // +0x16B9
	crc(NukeSilo);                       // +0x16BA
	crc(Refinery);                       // +0x16BB
	crc(WeaponsFactory);                 // +0x16BD
	crc(LaserFencePost);                 // +0x16BE
	crc(LaserFence);                     // +0x16BF
	crc(FirestormWall);                  // +0x16C0
	crc(Helipad);                        // +0x16CB
	crc(OrePurifier);                    // +0x16CC
	crc(ExtraDamageStage);               // +0x1704
	crc(Hospital);                       // +0x16C1
	crc(Armory);                         // +0x16C2
	crc(GateStages);                     // +0x16F8
	crc(PowersUpToLevel);                // +0x16FC
	crc(DamagedDoor);                    // +0x1700
	crc(InvisibleInGame);                // +0x1701
	crc(TerrainPalette);                 // +0x1702
	crc(TurretAnimIsVoxel);              // +0x16C5
	crc(BarrelAnimIsVoxel);              // +0x16C6
	crc(static_cast<char const *>(VoxelBarrelFile)); // +0x1714
	crc(VoxelBarrelScale);               // +0x1728  the double overload
	crc(&VoxelBarrelOffsetToPitchPivotPoint, 0xC);    // +0x1730  the bytes
	crc(&VoxelBarrelOffsetToRotatePivotPoint, 0xC);   // +0x173C
	crc(&VoxelBarrelOffsetToBuildingPivotPoint, 0xC); // +0x1748
	crc(&VoxelBarrelOffsetToBarrelEnd, 0xC);          // +0x1754
	crc(CrateBeneath);                   // +0x1767
	crc(LeaveRubble);                    // +0x1768
	crc(CrateBeneathIsMoney);            // +0x1769
	crc(NumberOfDocks);                  // +0x1780
	crc(BarrelStartPitch);               // +0x1710
	crc(ConcentricRadialIndicator);      // +0x1708
}

#include "file/ccfileclass.h"
#include "graphics/shpstruct.h"
#include "object/imagename.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"

#include <cstring>

// gamemd 0x45F040 BuildingTypeClass::GetImage()
SHPStruct * BuildingTypeClass::GetImage() const
{
	// Loading on demand fills Image: the original is not const.
	BuildingTypeClass * const self = const_cast<BuildingTypeClass *>(this);
	if (self->Image == nullptr && self->DemandLoad) {
		// ("Demand loading image for %s" goes to the debug log, a no-op.)
		if (self->TheaterSpecificID[0] != '\0') {
			CCFileClass file(self->TheaterSpecificID);
			file.Exists(false); // the answer is not read
			self->Image = static_cast<SHPStruct *>(file.ReadWholeFile());
			if (self->Image == nullptr) {
				// strncpy of 0x13 characters into a 260-byte local the
				// original does not clear; a name that fills all 0x13
				// would run on into whatever the stack held. Cleared here.
				char name[260] = {};
				std::strncpy(name, self->TheaterSpecificID, 0x13);
				ImageName_SetGenericLetter(name);
				CCFileClass generic(name);
				self->Image = static_cast<SHPStruct *>(generic.ReadWholeFile());
				if (self->Image != nullptr) {
					self->ImageAllocated = true;
				}
			} else {
				self->ImageAllocated = true;
			}
		}
	}
	return self->Image;
}

// gamemd 0x45F160 BuildingTypeClass::GetRubbleImage(SHPStruct**, int*) (?)
bool BuildingTypeClass::GetRubbleImage(SHPStruct ** image, int * frame)
{
	if (!LeaveRubble || image == nullptr) {
		return false;
	}
	if (Rubble != nullptr) {
		*image = Rubble;
		*frame = 0;
		return true;
	}
	SHPStruct * const shape = GetImage(); // slot 39
	*image = shape;
	if (shape != nullptr && shape->Frames / 2 > 3) {
		*frame = 3;
		return true;
	}
	return false;
}

// gamemd 0x465960 BuildingTypeClass::LoadBuildup()
SHPStruct * BuildingTypeClass::LoadBuildup()
{
	if (Buildup == nullptr && DemandLoadBuildup) { // +0xE00, +0x1761
		if (BuildupFile[0] != '\0') { // +0xE5C; strlen inlined
			// _makepath(name, null, null, BuildupFile, ".SHP"): the name, a
			// dot and the extension.
			char name[260] = {};
			std::strcpy(name, BuildupFile);
			std::strcat(name, ".SHP");
			ImageName_SetTheaterLetter(name, ScenarioClass::Instance->Theater); // +0x1258
			// The first file object lives to the end of the block; the
			// second only for its read.
			CCFileClass file(name);
			SHPStruct * shape = static_cast<SHPStruct *>(file.ReadWholeFile());
			if (shape == nullptr) {
				ImageName_SetGenericLetter(name);
				CCFileClass generic(name);
				shape = static_cast<SHPStruct *>(generic.ReadWholeFile());
			}
			Buildup = shape;
			if (shape != nullptr) {
				BuildupLoaded = true; // +0xE04
				// Half the frames (the other half are the shadows),
				// toward zero; a gate has its own count.
				int count = shape->Frames / 2; // +0x06
				if (Gate) { // +0x16B7
					count = GateStages + 1; // +0x16F8
				}
				int duration = 1;
				if (count > 0) {
					// fld BuildupTime; fmul 900.0 (0x7E27F8); fidiv count.
					duration = FPU::Ftol(FPU::Chop_Divide(
						FPU::Chop_Multiply(RulesClass::Instance->BuildupTime, 900.0), // +0x1518
						static_cast<double>(count)));
				}
				BuildingAnimFrame[0].Start = 0;           // +0xF04
				BuildingAnimFrame[0].Count = count;       // +0xF08
				BuildingAnimFrame[0].Duration = duration; // +0xF0C
			}
		}
	}
	return Buildup;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BuildingTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0750 VectorClass<BuildingTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F07A0 DynamicVectorClass<BuildingTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BuildingTypeClass *>::~VectorClass();
// gamemd 0x4ED860 VectorClass<BuildingTypeClass *>::operator==(VectorClass<BuildingTypeClass *> const &) const
template bool VectorClass<BuildingTypeClass *>::operator==(VectorClass<BuildingTypeClass *> const &) const;
// gamemd 0x4ED8A0 VectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *)
template bool VectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *);
// gamemd 0x4ED9E0 DynamicVectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *)
template bool DynamicVectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *);
// gamemd 0x4ED950 VectorClass<BuildingTypeClass *>::Clear()
template void VectorClass<BuildingTypeClass *>::Clear();
// gamemd 0x4E8D80 DynamicVectorClass<BuildingTypeClass *>::Clear()
template void DynamicVectorClass<BuildingTypeClass *>::Clear();
// gamemd 0x4ED980 VectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const
template int VectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const;
// gamemd 0x4EDA90 DynamicVectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const
template int DynamicVectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const;
// gamemd 0x4ED9C0 VectorClass<BuildingTypeClass *>::GetItemIndex(BuildingTypeClass * const *) const
// gamemd 0x4E8DB0 VectorClass<BuildingTypeClass *>::GetItemIndex(BuildingTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingTypeClass *>::GetItemIndex(BuildingTypeClass * const *) const;
// gamemd 0x4E8DD0 VectorClass<BuildingTypeClass *>::GetItem(int) const
template BuildingTypeClass * VectorClass<BuildingTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for BuildingTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x50FFF0 VectorClass<BuildingTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x510040 DynamicVectorClass<BuildingTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x5AC650 TypeList<BuildingTypeClass const *>::~TypeList() (deleting)
template VectorClass<BuildingTypeClass const *>::~VectorClass();
// gamemd 0x50E910 VectorClass<BuildingTypeClass const *>::operator==(VectorClass<BuildingTypeClass const *> const &) const
template bool VectorClass<BuildingTypeClass const *>::operator==(VectorClass<BuildingTypeClass const *> const &) const;
// gamemd 0x50EA30 VectorClass<BuildingTypeClass const *>::FindItemIndex(BuildingTypeClass const * const &) const
template int VectorClass<BuildingTypeClass const *>::FindItemIndex(BuildingTypeClass const * const &) const;
// gamemd 0x50EA70 VectorClass<BuildingTypeClass const *>::GetItemIndex(BuildingTypeClass const * const *) const
// gamemd 0x50E4D0 VectorClass<BuildingTypeClass const *>::GetItemIndex(BuildingTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingTypeClass const *>::GetItemIndex(BuildingTypeClass const * const *) const;
// gamemd 0x50E4F0 VectorClass<BuildingTypeClass const *>::GetItem(int) const
template BuildingTypeClass const * VectorClass<BuildingTypeClass const *>::GetItem(int) const;
