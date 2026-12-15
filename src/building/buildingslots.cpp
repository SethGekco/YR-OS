// BuildingClass's own entries of vtable slots that its bases declare (wave
// 12b), and the deleting destructor's marker.
#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x447E90 BuildingClass::GetDestination(CoordStruct *, TechnoClass *) const
CoordStruct * BuildingClass::GetDestination(CoordStruct * result, TechnoClass * docker) const
{
	// A helipad, a repair bay or a bunker sends a docker to its dock
	// (slot 42); anything else to its centre (slot 18). The answer is
	// built in a temporary and copied.
	CoordStruct coords;
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->Helipad || type->UnitRepair || type->Bunker) { // +0x16CB, +0x16A9, +0x16AB
		GetDockCoords(&coords, docker);
	} else {
		GetCoords(&coords);
	}
	*result = coords;
	return result;
}

// gamemd 0x449440 BuildingClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int BuildingClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
{
	(void)facing;
	(void)level;
	(void)source;
	(void)alt;
	// The cell's coordinates (+0x24) stand for the cell.
	CellStruct cell = destination->MapCoords;
	BuildingTypeClass * const type = Type;
	bool fits;
	if (type->UndeploysInto != nullptr && IsOnMap) { // +0x408; +0x74
		// A building that can pack up asks the cell itself, with its own
		// type's SpeedType.
		fits = MapClass::Instance.GetCellAt(cell)->CanThisExistHere(type->SpeedType, type, Owner); // 0x5657A0, 0x47C620; +0x67C, +0x21C
	} else {
		fits = type->CanPlaceHere(&cell, Owner); // BuildingTypeClass slot 42
	}
	// Move::OK (0) or Move::No (7).
	return fits ? 0 : 7;
}

// gamemd 0x4494C0 BuildingClass::CanBeSold() const
bool BuildingClass::CanBeSold() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Bunker.Raidable= (Ares 0.1): not while raided.
		if (Library::Gamma1::Raided(this)) {
			return false;
		}
	}
	if (IsBeingDrained() || Type->Unsellable) { // 0x70FEC0; +0x1579
		return false;
	}
	// A building that has built up and plays a state animation, unless it
	// is being built or sold.
	if (HasBuildUp && BState != 0) { // +0x6E9, +0x534
		Mission const mission = GetCurrentMission(); // slot 97, asked twice
		if (mission != Mission::Selling && GetCurrentMission() != Mission::Construction) {
			return true;
		}
	}
	// A firestorm wall while its owner's firestorm is off.
	return Type->FirestormWall && !Owner->FirestormActive; // +0x16C0; +0x1FA
}

// gamemd 0x44F5C0 BuildingClass::IsControllable() const
bool BuildingClass::IsControllable() const
{
	// The lock is compared as a signed number.
	if (static_cast<int>(EMPLockRemaining) > 0) { // +0x504
		return false;
	}
	if (IsUnitFactory()) { // slot 161
		return true;
	}
	if (Type->ConstructionYard) { // +0x16B9
		// A yard can be told to pack up only by a human, outside the
		// campaign, with MCVRedeploy and not mind controlled.
		// LIBRARY Delta4 [Basic] MCVRedeploys= (Phobos 0.4): in a campaign.
		if (!Owner->IsControlledByHuman() // 0x50B730
			|| (SessionClass::Instance.GameMode == 0 && !(Library::Points && Library::Delta4::Campaign_Redeploys())) // 0xA8B238
			|| (!Unsorted::MCVRedeploy && !(Library::Points && Library::Delta4::Campaign_Redeploys()))
			|| MindControlledBy != nullptr) { // 0xA8B320; +0x2C0
			return false;
		}
	}
	return Type->UndeploysInto != nullptr; // +0x408
}

// gamemd 0x44D6A0 BuildingClass::EnterIdleMode(bool, bool)
bool BuildingClass::EnterIdleMode(bool initial, bool unused)
{
	(void)unused;
	// Placed for the first time in a running game: the build-up and
	// construction; otherwise the idle state and guarding. False either
	// way (the low byte of the answer is cleared).
	if (initial && Unsorted::ScenarioInit == 0 && !Unsorted::ArmageddonMode) { // 0xA8E7AC, 0xA8ED6B
		BeginMode(0); // 0x447780
		QueueMission(Mission::Construction, false); // slot 122
		return false;
	}
	BeginMode(1);
	QueueMission(Mission::Guard, false);
	return false;
}

// gamemd 0x456640 BuildingClass::RadarTrackingFlash()
void BuildingClass::RadarTrackingFlash()
{
	// Every radar pixel of the foundation is redrawn.
	DynamicVectorClass<Point2D> const * const pixels = RadarClass::Instance.GetFoundationPixels(Type); // 0x656580
	for (int i = 0; i < pixels->Count; ++i) {
		Point2D const point{RadarPosition.X + pixels->Items[i].X, pixels->Items[i].Y + RadarPosition.Y}; // +0x208, +0x20C
		RadarClass::Instance.RefreshCrd(&point); // 0x6562D0
	}
}

// gamemd 0x4576F0 BuildingClass::GotHijacked()
void BuildingClass::GotHijacked()
{
	// Every live unit whose destination point (slot 19, no docker) lies on
	// this building, and that is going nowhere or here, scatters (slot 93,
	// from "no position", ignoring its mission and destination).
	for (int i = 0; i < UnitClass::Array.Count; ++i) {
		UnitClass * const unit = UnitClass::Array.Items[i];
		CoordStruct going;
		unit->GetDestination(&going, nullptr);
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{going.X, going.Y}); // 0x565730
		ObjectClass * const building = cell->GetBuilding(); // 0x47C520
		if (unit->IsAlive && building != nullptr && building == this // +0x90
			&& (unit->Destination == nullptr || unit->Destination == building)) { // +0x5A4
			// The CoordStruct at 0x89C848, which nothing writes: (0, 0, 0).
			unit->Scatter(CoordStruct{0, 0, 0}, true, true);
		}
	}
}

// gamemd 0x447E00 BuildingClass::DistanceToDockingCoord(ObjectClass *) const
int BuildingClass::DistanceToDockingCoord(ObjectClass * object) const
{
	CoordStruct theirs;
	object->GetCoords(&theirs); // slot 18
	CoordStruct dock;
	// The object is handed over as the docker.
	GetDockCoords(&dock, static_cast<TechnoClass *>(object)); // slot 42
	// The squares (Y, then Z, then X) are exact in a double for map
	// coordinates, and so is their sum.
	double const dy = static_cast<double>(dock.Y - theirs.Y);
	double const dz = static_cast<double>(dock.Z - theirs.Z);
	double const dx = static_cast<double>(dock.X - theirs.X);
	return FPU::Ftol(Math::sqrt(dy * dy + dz * dz + dx * dx)); // 0x4CAC40, 0x7C5F00
}

#include "tactical/tacticalclass.h"

namespace {

// atan2(fromY - toY, toX - fromX) turned into a facing's 16 bits: less pi / 2
// (0x7E2820), times -65536 / (2 pi) (0x7E2818), truncated (0x7C5F00). The
// integer differences are exact in double.
unsigned short FacingRaw(int fromX, int fromY, int toX, int toY)
{
	double const angle = Math::atan2(static_cast<double>(fromY) - static_cast<double>(toY),
		static_cast<double>(toX) - static_cast<double>(fromX)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

} // namespace

// gamemd 0x445E50 BuildingClass::TurretFacing(DirStruct *) const
DirStruct * BuildingClass::TurretFacing(DirStruct * buffer) const
{
	if (!HasTurret() && Target != nullptr) { // slot 255; +0x2B4
		CoordStruct theirs;
		Target->GetCoords(&theirs); // slot 18
		CoordStruct ours;
		GetCoords(&ours);
		buffer->Raw = FacingRaw(ours.X, ours.Y, theirs.X, theirs.Y);
		// The high word is the stack word under it: the high half of the
		// building's X.
		buffer->Padding = static_cast<unsigned short>(static_cast<unsigned>(ours.X) >> 16);
		return buffer;
	}
	*buffer = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	return buffer;
}

// gamemd 0x44D7D0 BuildingClass::GetRealFacing(DirStruct *) const
DirStruct * BuildingClass::GetRealFacing(DirStruct * buffer) const
{
	// The rounded answers come from the facing's whole dword (the padding
	// above the value cannot reach the bits kept) and are stored as a
	// word: the buffer's padding is left as it was.
	if (Target == nullptr) { // +0x2B4
		unsigned const raw = PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		buffer->Raw = static_cast<unsigned short>(((((raw >> 7) + 1) >> 1) & 0xFFu) << 8);
		return buffer;
	}
	if (HasTurret() && !Type->TurretAnimIsVoxel) { // slot 255; +0x16C5
		unsigned const raw = PrimaryFacing.Current().Raw;
		buffer->Raw = static_cast<unsigned short>(((((raw >> 10) + 1) >> 1) & 0x1Fu) << 11);
		return buffer;
	}
	DirStruct angle;
	*buffer = *FireAngleTo(&angle, Target); // slot 314
	return buffer;
}

// gamemd 0x43ED40 BuildingClass::FireAngleTo(DirStruct *, AbstractClass *) const
DirStruct * BuildingClass::FireAngleTo(DirStruct * buffer, AbstractClass * target) const
{
	// Without an offset the zero coordinate (0x89C848, which nothing
	// writes) is added. Its height, stored with the offset, is not read.
	Point2D offset{0, 0};
	Point2D const & fire = Type->PrimaryFirePixelOffset; // +0xE44
	if (fire.X != 0xFFFF || fire.Y != 0xFFFF) {
		TacticalClass::Instance->ApplyMatrix_Pixel(&offset, &fire); // 0x887324; 0x6D2070
	} else {
		Point2D const turret = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position; // +0x11E0
		if (turret.X != 0 || turret.Y != 0) {
			TacticalClass::Instance->ApplyMatrix_Pixel(&offset, &turret);
		}
	}
	CoordStruct ours;
	GetCoords(&ours); // slot 18
	int const x = ours.X + offset.X;
	int const y = ours.Y + offset.Y;
	CoordStruct theirs;
	target->GetCoords(&theirs);
	buffer->Raw = FacingRaw(x, y, theirs.X, theirs.Y);
	// The high word is the high half of the target's X (the stack word
	// the result is assembled in).
	buffer->Padding = static_cast<unsigned short>(static_cast<unsigned>(theirs.X) >> 16);
	return buffer;
}

#include "graphics/matrix3dmath.h"
#include "radar/radareventclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x4544A0 BuildingClass::VisualCharacter(VARIANT_BOOL, HouseClass *) const
int BuildingClass::VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const
{
	char const translucency = Translucency; // +0x6ED, compared signed
	if (translucency == 0) {
		return TechnoClass::VisualCharacter(specificOwner, whoIsAsking); // 0x703860
	}
	if (translucency <= 10) {
		return translucency > 5 ? 2 : 1;
	}
	if (static_cast<unsigned char>(specificOwner) != 0) {
		if (whoIsAsking == nullptr) {
			return 5;
		}
		// The cell under Location (each coordinate divided by 256 toward
		// zero) on the global map.
		CellStruct const cell{static_cast<short>(Location.X / 256), static_cast<short>(Location.Y / 256)}; // +0x9C
		return MapClass::Instance.GetCellAt(cell)->IsSensedByHouse(whoIsAsking->ArrayIndex) ? 3 : 5; // 0x5657A0; +0x30; 0x4870D0
	}
	// LIBRARY Delta4 (Phobos 0.4): the observer sees it.
	if (IsOwnedByCurrentPlayer || IsSensorVisibleToPlayer() // +0x41A; slot 202
		|| (Library::Points && Library::Delta4::Observer_Watching())) {
		return 3;
	}
	if (Game::hWnd == nullptr) { // 0xB73550
		return 3;
	}
	// LIBRARY Delta4 (Phobos 0.4): allies' in a campaign too.
	if ((SessionClass::Instance.GameMode == 0 && !(Library::Points && Library::Delta4::Campaign_Allies()))
		|| Owner == nullptr || HouseClass::CurrentPlayer == nullptr) { // 0xA8B238; +0x21C; 0xA83D4C
		return 5;
	}
	if (HouseClass::CurrentPlayer->IsAlliedWith(static_cast<HouseClass const *>(Owner)) // 0x4F9A50
		&& Owner->IsAlliedWith(static_cast<HouseClass const *>(HouseClass::CurrentPlayer))) {
		return 3;
	}
	return 5;
}

// gamemd 0x453A70 BuildingClass::vt_entry_300(CoordStruct *, DWORD) const
CoordStruct * BuildingClass::vt_entry_300(CoordStruct * result, int weaponIndex) const
{
	Point2D pixel;
	bool offset = false;
	if (Type->CanBeOccupied && GetOccupantCount() > 0) { // +0x520, +0x157B; slot 258
		// LIBRARY Delta3 (Phobos 0.3): past the tenth too.
		TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, Library::Points
				? Library::Delta3::Muzzle_Flash(Type, FiringOccupantIndex)
				: &Type->MuzzleFlash[FiringOccupantIndex]); // 0x887324; +0x1588, +0x69C; 0x6D2070
		offset = true;
	} else if (Type->PrimaryFirePixelOffset.X != 0xFFFF || Type->PrimaryFirePixelOffset.Y != 0xFFFF) { // +0xE44
		TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &Type->PrimaryFirePixelOffset);
		offset = true;
	}
	if (offset) {
		// The pixel offset goes onto the leptons as it is; the height is
		// left alone.
		CoordStruct coordBuffer;
		CoordStruct const * const coords = GetRenderCoords(&coordBuffer); // slot 43
		result->X = coords->X + pixel.X;
		result->Y = coords->Y + pixel.Y;
		result->Z = coords->Z;
		return result;
	}
	if (Type->BarrelAnimIsVoxel) { // +0x16C6
		CoordStruct end;
		*result = *GetBarrelEndCoords(&end, weaponIndex, false); // 0x453BF0
		return result;
	}
	CoordStruct turret;
	TechnoClass::vt_entry_300(&turret, weaponIndex); // 0x6F3D60
	if (Type->TurretAnimIsVoxel) { // +0x16C5
		Point2D const position = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position; // +0x11E0
		Point2D shift;
		TacticalClass::Instance->ApplyMatrix_Pixel(&shift, &position);
		turret.X += shift.X;
		turret.Y += shift.Y;
	}
	*result = turret;
	return result;
}

// gamemd 0x453BF0 BuildingClass::GetBarrelEndCoords(CoordStruct *, int, bool) const (?)
CoordStruct * BuildingClass::GetBarrelEndCoords(CoordStruct * result, int weaponIndex, bool previousShot) const
{
	BuildingClass * const self = const_cast<BuildingClass *>(this);
	WeaponTypeClass const * const weapon = self->GetWeapon(weaponIndex)->WeaponType; // slot 254
	int shot = CurrentBurstIndex; // +0x3B8
	if (previousShot) {
		shot = CurrentBurstIndex == 0 ? weapon->Burst - 1 : CurrentBurstIndex - 1; // +0x9C
	}
	CoordStruct const & end = Type->VoxelBarrelOffsetToBarrelEnd; // +0x1754
	int lateral = 0;
	if (shot == 0) {
		lateral = end.Y; // +0x1758
	} else if (shot == 1) {
		lateral = -end.Y;
	}
	// fild, fstp DWORD: each stored as a float.
	Vector3D<float> const along(FPU::Chop_To_Float(static_cast<double>(end.X)),
		FPU::Chop_To_Float(static_cast<double>(lateral)), FPU::Chop_To_Float(static_cast<double>(end.Z)));
	Matrix3D matrix;
	Matrix3D const * const barrel = self->GetVoxelBarrelOffsetMatrix(&matrix); // 0x458810
	Vector3D<float> moved;
	Matrix3D_MatrixApply(&moved, barrel, &along); // 0x5AFB80
	// The matrix's Y points the other way from the map's.
	int const x = FPU::Ftol(static_cast<double>(moved.X)); // 0x7C5F00
	int const y = FPU::Ftol(-static_cast<double>(moved.Y));
	int const z = FPU::Ftol(static_cast<double>(moved.Z));
	CoordStruct coordBuffer;
	CoordStruct const * const coords = GetRenderCoords(&coordBuffer); // slot 43
	int const cx = coords->X + x;
	int const cy = coords->Y + y;
	int const cz = coords->Z + z;
	Point2D const position = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position; // +0x11E0
	Point2D shift;
	TacticalClass::Instance->ApplyMatrix_Pixel(&shift, &position); // 0x887324; 0x6D2070
	result->X = cx + shift.X;
	result->Y = cy + shift.Y;
	result->Z = cz;
	return result;
}

// gamemd 0x44D760 BuildingClass::Destroyed(ObjectClass *)
void BuildingClass::Destroyed(ObjectClass * killer)
{
	if (killer == nullptr) {
		return;
	}
	if (!Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 EVA.Lost= on structures (Ares 3.0).
		Library::Gamma12::Structure_Lost(this);
	}
	CoordStruct buffer;
	CoordStruct const * const coords = GetDestination(&buffer, nullptr); // slot 19
	// Each coordinate divided by 256 toward zero (cdq, and 0xFF, add, sar).
	CellStruct const cell{static_cast<short>(coords->X / 256), static_cast<short>(coords->Y / 256)};
	RadarEventClass::NoteLastEventCell(cell); // 0x660B80
}

// gamemd 0x445F00 BuildingClass::GreatestThreat(unsigned, CoordStruct *, bool)
AbstractClass * BuildingClass::GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy)
{
	if (GetWeapon(0)->WeaponType != nullptr) { // slot 254
		threat |= GetWeapon(0)->WeaponType->AllowedThreats(); // 0x772A90
	}
	if (GetWeapon(1)->WeaponType != nullptr) {
		threat |= GetWeapon(1)->WeaponType->AllowedThreats();
	}
	return TechnoClass::GreatestThreat(threat | 1u, coords, onlyTargetHouseEnemy); // 0x6F8DF0
}

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "rules/rulesclass.h"

// gamemd 0x446FF0 BuildingClass::SetRepairState(int)
void BuildingClass::SetRepairState(int state)
{
	if (state == -1) {
		IsBeingRepaired = !IsBeingRepaired; // +0x6E8
	} else if (state == 0) {
		if (!IsBeingRepaired) {
			return;
		}
		IsBeingRepaired = false;
	} else if (state == 1) {
		if (IsBeingRepaired) {
			return;
		}
		IsBeingRepaired = true;
	}
	int sound;
	if (IsBeingRepaired) {
		if (Health == Type->Strength) { // +0x6C, +0x520, +0xA0
			sound = RulesClass::Instance->ScoldSound; // +0x700
		} else {
			sound = RulesClass::Instance->GenericClick; // +0x70C
			if (Owner->IsControlledByCurrentPlayer()) { // +0x21C, 0x50B6F0
				Flash(7); // slot 82
			}
			NeedsRepairs = true; // +0x6DE
			if (Owner->IsControlledByCurrentPlayer()) {
				VoxClass::Play("EVA_Repairing", -1, -1); // 0x818F18, 0x752700
			}
		}
	} else {
		sound = RulesClass::Instance->GenericClick;
	}
	if (Owner->IsControlledByCurrentPlayer()) {
		CoordStruct const at = Location; // +0x9C
		VocClass::PlayAt(sound, at, nullptr); // 0x7509E0
	}
}

// gamemd 0x447110 BuildingClass::Sell(int)
void BuildingClass::Sell(int control)
{
	if (!HasBuildUp) { // +0x6E9
		if (!Type->FirestormWall) { // +0x16C0
			return;
		}
		(void)Type->GetActualCost(Owner); // slot 33, the answer unused
		(void)Owner->IsControlledByHuman(); // 0x50B730, the answer unused
		Limbo();  // slot 53
		UnInit(); // slot 62
		return;
	}
	bool queue = false;
	if (control == -1) {
		queue = GetCurrentMission() != Mission::Selling; // slot 97
	} else if (control == 0) {
		if (GetCurrentMission() != Mission::Selling) {
			return;
		}
	} else if (control == 1) {
		if (GetCurrentMission() == Mission::Selling || C4Applied) { // +0x6DF
			return;
		}
		queue = true;
	}
	if (queue) {
		QueueMission(Mission::Selling, false); // slot 122
		NextMission();                          // slot 123
	}
	if (Owner->IsControlledByCurrentPlayer()) {
		VocClass::PlayGlobal(RulesClass::Instance->GenericClick, 0x2000, 1.0f, nullptr); // 0x750920
	}
}

// gamemd 0x448160 BuildingClass::TogglePrimaryFactory()
bool BuildingClass::TogglePrimaryFactory()
{
	if (Type->Factory == AbstractType::None) { // +0xEB8
		return IsPrimaryFactory; // +0x3D3
	}
	if (IsPrimaryFactory) {
		IsPrimaryFactory = false;
	} else {
		int const count = Owner->Buildings.Count; // +0x78, read once
		for (int i = 0; i < count; ++i) {
			BuildingClass * const other = Owner->Buildings.Items[i]; // +0x6C
			if (other->InLimbo) { // +0x81
				continue;
			}
			if (other->Type->Factory != Type->Factory) {
				continue;
			}
			if (other->Type->Naval != Type->Naval) { // +0xCCE
				continue;
			}
			other->IsPrimaryFactory = false;
		}
		IsPrimaryFactory = true;
		if (Owner->IsControlledByCurrentPlayer()) {
			VoxClass::Play("EVA_PrimaryBuildingSelected", -1, -1); // 0x818F28
		}
		if (Type->Factory == AbstractType::BuildingType) {
			Owner->UpdateEdgeFromBase(this); // 0x50DB00
		}
	}
	Mark(MarkType::Change); // slot 73
	return IsPrimaryFactory;
}

#include "aircrafttype/aircrafttypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "sidebar/sidebarclass.h"

namespace {

// Every type of `types` the player can build now (CanBuild with the build
// limit counted and production allowed: not Unbuildable) gets a cameo of
// `kind` at its index. Each pass reads the count again.
template<class T>
void AddBuildableCameos(DynamicVectorClass<T *> const & types, AbstractType kind)
{
	for (int i = 0; i < types.Count; ++i) {
		if (HouseClass::CurrentPlayer->CanBuild(types.Items[i], false, true) != CanBuildResult::Unbuildable) { // 0x4F7870
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): only with a factory for it.
				if (!Library::Gamma1::Has_Factory(types.Items[i])) {
					continue;
				}
			}
			TabClass::Instance.AddCameo(kind, i); // 0x6A6300
		}
	}
}

} // namespace

// gamemd 0x4456D0 BuildingClass::UpdateConstructionOptions()
void BuildingClass::UpdateConstructionOptions()
{
	if (Owner != HouseClass::CurrentPlayer || InLimbo || !DiscoveredByCurrentPlayer || !HasPower) { // +0x21C +0x81 +0x41B +0x660
		return;
	}
	// The player is asked (HouseClass::CurrentPlayer, the same house here).
	switch (Type->Factory) { // +0xEB8
	case AbstractType::AircraftType:
		AddBuildableCameos(AircraftTypeClass::Array, AbstractType::AircraftType);
		break;
	case AbstractType::BuildingType:
		AddBuildableCameos(BuildingTypeClass::Array, AbstractType::BuildingType);
		break;
	case AbstractType::InfantryType:
		AddBuildableCameos(InfantryTypeClass::Array, AbstractType::InfantryType);
		break;
	case AbstractType::UnitType:
		AddBuildableCameos(UnitTypeClass::Array, AbstractType::UnitType);
		break;
	default:
		break;
	}
}

#include "runtime/gamenew.h"
#include "game/initialvalues.h"
#include "particle/particlesystemclass.h"

// gamemd 0x459900 BuildingClass::UpdateRefinerySmokeSystems()
void BuildingClass::UpdateRefinerySmokeSystems()
{
	ParticleSystemTypeClass * const system = Type->RefinerySmokeParticleSystem; // +0x520; +0x774
	if (system == nullptr) {
		return;
	}
	int const frames = Type->RefinerySmokeFrames; // +0x156C, read once
	// The zero coordinate is the one at 0x89C848 (nothing writes it); the
	// second one, compared through CoordStruct::operator== (0x459F60), is
	// the one at 0x89C870: (128, 128, 0), a cell's centre.
	CoordStruct const zero{0, 0, 0};
	CoordStruct const centre{InitialValues::g_89c870, InitialValues::g_89c874, InitialValues::g_89c878};
	// The type is read again for each offset.
	CoordStruct const BuildingTypeClass::* const offsets[4] = {
		&BuildingTypeClass::RefinerySmokeOffsetOne,   // +0x7CC
		&BuildingTypeClass::RefinerySmokeOffsetTwo,   // +0x7D8
		&BuildingTypeClass::RefinerySmokeOffsetThree, // +0x7E4
		&BuildingTypeClass::RefinerySmokeOffsetFour,  // +0x7F0
	};
	for (CoordStruct const BuildingTypeClass::* const which : offsets) {
		CoordStruct const offset = Type->*which;
		bool const none = offset.X == zero.X && offset.Y == zero.Y && offset.Z == zero.Z;
		if (none || offset == centre) {
			continue;
		}
		CoordStruct const at{Location.X + offset.X, Location.Y + offset.Y, Location.Z + offset.Z}; // +0x9C
		// No target, target coordinates the zero coordinate, no house.
		ParticleSystemClass * const smoke =
			GameNew<ParticleSystemClass>(system, at, nullptr, this, zero, nullptr); // 0x62DC50
		// The setter is called on whatever operator new answered.
		if constexpr (Fixes::Enabled) {
			// FIX RefinerySmokeNoMemory: the executable sets the lifetime
			// through the null answer of a failed allocation (a fault);
			// this sets nothing then.
			if (smoke == nullptr) {
				continue;
			}
		}
		smoke->Set_Lifetime(frames); // 0x6301F0
	}
}
