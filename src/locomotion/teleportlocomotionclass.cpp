#include "locomotion/teleportlocomotionclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "bullet/bulletclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "parasite/parasiteclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "spawn/slavemanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>

namespace {

// The zero coordinate at 0xB0EBF8 (three constant zeros; the generated
// header names the first word).
const CoordStruct ZeroCoord{InitialValues::g_b0ebf8, 0, 0};

} // namespace

// gamemd 0x718000 TeleportLocomotionClass::TeleportLocomotionClass()
TeleportLocomotionClass::TeleportLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	MovingDestination = ZeroCoord; // +0x1C
	LastCoords = ZeroCoord;        // +0x28
	Moving = false;                // +0x34
	unknown_bool_35 = false;       // +0x35
	unknown_bool_36 = false;       // +0x36
	State = 0;                     // +0x38
	// The timer's constructor in line: stamped now, no time. (Its clock
	// word at +0x40 is not written.)
	Timer.StartTime = Unsorted::CurrentFrame; // +0x3C
	Timer.TimeLeft = 0;                       // +0x44
	Piggybackee = nullptr;         // +0x48
}

// gamemd 0x71A130 TeleportLocomotionClass::~TeleportLocomotionClass() (deleting)
TeleportLocomotionClass::~TeleportLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x719E30 TeleportLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x71A160 TeleportLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x71A190 TeleportLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	long result = LocomotionClass::QueryInterface(interfaceId, out); // 0x55A9B0
	if (static_cast<int>(result) == static_cast<int>(0x80004002u)) { // E_NOINTERFACE
		if (Platform_SameId(interfaceId, IID_IPiggyback)) { // 0x7E9B10
			*out = static_cast<IPiggyback *>(this); // +0x18
		}
		if (*out == nullptr) {
			return static_cast<long>(0x80004002u);
		}
		AddRef(); // slot 1
		result = 0;
	}
	return result;
}

// gamemd 0x71A0E0 TeleportLocomotionClass::AddRef()
// gamemd 0x71A170 TeleportLocomotionClass::AddRef()
// gamemd 0x71A1A0 TeleportLocomotionClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL TeleportLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x71A0F0 TeleportLocomotionClass::Release()
// gamemd 0x71A180 TeleportLocomotionClass::Release()
// gamemd 0x71A1B0 TeleportLocomotionClass::Release()
unsigned long OPENYR_SYSTEM_CALL TeleportLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x719C60 TeleportLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582747, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::TeleportLocomotion;
	return 0;
}

// gamemd 0x718090 TeleportLocomotionClass::IsStill()
bool TeleportLocomotionClass::IsStill()
{
	return !Is_Moving(); // ILocomotion slot 4
}

// gamemd 0x718080 TeleportLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL TeleportLocomotionClass::Is_Moving()
{
	// The byte is compared with 1 (a flag that only ever holds 0 or 1).
	return Moving; // +0x34
}

// gamemd 0x7180A0 TeleportLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL TeleportLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination; // +0x1C
	}
	return LinkedTo->Location; // +0x9C
}

// gamemd 0x718230 TeleportLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL TeleportLocomotionClass::Stop_Moving()
{
	MovingDestination = ZeroCoord; // +0x1C
	Moving = false;                // +0x34
	unknown_bool_36 = false;       // +0x36
}

// gamemd 0x718100 TeleportLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL TeleportLocomotionClass::Move_To(CoordStruct to)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	// Slots 223, 224, 117 and 118.
	if (foot->IsUnderEMP() || foot->IsParalyzed() || foot->IsBeingWarpedOut() || foot->IsWarpingIn()) {
		foot->Destination = nullptr; // +0x5A4, written directly
		return;
	}
	CoordStruct const spot = to;
	if (foot->UnlimboingInfantry && foot->WhatAmI() == AbstractType::Infantry) { // +0x1F8; slot 11, 0xF
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}); // 0x565730
		cell->ScatterContent(ZeroCoord, true, true, false); // 0x481670, toward 0xB0EBF8
	}
	Find_Destination(spot); // 0x718B70
	if (LastCoords.X == ZeroCoord.X && LastCoords.Y == ZeroCoord.Y && LastCoords.Z == ZeroCoord.Z) { // +0x28
		foot->SetDestination(nullptr, true); // slot 288
		return;
	}
	Moving = true;                  // +0x34
	MovingDestination = LastCoords; // +0x1C
}

namespace {

bool IsZero(CoordStruct const & coords)
{
	return coords.X == ZeroCoord.X && coords.Y == ZeroCoord.Y && coords.Z == ZeroCoord.Z;
}

// The zero cell at 0xB0EBD8.
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_b0ebd8 && cell.Y == InitialValues::g_b0ebda;
}

// The cell of a lepton position as the executable forms it: each
// coordinate divided by 256 toward zero, cut to 16 bits.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// Slot 107 asked as the warp asks it: no facing, any level, no cell to
// come from, the bridge's bits; 0 (Move::OK) when the object may stand
// there.
bool MayStand(FootClass const * foot, CellStruct const & cell)
{
	return foot->IsCellOccupied(MapClass::Instance.GetCellAt(cell), static_cast<FacingType>(-1), -1, nullptr, true) == 0; // 0x5657A0
}

} // namespace

// gamemd 0x718B70 TeleportLocomotionClass::Find_Destination(CoordStruct const &) (?)
// (From the disassembly; the pseudocode loses the stack slots, two of which
// are reused: the argument's for the infantry flag and the cell, and a
// cell's for the zero `closeTo`.)
bool TeleportLocomotionClass::Find_Destination(CoordStruct const & to)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	// The occupation is lifted where it was marked (LastCoords), or where
	// the object stands when nothing is marked.
	if (IsZero(LastCoords)) { // +0x28
		CoordStruct const here = foot->Location; // +0x9C
		foot->UnmarkAllOccupationBits(here); // slot 61
	} else {
		foot->UnmarkAllOccupationBits(LastCoords);
	}
	if (IsZero(to)) {
		LastCoords = to;
	} else {
		CoordStruct const spot = to;
		// Over a bridge head: whether the object is more than three levels
		// (0xB0EC38, a level's height) over the ground there.
		bool bridge = false;
		if ((MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->Flags & 0x100u) != 0) { // 0x565730; +0x140
			int const height = foot->Location.Z;
			bridge = height > MapClass::Instance.GetZPos(spot) + InitialValues::g_b0ec38 * 3; // 0x578080
		}
		if (foot->WhatAmI() == AbstractType::Infantry) { // slot 11
			// Whether the spot is what the infantry is entering, capturing
			// or patrolling to: a unit or aircraft standing on the cell, or
			// the building there. Its own spot is then not refused for
			// being taken (FindInfantrySubposition's ignoreContents).
			bool entering = false;
			if (foot->ReadyToNextMission()) { // slot 128
				foot->NextMission(); // slot 123
			}
			// The mission (slot 97) is asked again for each comparison.
			Mission const mission = foot->GetCurrentMission();
			if (mission == Mission::Capture || mission == Mission::Eaten || mission == Mission::Enter
				|| mission == Mission::Patrol) {
				CellStruct const target = CellOf(to);
				for (AbstractType const kind : {AbstractType::Unit, AbstractType::Aircraft}) {
					AbstractClass * const destination = foot->Destination; // +0x5A4, read for each test
					if (destination != nullptr && destination->WhatAmI() == kind) { // slot 11
						CellStruct cell;
						static_cast<ObjectClass *>(destination)->GetMapCoords(&cell); // slot 110
						if (cell.X == target.X && cell.Y == target.Y) {
							entering = true;
						}
					}
				}
				AbstractClass * const destination = foot->Destination;
				if (destination != nullptr && destination->WhatAmI() == AbstractType::Building
					&& MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->GetBuilding() == destination) { // 0x565730; 0x47C520
					entering = true;
				}
			}
			CoordStruct const old = LastCoords;
			CoordStruct found;
			LastCoords = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})
				->FindInfantrySubposition(&found, spot, entering, bridge, false); // 0x481180
			if (!MayStand(foot, CellOf(LastCoords))) {
				LastCoords = ZeroCoord;
			}
			// The original asks the old spot's cell for its coordinates
			// (GetTargetCell, CellClass slot 18) and drops the answer.
			(void)old;
			AbstractClass * const destination = foot->Destination;
			if (IsZero(LastCoords) && destination != nullptr
				&& (destination->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) { // +0x14
				// No room: the nearest free cell around where the
				// destination is to be reached (slot 19 of the
				// destination), in the zone of the cell of the object's
				// own destination (slot 19 of the object; its bridge flag
				// from slot 47), afloat over a bridge head there.
				TechnoTypeClass const * const type = foot->GetTechnoType(); // slot 33
				int const movementZone = type->MovementZone; // +0x5B4
				CoordStruct reach;
				CellStruct const near = CellOf(*destination->GetDestination(&reach, nullptr));
				CoordStruct own;
				foot->GetDestination(&own, nullptr);
				CellClass * const ownCell = MapClass::Instance.GetTargetCell(Point2D{own.X, own.Y}); // 0x565730
				bool const onBridge = foot->IsOnBridge(nullptr); // slot 47
				bool const alt = (MapClass::Instance.GetCellAt(near)->Flags & 0x100u) != 0; // +0x140
				int const zone = MapClass::Instance.GetMovementZoneType(ownCell->MapCoords,
					static_cast<MovementZone>(movementZone), onBridge); // 0x56D230; +0x24
				CellStruct free;
				MapClass::Instance.NearByLocation(free, near, foot->GetTechnoType()->SpeedType, zone,
					static_cast<MovementZone>(movementZone), alt, 1, 1, false, true, false, true, CellStruct{0, 0}, false,
					false); // 0x56DC20; +0x67C
				if (!IsZeroCell(free)) {
					CoordStruct centre;
					MapClass::Instance.GetCellAt(free)->GetCoords(&centre); // slot 18
					CoordStruct subposition;
					LastCoords = *MapClass::Instance.GetCellAt(free)->FindInfantrySubposition(&subposition, centre,
						entering, bridge, false);
				}
			}
		} else if (foot->IsImmobilized) { // +0x27C
			foot->MarkAllOccupationBits(LastCoords); // slot 60 (and again below)
		} else {
			int const movementZone = foot->GetTechnoType()->MovementZone; // slot 33; +0x5B4
			CellStruct cell = CellOf(to);
			if (!IsZeroCell(cell) && !MayStand(foot, cell)) {
				int const zone = MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(movementZone),
					bridge); // 0x56D230
				CellStruct free;
				MapClass::Instance.NearByLocation(free, cell, foot->GetTechnoType()->SpeedType, zone,
					static_cast<MovementZone>(movementZone), bridge, 1, 1, false, false, false, true, CellStruct{0, 0},
					false, false); // 0x56DC20; +0x67C
				cell = free;
			}
			// Quirk kept: with no cell, LastCoords stays as it was, and a
			// spot marked before is marked again and answered.
			if (!IsZeroCell(cell)) {
				foot->UnmarkAllOccupationBits(LastCoords); // slot 61
				CoordStruct centre;
				CellStruct const at = CellOf(*MapClass::Instance.GetCellAt(cell)->GetCoords(&centre)); // slot 18
				LastCoords = CoordStruct{at.X * 256 + 128, at.Y * 256 + 128, 0};
				LastCoords.Z = MapClass::Instance.GetZPos(LastCoords); // 0x578080
				foot->MarkAllOccupationBits(LastCoords); // slot 60 (and again below)
			}
		}
	}
	if (!IsZero(LastCoords)) {
		foot->MarkAllOccupationBits(LastCoords); // slot 60
		return true;
	}
	CoordStruct const here = foot->Location;
	foot->MarkAllOccupationBits(here);
	return false;
}

// gamemd 0x719BF0 TeleportLocomotionClass::Warp_Timer_AI() (?)
void TeleportLocomotionClass::Warp_Timer_AI()
{
	if (Timer.GetTimeLeft() != 0) { // +0x3C, inlined
		return;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	techno->WarpingOut = false; // +0x271
	if (techno->Target == nullptr) { // +0x2B4
		techno->HurryTargetingTimer(); // 0x70F770
		if (!techno->Look_For_Target()) { // 0x709480
			techno->EnterIdleMode(false, true); // slot 289
		}
	}
	if (State > 0) { // +0x38
		++State;
	}
}

namespace {

// The rules' chrono values (YRpp's names), read together.
struct ChronoRules
{
	int InSound;
	int OutSound;
	int Delay;
	int DistanceFactor;
	bool Trigger;
	int MinimumDelay;
	int RangeMinimum;
};

ChronoRules ChronoRulesOf(RulesClass const * rules)
{
	return ChronoRules{
		rules->ChronoInSound,        // +0x218
		rules->ChronoOutSound,       // +0x21C
		rules->ChronoDelay,          // +0xBEC
		rules->ChronoDistanceFactor, // +0xBF4
		rules->ChronoTrigger,        // +0xBF8
		rules->ChronoMinimumDelay,   // +0xBFC
		rules->ChronoRangeMinimum,   // +0xC00
	};
}

// Every bullet aimed at `object` (+0x10C) loses its target
// (BulletClass::LoseTarget, 0x468430), from the last of BulletClass::Array
// (0xA8ED40) down.
void BulletsLoseTarget(AbstractClass * object)
{
	for (int i = BulletClass::Array.Count - 1; i >= 0; --i) {
		BulletClass * const bullet = BulletClass::Array.Items[i];
		if (bullet->Target == object) {
			bullet->LoseTarget();
		}
	}
}

// `object` takes its type's whole Strength (slot 33; +0xA0) as C4Warhead
// damage (the rules' +0xFA8): no distance, no attacker, defenses ignored,
// passengers not held, no house (slot 91).
void Kill(ObjectClass * object)
{
	int damage = object->GetTechnoType()->Strength;
	object->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
}

// A chrono sound where `where` is: the type's own (`typeSound`), else the
// rules' when the type has none (-1); nothing when neither has one.
void PlayChronoSound(int typeSound, int rulesSound, CoordStruct const & where)
{
	int const sound = typeSound != -1 ? typeSound : rulesSound;
	if (sound != -1) {
		VocClass::PlayAt(sound, where, nullptr); // 0x7509E0
	}
}

// Not a game function (Library Delta 2): the rules' chrono values with
// the foot's type's own (Phobos 0.2).
ChronoRules ChronoRulesFor(FootClass const * foot)
{
	ChronoRules rules = ChronoRulesOf(RulesClass::Instance);
	Library::Delta2::Chrono_Keys(foot->GetTechnoType(), rules.Delay, rules.DistanceFactor, rules.Trigger,
		rules.MinimumDelay, rules.RangeMinimum);
	return rules;
}

// Not a game function (Library Delta 2): the warp's animation at the
// foot, the type's WarpOut= at the start and WarpIn= at the end (Phobos
// 0.2; gamemd: the rules' WarpOut= for both). `chronosphere`: this
// locomotor rides on the unit's own (Delta2::Warp_Anim).
void WarpAnimOf(FootClass const * foot, bool arriving, bool chronosphere)
{
	AnimTypeClass * const rules = RulesClass::Instance->WarpOut; // +0x33C
	AnimTypeClass * const type = Library::Delta2::Warp_Anim(foot->GetTechnoType(), arriving, chronosphere, rules);
	GameNew<AnimClass>(type, foot->Location, 0, 1, 0x600u, 0, false);
}

// The rules' WarpOut animation (+0x33C) at `where`: one loop, flags 0x600.
void WarpOutAnim(CoordStruct const & where)
{
	GameNew<AnimClass>(RulesClass::Instance->WarpOut, where, 0, 1, 0x600u, 0, false); // 0x421EA0
}

// The object sinks: IsSinking (+0x3CD), stunned (slot 232); a slave manager
// it has (+0x2D8) is killed by whoever warped it (+0x428, +0x42C),
// deleted (tested again, as in the original; slot 8) and forgotten.
void Sink(FootClass * foot)
{
	foot->IsSinking = true;
	foot->Stun();
	if (foot->SlaveManager != nullptr) {
		foot->SlaveManager->Killed(foot->BeingManipulatedBy, foot->ChronoWarpedByHouse); // 0x6B0AE0
		if (foot->SlaveManager != nullptr) {
			delete foot->SlaveManager;
		}
		foot->SlaveManager = nullptr;
	}
}

} // namespace

// gamemd 0x718260 TeleportLocomotionClass::Clear_Landing(CoordStruct, bool) (?)
// (From the disassembly; the pseudocode loses the stack slots, several of
// which are reused: the `settle` argument's for the blocked flag and the
// cell, a cell's for the zero `closeTo`.)
bool TeleportLocomotionClass::Clear_Landing(CoordStruct coords, bool settle)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (!settle) {
		Point2D const at{coords.X, coords.Y};
		CellClass * const cell = map.GetTargetCell(at); // 0x565730
		ObjectClass * object = (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
			? map.GetTargetCell(at)->AltObject   // +0xE8
			: map.GetTargetCell(at)->FirstObject; // +0xE4
		// The cell's overlay (+0x44) is read here for a test below.
		bool blocked = false;
		for (; object != nullptr; object = object->NextObject) { // +0x30
			if (!object->IsIronCurtained() // slot 88
				&& object->WhatAmI() == AbstractType::Infantry && foot->WhatAmI() == AbstractType::Infantry) { // slot 11
				// Between two infantry only the one at exactly that spot.
				CoordStruct where;
				object->GetCoords(&where); // slot 18
				if (where.X == coords.X && where.Y == coords.Y && where.Z == coords.Z) {
					// LIBRARY Gamma10 Chronoshift.Crushable= (Ares 0.E): the
					// arrival dies instead.
					Kill(Library::Points ? (Library::Gamma10::Chrono_Crushes(foot, object) ? object : foot) : object);
				}
				continue;
			}
			bool const isFoot = (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14
			if (!object->IsIronCurtained() && isFoot) {
				// LIBRARY Gamma10 Chronoshift.Crushable=, ChronoInfantryCrush=
				// (Ares 0.E): the arrival dies instead.
				Kill(Library::Points ? (Library::Gamma10::Chrono_Crushes(foot, object) ? object : foot) : object);
				continue;
			}
			if (object->IsIronCurtained()) {
				Kill(foot);
				continue;
			}
			// The foot test again (it cannot pass here); anything else
			// blocks.
			if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
				continue;
			}
			blocked = true;
		}
		// A bridge head without bit 0x200 blocks too.
		CellClass * const target = map.GetTargetCell(at);
		if ((target->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0
			&& (map.GetTargetCell(at)->Flags & 0x200u) == 0) {
			blocked = true;
		}
		CoordStruct here;
		foot->GetCoords(&here); // slot 18
		CellClass * const under = map.GetCellAt(CellOf(here)); // 0x5657A0
		// The executable then tests the overlay read above (none, or
		// OverlayTypeClass's Tiberium flag +0x2A9 of its type) together with
		// the address 0x483610 tested for null; every outcome goes on to the
		// same test of `blocked`, so nothing comes of it.
		if (blocked) {
			// Its movement zone (+0x5B4), Fly (9) and Destroyer (2) taken
			// as Normal, AmphibiousDestroyer (3) as Amphibious (5).
			int movementZone = foot->GetTechnoType()->MovementZone; // slot 33
			if (movementZone == 9) {
				movementZone = 0;
			} else if (movementZone == 2) {
				movementZone = 0;
			} else if (movementZone == 3) {
				movementZone = 5;
			}
			CellStruct const none{0, 0};
			CellStruct const cellAt = CellOf(coords);
			bool const alt = (map.GetCellAt(cellAt)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
			int const zone = map.GetMovementZoneType(under->MapCoords, static_cast<MovementZone>(movementZone), true); // 0x56D230; +0x24
			CellStruct found;
			map.NearByLocation(found, cellAt, 1, zone, static_cast<MovementZone>(movementZone), alt, 1, 1, false, false,
				false, true, none, false, false); // 0x56DC20
			if constexpr (Library::Points) {
				// LIBRARY Delta6 (Phobos 0.5's fix): no free cell near (the
				// zero cell): back to the spot it left; gamemd takes the
				// zero cell as found and warps it to cell (0, 0).
				if (IsZeroCell(found) && Library::Delta6::In_Series()) {
					foot->ChronoDestCoords = foot->Location; // +0x288; +0x9C
					return false;
				}
			}
			// The same spot in the cell found: the offset from the centre of
			// the cell at `coords` (slot 18) added to its centre.
			CoordStruct centre;
			map.GetTargetCell(at)->GetCoords(&centre);
			int const dx = coords.X - centre.X;
			int const dy = coords.Y - centre.Y;
			int const dz = coords.Z - centre.Z;
			CoordStruct there;
			map.GetCellAt(found)->GetCoords(&there);
			foot->ChronoDestCoords = CoordStruct{there.X + dx, there.Y + dy, there.Z + dz}; // +0x288
			return false;
		}
	} else {
		CoordStruct const marked = IsZero(LastCoords) ? foot->Location : LastCoords; // +0x28; +0x9C
		foot->UnmarkAllOccupationBits(marked); // slot 61
		LastCoords = foot->ChronoDestCoords; // +0x288
		LastCoords.Z = map.GetZPos(LastCoords); // 0x578080
		if ((map.GetTargetCell(Point2D{LastCoords.X, LastCoords.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0
			&& !foot->OnBridge) { // +0x8C
			foot->OnBridge = true;
			LastCoords.Z += InitialValues::g_b0ec2c; // a bridge's height
		} else {
			// Quirk kept: one already on a bridge lands on the ground.
			foot->OnBridge = false;
		}
		foot->MarkAllOccupationBits(LastCoords); // slot 60
	}
	CoordStruct const marked = IsZero(LastCoords) ? foot->Location : LastCoords;
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): not by one killed as it landed.
		if (!Library::Delta4::Warp_Died(foot)) {
			foot->MarkAllOccupationBits(marked); // slot 60
		}
	} else {
		foot->MarkAllOccupationBits(marked); // slot 60
	}
	return true;
}

// gamemd 0x7187A0 TeleportLocomotionClass::Settle_At(CoordStruct) (?)
// (From the disassembly; the pseudocode loses the stack arguments.)
void TeleportLocomotionClass::Settle_At(CoordStruct coords)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	MapClass & map = MapClass::Instance;
	Point2D const at{coords.X, coords.Y};
	for (ObjectClass * object = map.GetTargetCell(at)->FirstObject; object != nullptr; object = object->NextObject) {
		if (object->IsIronCurtained()) { // slot 88
			Kill(foot);
		}
	}
	// A naval type over a bridge head or on a road.
	bool misplaced = false;
	if (foot->GetTechnoType()->Naval) { // +0xCCE
		if ((map.GetTargetCell(at)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0
			|| map.GetTargetCell(at)->Land == LandType::Road) { // +0xEC
			misplaced = true;
		}
	}
	// SpeedType 3 (+0x67C; Hover in YRpp's list) floats, a PoweredUnit
	// (+0x410) only while its house (+0x21C) has a powered-unit centre.
	bool floats = false;
	if (foot->GetTechnoType()->SpeedType == 3) {
		floats = true;
		if (foot->GetTechnoType()->PoweredUnit && !foot->Owner->GainedPoweredCenter(foot->GetTechnoType())) { // 0x50E1B0
			floats = false;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): an amphibious type does not sink.
		if (Library::Gamma1::Swims(foot->GetTechnoType())) {
			floats = true;
		}
		// LIBRARY Gamma2 (Ares 0.2): a Hover jumpjet sinks.
		if (Library::Gamma2::Jumpjet_Sinks(foot->GetTechnoType())) {
			floats = false;
		}
	}
	CellClass * const cell = map.GetCellAt(CellOf(coords));
	if (cell->Land == LandType::Water && !floats && !foot->GetTechnoType()->Naval
		&& foot->WhatAmI() != AbstractType::Infantry
		&& (map.GetTargetCell(at)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0
		&& map.GetTargetCell(at)->Land != LandType::Road) {
		Sink(foot);
		// The kill booked for whoever warped it (slots 56 and 57).
		if (foot->BeingManipulatedBy != nullptr) {
			foot->RegisterDestruction(foot->BeingManipulatedBy);
		} else if (foot->ChronoWarpedByHouse != nullptr) {
			foot->RegisterKill(foot->ChronoWarpedByHouse);
		}
		return;
	}
	int const refusal = foot->IsCellOccupied(map.GetCellAt(CellOf(coords)), static_cast<FacingType>(-1), -1, nullptr, true); // slot 107
	if (refusal != 7 && !misplaced) {
		return;
	}
	if (map.GetCellAt(CellOf(coords))->Tile_Is_Wet() && foot->WhatAmI() != AbstractType::Infantry) { // 0x4865D0
		Sink(foot); // nothing booked
		return;
	}
	Kill(foot);
}

// gamemd 0x7192F0 TeleportLocomotionClass::Process()
// (From the disassembly. The timer's clock word, +0x40, gets whatever stack
// word the executable had at hand; this timer has no use for it.)
bool OPENYR_SYSTEM_CALL TeleportLocomotionClass::Process()
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	// LIBRARY Delta2 the per-type chrono keys (Phobos 0.2).
	ChronoRules const chrono = Library::Points ? ChronoRulesFor(foot) : ChronoRulesOf(RulesClass::Instance); // 0x8871E0
	if (foot->WarpingOut && State == 0 && foot->unknown_280 == 0) { // +0x271; +0x38; +0x280
		Warp_Timer_AI(); // slot 10
		return false;
	}
	if (State == 0 && foot->unknown_280 != 0) {
		State = static_cast<int>(foot->unknown_280);
		return false;
	}
	if (foot->IsImmobilized) { // +0x27C
		if (State == 0) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 ChronoSpherePreDelay= (Phobos 0.4): held
				// where it is first.
				if (Library::Delta4::Chrono_Pre_Wait(foot)) {
					return false;
				}
			}
			foot->BeingWarpedOut = true; // +0x270
			// LIBRARY Delta4 ChronoSphereDelay= (Phobos 0.4).
			Timer.Start(Library::Points ? Library::Delta4::Chrono_Sphere_Delay(foot, 60) : 60); // +0x3C
			++State;
			return false;
		}
	} else if (State <= 0) {
		// The chrono jump to LastCoords.
		if (!Is_Moving()) { // slot 4
			return false;
		}
		CoordStruct const location = foot->Location; // +0x9C
		if ((location.X == LastCoords.X && location.Y == LastCoords.Y && location.Z == LastCoords.Z) || IsZero(LastCoords)) {
			foot->SetDestination(nullptr, true); // slot 288
			Stop_Moving(); // slot 18
			return false;
		}
		TechnoClass::BecomeUntargetable(foot); // 0x70D4A0
		BulletsLoseTarget(foot);
		if constexpr (Library::Points) {
			// LIBRARY Delta2 WarpOut=, WarpIn= per type (Phobos 0.2).
			WarpAnimOf(foot, false, Piggybackee != nullptr);
			// LIBRARY Delta3 WarpOutWeapon= (Phobos 0.3).
			Library::Delta3::Warp_Out(foot, LastCoords);
		} else {
			WarpOutAnim(foot->Location);
		}
		// The distance (the squares summed X, Z, Y, the table root,
		// truncated).
		CoordStruct here;
		foot->GetCoords(&here); // slot 18
		double const dx = static_cast<double>(here.X - LastCoords.X);
		double const dy = static_cast<double>(here.Y - LastCoords.Y);
		double const dz = static_cast<double>(here.Z - LastCoords.Z);
		int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x4CAC40; 0x7C5F00
		Timer.Start(0);
		if (chrono.Trigger) {
			bool divide = true;
			if constexpr (Fixes::Enabled) {
				// FIX TeleportNoDistanceFactor: the executable divides the
				// distance by a ChronoDistanceFactor of 0 (an integer divide
				// fault, 0x7194E3); this leaves the time at 0.
				divide = chrono.DistanceFactor != 0;
			}
			if (divide) {
				Timer.Start(distance / chrono.DistanceFactor);
			}
		}
		if (!(Timer.GetTimeLeft() > chrono.MinimumDelay)) {
			Timer.Start(chrono.MinimumDelay);
		}
		if (distance < chrono.RangeMinimum) {
			Timer.Start(chrono.MinimumDelay);
		}
		foot->WarpingOut = true;
		// A chrono harvester (UnitTypeClass Harvester, +0xE0E) is there at
		// once.
		if (foot->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(foot)->Type->Harvester) { // +0x6C4
			Timer.Start(0);
			foot->WarpingOut = false;
		}
		// A parasite inside (+0x694) lets go (its own half, +0x69C; the
		// executable does not test that half for null).
		if (foot->ParasiteEatingMe != nullptr && foot->ParasiteEatingMe->ParasiteImUsing != nullptr) {
			foot->ParasiteEatingMe->ParasiteImUsing->ExitUnit(); // 0x62A4A0
		}
		foot->Mark(MarkType::Up); // slot 73
		PlayChronoSound(foot->GetTechnoType()->ChronoOutSound, chrono.OutSound, foot->Location); // +0x578
		foot->SetLocation(LastCoords); // slot 109
		CellClass * const cell = MapClass::Instance.GetCellAt(CellOf(LastCoords));
		foot->SetLocation(LastCoords); // again
		foot->OnBridge = (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x8C
		foot->SetHeight(0); // slot 115
		foot->Mark(MarkType::Down);
		PlayChronoSound(foot->GetTechnoType()->ChronoInSound, chrono.InSound, foot->Location); // +0x574
		foot->UpdatePosition(2); // slot 99
		Stop_Moving();
		cell->CollectCrate(foot); // 0x481A00
		foot->SetDestination(nullptr, true);
		if constexpr (Library::Points) {
			// LIBRARY Delta2 WarpOut=, WarpIn= per type (Phobos 0.2).
			WarpAnimOf(foot, true, Piggybackee != nullptr);
			// LIBRARY Delta3 WarpInWeapon=, WarpInMinRangeWeapon= (Phobos 0.3).
			Library::Delta3::Warp_In(foot, chrono.RangeMinimum);
		} else {
			WarpOutAnim(foot->Location);
		}
		foot->unknown_280 = 0;
		return false;
	}

	// The legionnaire's warp.
	switch (State) {
	case 1:
	case 6:
		Warp_Timer_AI();
		return false;
	case 2: {
		if constexpr (Library::Points) {
			// LIBRARY Delta2 WarpOut=, WarpIn= per type (Phobos 0.2).
			WarpAnimOf(foot, false, Piggybackee != nullptr);
			// LIBRARY Delta3 WarpOutWeapon= (Phobos 0.3).
			Library::Delta3::Warp_Out(foot, LastCoords);
		} else {
			WarpOutAnim(foot->Location);
		}
		foot->Mark(MarkType::Up);
		PlayChronoSound(foot->GetTechnoType()->ChronoOutSound, chrono.OutSound, foot->Location);
		foot->WarpingOut = true;
		foot->IsImmobilized = false;
		foot->BeingWarpedOut = false;
		foot->OnBridge = false;
		bool const clear = Clear_Landing(foot->ChronoDestCoords, false); // 0x718260
		++State;
		if (clear) {
			++State;
		}
		return false;
	}
	case 3:
		if (Clear_Landing(foot->ChronoDestCoords, false)) {
			++State;
		}
		foot->ChronoLockRemaining = chrono.Delay; // +0x284
		return false;
	case 4:
		Clear_Landing(foot->ChronoDestCoords, true);
		foot->SetLocation(LastCoords);
		foot->SetHeight(0);
		foot->Mark(MarkType::Down);
		++State;
		return false;
	case 5: {
		foot->SetLocation(LastCoords);
		foot->SetHeight(0);
		foot->Mark(MarkType::Down);
		PlayChronoSound(foot->GetTechnoType()->ChronoInSound, chrono.InSound, foot->Location);
		CellStruct cell;
		if (!MapClass::Instance.IsWithinUsableArea(*foot->GetMapCoords(&cell), true)) { // slot 110; 0x578460
			foot->IsInPlayfield = false; // +0x3D5
		}
		if (foot->unknown_280 == 0) {
			Settle_At(LastCoords); // 0x7187A0
		}
		if (!foot->IsAlive) { // +0x90
			return false;
		}
		foot->UpdatePosition(2);
		Stop_Moving();
		foot->BeingManipulatedBy = nullptr;  // +0x428
		foot->ChronoWarpedByHouse = nullptr; // +0x42C
		foot->SetArchiveTarget(nullptr);     // 0x70C610
		foot->SetDestination(nullptr, true);
		Timer.Start(foot->ChronoLockRemaining);
		if constexpr (Library::Points) {
			// LIBRARY Delta2 WarpOut=, WarpIn= per type (Phobos 0.2).
			WarpAnimOf(foot, true, Piggybackee != nullptr);
			// LIBRARY Delta3 WarpInWeapon=, WarpInMinRangeWeapon= (Phobos 0.3).
			Library::Delta3::Warp_In(foot, chrono.RangeMinimum);
		} else {
			WarpOutAnim(foot->Location);
		}
		++State;
		return false;
	}
	case 7:
		foot->WarpingOut = false;
		foot->SetArchiveTarget(nullptr);
		foot->SetDestination(nullptr, true);
		Moving = false; // +0x34
		foot->unknown_280 = 0;
		State = 0;
		return false;
	default:
		return false;
	}
}

// gamemd 0x7192C0 TeleportLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL TeleportLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing); // +0x388; 0x4C9220
}

// gamemd 0x71A090 TeleportLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL TeleportLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x719E90 TeleportLocomotionClass::Begin_Piggyback(ILocomotion *)
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) { // +0x48
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	Piggybackee = pointer;
	pointer->AddRef();
	return 0;
}

// gamemd 0x719EE0 TeleportLocomotionClass::End_Piggyback(ILocomotion **)
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The linked object is taken as a techno without a test of its kind.
	TechnoClass * const techno = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	if (techno != nullptr) {
		techno->BeingManipulatedBy = nullptr;  // +0x428
		techno->ChronoWarpedByHouse = nullptr; // +0x42C
	}
	if (Piggybackee != nullptr) {
		*pointer = Piggybackee;
		Piggybackee = nullptr;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the one handed back powered.
			Library::Delta4::Unpiggybacked(LinkedTo, *pointer);
		}
		return 0;
	}
	return 1; // S_FALSE
}

// gamemd 0x719F30 TeleportLocomotionClass::Is_Ok_To_End()
bool OPENYR_SYSTEM_CALL TeleportLocomotionClass::Is_Ok_To_End()
{
	if (Is_Moving() || Piggybackee == nullptr) { // slot 4
		return false;
	}
	if (unknown_bool_35) { // +0x35
		return false;
	}
	FootClass const * const foot = static_cast<FootClass const *>(LinkedTo);
	return !foot->IsImmobilized // +0x27C
		&& State == 0 // +0x38
		&& !foot->IsAttackedByLocomotor; // +0x6AD
}

// gamemd 0x71A100 TeleportLocomotionClass::Is_Piggybacking()
bool OPENYR_SYSTEM_CALL TeleportLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x719CA0 TeleportLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The object's loading constructor in line. Quirk kept: it builds the
	// timer afresh, so the saved countdown is lost; the saved pointer the
	// image brought along is dropped without a release.
	// LIBRARY Delta4 (Phobos 0.4): the saved countdown kept.
	if constexpr (Library::Points) {
		if (!Library::Delta4::Teleport_Timer_Kept()) {
			Timer.StartTime = Unsorted::CurrentFrame;
			Timer.TimeLeft = 0;
		}
	} else {
		Timer.StartTime = Unsorted::CurrentFrame; // +0x3C
		Timer.TimeLeft = 0;                       // +0x44
	}
	Piggybackee = nullptr;                    // +0x48
	// One byte: whether a locomotor was underneath. A read that fails
	// leaves the byte as it was in the original (the low byte of the
	// stream pointer's stack slot); no locomotor here.
	unsigned char present = 0;
	stream->Read(&present, 1, nullptr);
	if (present != 0) {
		void * loaded = nullptr;
		long const loadResult = Platform_OleLoadFromStream(stream, IID_ILocomotion, &loaded); // 0x7ED358
		Piggybackee = static_cast<ILocomotion *>(loaded);
		return loadResult;
	}
	return result;
}

void TeleportLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7F50CCu, 0x7F5000u);
	Put32(image, 0x18, 0x7F4FDCu);
	PutCoord(image, 0x1C, MovingDestination);
	PutCoord(image, 0x28, LastCoords);
	image[0x34] = Moving ? 1 : 0;
	image[0x35] = unknown_bool_35 ? 1 : 0;
	image[0x36] = unknown_bool_36 ? 1 : 0;
	Put32(image, 0x38, static_cast<unsigned>(State));
	Put32(image, 0x3C, static_cast<unsigned>(Timer.StartTime));
	Put32(image, 0x40, static_cast<unsigned>(Timer.Clock));
	Put32(image, 0x44, static_cast<unsigned>(Timer.TimeLeft));
	Put32(image, 0x48, IdOf(Piggybackee));
}

void TeleportLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	MovingDestination = GetCoord(image, 0x1C);
	LastCoords = GetCoord(image, 0x28);
	Moving = image[0x34] != 0;
	unknown_bool_35 = image[0x35] != 0;
	unknown_bool_36 = image[0x36] != 0;
	State = static_cast<int>(Get32(image, 0x38));
	Timer.StartTime = static_cast<int>(Get32(image, 0x3C));
	Timer.Clock = static_cast<int>(Get32(image, 0x40));
	Timer.TimeLeft = static_cast<int>(Get32(image, 0x44));
	Piggybackee = reinterpret_cast<ILocomotion *>(static_cast<std::uintptr_t>(Get32(image, 0x48)));
}

// gamemd 0x719D40 TeleportLocomotionClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x48
}

// gamemd 0x719F80 TeleportLocomotionClass::Piggyback_CLSID(CLSID *)
long OPENYR_SYSTEM_CALL TeleportLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x48
}
