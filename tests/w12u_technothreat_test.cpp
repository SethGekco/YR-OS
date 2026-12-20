// TechnoClass: the threat value of a target, the retaliation check, the
// fire suppression near allied buildings and the laser a weapon makes
// (wave 12b, upper range).
// VERIFIES 0x70CD10
// VERIFIES 0x7087C0
// VERIFIES 0x6F79A0
// VERIFIES 0x6FD210
//
// Expected values by hand from the pseudocode and the disassembly (the
// coefficients and distances are chosen so every product and sum is exact
// in a double). The firers and targets are the recorders of tests/fakes.h:
// SelectWeapon answers 0 and GetFLH the object's Location; the firer's
// GetFireErrorWithoutRange (slot 239) is answered by the test. The screen
// rise of a building's laser is worked out with a HeightToPixelFactor of
// 0.25 set for that case.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "laserdraw/laserdrawclass.h"
#include "mission/missioncontrolclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"
#include "library/library.h"
#include "library/delta6.h"
#include "ini/cciniclass.h"
#include "game/globals.h"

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

// An infantry firer whose fire error (slot 239) is always none.
class Sapper : public FakeInfantry
{
public:
	int GetFireErrorWithoutRange(AbstractClass *, int) override { return 0; }
};

// A building whose weapon fires from `Rise` leptons above its Location.
class Tower : public FakeBuilding
{
public:
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct) const override
	{
		LastFLHWeapon = weaponIndex;
		*result = CoordStruct{Location.X, Location.Y, Location.Z + Rise};
		return result;
	}
	int Rise = 0;
	mutable int LastFLHWeapon = -1;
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
		me.LaserColor = ColorStruct{201, 100, 51};

		// The firer's type: armor 2, one gun of 10 damage and 5 cells'
		// range whose warhead does 0.75 against armor 3.
		mine->Armor = 2;
		mine->Strength = 300;
		mine->CanRetaliate = true;
		mine->GuardRange = 768;
		mine->Weapon[0].WeaponType = &gun;
		gun.Warhead = &gunHead;
		gun.Damage = 10;
		gun.Range = 1280;
		gunHead.Verses[3] = 0.75;

		// The targets' type: armor 3, strength 200, special threat 3, a
		// gun whose warhead does 0.25 against armor 2.
		theirs->Armor = 3;
		theirs->Strength = 200;
		theirs->SpecialThreatValue = 3.0;
		theirs->Weapon[0].WeaponType = &answer;
		answer.Warhead = &answerHead;
		answer.Range = 1280;
		answerHead.Verses[2] = 0.25;

		yard.Armor = 3;
		artillery.Artillary = true;

		Rules().DumbMyEffectivenessCoefficient = 2.0;
		Rules().DumbTargetEffectivenessCoefficient = 4.0;
		Rules().DumbTargetSpecialThreatCoefficient = 0.5;
		Rules().DumbTargetStrengthCoefficient = 8.0;
		Rules().DumbTargetDistanceCoefficient = 16.0;
		Rules().EnemyHouseThreatBonus = 1000.0;
		Rules().PlayerReturnFire = false;
	}

	static RulesClass & Rules() { return *RulesClass::Instance; }

	HouseTypeClass country;
	HouseClass me;
	HouseClass enemy;
	UnitTypeClass * mine = new UnitTypeClass;
	UnitTypeClass * theirs = new UnitTypeClass;
	BuildingTypeClass yard;
	BuildingTypeClass artillery;
	WeaponTypeClass gun;
	WarheadTypeClass gunHead;
	WeaponTypeClass answer;
	WarheadTypeClass answerHead;
	TeamTypeClass teamType;
};

Fixture * fx = nullptr;

// A live unit of `type` owned by `owner` at the centre of cell (x, y),
// guarding, with health 100.
void Ready(FakeUnit & unit, UnitTypeClass * type, HouseClass * owner, int x, int y)
{
	unit.Type = type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.Health = 100;
	unit.InLimbo = false;
	unit.Location = Center(x, y);
	unit.CurrentMission = Mission::Guard;
}

void TestThreat()
{
	CoordStruct const zero{0, 0, 0};
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	FakeUnit them;
	Ready(them, fx->theirs, &fx->enemy, 10, 2);

	// Their answer 4 * 0.25 = 1; special 0.5 * 3 = 1.5; the enemy house's
	// bonus 1000; my gun 2 * 0.75 = 1.5; their health 0.5 * 8 = 4; 8 cells
	// away, 3 beyond my range, 3 * 16 = 48: 1056 above 100000.
	Check("threat exact", me.ThreatCoeffients(&them, &zero) == 101056.0);

	// A target aiming at the firer counts its answer against it: 1054.
	them.Target = &me;
	Check("threat aimed at me", me.ThreatCoeffients(&them, &zero) == 101054.0);
	them.Target = nullptr;

	// Not the enemy house: no bonus.
	fx->me.EnemyHouseIndex = -1;
	Check("threat no enemy house", me.ThreatCoeffients(&them, &zero) == 100056.0);
	fx->me.EnemyHouseIndex = 0;
	Check("threat other house", me.ThreatCoeffients(&them, &zero) == 100056.0);
	fx->me.EnemyHouseIndex = 1;

	// Within range: nothing for the distance.
	them.Location = Center(4, 2);
	Check("threat within range", me.ThreatCoeffients(&them, &zero) == 101008.0);
	them.Location = Center(10, 2);

	// A house with a threat node takes the firer type's coefficients (all
	// 1 here): 0.25 + 3 + 1000 + 0.75 + 0.5 + 3 = 1007.5.
	fx->me.HasThreatNode = true;
	fx->mine->MyEffectivenessCoefficient = 1.0;
	fx->mine->TargetEffectivenessCoefficient = 1.0;
	fx->mine->TargetSpecialThreatCoefficient = 1.0;
	fx->mine->TargetStrengthCoefficient = 1.0;
	fx->mine->TargetDistanceCoefficient = 1.0;
	Check("threat node coefficients", me.ThreatCoeffients(&them, &zero) == 101007.5);
	fx->me.HasThreatNode = false;

	// A position given: the distance to it is taken in leptons, not cells
	// (2048 - 5 = 2043 beyond, * 16 = 32688): 1008 + 32688.
	CoordStruct const here = me.Location;
	Check("threat from a position", me.ThreatCoeffients(&them, &here) == 133696.0);

	// No gun: nothing for my weapon, the guard range (3 cells) for the
	// distance: 1002.5 + 4 + 5 * 16 = 1086.5.
	fx->mine->Weapon[0].WeaponType = nullptr;
	Check("threat unarmed", me.ThreatCoeffients(&them, &zero) == 101086.5);
	fx->mine->Weapon[0].WeaponType = &fx->gun;

	// Their gun without a warhead: no answer, the rest stays: 1055.
	fx->answer.Warhead = nullptr;
	Check("threat no answer", me.ThreatCoeffients(&them, &zero) == 101055.0);
	fx->answer.Warhead = &fx->answerHead;

	// Not a techno: my weapon, the health and the distance only:
	// 1.5 + 4 + 48.
	FakeObject rock(AbstractType::Terrain, &fx->enemy);
	rock.TypePtr = fx->theirs;
	rock.Health = 100;
	rock.Location = Center(10, 2);
	Check("threat non-techno", me.ThreatCoeffients(&rock, &zero) == 100053.5);

	// No type: nothing at all.
	them.Type = nullptr;
	Check("threat no type", me.ThreatCoeffients(&them, &zero) == 0.0);
	them.Type = fx->theirs;

	// Library Delta 6 ExtraThreat.* (Phobos 0.5): [General]'s IsThreat=
	// 10; the firer's own InRange= 100, InRangeDistance= 2, Facing=
	// 1/1024, DistanceToLastTarget= 0.5.
	std::strncpy(fx->mine->ID, "D6TMINE", sizeof(fx->mine->ID) - 1);
	std::strncpy(fx->theirs->ID, "D6TTHEIRS", sizeof(fx->theirs->ID) - 1);
	CCINIClass ini;
	ini.WriteString("General", "ExtraThreat.IsThreat", "10");
	ini.WriteString("D6TMINE", "ExtraThreat.InRange", "100");
	ini.WriteString("D6TMINE", "ExtraThreatCoefficient.InRangeDistance", "2");
	ini.WriteString("D6TMINE", "ExtraThreatCoefficient.Facing", "0.0009765625");
	ini.WriteString("D6TMINE", "ExtraThreatCoefficient.DistanceToLastTarget", "0.5");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(fx->mine, &ini);
		Library::Read_Techno_Type(fx->theirs, &ini);
	};
	// Facing them as the game works the direction out (east comes out
	// one step short of 0x4000).
	DirStruct east{};
	me.GetTargetDirection(&east, &them);
	me.PrimaryFacing.SetCurrent(east);
	read(Library::Id::Delta5);
	Check("extra threat: Delta 5, none", me.ThreatCoeffients(&them, &zero) == 101056.0);
	read(Library::Id::Delta6);
	Check("extra threat: a threat, out of range, facing it: +10", me.ThreatCoeffients(&them, &zero) == 101066.0);
	me.PrimaryFacing.SetCurrent(DirStruct{static_cast<unsigned short>(east.Raw - 0x4000), 0});
	Check("extra threat: a quarter turn away, 16384 / 1024: +16", me.ThreatCoeffients(&them, &zero) == 101082.0);
	me.PrimaryFacing.SetCurrent(east);
	them.Location = Center(4, 2);
	Check("extra threat: in range, 2 cells: +10 +100 +4", me.ThreatCoeffients(&them, &zero) == 101122.0);
	them.Location = Center(10, 2);
	// The last target 4 cells from them.
	FakeUnit other;
	Ready(other, fx->theirs, &fx->enemy, 10, 6);
	me.Target = &other;
	Library::Delta6::Note_Last_Target(&me);
	me.Target = nullptr;
	Check("extra threat: last target 4 cells away: +2", me.ThreatCoeffients(&them, &zero) == 101068.0);
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = frame + 15;
	Check("extra threat: kept 15 frames", me.ThreatCoeffients(&them, &zero) == 101068.0);
	Unsorted::CurrentFrame = frame + 16;
	Check("extra threat: then gone", me.ThreatCoeffients(&them, &zero) == 101066.0);
	// Their gun without a warhead: no threat; AlwaysConsideredThreat=yes: one.
	fx->answer.Warhead = nullptr;
	Check("extra threat: no answer, no threat", me.ThreatCoeffients(&them, &zero) == 101055.0);
	ini.WriteString("D6TTHEIRS", "AlwaysConsideredThreat", "yes");
	read(Library::Id::Delta6);
	Check("extra threat: AlwaysConsideredThreat=yes", me.ThreatCoeffients(&them, &zero) == 101065.0);
	fx->answer.Warhead = &fx->answerHead;
	Library::Clear();
	Check("extra threat: not chosen, none", me.ThreatCoeffients(&them, &zero) == 101056.0);
	Unsorted::CurrentFrame = frame;
	me.PrimaryFacing.SetCurrent(DirStruct{0, 0});
	fx->mine->ID[0] = '\0';
	fx->theirs->ID[0] = '\0';
}

void TestRetaliate()
{
	SessionClass::Instance.GameMode = 0;
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	FakeUnit them;
	Ready(them, fx->theirs, &fx->enemy, 10, 2);
	FakeUnit other;
	Ready(other, fx->theirs, &fx->enemy, 4, 2);

	// A computer's armed unit without a target answers a hit.
	Check("retaliate", me.CanRetaliateToAttacker(&them, nullptr));
	CheckIs("retaliate asks fire error", me.ErrorsAsked, 1);
	Check("retaliate fire error target", me.LastErrorTarget == &them);
	CheckIs("retaliate fire error weapon", me.LastErrorWeapon, 0);

	Check("no attacker", !me.CanRetaliateToAttacker(nullptr, nullptr));
	fx->mine->CanRetaliate = false;
	Check("type cannot retaliate", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->mine->CanRetaliate = true;

	me.SlaveOwner = &other;
	Check("a slave", !me.CanRetaliateToAttacker(&them, nullptr));
	me.SlaveOwner = nullptr;

	// The managers are only compared with null here; each is taken back
	// before anything could read it.
	alignas(8) static unsigned char stand[64] = {};
	me.SlaveManager = reinterpret_cast<SlaveManagerClass *>(stand);
	Check("a slave master", !me.CanRetaliateToAttacker(&them, nullptr));
	me.SlaveManager = nullptr;
	me.SpawnManager = reinterpret_cast<SpawnManagerClass *>(stand);
	Check("a spawner", !me.CanRetaliateToAttacker(&them, nullptr));
	me.SpawnManager = nullptr;

	// Draining: only a human's unit answers.
	me.DrainTarget = &other;
	Check("draining computer", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->me.IsHumanPlayer = true;
	Check("draining human", me.CanRetaliateToAttacker(&them, nullptr));
	fx->me.IsHumanPlayer = false;
	me.DrainTarget = nullptr;

	{
		CaptureManagerClass manager(&me, 1, false);
		me.CaptureManager = &manager;
		Check("controller with room", me.CanRetaliateToAttacker(&them, nullptr));
		manager.MaxControlNodes = 0;
		Check("controller full", !me.CanRetaliateToAttacker(&them, nullptr));
		manager.InfiniteMindControl = true;
		Check("controller infinite", me.CanRetaliateToAttacker(&them, nullptr));
		me.CaptureManager = nullptr;
	}

	// A human's unit with a target of its own keeps it.
	fx->me.IsHumanPlayer = true;
	me.Target = &other;
	Check("human with target", !me.CanRetaliateToAttacker(&them, nullptr));
	me.Target = nullptr;
	fx->me.IsHumanPlayer = false;

	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Retaliate = false;
	Check("mission without retaliation", !me.CanRetaliateToAttacker(&them, nullptr));
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Retaliate = true;

	fx->me.Allies = 1u << 1;
	Check("allied attacker", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->me.Allies = 0;
	them.Disguised = true;
	Check("disguised attacker", !me.CanRetaliateToAttacker(&them, nullptr));
	them.Disguised = false;

	fx->gun.Damage = 0;
	Check("no damage", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->gun.AmbientDamage = 5;
	Check("ambient damage", me.CanRetaliateToAttacker(&them, nullptr));
	fx->gun.AmbientDamage = 0;
	fx->gun.Damage = 10;

	me.FireError = 5;
	Check("fire error illegal", !me.CanRetaliateToAttacker(&them, nullptr));
	me.FireError = 6;
	Check("fire error cant", !me.CanRetaliateToAttacker(&them, nullptr));
	me.FireError = 8;
	Check("fire error range", me.CanRetaliateToAttacker(&them, nullptr));
	me.FireError = 0;

	// A human's veteran or elite unit with the C4 ability leaves buildings
	// alone (the veteran's flag counts for the elite too).
	{
		static FakeBuilding * const building = new FakeBuilding;
		building->Type = &fx->yard;
		building->Owner = &fx->enemy;
		building->Location = Center(6, 2);
		fx->me.IsHumanPlayer = true;
		Check("human against building", me.CanRetaliateToAttacker(building, nullptr));
		fx->mine->VeteranAbilities.Flags[14] = true;
		Check("human veteran-ability rookie", me.CanRetaliateToAttacker(building, nullptr));
		me.Veterancy.Veterancy = 1.0f;
		Check("human veteran C4", !me.CanRetaliateToAttacker(building, nullptr));
		Check("human veteran C4 against unit", me.CanRetaliateToAttacker(&them, nullptr));
		me.Veterancy.Veterancy = 2.0f;
		Check("human elite veteran C4", !me.CanRetaliateToAttacker(building, nullptr));
		fx->mine->VeteranAbilities.Flags[14] = false;
		fx->mine->EliteAbilities.Flags[14] = true;
		Check("human elite C4", !me.CanRetaliateToAttacker(building, nullptr));
		me.Veterancy.Veterancy = 1.0f;
		Check("human veteran elite-only C4", me.CanRetaliateToAttacker(building, nullptr));
		me.Veterancy.Veterancy = 2.0f;
		fx->me.IsHumanPlayer = false;
		Check("computer elite C4", me.CanRetaliateToAttacker(building, nullptr));
		fx->mine->EliteAbilities.Flags[14] = false;
		me.Veterancy.Veterancy = 0.0f;

		// A human's infantry whose type plants C4 (InfantryTypeClass::C4,
		// +0xEC2) leaves buildings alone, but not units; without the flag
		// it answers the building (wave 13a: the field is declared).
		static InfantryTypeClass * const sappers = new InfantryTypeClass;
		sappers->CanRetaliate = true;
		sappers->Strength = 100;
		sappers->Weapon[0].WeaponType = &fx->gun;
		Sapper sapper;
		sapper.Type = sappers;
		sapper.Owner = &fx->me;
		sapper.IsAlive = true;
		sapper.Health = 100;
		sapper.InLimbo = false;
		sapper.Location = Center(3, 3);
		sapper.CurrentMission = Mission::Guard;
		fx->me.IsHumanPlayer = true;
		Check("human infantry against building", sapper.CanRetaliateToAttacker(building, nullptr));
		sappers->C4 = true;
		Check("human C4 infantry against building", !sapper.CanRetaliateToAttacker(building, nullptr));
		Check("human C4 infantry against unit", sapper.CanRetaliateToAttacker(&them, nullptr));
		fx->me.IsHumanPlayer = false;
		Check("computer C4 infantry against building", sapper.CanRetaliateToAttacker(building, nullptr));
		sappers->C4 = false;
	}

	// A human's unit that deploys into artillery holds its fire.
	fx->mine->DeploysInto = &fx->artillery;
	fx->me.IsHumanPlayer = true;
	Check("human artillery", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->artillery.Artillary = false;
	Check("human deployer", me.CanRetaliateToAttacker(&them, nullptr));
	fx->artillery.Artillary = true;
	fx->me.IsHumanPlayer = false;
	Check("computer artillery", me.CanRetaliateToAttacker(&them, nullptr));
	fx->mine->DeploysInto = nullptr;

	// Without PlayerReturnFire a human's unit answers only while guarding,
	// area guarding or patrolling.
	fx->me.IsHumanPlayer = true;
	me.CurrentMission = Mission::Hunt;
	Check("human hunting", !me.CanRetaliateToAttacker(&them, nullptr));
	me.CurrentMission = Mission::Area_Guard;
	Check("human area guard", me.CanRetaliateToAttacker(&them, nullptr));
	me.CurrentMission = Mission::Patrol;
	Check("human patrol", me.CanRetaliateToAttacker(&them, nullptr));
	me.CurrentMission = Mission::Hunt;
	Fixture::Rules().PlayerReturnFire = true;
	Check("human hunting, return fire", me.CanRetaliateToAttacker(&them, nullptr));
	Fixture::Rules().PlayerReturnFire = false;
	fx->me.IsHumanPlayer = false;
	Check("computer hunting", me.CanRetaliateToAttacker(&them, nullptr));
	me.CurrentMission = Mission::Guard;

	{
		TeamClass team;
		team.Type = &fx->teamType;
		me.Team = &team;
		Check("team member", me.CanRetaliateToAttacker(&them, nullptr));
		fx->teamType.Suicide = true;
		Check("suicide team member", !me.CanRetaliateToAttacker(&them, nullptr));
		fx->teamType.Suicide = false;
		me.Team = nullptr;
	}

	// A computer's unit keeps an object target worth less than the
	// attacker: 101008 (4 cells) against 101056 (10 cells).
	me.Target = &other;
	Check("computer target nearer", me.CanRetaliateToAttacker(&them, nullptr));
	me.Target = &them;
	Check("computer target farther", !me.CanRetaliateToAttacker(&other, nullptr));
	me.Target = &other;
	Check("computer same target", me.CanRetaliateToAttacker(&other, nullptr));
	me.Target = &theWorld->At(3, 3);
	Check("computer cell target", me.CanRetaliateToAttacker(&them, nullptr));
	me.Target = nullptr;
	{
		// Another attacker of the same worth (2 cells the other side):
		// gamemd answers it; LIBRARY Delta6 (Phobos 0.5's fix) keeps the
		// target; the target itself is still answered.
		FakeUnit twin;
		Ready(twin, fx->theirs, &fx->enemy, 0, 2);
		CoordStruct const zero{0, 0, 0};
		Check("twin: the same worth", me.ThreatCoeffients(&twin, &zero) == me.ThreatCoeffients(&other, &zero));
		me.Target = &other;
		Check("computer equal attacker", me.CanRetaliateToAttacker(&twin, nullptr));
		Library::Select(Library::Id::Delta6);
		Check("computer equal attacker, delta6: kept", !me.CanRetaliateToAttacker(&twin, nullptr));
		Check("computer same target, delta6", me.CanRetaliateToAttacker(&other, nullptr));
		Check("computer target nearer, delta6", me.CanRetaliateToAttacker(&them, nullptr));
		me.Target = &them;
		Check("computer target farther, delta6", !me.CanRetaliateToAttacker(&other, nullptr));
		me.Target = nullptr;
		Library::Clear();
	}

	me.ParasiteEatingMe = &them;
	Check("parasite inside", !me.CanRetaliateToAttacker(&them, nullptr));
	Check("parasite inside, other attacker", me.CanRetaliateToAttacker(&other, nullptr));
	me.ParasiteEatingMe = nullptr;

	// The warhead must do more than the float 0.01 against the attacker.
	fx->gunHead.Verses[3] = 0.0;
	Check("warhead useless", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->gunHead.Verses[3] = static_cast<double>(0.01f);
	Check("warhead at the float threshold", !me.CanRetaliateToAttacker(&them, nullptr));
	fx->gunHead.Verses[3] = 0.01;
	Check("warhead at the double 0.01", me.CanRetaliateToAttacker(&them, nullptr));
	fx->gunHead.Verses[3] = 0.75;
	fx->gun.Warhead = nullptr;
	Check("gun without warhead", me.CanRetaliateToAttacker(&them, nullptr));
	fx->gun.Warhead = &fx->gunHead;
}

// Places `building` (owned by `owner`) as the only object of cell (x, y).
FakeBuilding * Stand(HouseClass * owner, int x, int y)
{
	FakeBuilding * const building = new FakeBuilding;
	building->Owner = owner;
	building->Location = Center(x, y);
	theWorld->At(x, y).FirstObject = building;
	return building;
}

void TestSuppress()
{
	Gunner me;
	Ready(me, fx->mine, &fx->me, 8, 8);
	LTRBStruct const savedBounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 16, 16};
	Fixture::Rules().FireSupress = 768;

	static FakeBuilding * const near = Stand(&fx->me, 9, 8);     // ring 1
	static FakeBuilding * const corner = Stand(&fx->me, 6, 10);  // ring 2, a corner
	static FakeBuilding * const foreign = Stand(&fx->enemy, 7, 7);  // ring 1, not allied
	static FakeBuilding * const far = Stand(&fx->me, 11, 8);     // ring 3, not looked at
	Game::IsActive = true;
	(void)near;
	(void)corner;
	(void)foreign;
	(void)far;
	CellStruct cell{8, 8};

	Check("no suppressing weapon", me.ShouldSuppress(&cell) == 1.0);
	fx->gun.Supress = true;
	Check("two allied buildings", me.ShouldSuppress(&cell) == 0.25);
	fx->me.Allies = 1u << 1;
	Check("three allied buildings", me.ShouldSuppress(&cell) == 0.125);
	fx->me.Allies = 0;

	// One ring looked at for 512, none for 256.
	Fixture::Rules().FireSupress = 512;
	Check("one ring", me.ShouldSuppress(&cell) == 0.5);
	Fixture::Rules().FireSupress = 256;
	Check("no ring", me.ShouldSuppress(&cell) == 1.0);
	Fixture::Rules().FireSupress = 768;

	// Columns 9 and on are outside a map 9 cells wide.
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 9, 16};
	Check("bounded right", me.ShouldSuppress(&cell) == 0.5);
	// Rows 10 and on are outside a map 10 rows high.
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 16, 10};
	Check("bounded below", me.ShouldSuppress(&cell) == 0.5);
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 16, 16};

	// A building standing in two cells of the rings counts twice.
	theWorld->At(9, 9).FirstObject = near;
	Check("one building in two cells", me.ShouldSuppress(&cell) == 0.125);
	theWorld->At(9, 9).FirstObject = nullptr;

	// At the map's corner the cells off the map are passed over.
	CellStruct edge{0, 0};
	theWorld->At(1, 1).FirstObject = near;
	Check("map corner", me.ShouldSuppress(&edge) == 0.5);
	theWorld->At(1, 1).FirstObject = nullptr;

	// Out of a game no cell answers a building.
	Game::IsActive = false;
	Check("no game", me.ShouldSuppress(&cell) == 1.0);

	fx->gun.Supress = false;
	MapClass::Instance.MapCoordBounds = savedBounds;
	for (CellStruct const at : {CellStruct{9, 8}, CellStruct{6, 10}, CellStruct{7, 7}, CellStruct{11, 8}}) {
		theWorld->At(at.X, at.Y).FirstObject = nullptr;
	}
}

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

bool Same(ColorStruct const & left, ColorStruct const & right)
{
	return left.R == right.R && left.G == right.G && left.B == right.B;
}

void TestLaser()
{
	CoordStruct const zero{0, 0, 0};
	Gunner me;
	Ready(me, fx->mine, &fx->me, 2, 2);
	FakeUnit them;
	Ready(them, fx->theirs, &fx->enemy, 10, 2);
	WeaponTypeClass beam;
	beam.LaserDuration = 15;
	beam.LaserInnerColor = ColorStruct{10, 20, 30};
	beam.LaserOuterColor = ColorStruct{40, 50, 60};
	beam.LaserOuterSpread = ColorStruct{70, 80, 90};
	int const before = LaserDrawClass::Array.Count;

	LaserDrawClass * const laser = me.CreateLaser(&them, 0, &beam, zero);
	Check("laser made", laser != nullptr);
	if (laser == nullptr) {
		return;
	}
	CheckIs("laser listed", LaserDrawClass::Array.Count, before + 1);
	Check("laser last", LaserDrawClass::Array.Items[LaserDrawClass::Array.Count - 1] == laser);
	Check("laser source", Same(laser->Source, Center(2, 2)));
	Check("laser target", Same(laser->Target, Center(10, 2)));
	CheckIs("laser z", laser->ZAdjust, 0);
	CheckIs("laser byte", laser->field_40, 1);
	Check("laser inner", Same(laser->InnerColor, ColorStruct{10, 20, 30}));
	Check("laser outer", Same(laser->OuterColor, ColorStruct{40, 50, 60}));
	Check("laser spread", Same(laser->OuterSpread, ColorStruct{70, 80, 90}));
	CheckIs("laser duration", laser->Duration, 15);
	Check("laser no blink", !laser->Blinks);
	Check("laser fades", laser->Fades);
	Check("laser intensities", laser->StartIntensity == 1.0f && laser->EndIntensity == 0.0f);
	Check("laser not house colour", !laser->IsHouseColor);
	delete laser;
	CheckIs("laser unlisted", LaserDrawClass::Array.Count, before);

	// In the house's colour: the outer colour is half of it.
	beam.IsHouseColor = true;
	CoordStruct const from{1000, 2000, 300};
	LaserDrawClass * const house = me.CreateLaser(&them, 1, &beam, from);
	Check("house laser source", Same(house->Source, from));
	Check("house laser inner", Same(house->InnerColor, ColorStruct{201, 100, 51}));
	Check("house laser outer", Same(house->OuterColor, ColorStruct{100, 50, 25}));
	Check("house laser spread", Same(house->OuterSpread, ColorStruct{70, 80, 90}));
	Check("house laser flagged", house->IsHouseColor);
	delete house;
	beam.IsHouseColor = false;

	// At a cell: its centre on the ground. The duration byte is signed.
	beam.LaserDuration = static_cast<char>(0xC8);
	LaserDrawClass * const ground = me.CreateLaser(&theWorld->At(4, 5), 0, &beam, zero);
	Check("cell laser target", Same(ground->Target, Center(4, 5)));
	CheckIs("signed duration", ground->Duration, -56);
	delete ground;
	beam.LaserDuration = 15;

	// A building's beam starts as high above its drawn position as its
	// muzzle shows: muzzle (1280, 1280, 416) at screen row 150 - 104,
	// drawn position (1152, 1152, 0) at row 135.
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.25;
	static Tower * const tower = new Tower;
	tower->Owner = &fx->me;
	tower->Location = CoordStruct{1280, 1280, 0};
	tower->Rise = 416;
	LaserDrawClass * const high = tower->CreateLaser(&them, 1, &beam, zero);
	CheckIs("tower FLH weapon", tower->LastFLHWeapon, 1);
	Check("tower laser source", Same(high->Source, CoordStruct{1280, 1280, 416}));
	CheckIs("tower laser z", high->ZAdjust, -89);
	delete high;
	// A muzzle drawn below the building's position gives no adjustment.
	tower->Rise = 0;
	LaserDrawClass * const low = tower->CreateLaser(&them, 0, &beam, zero);
	CheckIs("tower low laser z", low->ZAdjust, 0);
	delete low;
	TacticalClass::HeightToPixelFactor = savedFactor;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	theWorld = &world;
	static Fixture fixture;
	fx = &fixture;
	TestThreat();
	TestRetaliate();
	TestSuppress();
	TestLaser();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
