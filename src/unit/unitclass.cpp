#include "unit/unitclass.h"

#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "unittype/unittypeclass.h"

// gamemd 0x741490 UnitClass::GetType() const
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

ConvertClass * UnitClass::TerrainPaletteConvert = nullptr; // 0xB1D140

// The four words the initializer 0x735390 copies from 0xB1CFA8: all 0.
RectangleStruct UnitClass::TerrainPaletteArea = {InitialValues::g_b1cfc0, InitialValues::g_b1cfc4,
	InitialValues::g_b1cfc8, InitialValues::g_b1cfcc};

DynamicVectorClass<UnitClass *> & UnitClass::Array = InitialValues::UnitClass_Array;

#include "locomotion/locomotionclass.h"
#include "team/teamclass.h"

// gamemd 0x740E80 UnitClass::APCOpenDoor()
void UnitClass::APCOpenDoor()
{
	if constexpr (Fixes::Enabled) {
		// FIX UnitAPCDoorNoLocomotor: the executable raises a COM error
		// (0x7DC720, E_POINTER) for a missing locomotor; this leaves the
		// door as it is.
		if (Locomotor == nullptr) {
			return;
		}
	}
	if (Locomotor == nullptr) { // +0x674
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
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
		// error (0x7DC720, the game ends), and so does a holder left empty
		// before the link (E_POINTER).
		ILocomotion * made = nullptr;
		long const created = LocomotionClass::CreateInstance(&made, &Type->Locomotor, nullptr, 7); // 0x41C250; type +0x34C
		if constexpr (!Fixes::Enabled) {
			if (static_cast<int>(created) < 0 && created != static_cast<long>(0x80004002u)) { // E_NOINTERFACE
				ComSupport::Issue_Error(created);
			}
		}
		ILocomotion * const old = Locomotor;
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
		if constexpr (Fixes::Enabled) {
			// FIX UnitNewNoLocomotor: the executable raises a COM error
			// (0x7DC720, the game ends) for a failed creation of the
			// locomotor other than E_NOINTERFACE and for a holder still
			// empty at the link; this leaves the unit without one.
			if (Locomotor != nullptr) {
				Locomotor->Link_To_Object(this);
			}
		} else {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			Locomotor->Link_To_Object(this); // ILocomotion slot 3
		}
	}
	if (Type != nullptr) {
		PrimaryFacing.SetROT(Type->ROT);   // type +0x71C
		// LIBRARY Gamma9 TurretROT= (Ares 0.D).
		// LIBRARY Beta4 TurretROT= (NPExt 25).
		SecondaryFacing.SetROT(Library::Points ? Library::Beta4::Turret_ROT(Type, Library::Gamma9::Turret_ROT(Type, Type->ROT)) : Type->ROT);
		Ammo = Type->InitialAmmo == -1 ? Type->Ammo : Type->InitialAmmo; // +0x2FC; type +0x680, +0x684
		Cloakable = Type->Cloakable; // +0x3D2; type +0xCD0
		// LIBRARY Delta3 InitialStrength= (Phobos 0.3).
		Health = Library::Points ? Library::Delta3::Initial_Strength(Type) : Type->Strength; // +0x6C; type +0xA0
		EstimatedHealth = Library::Points ? Library::Delta3::Initial_Strength(Type) : Type->Strength; // +0x70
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
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 Academy.* (Ares 0.8).
			Library::Gamma6::Academy(this);
		}
		if (Type->Gunner) { // type +0x805
			SetCurrentWeaponNumber(0); // 0x70DC70
		}
	}
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table that
	// cannot grow leaves the unit out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
	if constexpr (Library::Points) {
		// LIBRARY Delta6 DistributeTargetingFrame= (Phobos 0.5): the first
		// look for a target 0 to 15 frames on.
		Library::Delta6::Distribute_Targeting(this);
	}
}

#include "ebolt/ebolt.h"

// gamemd 0x735780 UnitClass::~UnitClass()
// gamemd 0x746E80 UnitClass::~UnitClass() (deleting)
UnitClass::~UnitClass()
{
	// The bolt lets go of the unit (EBolt's destructor body, 0x4C2C10, run
	// on it without the free: the same body as ClearOwner).
	if (ElectricBolt != nullptr) { // +0x6DC
		ElectricBolt->ClearOwner();
		ElectricBolt = nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): its other bolts too.
		Library::Delta4::Drop_Bolts(this);
	}
	if (Game::IsActive && Type != nullptr) { // 0xA8E9A0; +0x6C4
		// The owner is not checked for null here.
		if (Owner->CanBuild(Type, false, false) == CanBuildResult::TemporarilyUnbuildable) { // +0x21C; 0x4F7870
			Owner->RecheckTechTree = true; // +0x1FC
		}
		if (Team != nullptr) { // +0x5D4
			Team->LiberateMember(this, -1, false); // 0x6EA870
			Team = nullptr;
		}
		Owner->RemoveTracking(this); // 0x4FF550
		// Outside a scenario's setup the passengers are deleted with it.
		if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
			// While the list (+0x118) has a head, not the count (+0x114).
			while (Passengers.FirstPassenger != nullptr) { // +0x118
				FootClass * const passenger = Passengers.RemoveFirstPassenger(); // +0x114; 0x473430
				if (passenger != nullptr) { // tested, though never null here
					delete passenger; // slot 8 with 1
				}
			}
		}
		// FootClass::Limbo called directly (not UnitClass::Limbo); the flag
		// a vehicle carries is dropped on its cell as UnitClass::Limbo does.
		if (FootClass::Limbo() && FlagHouseIndex != -1) { // 0x4DB260; +0x6CC
			HouseClass * const house = HouseClass::ArrayItems[FlagHouseIndex]; // 0xA8022C, unchecked
			CellStruct cell;
			house->DroppedFlag(*GetMapCoords(&cell), false); // slot 110; 0x4FBF60
			FlagHouseIndex = -1;
		}
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// The removal is inlined: the index through slot 4, and when it is
	// found (not -1, below Count) the items after it move down.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840), the
	// table sorted first when it is not (qsort, 0x7C8B48).
	TargetIndex.Remove_Index(Fetch_ID()); // 0x410220
	IsAlive = false; // +0x90
	// FootClass's destructor (0x4D3590) follows.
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 Academy.* (Ares 0.8).
		Library::Gamma6::Academy(this);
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

// gamemd 0x73B0B0 UnitClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
bool UnitClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	(void)unknown;
	if (IsTether) { // +0x418
		TechnoClass * const link = GetNthLink(0); // 0x65AD40
		// See the header for the missing link.
		if (link != nullptr && link->WhatAmI() == AbstractType::Building
			&& (link->GetCurrentMission() == Mission::Unload || link->QueuedMission == Mission::Unload)) { // slot 97; +0xB4
			TransitionTimer const & timer = link->UnloadTimer; // +0x350
			if (timer.AreStates11() || timer.AreStates10() || timer.AreStates01() || timer.AreStates00()) {
				return false;
			}
		}
	}
	return ObjectClass::DrawIfVisible(bounds, force, 0); // a direct call of 0x5F4B10
}

// gamemd 0x746DE0 UnitClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL UnitClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DCA, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassIds::Unit;
	return 0;
}

// gamemd 0x746400 UnitClass::IsStrange() const
bool UnitClass::IsStrange() const
{
	return !Type->NonVehicle; // +0x6C4; type +0xE1B
}

// gamemd 0x7465B0 UnitClass::GetDisguise(bool) const
ObjectTypeClass * UnitClass::GetDisguise(bool disguisedAgainstAllies) const
{
	// LIBRARY Delta4 (Phobos 0.4): the observer as an ally.
	if ((Owner->IsAlliedWith(HouseClass::CurrentPlayer) || (Library::Points && Library::Delta4::Observer_Watching()))
		&& !disguisedAgainstAllies) { // +0x21C; 0x4F9A50
		return Type; // +0x6C4
	}
	return Disguise; // +0x518
}

// gamemd 0x7465F0 UnitClass::GetDisguiseHouse(bool) const
HouseClass * UnitClass::GetDisguiseHouse(bool disguisedAgainstAllies) const
{
	// LIBRARY Delta4 (Phobos 0.4): the observer as an ally.
	if ((Owner->IsAlliedWith(HouseClass::CurrentPlayer) || (Library::Points && Library::Delta4::Observer_Watching()))
		&& !disguisedAgainstAllies) {
		return Owner; // +0x21C
	}
	return DisguisedAsHouse; // +0x51C
}

// gamemd 0x746720 UnitClass::ClearDisguise()
void UnitClass::ClearDisguise()
{
	Disguised = false;        // +0x1D8
	RadarTrackingFlash();     // slot 295
	Disguise = nullptr;       // +0x518
	DisguisedAsHouse = nullptr; // +0x51C
}

// gamemd 0x746C90 UnitClass::IsUnderEMP() const
bool UnitClass::IsUnderEMP() const
{
	if (DeathFrameCounter == -1) { // +0x6D8
		return TechnoClass::IsUnderEMP(); // 0x70EFD0
	}
	return true;
}

// gamemd 0x746CD0 UnitClass::SelectWeapon(AbstractClass *) const
int UnitClass::SelectWeapon(AbstractClass * target) const
{
	if (Deployed && Type->DeployFire) { // +0x6E0; type +0x6AC
		return Type->DeployFireWeapon; // type +0x6A8
	}
	return TechnoClass::SelectWeapon(target); // 0x6F3330
}

// gamemd 0x746E30 UnitClass::TurretFacing(DirStruct *) const
DirStruct * UnitClass::TurretFacing(DirStruct * buffer) const
{
	if (Type->Turret) { // type +0xCA1
		*buffer = SecondaryFacing.Current(); // +0x3A0; 0x4C93D0
	} else {
		*buffer = PrimaryFacing.Current(); // +0x388
	}
	return buffer;
}

// gamemd 0x740F80 UnitClass::GetRealFacing(DirStruct *) const
DirStruct * UnitClass::GetRealFacing(DirStruct * buffer) const
{
	if (Type->Turret) { // type +0xCA1
		*buffer = SecondaryFacing.Current(); // +0x3A0; 0x4C93D0
	} else {
		DirStruct facing;
		*buffer = *TechnoClass::GetRealFacing(&facing); // 0x708D70
	}
	return buffer;
}

// gamemd 0x7414A0 UnitClass::GetStoragePercentage() const
double UnitClass::GetStoragePercentage() const
{
	if (!Type->Harvester && !Type->Weeder) { // type +0xE0E, +0xE0F
		return 0.0; // the double at 0x7E2800
	}
	// The total stays on the x87 and is divided by the integer (fidiv)
	// under the game's rounding. A Storage of 0 gives the x87's infinity
	// or NaN, as there.
	double const total = Tiberium.GetTotalAmount(); // +0x33C; 0x6C9650
	return FPU::Chop_Divide(total, static_cast<double>(Type->Storage)); // type +0x800
}

// gamemd 0x744180 UnitClass::IsDoorClosed() const (?)
bool UnitClass::IsDoorClosed() const
{
	return !(UnloadTimer.AreStates11() || UnloadTimer.AreStates10() || UnloadTimer.AreStates01()); // +0x350
}

// gamemd 0x746D00 UnitClass::IsDeployFire() const (?)
bool UnitClass::IsDeployFire() const
{
	return Type->DeployFire; // type +0x6AC
}

// gamemd 0x746D10 UnitClass::CanSimpleDeployHere() const (?)
bool UnitClass::CanSimpleDeployHere() const
{
	if (!Type->IsSimpleDeployer) { // type +0xE13
		return false;
	}
	if (GetHeight() > 0 && !GetTechnoType()->DeployToLand) { // slot 114; slot 33, type +0x6AD
		return false;
	}
	return true;
}

// gamemd 0x746D80 UnitClass::IsDeployed() const (?)
bool UnitClass::IsDeployed() const
{
	return Deployed; // +0x6E0
}

// gamemd 0x746D90 UnitClass::IsDeployedOrDeploying() const (?)
bool UnitClass::IsDeployedOrDeploying() const
{
	return Deployed || Deploying; // +0x6E0, +0x6E1
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"

// gamemd 0x744270 UnitClass::ReadyToNextMission() const
bool UnitClass::ReadyToNextMission() const
{
	if (CurrentMission == Mission::Sticky || CurrentMission == Mission::Rescue) { // +0xAC
		return false;
	}
	if (Deploying || Undeploying || Unloading) { // +0x6E1; +0x6E2; +0x6D1
		return false;
	}
	if (QueuedMission != Mission::Enter) { // +0xB4
		bool moving = false;
		if constexpr (Fixes::Enabled) {
			// FIX UnitReadyNoLocomotor: the executable raises a COM error
			// (0x7DC720, E_POINTER) for a missing locomotor; this takes such
			// a unit as not moving.
			if (Locomotor == nullptr) {
				goto stopped;
			}
		}
		if (Locomotor == nullptr) { // +0x674
			ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
		}
		moving = Locomotor->Is_Moving_Now(); // ILocomotion slot 32
	stopped:
		if (moving
			&& GetHeight() >= 0                                // slot 114
			&& GetCurrentMission() != Mission::Guard           // slot 97, asked again for each test
			&& (GetCurrentMission() != Mission::Attack || Target != nullptr) // +0x2B4
			&& !unknown_bool_B8) {                             // +0xB8
			return false;
		}
	}
	if (!UnloadTimer.AreStates00()) { // +0x350; 0x4A51D0
		return false;
	}
	// The non-const twin (0x65AD40) is what the executable calls.
	TechnoClass * const link = const_cast<UnitClass *>(this)->GetNthLink(0);
	if (link != nullptr) {
		if (link->WhatAmI() == AbstractType::Building                       // slot 11
			&& static_cast<BuildingClass *>(link)->Type->WeaponsFactory     // +0x520; +0x16BD
			&& QueuedMission != Mission::Move && QueuedMission != Mission::Enter) {
			return false;
		}
		return true;
	}
	// Leptons to a cell coordinate: divided by 256 toward zero, kept to
	// 16 bits.
	auto const cellOf = [](int leptons) {
		return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
	};
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x87F7E8; 0x565730
	BuildingClass * const building = static_cast<BuildingClass *>(cell->GetBuilding()); // 0x47C520
	if (building != nullptr && building->Type->WeaponsFactory) {
		short const dx = static_cast<short>(cellOf(Location.X) - cellOf(building->Location.X)); // +0x9C
		short const dy = static_cast<short>(cellOf(Location.Y) - cellOf(building->Location.Y)); // +0xA0
		if (dx == 0 && dy == 1) {
			return false;
		}
	}
	return true;
}
