#include "unit/unitclass.h"

#include "unittype/unittypeclass.h"

// UnitClass::GetType() const at 0x741490: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C4]; ret.
ObjectTypeClass * UnitClass::GetType() const
{
	return Type;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x744210 UnitClass::UnmarkAllOccupationBits(const CoordStruct&)
void UnitClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The unit code's own copy of the bridge height (0xB1D0AC), one
	// variable here.
	if (ground + Unsorted::BridgeHeight <= coords.Z) {
		cell->AltOccupationFlags &= ~0x20u;
		return;
	}
	cell->OccupationFlags &= ~0x20u;
}

// gamemd 0x7441B0 UnitClass::MarkAllOccupationBits(const CoordStruct&)
void UnitClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// Unlike the clearing twin above, setting the bridge's bit also asks
	// for the cell to be a bridge head (0x100): the asymmetry is the
	// original's.
	if (ground + Unsorted::BridgeHeight <= coords.Z && (cell->Flags & 0x100u) != 0) {
		cell->AltOccupationFlags |= 0x20u;
		return;
	}
	cell->OccupationFlags |= 0x20u;
}

// gamemd 0x740DF0 UnitClass::FlagAttach(int)
bool UnitClass::FlagAttach(int index)
{
	if (index != -1 && FlagHouseIndex == -1) {
		FlagHouseIndex = index;
		Mark(MarkType::Change);
		return true;
	}
	return false;
}

// gamemd 0x740E20 UnitClass::FlagRemove()
bool UnitClass::FlagRemove()
{
	if (FlagHouseIndex != -1) {
		FlagHouseIndex = -1;
		Mark(MarkType::Change);
		return true;
	}
	return false;
}

// gamemd 0x740E60 UnitClass::APCCloseDoor()
void UnitClass::APCCloseDoor()
{
	UnloadTimer.StartTimer10(Type->DeployTime);
}

#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x7438F0 UnitClass::ShouldCrashIt(TechnoClass*)
bool UnitClass::ShouldCrashIt(TechnoClass * target)
{
	if (!Type->Crusher && !HasAbility(0x11)) {
		return false;
	}
	if (target == nullptr || !target->IsCrushable(this)) {
		return false;
	}

	// The straight-line distance in leptons, height included, cut to an
	// integer.
	CoordStruct theirs;
	target->GetCoords(&theirs);
	CoordStruct mine;
	GetCoords(&mine);
	double const dx = static_cast<double>(mine.X - theirs.X);
	double const dy = static_cast<double>(mine.Y - theirs.Y);
	double const dz = static_cast<double>(mine.Z - theirs.Z);
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));

	RulesClass const & rules = *RulesClass::Instance;
	if (distance > rules.Crush) {
		return false;
	}
	// A human's units crush on their own only when [General]
	// PlayerAutoCrush or the type's AutoCrush says so.
	if (Owner->IsControlledByHuman() && !rules.PlayerAutoCrush && !Type->AutoCrush) {
		return false;
	}
	// Never for a house at AIDifficulty 2 (easy).
	if (Owner->AIDifficulty == 2) {
		return false;
	}
	// A computer needs the [IQ] AutoCrush level.
	if (!Owner->IsControlledByHuman() && Owner->IQLevel2 < rules.AutoCrush) {
		return false;
	}
	// Not what looks like one of its own (a disguised spy or mirage).
	return !target->IsDisguisedAs(Owner);
}

#include "game/initialvalues.h"

DynamicVectorClass<UnitClass *> & UnitClass::Array = InitialValues::UnitClass_Array;

#include "locomotion/locomotionclass.h"
#include "team/teamclass.h"

// gamemd 0x740E80 UnitClass::APCOpenDoor()
void UnitClass::APCOpenDoor()
{
	// Deliberate change: the original raises a COM error (E_POINTER) for a
	// missing locomotor; here the door stays as it is.
	if (Locomotor == nullptr) {
		return;
	}
	if (!Locomotor->Is_Moving() && !unknown_bool_6AF) { // ILocomotion slot 4
		UnloadTimer.StartTimer11(Type->DeployTime);
	}
}

// gamemd 0x736C10 UnitClass::UpdateEdgeOfWorld()
bool UnitClass::UpdateEdgeOfWorld()
{
	if (GetCurrentMission() == Mission::Guard) { // slot 97
		CoordStruct const coords = Location;
		if (!MapClass::Instance.CoordinatesLegal(coords) && IsInPlayfield) {
			if (Team != nullptr) {
				Team->IsLeavingMap = true;
			}
			Stun();   // slot 232
			UnInit(); // slot 62
			return true;
		}
	}
	return false;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for UnitClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFF30 VectorClass<UnitClass *>::~VectorClass() (deleting)
// gamemd 0x4EFF80 DynamicVectorClass<UnitClass *>::~DynamicVectorClass() (deleting)
template VectorClass<UnitClass *>::~VectorClass();
// gamemd 0x4EB980 VectorClass<UnitClass *>::operator==(VectorClass<UnitClass *> const &) const
template bool VectorClass<UnitClass *>::operator==(VectorClass<UnitClass *> const &) const;
// gamemd 0x4EB9C0 VectorClass<UnitClass *>::SetCapacity(int, UnitClass * *)
template bool VectorClass<UnitClass *>::SetCapacity(int, UnitClass * *);
// gamemd 0x4EBB00 DynamicVectorClass<UnitClass *>::SetCapacity(int, UnitClass * *)
template bool DynamicVectorClass<UnitClass *>::SetCapacity(int, UnitClass * *);
// gamemd 0x4EBA70 VectorClass<UnitClass *>::Clear()
template void VectorClass<UnitClass *>::Clear();
// gamemd 0x4E88A0 DynamicVectorClass<UnitClass *>::Clear()
template void DynamicVectorClass<UnitClass *>::Clear();
// gamemd 0x4EBAA0 VectorClass<UnitClass *>::FindItemIndex(UnitClass * const &) const
template int VectorClass<UnitClass *>::FindItemIndex(UnitClass * const &) const;
// gamemd 0x4EBBB0 DynamicVectorClass<UnitClass *>::FindItemIndex(UnitClass * const &) const
template int DynamicVectorClass<UnitClass *>::FindItemIndex(UnitClass * const &) const;
// gamemd 0x4EBAE0 VectorClass<UnitClass *>::GetItemIndex(UnitClass * const *) const
// gamemd 0x4E88D0 VectorClass<UnitClass *>::GetItemIndex(UnitClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<UnitClass *>::GetItemIndex(UnitClass * const *) const;
// gamemd 0x4E88F0 VectorClass<UnitClass *>::GetItem(int) const
template UnitClass * VectorClass<UnitClass *>::GetItem(int) const;

#include "scenario/scenarioclass.h"

// gamemd 0x737BA0 UnitClass::Unlimbo(CoordStruct const &, DirType)
bool UnitClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	if (!FootClass::Unlimbo(coords, facing)) { // 0x4D7170
		return false;
	}
	// The byte as the high half of a facing word.
	DirStruct dir;
	dir.Raw = static_cast<unsigned short>(static_cast<unsigned>(facing) << 8);
	SecondaryFacing.SetCurrent(dir); // +0x3A0
	if (Cloakable && !IsInPlayfield) { // +0x3D2, +0x3D5
		CloakState = 2; // +0x220
	}
	if (!Type->SmallVisceroid && !Type->LargeVisceroid) { // +0x6C4; type +0xE18, +0xE19
		Animation.Value = 0;                               // +0xF8
		Animation.Rate = 0;                                // +0x10C
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
		// (+0x104, the timer's clock word, takes an uninitialized stack
		// word in the original; left alone here.)
		Animation.Timer.TimeLeft = 0;                      // +0x108
		return true;
	}
	// The scenario (0xA8B230) is read unchecked.
	Animation.Value = ScenarioClass::Instance->Random.RandomRanged(0, 29); // scenario +0x218
	Animation.Rate = 1;
	Animation.Timer.StartTime = Unsorted::CurrentFrame;
	Animation.Timer.TimeLeft = 1;
	return true;
}

#include "housetype/housetypeclass.h"
#include "target/targetindex.h"

// gamemd 0x7353C0 UnitClass::UnitClass(UnitTypeClass*, HouseClass*)
UnitClass::UnitClass(UnitTypeClass * type, HouseClass * owner)
	: FootClass(owner) // 0x4D31E0
{
	CurrentFiringFrame = -1; // +0x6C0
	Type = type;             // +0x6C4
	FollowerCar = nullptr;   // +0x6C8
	FlagHouseIndex = -1;     // +0x6CC
	IsFollowerCar = false;   // +0x6D0
	Unloading = false;       // +0x6D1
	IsHarvesting = false;    // +0x6D2
	TerrainPalette = false;  // +0x6D3
	unknown_int_6D4 = -1;    // +0x6D4
	DeathFrameCounter = -1;  // +0x6D8
	ElectricBolt = nullptr;  // +0x6DC
	Deployed = false;        // +0x6E0
	Deploying = false;       // +0x6E1
	Undeploying = false;     // +0x6E2
	NonPassengerCount = 0;   // +0x6E4
	Create_ID(); // 0x410230
	Array.AddItem(this); // 0x8B4108, inlined
	SecondaryFacing.SetCurrent(PrimaryFacing.Current()); // +0x3A0; +0x388 (0x4C93D0)
	if (Type != nullptr) {
		// The locomotor holder (+0x674) takes a new locomotor of the
		// type's class. A failure other than E_NOINTERFACE raises a COM
		// error in the original, and so does a holder left empty before
		// the link; here the unit is then left without a locomotor.
		LocomotionClass * made = nullptr;
		LocomotionClass::CreateInstance(&made, &Type->Locomotor, nullptr, 7); // 0x41C250; type +0x34C
		LocomotionClass * const old = Locomotor;
		if (old != made) {
			Locomotor = made;
			if (made != nullptr) {
				made->AddRef();
			}
			if (old != nullptr) {
				old->Release();
			}
		}
		if (made != nullptr) {
			made->Release();
		}
		if (Locomotor != nullptr) {
			Locomotor->Link_To_Object(this); // ILocomotion slot 3
		}
	}
	if (Type != nullptr) {
		PrimaryFacing.SetROT(Type->ROT);   // type +0x71C
		SecondaryFacing.SetROT(Type->ROT);
		Ammo = Type->InitialAmmo == -1 ? Type->Ammo : Type->InitialAmmo; // +0x2FC; type +0x680, +0x684
		Cloakable = Type->Cloakable; // +0x3D2; type +0xCD0
		Health = Type->Strength;     // +0x6C; type +0xA0
		EstimatedHealth = Type->Strength; // +0x70
	}
	ReloadTimer.StartTime = Unsorted::CurrentFrame; // +0x1FC
	// (The clock word +0x200 takes an uninitialized stack word in the
	// original; left alone here.)
	ReloadTimer.TimeLeft = 0; // +0x204
	if (Owner != nullptr) { // +0x21C
		Owner->AddTracking(this); // 0x4FF700
	}
	TechnoClass::Init(); // 0x6F3F40, called directly
	if (Type != nullptr) {
		if (Owner != nullptr) {
			// The country (+0x34) is read unchecked.
			DynamicVectorClass<UnitTypeClass *> const & veterans = Owner->Type->VeteranUnits; // +0x168
			for (int i = 0; i < veterans.Count; ++i) {
				if (veterans.Items[i] == Type) {
					Veterancy.SetVeteran(true); // +0x150
					break;
				}
			}
		}
		if (Owner != nullptr && Owner->WarFactoryInfiltrated && !Type->Naval && Type->Trainable) { // +0x2C0; type +0xCCE, +0xC8E
			Veterancy.SetVeteran(true);
		}
		if (Type->Gunner) { // type +0x805
			SetCurrentWeaponNumber(0); // 0x70DC70
		}
	}
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table that
	// cannot grow leaves the unit out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
}

#include "housetype/housetypeclass.h"

// gamemd 0x746810 UnitClass::Init()
void UnitClass::Init()
{
	TechnoClass::Init(); // 0x6F3F40
	if (Type == nullptr) { // +0x6C4
		return;
	}
	if (Owner != nullptr) { // +0x21C
		// The country's veteran units (+0x168; inlined search).
		DynamicVectorClass<UnitTypeClass *> const & veterans = Owner->Type->VeteranUnits; // +0x34
		for (int i = 0; i < veterans.Count; ++i) {
			if (veterans.Items[i] == Type) {
				Veterancy.SetVeteran(true); // +0x150
				break;
			}
		}
	}
	if (Owner != nullptr && Owner->WarFactoryInfiltrated && !Type->Naval && Type->Trainable) { // +0x2C0, +0xCCE, +0xC8E
		Veterancy.SetVeteran(true);
	}
	if (Type->Gunner) { // +0x805
		SetCurrentWeaponNumber(0);
	}
}

// gamemd 0x746DB0 UnitClass::IsDeployingOrUndeploying() const (?)
bool UnitClass::IsDeployingOrUndeploying() const
{
	return Deploying || Undeploying; // +0x6E1, +0x6E2
}
