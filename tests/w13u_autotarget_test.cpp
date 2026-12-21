// TechnoClass's scan helpers under GreatestThreat (wave 13b, upper range):
// the test of one object (CanAutoTargetObject), the candidate of one cell
// (TryAutoTargetObject) and the wall worth shooting at (WallTargetMargin).
// VERIFIES 0x6F7CA0
// VERIFIES 0x6F8960
// VERIFIES 0x6F8C10
//
// Expected values by hand from the disassembly. The threat of the enemy
// vehicle eight cells east is ThreatCoeffients' (worked out by hand in
// tests/w12u_technothreat_test.cpp with the same numbers): its answer 4 *
// 0.25 = 1, its special threat 0.5 * 3 = 1.5, the enemy house's 1000, my
// gun 2 * 0.75 = 1.5, its health 0.5 * 8 = 4, three cells beyond my range
// 3 * 16 = 48, plus 100000: 101056. The firers and targets are the
// recorders of tests/fakes.h: SelectWeapon answers 0, IsCloseEnough
// (slot 234) answers CloseEnough and records the target, GetHeight answers
// Height; the firer's GetFireErrorWithoutRange (slot 239) is answered by
// the test.
#include "w10a_world.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * theWorld = nullptr;

// A firer whose fire error (slot 239) the test answers.
class Gunner : public FakeUnit
{
public:
	int GetFireErrorWithoutRange(AbstractClass * target, int weaponIndex) override
	{
		++ErrorsAsked;
		LastErrorTarget = target;
		LastErrorWeapon = weaponIndex;
		return FireError;
	}
	int FireError = 0;
	int ErrorsAsked = 0;
	AbstractClass * LastErrorTarget = nullptr;
	int LastErrorWeapon = -1;
};

CoordStruct Center(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// The objects every test shares: never deleted.
struct Fixture
{
	Fixture()
	{
		me.ArrayIndex = 0;
		enemy.ArrayIndex = 1;
		me.Type = &country;
		enemy.Type = &country;
		me.EnemyHouseIndex = 1;
		houses[0] = &me;
		houses[1] = &enemy;

		// The firer's type: armor 2, one gun of 10 damage and 5 cells'
		// range whose warhead does 0.75 against armor 3.
		mine->Armor = 2;
		mine->Strength = 300;
		mine->GuardRange = 768;
		mine->Weapon[0].WeaponType = &gun;
		gun.Warhead = &gunHead;
		gun.Damage = 10;
		gun.Range = 1280;
		gunHead.Verses[3] = 0.75;

		// The targets' type: armor 3, strength 200, special threat 3, a
		// gun whose warhead does 0.25 against armor 2; a legal target.
		theirs->Armor = 3;
		theirs->Strength = 200;
		theirs->SpecialThreatValue = 3.0;
		theirs->LegalTarget = true;
		theirs->Weapon[0].WeaponType = &answer;
		answer.Warhead = &answerHead;
		answer.Range = 1280;
		answerHead.Verses[2] = 0.25;

		Rules().DumbMyEffectivenessCoefficient = 2.0;
		Rules().DumbTargetEffectivenessCoefficient = 4.0;
		Rules().DumbTargetSpecialThreatCoefficient = 0.5;
		Rules().DumbTargetStrengthCoefficient = 8.0;
		Rules().DumbTargetDistanceCoefficient = 16.0;
		Rules().EnemyHouseThreatBonus = 1000.0;
		Rules().ConditionRed = 0.25;
	}

	static RulesClass & Rules() { return *RulesClass::Instance; }

	HouseTypeClass country;
	HouseClass me;
	HouseClass enemy;
	HouseClass * houses[2] = {};
	UnitTypeClass * mine = new UnitTypeClass;
	UnitTypeClass * theirs = new UnitTypeClass;
	WeaponTypeClass gun;
	WarheadTypeClass gunHead;
	WeaponTypeClass answer;
	WarheadTypeClass answerHead;
};

Fixture * fx = nullptr;

// A live unit of `type` owned by `owner` at the centre of cell (x, y),
// guarding, on the map in the playfield, with health 100 (the estimate
// too).
void Ready(FakeUnit & unit, UnitTypeClass * type, HouseClass * owner, int x, int y)
{
	unit.Type = type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.Health = 100;
	unit.EstimatedHealth = 100;
	unit.InLimbo = false;
	unit.IsOnMap = true;
	unit.IsInPlayfield = true;
	unit.Height = 0;
	unit.Location = Center(x, y);
	unit.CurrentMission = Mission::Guard;
}

unsigned const Unit = 1u << 1; // the vehicles' class bit

// CanAutoTargetObject with no zone and no coordinates; `threat` gets the
// answer's threat.
bool Can(Gunner & me, FakeUnit & them, unsigned flags, int & threat, int wanted = -1, int zone = -1)
{
	static CoordStruct const zero{0, 0, 0};
	threat = -7;
	return me.CanAutoTargetObject(flags, static_cast<int>(Unit), wanted, &them, &threat, zone, &zero);
}

void TestCanAutoTarget()
{
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	FakeUnit them;
	Ready(them, fx->theirs, &fx->enemy, 10, 2);
	int threat = 0;

	Check("enemy vehicle", Can(me, them, 0, threat));
	CheckIs("enemy vehicle threat", threat, 101056);
	CheckIs("fire error asked", me.ErrorsAsked, 1);
	Check("fire error target and weapon", me.LastErrorTarget == &them && me.LastErrorWeapon == 0);

	// ILLEGAL refuses; OccupiableBuildings (and Capture, TechBuildings)
	// skip the question (a vehicle is no building: refused later).
	me.FireError = 5;
	Check("illegal", !Can(me, them, 0, threat));
	me.ErrorsAsked = 0;
	Check("occupiable: not asked", !Can(me, them, 0x8000, threat) && me.ErrorsAsked == 0);
	me.FireError = 6;
	Check("other fire error", Can(me, them, 0, threat));
	me.FireError = 0;

	// VHPScan Strong refuses a dead estimate; Normal halves it and
	// doubles at half strength (100 of 200) or below.
	them.EstimatedHealth = 0;
	fx->mine->VHPScan = 2;
	Check("strong scan, dead estimate", !Can(me, them, 0, threat));
	fx->mine->VHPScan = 1;
	Check("normal scan, dead estimate", Can(me, them, 0, threat) && threat == 50528);
	them.EstimatedHealth = 100;
	Check("normal scan, half strength", Can(me, them, 0, threat) && threat == 202112);
	them.EstimatedHealth = 101;
	Check("normal scan, above half", Can(me, them, 0, threat) && threat == 101056);
	them.EstimatedHealth = 100;
	fx->mine->VHPScan = 0;

	// The warhead against the target's armor 3: refused at or below the
	// float 0.02, not at the double 0.02 just above it.
	fx->gunHead.Verses[3] = static_cast<double>(0.02f);
	Check("verses 0.02f", !Can(me, them, 0, threat));
	fx->gunHead.Verses[3] = 0.02;
	Check("verses 0.02", Can(me, them, 0, threat));
	fx->gunHead.Verses[3] = 0.0;
	Check("verses 0", !Can(me, them, 0, threat));
	fx->gunHead.Verses[3] = 0.75;

	// LandTargeting 2: a target on the ground only on water.
	fx->mine->LandTargeting = 2;
	Check("land targeting 2, clear ground", !Can(me, them, 0, threat));
	theWorld->At(10, 2).Land = LandType::Water;
	Check("land targeting 2, water", Can(me, them, 0, threat));
	theWorld->At(10, 2).Land = LandType::Clear;
	them.Height = 300; // above two levels: not on the floor
	Check("land targeting 2, flying", Can(me, them, 0, threat));
	them.Height = 0;
	fx->mine->LandTargeting = 0;

	them.InLimbo = true;
	Check("in limbo", !Can(me, them, 0, threat));
	them.InLimbo = false;
	them.Health = 0;
	Check("no health", !Can(me, them, 0, threat));
	them.Health = 100;
	them.CloakState = 2;
	Check("cloaked, not sensed", !Can(me, them, 0, threat));
	them.CloakState = 1;
	Check("cloaking", Can(me, them, 0, threat));
	them.CloakState = 0;
	them.IsInPlayfield = false;
	Check("out of the playfield", !Can(me, them, 0, threat));
	them.IsInPlayfield = true;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].NoThreat = true;
	Check("no-threat mission", !Can(me, them, 0, threat));
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].NoThreat = false;
	them.Height = -21;
	Check("below -20", !Can(me, them, 0, threat));
	them.Height = -20;
	Check("at -20", Can(me, them, 0, threat));
	them.Height = 0;

	// The zone the map gives the target's cell, or another.
	int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{10, 2},
		static_cast<MovementZone>(fx->mine->MovementZone), false);
	Check("its zone", Can(me, them, 0, threat, -1, zone));
	Check("another zone", !Can(me, them, 0, threat, -1, zone + 1));
	// LIBRARY Delta4 TargetZoneScanType= (Phobos 0.4): another zone with
	// any, with inrange when a weapon reaches (IsCloseEnough).
	{
		CCINIClass ini;
		std::strcpy(fx->mine->ID, "W13UMINE");
		auto read = [&](Library::Id id, char const * scan) {
			ini.WriteString("W13UMINE", "TargetZoneScanType", scan);
			Library::Clear();
			Library::Select(id);
			Library::Delta4::Read_Zone_Keys(fx->mine, &ini);
		};
		read(Library::Id::Delta3, "any");
		Check("delta3 TargetZoneScanType=any not read: another zone", !Can(me, them, 0, threat, -1, zone + 1));
		read(Library::Id::Delta4, "any");
		Check("delta4 TargetZoneScanType=any: another zone", Can(me, them, 0, threat, -1, zone + 1));
		read(Library::Id::Delta4, "inrange");
		bool const close = me.CloseEnough;
		me.CloseEnough = false;
		Check("delta4 inrange, out of range: not another zone", !Can(me, them, 0, threat, -1, zone + 1));
		me.CloseEnough = true;
		Check("delta4 inrange, in range: another zone", Can(me, them, 0, threat, -1, zone + 1));
		me.CloseEnough = close;
		read(Library::Id::Delta4, "same");
		Check("delta4 same: not another zone", !Can(me, them, 0, threat, -1, zone + 1));
		Library::Clear();
		fx->mine->ID[0] = '\0';
	}

	// Allies: an armed vehicle leaves them alone; Berzerk and
	// AttackFriendlies do not ask. A healer vehicle takes a strange ally
	// (UnitClass: one that is not NonVehicle) whose health fraction is not
	// unknown_double_16F8.
	fx->me.Allies = 1u << 1;
	Check("ally", !Can(me, them, 0, threat));
	me.Berzerk = true;
	Check("ally, berserk", Can(me, them, 0, threat));
	me.Berzerk = false;
	fx->mine->AttackFriendlies = true;
	Check("ally, attack friendlies", Can(me, them, 0, threat));
	fx->mine->AttackFriendlies = false;
	// LIBRARY Delta6 [Weapon] AttackFriendlies= (Phobos 0.5): the weapon's
	// own over the type's.
	{
		std::strcpy(fx->gun.ID, "D6AFAGUN");
		CCINIClass ini;
		ini.WriteString("D6AFAGUN", "AttackFriendlies", "yes");
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Weapon_Type(&fx->gun, &ini);
		};
		read(Library::Id::Delta5);
		Check("delta5 ally: the weapon's AttackFriendlies not read", !Can(me, them, 0, threat));
		read(Library::Id::Delta6);
		Check("delta6 ally: the weapon's AttackFriendlies", Can(me, them, 0, threat));
		ini.WriteString("D6AFAGUN", "AttackFriendlies", "no");
		fx->mine->AttackFriendlies = true;
		read(Library::Id::Delta6);
		Check("delta6 ally: the weapon's no over the type's yes", !Can(me, them, 0, threat));
		fx->mine->AttackFriendlies = false;
		Library::Clear();
		fx->gun.ID[0] = '\0';
	}
	fx->gun.Damage = -10;
	Check("ally, healer vehicle against a vehicle", Can(me, them, 0, threat));
	fx->Rules().unknown_double_16F8 = 0.5;
	Check("ally, healer, at that health", !Can(me, them, 0, threat));
	fx->Rules().unknown_double_16F8 = 0.0;
	fx->theirs->NonVehicle = true;
	Check("ally, healer vehicle against a non-vehicle", !Can(me, them, 0, threat));
	fx->theirs->NonVehicle = false;
	fx->gun.Damage = 10;
	fx->me.Allies = 0;

	// Itself (asked as a berserker, past the allies; the gun does 0.75
	// against its own armor 2 for this case).
	me.Berzerk = true;
	fx->gunHead.Verses[2] = 0.75;
	int own = 0;
	static CoordStruct const zero{0, 0, 0};
	Check("itself", !me.CanAutoTargetObject(0, static_cast<int>(Unit), -1, &me, &own, -1, &zero));
	fx->gunHead.Verses[2] = 0.0;
	me.Berzerk = false;

	// Harvesters are immune when the scenario says so.
	fx->Rules().HarvesterUnit.AddItem(fx->theirs);
	Check("harvester, not immune", Can(me, them, 0, threat));
	ScenarioClass::Instance->SpecialFlags |= static_cast<unsigned>(ScenarioFlag::HarvesterImmune);
	Check("harvester immune", !Can(me, them, 0, threat));
	ScenarioClass::Instance->SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::HarvesterImmune);
	fx->Rules().HarvesterUnit.Clear();

	// The distance (2048 leptons): within, beyond; 0 asks the weapon's
	// reach when armed, else GuardRange (768).
	Check("wanted 2048", Can(me, them, 0, threat, 2048));
	Check("wanted 2047", !Can(me, them, 0, threat, 2047));
	me.CloseEnough = false;
	me.CloseEnoughAsked = 0;
	Check("wanted 0, armed, out of reach", !Can(me, them, 0, threat, 0) && me.CloseEnoughAsked == 1
		&& me.LastCloseEnoughTarget == &them && me.LastCloseEnoughWeapon == 0);
	me.CloseEnough = true;
	Check("wanted 0, armed, in reach", Can(me, them, 0, threat, 0));
	fx->mine->Weapon[0].WeaponType = nullptr;
	Check("wanted 0, unarmed, beyond guard range", !Can(me, them, 0, threat, 0));
	fx->mine->GuardRange = 2048;
	Check("wanted 0, unarmed, within guard range", Can(me, them, 0, threat, 0));
	fx->mine->GuardRange = 768;
	fx->mine->Weapon[0].WeaponType = &fx->gun;
	// Flying (500 leptons up, Z 1000): flat 2048; on the ground with Z 1000
	// sqrt(2048^2 + 1000^2) = 2279.1.
	them.Location.Z = 1000;
	them.Height = 500;
	Check("flying: flat distance", Can(me, them, 0, threat, 2100));
	them.Height = 0;
	Check("on the ground: full distance", !Can(me, them, 0, threat, 2100));
	Check("on the ground: 2279", Can(me, them, 0, threat, 2279));
	them.Location.Z = 0;

	// The player's own house (in a campaign: one in the player's
	// control) leaves unseen objects alone; in a multiplayer game the
	// player's house is CurrentPlayer (none here).
	fx->me.IsInPlayerControl = true;
	Check("unseen by the player", !Can(me, them, 0, threat));
	them.DiscoveredByCurrentPlayer = true;
	Check("discovered by the player", Can(me, them, 0, threat));
	them.DiscoveredByCurrentPlayer = false;
	them.IsOwnedByCurrentPlayer = true;
	Check("the player's own", Can(me, them, 0, threat));
	them.IsOwnedByCurrentPlayer = false;
	SessionClass::Instance.GameMode = 1;
	Check("unseen, multiplayer", Can(me, them, 0, threat));
	SessionClass::Instance.GameMode = 0;
	fx->me.IsInPlayerControl = false;

	// The class bits.
	int other = 0;
	Check("buildings only", !me.CanAutoTargetObject(0, 1 << 6, -1, &them, &other, -1, &zero));
	fx->theirs->LegalTarget = false;
	Check("not a legal target", !Can(me, them, 0, threat));
	fx->theirs->LegalTarget = true;

	// A passive country in a multiplayer game: only for a computer's
	// infantry against a building.
	SessionClass::Instance.GameMode = 1;
	fx->country.MultiplayPassive = true;
	Check("passive country", !Can(me, them, 0, threat));
	fx->country.MultiplayPassive = false;
	Check("active country", Can(me, them, 0, threat));
	SessionClass::Instance.GameMode = 0;
	fx->theirs->Insignificant = true;
	Check("insignificant", !Can(me, them, 0, threat));
	alignas(8) static unsigned char stand[64] = {};
	them.MindControlledBy = reinterpret_cast<TechnoClass *>(stand); // compared with null only
	Check("insignificant, mind-controlled", Can(me, them, 0, threat));
	them.MindControlledBy = nullptr;
	fx->theirs->Insignificant = false;

	// The kinds: Civilians never; the building kinds refuse a vehicle; Power
	// and Factories leave a vehicle's threat alone; Tiberium wants
	// Storage.
	Check("civilians", !Can(me, them, 0x100, threat));
	Check("capture", !Can(me, them, 0x200, threat));
	Check("power, a vehicle", Can(me, them, 0x800, threat) && threat == 101056);
	Check("factories, a vehicle", Can(me, them, 0x1000, threat) && threat == 101056);
	Check("tech buildings", !Can(me, them, 0x10000, threat));
	Check("base defense, a vehicle", !Can(me, them, 0x2000, threat));
	Check("tiberium, no storage", !Can(me, them, 0x40, threat));
	fx->theirs->Storage = 10;
	Check("tiberium, storage", Can(me, them, 0x40, threat));
	fx->theirs->Storage = 0;

	// Both on bridge cells: only on the same level.
	theWorld->At(2, 2).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	theWorld->At(10, 2).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	them.OnBridge = true;
	Check("bridge, other level", !Can(me, them, 0, threat));
	me.OnBridge = true;
	Check("bridge, same level", Can(me, them, 0, threat));
	me.OnBridge = false;
	them.OnBridge = false;
	theWorld->At(2, 2).Flags = 0;
	theWorld->At(10, 2).Flags = 0;

	// An all-to-hunt owner: 1 for a target of another house than its
	// enemy.
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	HouseClass::ArrayItems = fx->houses;
	fx->me.AllToHunt = true;
	Check("hunting its enemy", Can(me, them, 0, threat) && threat == 101056);
	fx->me.EnemyHouseIndex = 0;
	Check("hunting another house", Can(me, them, 0, threat) && threat == 1);
	fx->me.EnemyHouseIndex = 1;
	fx->me.AllToHunt = false;
	HouseClass::ArrayItems = savedHouses;

	// Suppressed by an allied building next to the target: half,
	// 101056 * 0.5 = 50528.
	LTRBStruct const savedBounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 16, 16};
	fx->Rules().FireSupress = 512;
	static FakeBuilding * const near = new FakeBuilding; // never deleted
	near->Owner = &fx->me;
	near->Location = Center(11, 2);
	theWorld->At(11, 2).FirstObject = near;
	Game::IsActive = true;
	fx->gun.Supress = true;
	Check("suppressed", Can(me, them, 0, threat) && threat == 50528);
	fx->gun.Supress = false;
	theWorld->At(11, 2).FirstObject = nullptr;
	MapClass::Instance.MapCoordBounds = savedBounds;
	// The UnitClass destructor is real (tests/fakes.h).
	RetireVehicle(them);
	RetireVehicle(me);
}

// TryAutoTargetObject over the objects of cell (10, 2).
bool Try(Gunner & me, CellStruct cell, TechnoClass *& found, int & threat, int zone = -1)
{
	found = reinterpret_cast<TechnoClass *>(&threat); // anything not null
	threat = -7;
	return me.TryAutoTargetObject(0, static_cast<int>(Unit), &cell, -1, &found, &threat, zone);
}

void Chain(CellClass & cell, std::initializer_list<ObjectClass *> objects, bool bridge = false)
{
	ObjectClass *& head = bridge ? cell.AltObject : cell.FirstObject;
	head = nullptr;
	ObjectClass * last = nullptr;
	for (ObjectClass * object : objects) {
		object->NextObject = nullptr;
		if (last == nullptr) {
			head = object;
		} else {
			last->NextObject = object;
		}
		last = object;
	}
}

void TestTryAutoTarget()
{
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	FakeUnit them;
	Ready(them, fx->theirs, &fx->enemy, 10, 2);
	FakeUnit ally;
	Ready(ally, fx->theirs, &fx->me, 10, 2);
	FakeObject rock(AbstractType::Terrain, &fx->enemy);
	CellClass & cell = theWorld->At(10, 2);
	CellStruct const at{10, 2};
	TechnoClass * found = nullptr;
	int threat = 0;

	Chain(cell, {});
	Check("empty cell", !Try(me, at, found, threat) && found == nullptr && threat == 0);
	Chain(cell, {&them});
	Check("an enemy", Try(me, at, found, threat) && found == &them && threat == 101056);
	Chain(cell, {&me});
	Check("only itself", !Try(me, at, found, threat) && found == nullptr && threat == 0);
	Chain(cell, {&ally, &them});
	Check("an ally, then an enemy", Try(me, at, found, threat) && found == &them);
	Chain(cell, {&them, &ally});
	Check("an enemy first", Try(me, at, found, threat) && found == &them);
	// None passes: the last techno walked is handed on; an ally ends it
	// there.
	Chain(cell, {&ally});
	Check("only an ally", !Try(me, at, found, threat) && found == &ally && threat == 0);
	Chain(cell, {&ally, &rock});
	Check("an ally, then a rock", !Try(me, at, found, threat) && found == nullptr);
	Chain(cell, {&ally, &me});
	Check("an ally, then itself", !Try(me, at, found, threat) && found == &ally);
	// Berzerk takes the ally (ThreatCoeffients without the enemy bonus:
	// 100056).
	me.Berzerk = true;
	Chain(cell, {&ally});
	Check("berserk: the ally", Try(me, at, found, threat) && found == &ally && threat == 100056);
	me.Berzerk = false;
	// The bridge's objects first.
	Chain(cell, {&ally});
	Chain(cell, {&them}, true);
	Check("the bridge's objects", Try(me, at, found, threat) && found == &them);
	cell.AltObject = nullptr;
	them.NextObject = nullptr;
	// Another zone: nothing, nothing walked.
	Chain(cell, {&them});
	int const zone = MapClass::Instance.GetMovementZoneType(at, static_cast<MovementZone>(fx->mine->MovementZone), true);
	Check("its zone", Try(me, at, found, threat, zone) && found == &them);
	Check("another zone", !Try(me, at, found, threat, zone + 1) && found == nullptr && threat == 0);
	Chain(cell, {});
	ally.NextObject = nullptr;
	me.NextObject = nullptr;
	rock.NextObject = nullptr;
	RetireVehicle(them);
	RetireVehicle(ally);
	RetireVehicle(me);
}

void TestWallTargetMargin()
{
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	HouseClass::ArrayItems = fx->houses;
	static OverlayTypeClass wall;
	wall.Wall = true;
	int const savedOverlays = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.AddItem(&wall);
	CellClass & cell = theWorld->At(4, 2);
	cell.OverlayTypeIndex = savedOverlays;
	cell.WallOwnerIndex = 1;
	fx->Rules().Difficulties[0].DestroyWalls = true;
	fx->gunHead.Wall = true;
	me.CloseEnough = true;
	CellStruct const at{4, 2};

	// 512 leptons from the middle of (2, 2) to the middle of (4, 2):
	// 1280 - 512.
	me.CloseEnoughAsked = 0;
	CheckIs("enemy wall in reach", me.WallTargetMargin(&at), 768);
	Check("reach asked for the cell with weapon 0", me.CloseEnoughAsked == 1 && me.LastCloseEnoughTarget == &cell
		&& me.LastCloseEnoughWeapon == 0);
	// Height counts: 100 up, sqrt(512^2 + 100^2) = 521.67.
	me.Location.Z = 100;
	CheckIs("from above", me.WallTargetMargin(&at), 759);
	me.Location.Z = 0;

	fx->me.IsHumanPlayer = true;
	CheckIs("human", me.WallTargetMargin(&at), 0);
	fx->me.IsHumanPlayer = false;
	fx->Rules().Difficulties[0].DestroyWalls = false;
	CheckIs("difficulty keeps walls", me.WallTargetMargin(&at), 0);
	fx->me.AIDifficulty = 1;
	fx->Rules().Difficulties[1].DestroyWalls = true;
	CheckIs("the house's difficulty", me.WallTargetMargin(&at), 768);
	fx->me.AIDifficulty = 0;
	fx->Rules().Difficulties[0].DestroyWalls = true;
	me.CloseEnough = false;
	CheckIs("out of reach", me.WallTargetMargin(&at), 0);
	me.CloseEnough = true;
	wall.Wall = false;
	CheckIs("not a wall", me.WallTargetMargin(&at), 0);
	wall.Wall = true;
	cell.OverlayTypeIndex = -1;
	CheckIs("no overlay", me.WallTargetMargin(&at), 0);
	cell.OverlayTypeIndex = savedOverlays;
	fx->gunHead.Wall = false;
	CheckIs("warhead leaves walls", me.WallTargetMargin(&at), 0);
	fx->gunHead.Wall = true;
	static BulletTypeClass shell;
	fx->gun.Projectile = &shell;
	CheckIs("projectile not AG", me.WallTargetMargin(&at), 0);
	shell.AG = true;
	CheckIs("projectile AG", me.WallTargetMargin(&at), 768);
	fx->gun.Projectile = nullptr;
	cell.WallOwnerIndex = -1;
	CheckIs("no wall owner", me.WallTargetMargin(&at), 0);
	cell.WallOwnerIndex = 0;
	CheckIs("own wall", me.WallTargetMargin(&at), 0);
	cell.WallOwnerIndex = 1;
	fx->me.Allies = 1u << 1;
	CheckIs("allied wall", me.WallTargetMargin(&at), 0);
	fx->me.Allies = 0;
	fx->mine->Weapon[0].WeaponType = nullptr;
	CheckIs("unarmed", me.WallTargetMargin(&at), 0);
	fx->mine->Weapon[0].WeaponType = &fx->gun;

	fx->gunHead.Wall = false;
	cell.OverlayTypeIndex = -1;
	cell.WallOwnerIndex = -1;
	OverlayTypeClass::Array.Count = savedOverlays;
	fx->Rules().Difficulties[0].DestroyWalls = false;
	fx->Rules().Difficulties[1].DestroyWalls = false;
	HouseClass::ArrayItems = savedHouses;
	RetireVehicle(me);
}

} // namespace

// LIBRARY Delta6 AutoTarget.NoThreatBuildings=, AutoTargetAI.
// NoThreatBuildings=, AttackNoThreatBuildings= (Phobos 0.5): whether a
// techno leaves an unarmed building alone (CanAutoTargetObject asks it in
// place of gamemd's "a human's house").
void TestNoThreatBuildings()
{
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	FakeUnit them;
	Ready(them, fx->theirs, &fx->enemy, 10, 2);
	std::strcpy(fx->gun.ID, "D6NTGUN");
	CCINIClass ini;
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Weapon_Type(&fx->gun, &ini);
	};
	read(Library::Id::Delta5);
	Check("delta5 no threat: a human's skips (gamemd)", Library::Delta6::Skips_No_Threat(&me, &them, true));
	Check("delta5 no threat: the computer's takes", !Library::Delta6::Skips_No_Threat(&me, &them, false));
	ini.WriteString("General", "AutoTarget.NoThreatBuildings", "yes");
	ini.WriteString("General", "AutoTargetAI.NoThreatBuildings", "no");
	read(Library::Id::Delta5);
	Check("delta5 no threat: the keys not read", Library::Delta6::Skips_No_Threat(&me, &them, true));
	read(Library::Id::Delta6);
	Check("delta6 no threat: AutoTarget.NoThreatBuildings=yes: a human's takes",
		!Library::Delta6::Skips_No_Threat(&me, &them, true));
	Check("delta6 no threat: AutoTargetAI.NoThreatBuildings=no: the computer's skips",
		Library::Delta6::Skips_No_Threat(&me, &them, false));
	ini.WriteString("D6NTGUN", "AttackNoThreatBuildings", "no");
	read(Library::Id::Delta6);
	Check("delta6 no threat: the weapon's no over [General]'s yes", Library::Delta6::Skips_No_Threat(&me, &them, true));
	ini.WriteString("D6NTGUN", "AttackNoThreatBuildings", "yes");
	read(Library::Id::Delta6);
	Check("delta6 no threat: the weapon's yes over [General]'s no", !Library::Delta6::Skips_No_Threat(&me, &them, false));
	Library::Clear();
	Check("not chosen: gamemd's", Library::Delta6::Skips_No_Threat(&me, &them, true)
		&& !Library::Delta6::Skips_No_Threat(&me, &them, false));
	fx->gun.ID[0] = '\0';
	// The UnitClass destructor is real (tests/fakes.h).
	RetireVehicle(them);
	RetireVehicle(me);
}

int main()
{
	static World world;
	theWorld = &world;
	static Fixture fixture;
	fx = &fixture;
	SessionClass::Instance.GameMode = 0;
	TestCanAutoTarget();
	TestTryAutoTarget();
	TestWallTargetMargin();
	TestNoThreatBuildings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
