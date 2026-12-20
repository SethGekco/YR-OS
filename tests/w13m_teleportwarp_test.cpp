// VERIFIES 0x718260
// VERIFIES 0x7187A0
// VERIFIES 0x7192F0
// The chrono locomotor's frame (TeleportLocomotionClass::Process) and its
// two helpers, the landing a chrono legionnaire's warp clears
// (Clear_Landing) and what the spot does to the object afterwards
// (Settle_At), wave 13b, middle range, on the wave 10a ground. Expected
// values by hand from the disassembly; where the answer is a converted
// callee's (the nearest free cell, NearByLocation; the ground's height,
// GetZPos; the usable area; the game's table square root, all separately
// verified) the test asks that callee the same question. The rules' chrono
// values are read from the rules since wave 14b; the Rules constructor's
// (no sounds, ChronoDelay 60, ChronoDistanceFactor 32, ChronoTrigger on, no
// minimum delay or range) answer. BulletClass::Array is looked at since
// wave 14b: a bullet aimed at the jumping unit loses it. The crate pick-up
// (CellClass::CollectCrate 0x481A00)
// is real since wave 14b: a W14m::CrateProbe crate on the cell shows it
// taken.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w14m_crateprobe.h"

#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/teleportlocomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "types/warheadtypeclass.h"

#include <type_traits>

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct const Zero{0, 0, 0};

// An object whose iron curtain (slot 88), occupation marks (60), position
// update (99), height (115), kill bookkeeping (56, 57) and cell question
// (107) are scripted and recorded.
template<class Base>
struct Warper : Base
{
	bool IsIronCurtained() const override { return Curtained; }
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++MarksSet;
		LastMarked = coords;
	}
	void UpdatePosition(int how) override
	{
		++Updates;
		LastUpdate = how;
	}
	void SetHeight(int height) override
	{
		++HeightsSet;
		LastHeight = height;
	}
	void RegisterDestruction(TechnoClass * destroyer) override { LastDestroyer = destroyer; ++Bookings; }
	void RegisterKill(HouseClass * destroyer) override { LastKiller = destroyer; ++Bookings; }
	int IsCellOccupied(CellClass * destination, FacingType, int, CellClass *, bool) const override
	{
		++Asked;
		LastAsked = destination;
		return Occupied;
	}
	bool Curtained = false;
	int MarksSet = 0;
	CoordStruct LastMarked{};
	int Updates = 0;
	int LastUpdate = -1;
	int HeightsSet = 0;
	int LastHeight = -1;
	TechnoClass * LastDestroyer = nullptr;
	HouseClass * LastKiller = nullptr;
	int Bookings = 0;
	int Occupied = 0;
	mutable int Asked = 0;
	mutable CellClass * LastAsked = nullptr;
};

using Tank = Warper<FakeUnit>;
using Trooper = Warper<FakeInfantry>;

// A chrono locomotor whose timer wait (slot 10) is counted instead.
struct Chrono : TeleportLocomotionClass
{
	void Warp_Timer_AI() override { ++Waits; }
	int Waits = 0;
};

// The types and the rules' warhead and WarpOut animation.
struct Kit
{
	Kit()
	{
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&Wheels), static_cast<TechnoTypeClass *>(&Boat),
				 static_cast<TechnoTypeClass *>(&Feet)}) {
			type->ChronoInSound = -1;
			type->ChronoOutSound = -1;
			type->MovementZone = static_cast<int>(MovementZone::Normal);
		}
		Wheels.SpeedType = 2;
		Wheels.Strength = 300;
		Boat.SpeedType = 5;
		Boat.Naval = true;
		Boat.Strength = 700;
		Feet.SpeedType = 0;
		Feet.Strength = 125;
		Warp.End = 10;
		Warp.Rate = 1;
		world->Rules.C4Warhead = &C4;
		world->Rules.WarpOut = &Warp;
	}
	~Kit()
	{
		world->Rules.C4Warhead = nullptr;
		world->Rules.WarpOut = nullptr;
	}
	UnitTypeClass Wheels;
	UnitTypeClass Boat;
	InfantryTypeClass Feet;
	WarheadTypeClass C4;
	AnimTypeClass Warp;
};

Kit * kit = nullptr;
int anims = 0;
int destroyed = 0;

void Drop()
{
	Game::IsActive = true;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		AnimClass::Array.Items[i]->Limbo();
	}
	Game::IsActive = false;
	DropAnims(anims, destroyed);
}

// Frame 100, bare ground; `unit` at the centre of (5, 5), linked to `loco`.
template<class Unit>
void Ready(Unit & unit, TechnoTypeClass * type, Chrono & loco)
{
	Drop();
	world->Reset();
	Unsorted::CurrentFrame = 100;
	unit.Type = static_cast<decltype(unit.Type)>(type);
	Place(unit, Centre(5, 5));
	loco.Owner = &unit;
	loco.LinkedTo = &unit;
}

// Puts `object` alone into the cell's list (its bridge's with `alt`).
void Into(CellClass & cell, ObjectClass & object, bool alt = false)
{
	object.NextObject = nullptr;
	(alt ? cell.AltObject : cell.FirstObject) = &object;
}

// Each object of a cell list unlinked (the destructors run later).
void Unlink(CellClass & cell)
{
	cell.FirstObject = nullptr;
	cell.AltObject = nullptr;
}

bool KilledBy(ObjectClass const & victim, int damages, int strength)
{
	auto const & fake = static_cast<Tank const &>(victim);
	return fake.DamagesReceived == damages && fake.LastDamage == strength && fake.LastDamageDistance == 0
		&& fake.LastDamageWarhead == &kit->C4 && fake.LastDamageAttacker == nullptr && fake.LastDamageIgnoredDefenses
		&& !fake.LastDamagePreventedEscape && fake.LastDamageHouse == nullptr;
}

// --- Clear_Landing ------------------------------------------------------------

void TestClearLanding()
{
	{
		// An empty cell: clear; marked where it stands (LastCoords is the
		// zero coordinate); ChronoDestCoords untouched.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		tank.ChronoDestCoords = Centre(8, 8);
		Check("empty: clear", loco.Clear_Landing(Centre(8, 8), false));
		Check("empty: marked where it stands", tank.MarksSet == 1 && Same(tank.LastMarked, tank.Location)
			&& Same(tank.ChronoDestCoords, Centre(8, 8)) && tank.Unmarks == 0);
		// With LastCoords set: marked there.
		loco.LastCoords = Centre(7, 7);
		loco.Clear_Landing(Centre(8, 8), false);
		Check("empty: marked at LastCoords", tank.MarksSet == 2 && Same(tank.LastMarked, Centre(7, 7)));

		// A vehicle there: killed (its whole Strength as C4 damage); clear.
		Tank victim;
		victim.Type = &kit->Wheels;
		Place(victim, Centre(8, 8));
		Check("victim: a foot object", (victim.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0);
		Into(world->At(8, 8), victim);
		Check("vehicle there: clear", loco.Clear_Landing(Centre(8, 8), false));
		Check("vehicle there: killed", KilledBy(victim, 1, 300) && tank.DamagesReceived == 0);
		// Iron-curtained: the warping tank takes its own Strength instead.
		victim.Curtained = true;
		Check("curtained there: clear", loco.Clear_Landing(Centre(8, 8), false));
		Check("curtained there: the warper hurt", KilledBy(tank, 1, 300) && victim.DamagesReceived == 1);
		// The warper dead of it (as the damage would leave it): gamemd
		// marks the cells it left again; Library Delta 4 (Phobos 0.4) not.
		int const marks = tank.MarksSet;
		tank.IsAlive = false;
		loco.Clear_Landing(Centre(8, 8), false);
		Check("curtained there, the warper dead: marked again", tank.MarksSet == marks + 1);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		loco.Clear_Landing(Centre(8, 8), false);
		Check("delta4 curtained there, the warper dead: not marked", tank.MarksSet == marks + 1);
		tank.IsAlive = true;
		loco.Clear_Landing(Centre(8, 8), false);
		Check("delta4 curtained there, the warper alive: marked", tank.MarksSet == marks + 2);
		Library::Clear();
		victim.Curtained = false;
		// On the bridge over a bridge head (with bit 0x200, which a bridge
		// head without blocks): the bridge's list.
		Unlink(world->At(8, 8));
		Into(world->At(8, 8), victim, true);
		world->At(8, 8).Flags |= static_cast<unsigned>(CellFlag::BridgeHead) | 0x200u;
		Check("bridge list: clear", loco.Clear_Landing(Centre(8, 8), false));
		Check("bridge list: killed there", victim.DamagesReceived == 2);
		Unlink(world->At(8, 8));
		Into(world->At(8, 8), victim);
		Check("bridge head: the ground list not looked at", loco.Clear_Landing(Centre(8, 8), false)
			&& victim.DamagesReceived == 2);
		Unlink(world->At(8, 8));
		world->At(8, 8).Flags = 0;
	}
	{
		// Something that is not a foot object (a building stand-in) blocks:
		// ChronoDestCoords moves to the same spot in the nearest free cell
		// (NearByLocation from that cell: speed 1, the zone of the cell it
		// stands on, its own movement zone, the cell's bridge bit, any
		// level, bridges allowed); false, nothing marked.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		FakeObject block(AbstractType::Building);
		Check("block: no foot flag", (block.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0);
		Into(world->At(8, 8), block);
		CoordStruct const spot{8 * 256 + 40, 8 * 256 + 200, 30};
		tank.ChronoDestCoords = spot;
		int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{5, 5}, MovementZone::Normal, true);
		CellStruct found;
		MapClass::Instance.NearByLocation(found, CellStruct{8, 8}, 1, zone, MovementZone::Normal, false, 1, 1, false, false,
			false, true, CellStruct{0, 0}, false, false);
		CoordStruct centre;
		world->At(8, 8).GetCoords(&centre);
		CoordStruct there;
		world->At(found.X, found.Y).GetCoords(&there);
		CoordStruct const expected{there.X + spot.X - centre.X, there.Y + spot.Y - centre.Y, there.Z + spot.Z - centre.Z};
		Check("blocked: false", !loco.Clear_Landing(spot, false));
		Check("blocked: the same spot in the free cell nearby", Same(tank.ChronoDestCoords, expected)
			&& (found.X != 8 || found.Y != 8));
		Check("blocked: nothing marked, nobody hurt", tank.MarksSet == 0 && tank.DamagesReceived == 0);
		Unlink(world->At(8, 8));
		// A bridge head without bit 0x200 blocks an empty cell too; the Fly
		// zone is searched as Normal.
		kit->Wheels.MovementZone = static_cast<int>(MovementZone::Fly);
		world->At(8, 8).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		MapClass::Instance.NearByLocation(found, CellStruct{8, 8}, 1, zone, MovementZone::Normal, true, 1, 1, false, false,
			false, true, CellStruct{0, 0}, false, false);
		world->At(found.X, found.Y).GetCoords(&there);
		world->At(8, 8).GetCoords(&centre);
		tank.ChronoDestCoords = Zero;
		Check("bare bridge head: blocked", !loco.Clear_Landing(Centre(8, 8), false));
		Check("bare bridge head: moved (Fly as Normal, the bridge bit)", Same(tank.ChronoDestCoords,
			CoordStruct{there.X + Centre(8, 8).X - centre.X, there.Y + Centre(8, 8).Y - centre.Y, there.Z - centre.Z}));
		kit->Wheels.MovementZone = static_cast<int>(MovementZone::Normal);
		world->At(8, 8).Flags = 0;
		// No free cell near (a Water zone on dry land: the search finds the
		// zero cell): gamemd warps it to the same spot in cell (0, 0);
		// LIBRARY Delta6 (Phobos 0.5's fix): back to the spot it left.
		kit->Wheels.MovementZone = static_cast<int>(MovementZone::Water);
		Into(world->At(8, 8), block);
		world->At(8, 8).GetCoords(&centre);
		CellStruct none;
		MapClass::Instance.NearByLocation(none, CellStruct{8, 8}, 1,
			MapClass::Instance.GetMovementZoneType(CellStruct{5, 5}, MovementZone::Water, true), MovementZone::Water,
			false, 1, 1, false, false, false, true, CellStruct{0, 0}, false, false);
		Check("no room: the search finds the zero cell", none.X == 0 && none.Y == 0);
		world->At(0, 0).GetCoords(&there);
		tank.ChronoDestCoords = spot;
		Check("no room: blocked", !loco.Clear_Landing(spot, false));
		Check("no room: to cell (0, 0) (gamemd)", Same(tank.ChronoDestCoords,
			CoordStruct{there.X + spot.X - centre.X, there.Y + spot.Y - centre.Y, there.Z + spot.Z - centre.Z}));
		Library::Select(Library::Id::Delta6);
		tank.ChronoDestCoords = spot;
		Check("no room, delta6: blocked", !loco.Clear_Landing(spot, false));
		Check("no room, delta6: back where it left", Same(tank.ChronoDestCoords, tank.Location));
		Library::Clear();
		kit->Wheels.MovementZone = static_cast<int>(MovementZone::Normal);
		Unlink(world->At(8, 8));
	}
	{
		// Two infantry: only the one at exactly that spot dies; another in
		// the cell is left alone and does not block.
		Trooper trooper;
		Chrono loco;
		Ready(trooper, &kit->Feet, loco);
		Trooper other;
		other.Type = &kit->Feet;
		Place(other, CoordStruct{8 * 256 + 60, 8 * 256 + 60, 0});
		Into(world->At(8, 8), other);
		Check("infantry elsewhere in the cell: clear", loco.Clear_Landing(Centre(8, 8), false));
		Check("infantry elsewhere: unhurt", other.DamagesReceived == 0);
		Check("infantry at the spot: clear", loco.Clear_Landing(CoordStruct{8 * 256 + 60, 8 * 256 + 60, 0}, false));
		Check("infantry at the spot: killed", other.DamagesReceived == 1 && other.LastDamage == 125
			&& other.LastDamageWarhead == &kit->C4);
		// Iron-curtained: the warping infantry is hurt.
		other.Curtained = true;
		loco.Clear_Landing(Centre(8, 8), false);
		Check("curtained infantry: the warper hurt", trooper.DamagesReceived == 1 && other.DamagesReceived == 1);
		Unlink(world->At(8, 8));
	}
	{
		// Settling: the mark lifted where it stands (LastCoords zero), then
		// LastCoords is ChronoDestCoords on the ground, marked twice.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		world->At(8, 8).Level = 2;
		CoordStruct const dest{8 * 256 + 40, 8 * 256 + 200, 999};
		tank.ChronoDestCoords = dest;
		tank.OnBridge = true;
		CoordStruct ground = dest;
		ground.Z = MapClass::Instance.GetZPos(dest);
		Check("settle: true", loco.Clear_Landing(Centre(1, 1), true));
		Check("settle: unmarked where it stood", tank.Unmarks == 1 && Same(tank.LastUnmarked, tank.Location));
		Check("settle: on the ground there", Same(loco.LastCoords, ground) && ground.Z > 0 && !tank.OnBridge);
		Check("settle: marked twice there", tank.MarksSet == 2 && Same(tank.LastMarked, ground));
		// Over a bridge head: on the bridge, a bridge's height up; unmarked
		// at LastCoords.
		world->At(8, 8).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		tank.OnBridge = false;
		loco.Clear_Landing(Zero, true);
		Check("settle on a bridge: raised", loco.LastCoords.Z == ground.Z + InitialValues::g_b0ec2c && tank.OnBridge
			&& Same(tank.LastUnmarked, ground));
		// Already on a bridge: on the ground, off the bridge (quirk).
		loco.Clear_Landing(Zero, true);
		Check("settle, already on a bridge: the ground", Same(loco.LastCoords, ground) && !tank.OnBridge);
		world->At(8, 8).Flags = 0;
	}
}

// --- Settle_At ------------------------------------------------------------------

void TestSettle()
{
	{
		// Bare dry ground it may stand on: nothing.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		loco.Settle_At(Centre(8, 8));
		Check("dry: asked once about its cell", tank.Asked == 1 && tank.LastAsked == &world->At(8, 8));
		Check("dry: nothing", tank.DamagesReceived == 0 && tank.Stuns == 0 && !tank.IsSinking);
		// An iron-curtained object there: hurt once for each.
		Tank first;
		Tank second;
		first.Type = second.Type = &kit->Wheels;
		first.Curtained = second.Curtained = true;
		world->At(8, 8).FirstObject = &first;
		first.NextObject = &second;
		second.NextObject = nullptr;
		loco.Settle_At(Centre(8, 8));
		Check("curtained there: hurt twice", KilledBy(tank, 2, 300));
		Unlink(world->At(8, 8));
		// Where it may not stand (7): dry, it dies.
		tank.Occupied = 7;
		loco.Settle_At(Centre(8, 8));
		Check("refused, dry: killed", KilledBy(tank, 3, 300) && !tank.IsSinking);
		// Another refusal: nothing.
		tank.Occupied = 1;
		loco.Settle_At(Centre(8, 8));
		Check("refused otherwise: nothing", tank.DamagesReceived == 3);
		// Refused on a wet tile: it sinks, nothing booked.
		int const savedWaterSet = IsometricTileTypeClass::WaterSet;
		IsometricTileTypeClass::WaterSet = 100;
		world->At(8, 8).IsoTileTypeIndex = 100;
		tank.Occupied = 7;
		tank.BeingManipulatedBy = &tank;
		loco.Settle_At(Centre(8, 8));
		Check("refused, wet: sinks", tank.IsSinking && tank.Stuns == 1 && tank.DamagesReceived == 3 && tank.Bookings == 0);
		tank.BeingManipulatedBy = nullptr;
		IsometricTileTypeClass::WaterSet = savedWaterSet;
	}
	{
		// Water: a vehicle sinks; the kill booked for whoever warped it.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		world->At(8, 8).Land = LandType::Water;
		Tank legionnaire;
		tank.BeingManipulatedBy = &legionnaire;
		loco.Settle_At(Centre(8, 8));
		Check("water: sinks", tank.IsSinking && tank.Stuns == 1 && tank.Asked == 0);
		Check("water: booked for the legionnaire", tank.Bookings == 1 && tank.LastDestroyer == &legionnaire);
		// Only the house known: booked for the house.
		tank.IsSinking = false;
		tank.BeingManipulatedBy = nullptr;
		// (A stand-in address for the house, never dereferenced: slot 57 is
		// recorded and there is no slave manager.)
		HouseClass * const house = reinterpret_cast<HouseClass *>(&legionnaire);
		tank.ChronoWarpedByHouse = house;
		loco.Settle_At(Centre(8, 8));
		Check("water: booked for the house", tank.IsSinking && tank.Bookings == 2 && tank.LastKiller == house);
		tank.ChronoWarpedByHouse = nullptr;
		// Under a bridge head, or on a road (no water then), it does not
		// sink there.
		tank.IsSinking = false;
		world->At(8, 8).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		loco.Settle_At(Centre(8, 8));
		Check("water under a bridge head: no sinking", !tank.IsSinking && tank.Asked == 1);
		world->At(8, 8).Flags = 0;
		// A hovering type floats.
		kit->Wheels.SpeedType = 3;
		loco.Settle_At(Centre(8, 8));
		Check("hover over water: floats", !tank.IsSinking && tank.Asked == 2);
		kit->Wheels.SpeedType = 2;
	}
	{
		// A naval type: water is fine; on a road it is out of place and,
		// dry, dies; over a bridge head likewise.
		Tank boat;
		Chrono loco;
		Ready(boat, &kit->Boat, loco);
		world->At(8, 8).Land = LandType::Water;
		loco.Settle_At(Centre(8, 8));
		Check("naval on water: nothing", !boat.IsSinking && boat.DamagesReceived == 0);
		world->At(8, 8).Land = LandType::Road;
		loco.Settle_At(Centre(8, 8));
		Check("naval on a road: killed", KilledBy(boat, 1, 700));
		world->At(8, 8).Land = LandType::Clear;
		world->At(8, 8).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		loco.Settle_At(Centre(8, 8));
		Check("naval at a bridge head: killed", boat.DamagesReceived == 2);
		world->At(8, 8).Flags = 0;
	}
	{
		// Infantry neither sinks in water nor on a wet tile: refused, it
		// dies.
		Trooper trooper;
		Chrono loco;
		Ready(trooper, &kit->Feet, loco);
		world->At(8, 8).Land = LandType::Water;
		int const savedWaterSet = IsometricTileTypeClass::WaterSet;
		IsometricTileTypeClass::WaterSet = 100;
		world->At(8, 8).IsoTileTypeIndex = 100;
		loco.Settle_At(Centre(8, 8));
		Check("infantry in water: nothing", !trooper.IsSinking && trooper.DamagesReceived == 0);
		trooper.Occupied = 7;
		loco.Settle_At(Centre(8, 8));
		Check("infantry refused on a wet tile: killed", !trooper.IsSinking && trooper.DamagesReceived == 1
			&& trooper.LastDamage == 125);
		IsometricTileTypeClass::WaterSet = savedWaterSet;
	}
}

// --- Process ---------------------------------------------------------------------

void TestProcess()
{
	{
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		// Phasing in at State 0 with nothing pending: the timer waited on.
		tank.WarpingOut = true;
		Check("phasing in: false", !loco.Process());
		Check("phasing in: waits", loco.Waits == 1 && loco.State == 0);
		// A pending state is taken.
		tank.unknown_280 = 5;
		loco.Process();
		Check("pending: taken", loco.State == 5 && loco.Waits == 1);
		tank.unknown_280 = 0;
		tank.WarpingOut = false;
		loco.State = 0;
		// Held by a legionnaire: warped out, 60 frames, State 1; then the
		// timer waited on.
		tank.IsImmobilized = true;
		Unsorted::CurrentFrame = 120;
		loco.Process();
		Check("held: warped out, 60 frames", tank.BeingWarpedOut && loco.State == 1 && loco.Timer.StartTime == 120
			&& loco.Timer.TimeLeft == 60);
		loco.Process();
		Check("held, state 1: waits", loco.Waits == 2 && loco.State == 1);
		loco.State = -3;
		loco.Process();
		Check("held, a negative state: nothing", loco.State == -3 && loco.Waits == 2);

		// Library Delta 4: [General] ChronoSpherePreDelay=10 holds it
		// first, ChronoSphereDelay=25 replaces the 60; a type's own.
		CCINIClass rules;
		rules.WriteString("General", "ChronoSphereDelay", "25");
		rules.WriteString("General", "ChronoSpherePreDelay", "10");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Read_AI_Chrono_Rules(&rules);
		tank.BeingWarpedOut = false;
		loco.State = 0;
		Unsorted::CurrentFrame = 200;
		loco.Process();
		Check("delta4 ChronoSpherePreDelay=10: held first", !tank.BeingWarpedOut && loco.State == 0);
		Unsorted::CurrentFrame = 209;
		loco.Process();
		Check("delta4: still held", !tank.BeingWarpedOut && loco.State == 0);
		Unsorted::CurrentFrame = 210;
		loco.Process();
		Check("delta4 ChronoSphereDelay=25: warped out, 25 frames", tank.BeingWarpedOut && loco.State == 1
			&& loco.Timer.StartTime == 210 && loco.Timer.TimeLeft == 25);
		INIClass art;
		art.WriteString(tank.Type->ID, "ChronoSphereDelay", "7");
		art.WriteString(tank.Type->ID, "ChronoSpherePreDelay", "0");
		Library::Delta4::Read_Chrono_Sphere_Keys(tank.Type, &art);
		tank.BeingWarpedOut = false;
		loco.State = 0;
		loco.Process();
		Check("delta4: the type's own: no wait, 7 frames", tank.BeingWarpedOut && loco.State == 1 && loco.Timer.TimeLeft == 7);
		Library::Clear();
		tank.BeingWarpedOut = false;
		tank.IsImmobilized = false;
		loco.State = 0;
	}
	{
		// The jump: not moving, nothing.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		loco.Process();
		Check("still: nothing", tank.DestinationsSet == 0 && tank.Marks == 0);
		// Moving with LastCoords the zero coordinate, or where it is: no
		// destination, stopped.
		loco.Moving = true;
		loco.Process();
		Check("no spot: stopped", tank.DestinationsSet == 1 && !loco.Moving && tank.Marks == 0);
		loco.Moving = true;
		loco.LastCoords = tank.Location;
		loco.Process();
		Check("there already: stopped", tank.DestinationsSet == 2 && !loco.Moving);

		// Four cells east, a bridge head there: WarpOut where it stood, the
		// timer its distance over 32, warping; lifted and put down there
		// on the bridge at height 0, updated, stopped, the crate collected,
		// no destination, WarpOut there.
		loco.Moving = true;
		loco.LastCoords = Centre(9, 5);
		world->At(9, 5).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		W14m::CrateProbe probe;
		probe.Put(world->At(9, 5), true);
		int const marks = tank.Marks;
		CoordStruct const before = tank.Location;
		// Two bullets in BulletClass::Array (0xA8ED40): the one aimed at it
		// loses it (BulletClass::LoseTarget 0x468430: the cell it stood on,
		// on the ground, outside scenario setup); the other keeps its
		// target.
		TypedFakeBullet aimed;
		TypedFakeBullet elsewhere;
		aimed.Target = &tank;
		elsewhere.Target = &world->At(2, 2);
		// The distance factor is the rules' (+0xBF4): 16 here, not the
		// constructor's 32.
		RulesClass::Instance->ChronoDistanceFactor = 16;
		Game::IsActive = true;
		Check("jump: false", !loco.Process());
		Game::IsActive = false;
		RulesClass::Instance->ChronoDistanceFactor = 32;
		Check("jump: the bullet aimed at it gets the cell it left", BulletClass::Array.Count >= 2
			&& aimed.Target == &world->At(5, 5) && elsewhere.Target == &world->At(2, 2));
		int const time = FPU::Ftol(Math::sqrt(1024.0 * 1024.0)) / 16;
		Check("jump: the timer, over the rules' factor", loco.Timer.StartTime == 100 && loco.Timer.TimeLeft == time
			&& time >= 63);
		Check("jump: warping", tank.WarpingOut);
		Check("jump: lifted and put down there", tank.Marks == marks + 2 && tank.LastMark == MarkType::Down
			&& Same(tank.Location, Centre(9, 5)));
		Check("jump: on the bridge, height 0, updated", tank.OnBridge && tank.HeightsSet == 1 && tank.LastHeight == 0
			&& tank.Updates == 1 && tank.LastUpdate == 2);
		Check("jump: stopped, no destination", !loco.Moving && tank.DestinationsSet == 3 && tank.LastDestinationSet == nullptr);
		Check("jump: the crate", !probe.HasCrate(world->At(9, 5)));
		Check("jump: WarpOut before and after", AnimClass::Array.Count == anims + 2
			&& AnimClass::Array.Items[anims]->Type == &kit->Warp && Same(AnimClass::Array.Items[anims]->Location, before)
			&& Same(AnimClass::Array.Items[anims + 1]->Location, Centre(9, 5)));
		Drop();

		// Still phasing in: the timer is waited on first.
		loco.Moving = true;
		loco.LastCoords = Centre(5, 5);
		loco.Process();
		Check("phasing in after the jump: waits", loco.Waits == 1 && Same(tank.Location, Centre(9, 5)));
		tank.WarpingOut = false;
		// A chrono harvester is there at once.
		kit->Wheels.Harvester = true;
		loco.Moving = true;
		loco.LastCoords = Centre(5, 5);
		world->At(9, 5).Flags = 0;
		Game::IsActive = true;
		loco.Process();
		Game::IsActive = false;
		Check("harvester: no time, not warping", loco.Timer.TimeLeft == 0 && !tank.WarpingOut
			&& Same(tank.Location, Centre(5, 5)) && !tank.OnBridge);
		kit->Wheels.Harvester = false;
		Drop();
	}
	{
		// The legionnaire's warp, state by state, to a free cell.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		tank.IsImmobilized = true;
		tank.BeingWarpedOut = true;
		tank.OnBridge = true;
		tank.ChronoDestCoords = Centre(8, 8);
		loco.State = 2;
		int const marks = tank.Marks;
		Game::IsActive = true;
		loco.Process();
		Game::IsActive = false;
		Check("2: phased out", tank.Marks == marks + 1 && tank.LastMark == MarkType::Up && tank.WarpingOut
			&& !tank.IsImmobilized && !tank.BeingWarpedOut && !tank.OnBridge);
		Check("2: WarpOut", AnimClass::Array.Count == anims + 1);
		Check("2: clear, on to 4", loco.State == 4 && tank.MarksSet == 1);
		Drop();
		// 4: settled there, put down, height 0.
		CoordStruct ground = Centre(8, 8);
		ground.Z = MapClass::Instance.GetZPos(ground);
		loco.Process();
		Check("4: settled and put there", Same(loco.LastCoords, ground) && Same(tank.Location, ground)
			&& tank.LastMark == MarkType::Down && tank.HeightsSet == 1 && loco.State == 5);
		// 5: put there again, the spot's toll (asked once), stopped, nobody
		// warping it, its timer the lock time, WarpOut.
		Tank legionnaire;
		tank.BeingManipulatedBy = &legionnaire;
		tank.ArchiveTarget = &legionnaire;
		tank.ChronoLockRemaining = 45;
		tank.IsInPlayfield = true;
		Unsorted::CurrentFrame = 130;
		loco.Moving = true;
		CellStruct const cell{8, 8};
		bool const within = MapClass::Instance.IsWithinUsableArea(cell, true);
		Game::IsActive = true;
		loco.Process();
		Game::IsActive = false;
		Check("5: put down again", tank.HeightsSet == 2 && tank.Marks == marks + 3);
		Check("5: in the playfield as the usable area says", tank.IsInPlayfield == within);
		Check("5: the spot asked", tank.Asked == 1 && tank.LastAsked == &world->At(8, 8));
		Check("5: stopped, forgotten", tank.Updates == 1 && !loco.Moving && tank.BeingManipulatedBy == nullptr
			&& tank.ChronoWarpedByHouse == nullptr && tank.ArchiveTarget == nullptr && tank.LastDestinationSet == nullptr);
		Check("5: the lock time, WarpOut, on to 6", loco.Timer.StartTime == 130 && loco.Timer.TimeLeft == 45
			&& AnimClass::Array.Count == anims + 1 && loco.State == 6);
		Drop();
		loco.Process();
		Check("6: waits", loco.Waits == 1 && loco.State == 6);
		// 7: done.
		loco.State = 7;
		tank.WarpingOut = true;
		tank.unknown_280 = 3;
		loco.Moving = true;
		loco.Process();
		Check("7: done", loco.State == 0 && !tank.WarpingOut && tank.unknown_280 == 0 && !loco.Moving);
		// 8: nothing.
		loco.State = 8;
		loco.Process();
		Check("8: nothing", loco.State == 8);
	}
	{
		// A blocked landing: 2 goes to 3, which tries again (moved by the
		// first try to a free cell) and sets the lock time; a pending state
		// spares the spot's toll at 5, and a dead object stays at 5.
		Tank tank;
		Chrono loco;
		Ready(tank, &kit->Wheels, loco);
		FakeObject block(AbstractType::Building);
		Into(world->At(8, 8), block);
		tank.ChronoDestCoords = Centre(8, 8);
		loco.State = 2;
		Game::IsActive = true;
		loco.Process();
		Game::IsActive = false;
		Check("2 blocked: on to 3, moved", loco.State == 3 && !Same(tank.ChronoDestCoords, Centre(8, 8)));
		Drop();
		loco.Process();
		Check("3: clear now, on to 4, the lock time", loco.State == 4 && tank.ChronoLockRemaining == 60);
		Unlink(world->At(8, 8));
		loco.State = 5;
		tank.unknown_280 = 1;
		tank.IsAlive = false;
		loco.Process();
		Check("5 pending, dead: no toll, stays", tank.Asked == 0 && loco.State == 5 && tank.Updates == 0);
		tank.IsAlive = true;
		tank.unknown_280 = 0;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	anims = AnimClass::Array.Count;
	destroyed = DestroyedObjects.Count;
	kit = new Kit;
	TestClearLanding();
	TestSettle();
	TestProcess();
	Drop();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
