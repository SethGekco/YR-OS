#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "locomotion/locomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "runtime/comerror.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x41C200 AircraftClass::GetType() const
ObjectTypeClass * AircraftClass::GetType() const
{
	return Type;
}

// gamemd 0x41C1D0 AircraftClass::GetUIName() const
// The type's UIName, read without a null check.
WideChar const * AircraftClass::GetUIName() const
{
	return Type->UIName;
}

// The other two addresses are the entries of the interfaces at +0x04 and
// +0x6C0 (`this` moved back, then a jump).
// gamemd 0x414290 AircraftClass::QueryInterface(REFIID, void **)
// gamemd 0x41C640 AircraftClass::QueryInterface(REFIID, void **)
// gamemd 0x41C670 AircraftClass::QueryInterface(REFIID, void **)
long OPENYR_SYSTEM_CALL AircraftClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	// The id at 0x7E9B40.
	static ClassID const IFlyControlId{0x820F501Cu, 0x4F39, 0x11D2, {0x9B, 0x70, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};

	long const result = AbstractClass::QueryInterface(interfaceId, out);
	// The HRESULT's sign (long is 64-bit on the host).
	if (static_cast<int>(result) >= 0) {
		return result;
	}
	if (Platform_SameId(interfaceId, IFlyControlId)) {
		if (out == nullptr) {
			// The original stores through the null pointer here.
			return static_cast<long>(0x80004003u); // E_POINTER
		}
		// The interface at +0x6C0; a null `this` (no caller has one) would
		// clear `*out` and fall into the quirk below.
		*out = static_cast<IFlyControl *>(this);
		AddRef(); // slot 1
		return 0;
	}
	// Quirk kept: an id nobody knows (and E_POINTER from the base) still
	// counts a reference and answers S_OK; `*out`, when there is one, was
	// cleared by the base.
	AddRef(); // slot 1
	return 0;
}

// gamemd 0x41C190 AircraftClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL AircraftClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC2, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Aircraft;
	return 0;
}

// gamemd 0x41B870 AircraftClass::NextMission()
bool AircraftClass::NextMission()
{
	if (CurrentMission != Mission::SpyplaneApproach) {
		IsLocked = false;
	}
	return MissionClass::NextMission();
}

// gamemd 0x41B5E0 AircraftClass::ReadyToNextMission() const
bool AircraftClass::ReadyToNextMission() const
{
	Mission const mission = CurrentMission;
	if (mission == Mission::Sticky || mission == Mission::Rescue) {
		return false;
	}
	if (IsLocked && mission != Mission::SpyplaneApproach) {
		return false;
	}
	return IsCarryallNotLanding;
}

// gamemd 0x41A590 AircraftClass::Scatter(CoordStruct const &, bool, bool)
void AircraftClass::Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination)
{
	(void)coords;
	(void)ignoreMission;
	(void)ignoreDestination;
	if (GetMissionControl()->Scatter) {
		EnterIdleMode(false, true);
	}
}

// gamemd 0x41C1E0 AircraftClass::TurretFacing(DirStruct *) const
DirStruct * AircraftClass::TurretFacing(DirStruct * buffer) const
{
	*buffer = SecondaryFacing.Current();
	return buffer;
}

// gamemd 0x41A570 AircraftClass::GetRealFacing(DirStruct *) const
DirStruct * AircraftClass::GetRealFacing(DirStruct * buffer) const
{
	*buffer = SecondaryFacing.Current();
	return buffer;
}

// gamemd 0x41ADC0 AircraftClass::InWhichLayer() const
Layer AircraftClass::InWhichLayer() const
{
	// A missing locomotor raises E_POINTER (0x7DC720).
	if (Locomotor == nullptr) {
		if constexpr (Fixes::Enabled) {
			// FIX AircraftLayerNoLocomotor: the executable raises E_POINTER
			// (0x7DC720, the game ends) for a missing locomotor; this puts
			// the object in the ground layer.
			return Layer::Ground;
		}
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return Locomotor->In_Which_Layer(); // ILocomotion slot 29
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AircraftClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFE90 VectorClass<AircraftClass *>::~VectorClass() (deleting)
// gamemd 0x4EFEE0 DynamicVectorClass<AircraftClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AircraftClass *>::~VectorClass();
// gamemd 0x4EB720 VectorClass<AircraftClass *>::operator==(VectorClass<AircraftClass *> const &) const
template bool VectorClass<AircraftClass *>::operator==(VectorClass<AircraftClass *> const &) const;
// gamemd 0x4EB760 VectorClass<AircraftClass *>::SetCapacity(int, AircraftClass * *)
template bool VectorClass<AircraftClass *>::SetCapacity(int, AircraftClass * *);
// gamemd 0x4EB8A0 DynamicVectorClass<AircraftClass *>::SetCapacity(int, AircraftClass * *)
template bool DynamicVectorClass<AircraftClass *>::SetCapacity(int, AircraftClass * *);
// gamemd 0x4EB810 VectorClass<AircraftClass *>::Clear()
template void VectorClass<AircraftClass *>::Clear();
// gamemd 0x4E8840 DynamicVectorClass<AircraftClass *>::Clear()
template void DynamicVectorClass<AircraftClass *>::Clear();
// gamemd 0x4EB840 VectorClass<AircraftClass *>::FindItemIndex(AircraftClass * const &) const
template int VectorClass<AircraftClass *>::FindItemIndex(AircraftClass * const &) const;
// gamemd 0x4EB950 DynamicVectorClass<AircraftClass *>::FindItemIndex(AircraftClass * const &) const
template int DynamicVectorClass<AircraftClass *>::FindItemIndex(AircraftClass * const &) const;
// gamemd 0x4EB880 VectorClass<AircraftClass *>::GetItemIndex(AircraftClass * const *) const
// gamemd 0x4E8870 VectorClass<AircraftClass *>::GetItemIndex(AircraftClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AircraftClass *>::GetItemIndex(AircraftClass * const *) const;
// gamemd 0x4E8890 VectorClass<AircraftClass *>::GetItem(int) const
template AircraftClass * VectorClass<AircraftClass *>::GetItem(int) const;

#include "game/globals.h"
#include "map/mapclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x414310 AircraftClass::Unlimbo(CoordStruct const &, DirType)
bool AircraftClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	CoordStruct where = coords;
	bool fromCarrier = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 (Ares 0.6): a spawn of a carrier in the air
		// starts from it.
		fromCarrier = Library::Gamma6::Launch_From_Carrier(this);
	}
	if (fromCarrier) {
	} else if (!Type->MissileSpawn) { // +0x6C4; type +0xD68
		if (!Spawned && MapClass::Instance.IsWithinUsableArea(coords)) { // +0x3D4; 0x5785F0
			where.Z = MapClass::Instance.GetZPos(coords); // 0x578080
		} else {
			int const ground = MapClass::Instance.GetZPos(coords);
			where.Z = ground + Type->GetFlightLevel(); // type slot 47
		}
	}
	if (!FootClass::Unlimbo(where, facing)) { // 0x4D7170
		return false;
	}
	if (Type->Selectable && Type->Landable) { // type +0x230, +0xE0A
		// Weapon 0 is asked for twice; the slot is not checked for null.
		if (GetWeapon(0)->WeaponType != nullptr && GetWeapon(0)->WeaponType->Camera) { // slot 254; weapon +0x147
			Spawned = true;
		}
	} else {
		Spawned = true; // +0x3D4
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 IsALoaner= (Phobos 0.5).
		Spawned = Library::Delta6::Loaner(Type, Spawned);
	}
	if (Passengers.FirstPassenger != nullptr) { // +0x118
		HasPassengers = true; // +0x6C9
	}
	DirStruct dir;
	dir.Raw = static_cast<unsigned short>(static_cast<unsigned>(facing) << 8);
	SecondaryFacing.SetCurrent(dir); // +0x3A0
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
	Animation.Rate = 1;                                 // +0x10C
	// (The clock word +0x104 takes an uninitialized stack word in the
	// original; left alone here.)
	Animation.Timer.TimeLeft = 1;                       // +0x108
	Animation.Value = 0;                                // +0xF8
	int const flightLevel = Type->GetFlightLevel(); // type slot 47
	if (GetHeight() == flightLevel) { // slot 114
		SetSpeedPercentage(1.0); // slot 337
	} else {
		SetSpeedPercentage(0.0);
	}
	return true;
}

#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "target/targetindex.h"

DynamicVectorClass<AircraftClass *> & AircraftClass::Array = InitialValues::AircraftClass_Array; // 0xA8E390

// gamemd 0x413F80 AircraftClass::Init()
void AircraftClass::Init()
{
	TechnoClass::Init(); // 0x6F3F40
	if (Type != nullptr) { // +0x6C4
		if (Owner != nullptr) { // +0x21C
			// The country (+0x34) is read unchecked.
			DynamicVectorClass<AircraftTypeClass *> const & veterans = Owner->Type->VeteranAircraft; // +0x184
			for (int i = 0; i < veterans.Count; ++i) {
				if (veterans.Items[i] == Type) {
					Veterancy.SetVeteran(true); // +0x150
					break;
				}
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 Academy.* (Ares 0.8).
			Library::Gamma6::Academy(this);
		}
		PrimaryFacing.SetROT(Type->ROT);   // +0x388; type +0x71C
		// LIBRARY Gamma9 TurretROT= (Ares 0.D).
		SecondaryFacing.SetROT(Library::Points ? Library::Gamma9::Turret_ROT(Type, Type->ROT) : Type->ROT); // +0x3A0
		SecondaryFacing.SetCurrent(PrimaryFacing.Current()); // 0x4C93D0
		SetHeight(Type->GetFlightLevel()); // slot 115; type slot 47
		Ammo = Type->InitialAmmo == -1 ? Type->Ammo : Type->InitialAmmo; // +0x2FC; type +0x680, +0x684
		// LIBRARY Delta3 InitialStrength= (Phobos 0.3).
		Health = Library::Points ? Library::Delta3::Initial_Strength(Type) : Type->Strength; // +0x6C; type +0xA0
		EstimatedHealth = Library::Points ? Library::Delta3::Initial_Strength(Type) : Type->Strength; // +0x70
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 Cloakable (1.08): aircraft too.
			// Gamma2 (Ares 0.2) too.
			if (Library::Alpha5::Cloakable_Any() || Library::Gamma2::Cloakable_Any()) {
				Cloakable = Type->Cloakable;
			}
		}
	}
	if (Owner != nullptr) {
		Owner->AddTracking(this); // 0x4FF700
	}
}

// gamemd 0x413D20 AircraftClass::AircraftClass(AircraftTypeClass*, HouseClass*)
AircraftClass::AircraftClass(AircraftTypeClass * type, HouseClass * owner)
	: FootClass(owner) // 0x4D31E0
{
	Type = type;                     // +0x6C4
	ShouldLoseAmmo = false;          // +0x6C8
	HasPassengers = false;           // +0x6C9
	IsKamikaze = false;              // +0x6CA
	DockNowHeadingTo = nullptr;      // +0x6CC
	unknown_bool_6D0 = false;        // +0x6D0
	unknown_bool_6D1 = false;        // +0x6D1
	IsLocked = false;                // +0x6D2
	NumParadropsLeft = 5;            // +0x6D3
	IsCarryallNotLanding = true;     // +0x6D4
	IsReturningFromAttackRun = true; // +0x6D5
	Create_ID(); // 0x410230
	if (Type != nullptr) {
		// LocomotionClass::CreateInstance inlined on the holder (+0x674):
		// what it held is released, a locomotor of the type's class is
		// made, run and asked for ILocomotion (a failure is not tested).
		// A holder still empty then raises a COM error (E_POINTER,
		// 0x7DC720: the game ends).
		LocomotionClass::CreateInstance(&Locomotor, &Type->Locomotor, nullptr, 7); // type +0x34C
		if constexpr (Fixes::Enabled) {
			// FIX AircraftNewNoLocomotor: the executable raises a COM
			// error (0x7DC720, the game ends) when the type's locomotor
			// cannot be made (the holder still empty at the link); this
			// leaves the aircraft without one (as UnitNewNoLocomotor).
			if (Locomotor != nullptr) {
				Locomotor->Link_To_Object(this); // ILocomotion slot 3
			}
		} else {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			Locomotor->Link_To_Object(this); // ILocomotion slot 3
		}
	}
	AircraftClass::Init(); // 0x413F80, called directly
	Array.AddItem(this); // 0xA8E390, inlined
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table that
	// cannot grow leaves the aircraft out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
	if constexpr (Library::Points) {
		// LIBRARY Delta6 DistributeTargetingFrame= (Phobos 0.5): the first
		// look for a target 0 to 15 frames on.
		Library::Delta6::Distribute_Targeting(this);
	}
}

#include "rules/rulesclass.h"

// gamemd 0x417FD0 AircraftClass::GetPoseDir() (?)
int AircraftClass::GetPoseDir()
{
	return RulesClass::Instance->PoseDir; // 0x8871E0; +0x44
}

// The other two addresses are the entries of the interfaces at +0x04 and
// +0x6C0 (`this` moved back, then a jump).
// gamemd 0x4142F0 AircraftClass::AddRef()
// gamemd 0x41C650 AircraftClass::AddRef()
// gamemd 0x41C680 AircraftClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL AircraftClass::AddRef()
{
	return AbstractClass::AddRef();
}

// gamemd 0x414300 AircraftClass::Release()
// gamemd 0x41C660 AircraftClass::Release()
// gamemd 0x41C690 AircraftClass::Release()
unsigned long OPENYR_SYSTEM_CALL AircraftClass::Release()
{
	return AbstractClass::Release();
}
