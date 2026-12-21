// TechnoClass::ReceiveDamage and FireDeathWeapon: a techno hit, killed,
// driven berserk or kept alive on a C4 timer (wave 12b, upper range).
// VERIFIES 0x701900
// VERIFIES 0x70D690
//
// Expected values by hand from the disassembly. The victims are fakes
// whose iron curtain (slot 88), Scatter (slot 93), Override_Mission (slot
// 125), Reveal (slot 63), QueueMission (slot 122), IsArmed (slot 171) and
// fire error (slot 239) the test answers or records; ObjectClass's
// converted body (0x5F5390) takes the health. The death weapon's bullet
// comes from a registered COM class and goes off for real (0x4690B0,
// converted in wave 14a): its warhead is an ElectricAssault one aimed at
// a vehicle, so nothing is damaged, and the bright weapon's flash (red
// left out) marks where; an attached bomb's detonation (0x438720,
// real since wave 13b) is a real bomb stuck on a carrier in limbo, so
// going off only disarms it and frees the carrier. The world is the 16 x
// 16 one of wave 10a.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "radar/radareventclass.h"
#include "scenario/scenarioclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bomb/bombclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "spotlight/spotlightclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W10a;


namespace {

template<class Base>
class Victim : public Base
{
public:
	bool IsIronCurtained() const override { return Curtained; }
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterIgnoreMission = ignoreMission;
		LastScatterIgnoreDestination = ignoreDestination;
	}
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override
	{
		++Overrides;
		Overridden = mission;
		OverrideTarget = target;
		OverrideDestination = destination;
	}
	void Reveal() override { ++Reveals; }
	void QueueMission(Mission mission, bool start) override
	{
		++Queues;
		Queued = mission;
		(void)start;
	}
	bool IsArmed() const override { return Armed; }
	int GetFireErrorWithoutRange(AbstractClass *, int) override { return 0; }

	bool Curtained = false;
	bool Armed = false;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterIgnoreMission = false;
	bool LastScatterIgnoreDestination = true;
	int Overrides = 0;
	Mission Overridden = Mission::None;
	AbstractClass * OverrideTarget = nullptr;
	AbstractClass * OverrideDestination = nullptr;
	int Reveals = 0;
	int Queues = 0;
	Mission Queued = Mission::None;
};

using Tank = Victim<FakeUnit>;
using Depot = Victim<FakeBuilding>;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

CoordStruct Center(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

struct Fixture
{
	Fixture()
	{
		country.ArmorUnitsMult = 2.0f;
		me.Type = &country;
		them.Type = &country;
		me.ArrayIndex = 0;
		them.ArrayIndex = 1;
		tank->Strength = 200;
		tank->Cost = 800;
		depot->Strength = 300;
		for (double & verses : warhead->Verses) {
			verses = 1.0;
		}
		warhead->AffectsAllies = true;
		RulesClass & rules = *RulesClass::Instance;
		rules.MaxDamage = 10000;
		rules.ConditionYellow = 0.5;
		rules.ConditionRed = 0.25;
		rules.VeteranArmor = 1.5;
		rules.RadarCombatFlashTime = 30;
		// The guard mission neither scatters nor retaliates unless a case
		// says so.
		MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
		guard.Scatter = false;
		guard.Retaliate = false;
	}
	HouseTypeClass country;
	HouseClass me;
	HouseClass them;
	UnitTypeClass * tank = new UnitTypeClass;
	BuildingTypeClass * depot = new BuildingTypeClass;
	WarheadTypeClass * warhead = new WarheadTypeClass;
};

Fixture * fx = nullptr;

template<class T>
void Ready(T & victim, int health)
{
	victim.Owner = &fx->me;
	victim.Health = health;
	victim.IsAlive = true;
	victim.InLimbo = false;
	victim.Location = Center(5, 5);
	victim.CurrentMission = Mission::Guard;
	if constexpr (std::is_same_v<T, Depot>) {
		victim.Type = fx->depot;
	} else {
		victim.Type = fx->tank;
	}
}

void Ready(FakeUnit & attacker, HouseClass * owner)
{
	attacker.Owner = owner;
	attacker.Type = fx->tank;
	attacker.Health = 200;
	attacker.IsAlive = true;
	attacker.InLimbo = false;
	attacker.Location = Center(9, 9);
}

DamageState Hit(TechnoClass & victim, int & damage, bool ignoreDefenses, ObjectClass * attacker = nullptr,
	WarheadTypeClass * warhead = nullptr, HouseClass * attackingHouse = nullptr, int distance = 0)
{
	return victim.TechnoClass::ReceiveDamage(&damage, distance, warhead != nullptr ? warhead : fx->warhead, attacker,
		ignoreDefenses, false, attackingHouse);
}

void TestArmor()
{
	Tank victim;
	Ready(victim, 200);
	victim.ArmorMultiplier = 1.25;
	// 50 / (2.0 x 1.25) = 20.
	int damage = 50;
	DamageState state = Hit(victim, damage, false);
	Check("armor: divided by the country's and its own", state == DamageState::Unchanged && damage == 20
		&& victim.Health == 180);
	Check("armor: the radar flash runs", victim.RadarFlashTimer.StartTime == 100 && victim.RadarFlashTimer.TimeLeft == 30);
	Check("armor: revealed, nobody answered", victim.Reveals == 1 && victim.Overrides == 0 && victim.Scatters == 0);
	// A veteran with STRONGER: 20 / 1.5 = 13.
	victim.Veterancy.Veterancy = 1.0f;
	fx->tank->VeteranAbilities.Flags[1] = true;
	damage = 50;
	Hit(victim, damage, false);
	Check("armor: STRONGER divides by VeteranArmor", damage == 13 && victim.Health == 167);
	// 1 / 2.5 and / 1.5 is 0: at least 1.
	damage = 1;
	Hit(victim, damage, false);
	Check("armor: at least 1", damage == 1 && victim.Health == 166);
	fx->tank->VeteranAbilities.Flags[1] = false;
	victim.Veterancy.Veterancy = 0.0f;
	// The warhead's Verses after (ObjectClass): 20 x 0.5.
	fx->warhead->Verses[0] = 0.5;
	damage = 50;
	Hit(victim, damage, false);
	Check("armor: then the warhead against the armor", damage == 10 && victim.Health == 156);
	fx->warhead->Verses[0] = 1.0;
	// Defenses ignored: as it comes.
	damage = 50;
	Hit(victim, damage, true);
	Check("armor: ignored", damage == 50 && victim.Health == 106);
}

void TestTypeImmune()
{
	Tank victim;
	Ready(victim, 200);
	fx->tank->TypeImmune = true;
	FakeUnit twin;
	Ready(twin, &fx->me);
	int damage = 50;
	DamageState state = Hit(victim, damage, false, &twin);
	Check("type immune: its own kind of its own house", state == DamageState::Unaffected && damage == 25
		&& victim.Health == 200 && victim.Reveals == 0);
	damage = 50;
	Hit(victim, damage, true, &twin);
	Check("type immune: not with the defenses ignored", damage == 50 && victim.Health == 150);
	// Another house: hit, and the owner's anger at it grows by the share of
	// Strength times the cost (25 / 200 x 800).
	victim.Health = 200;
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	fx->me.AngerNodes.AddItem(AngerStruct{&fx->them, 0});
	damage = 50;
	state = Hit(victim, damage, false, &enemy);
	Check("type immune: another house's hits", state == DamageState::Unchanged && damage == 25 && victim.Health == 175);
	Check("anger: the share of the cost", fx->me.AngerNodes.Items[0].AngerLevel == 100 && fx->me.EnemyHouseIndex == 1);
	Check("attacked: by an enemy", victim.HasBeenAttacked);
	fx->me.AngerNodes.Clear();
	fx->me.EnemyHouseIndex = -1;
	fx->tank->TypeImmune = false;
}

void TestCurtainAndWarp()
{
	Tank victim;
	Ready(victim, 200);
	victim.Curtained = true;
	int const spots = SpotlightClass::Array.Count;
	// 50 / 2 = 25; the flash is for 50 (50 << 6 >> 8 = 12, at least 21).
	int damage = 50;
	DamageState state = Hit(victim, damage, false);
	Check("curtain: nothing taken", state == DamageState::Unaffected && damage == 0 && victim.Health == 200);
	Check("curtain: a flash at the victim", SpotlightClass::Array.Count == spots + 1
		&& Same(SpotlightClass::Array.Items[spots]->Coords, victim.Location) && SpotlightClass::Array.Items[spots]->Size == 21
		&& SpotlightClass::Array.Items[spots]->DisableFlags == 1);
	victim.ForceShielded = 1;
	damage = 50;
	Hit(victim, damage, false);
	Check("curtain: a force shield's flash flags", SpotlightClass::Array.Count == spots + 2
		&& SpotlightClass::Array.Items[spots + 1]->DisableFlags == 6);
	while (SpotlightClass::Array.Count > spots) {
		delete SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1];
	}
	// Healing and ignored defenses get through.
	victim.Health = 150;
	damage = -30;
	state = Hit(victim, damage, false);
	Check("curtain: healing gets through", state == DamageState::Unaffected && victim.Health == 180
		&& SpotlightClass::Array.Count == spots);
	damage = 30;
	Hit(victim, damage, true);
	Check("curtain: ignored", victim.Health == 150 && SpotlightClass::Array.Count == spots);
	victim.Curtained = false;

	victim.BeingWarpedOut = true;
	damage = 50;
	state = Hit(victim, damage, false);
	Check("warp: nothing taken", state == DamageState::Unaffected && damage == 0 && victim.Health == 150);
	damage = 50;
	Hit(victim, damage, true);
	Check("warp: ignored", victim.Health == 100);
}

void TestReadiness()
{
	Tank victim;
	Ready(victim, 200);
	fx->tank->DamageReducesReadiness = true;
	fx->tank->ReadinessReductionMultiplier = 2.0f;
	fx->tank->Ammo = 10;
	fx->tank->Reload = 30;
	fx->tank->EmptyReload = 90;
	victim.Ammo = 10;
	// 10 - 10 x 2 x 50 / 200 = 5, reloading.
	int damage = 50;
	Hit(victim, damage, true);
	Check("readiness: ammunition lost", victim.Ammo == 5 && victim.ReloadTimer.StartTime == 100
		&& victim.ReloadTimer.TimeLeft == 30 && victim.Health == 150);
	// 5 - 10 is below 0: none left, the empty reload.
	damage = 100;
	DamageState const state = Hit(victim, damage, true);
	Check("readiness: none left", victim.Ammo == 0 && victim.ReloadTimer.TimeLeft == 90);
	Check("readiness: below half, yellow", state == DamageState::NowYellow && victim.Health == 50);
	fx->tank->DamageReducesReadiness = false;
	fx->tank->Ammo = 0;
}

void TestImmunities()
{
	Tank victim;
	Ready(victim, 200);
	WarheadTypeClass & warhead = *fx->warhead;
	struct Case
	{
		char const * Name;
		bool & Warhead;
		bool & Immune;
	} const cases[] = {
		{"immune: radiation", warhead.Radiation, fx->tank->ImmuneToRadiation},
		{"immune: psychic damage", warhead.PsychicDamage, fx->tank->ImmuneToPsionicWeapons},
		{"immune: poison", warhead.Poison, fx->tank->ImmuneToPoison},
	};
	for (Case const & c : cases) {
		c.Warhead = true;
		c.Immune = true;
		int damage = 40;
		DamageState const state = Hit(victim, damage, true);
		bool const spared = state == DamageState::Unaffected && damage == 0 && victim.Health == 200;
		c.Immune = false;
		damage = 40;
		Hit(victim, damage, true);
		Check(c.Name, spared && victim.Health == 160);
		c.Warhead = false;
		victim.Health = 200;
	}
	// Without AffectsAllies an ally's weapon does nothing.
	warhead.AffectsAllies = false;
	FakeUnit friendly;
	Ready(friendly, &fx->me);
	int damage = 40;
	DamageState state = Hit(victim, damage, true, &friendly);
	Check("allies: unaffected", state == DamageState::Unaffected && damage == 0 && victim.Health == 200);
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	damage = 40;
	state = Hit(victim, damage, true, &enemy);
	Check("allies: an enemy's hits", state == DamageState::Unchanged && victim.Health == 160);
	warhead.AffectsAllies = true;
}

void TestBerserk()
{
	Tank victim;
	Ready(victim, 200);
	WarheadTypeClass * const psychic = new WarheadTypeClass;
	psychic->Psychedelic = true;
	psychic->AffectsAllies = true;
	psychic->Verses[0] = 0.5;
	// The damage through the warhead (40 x 0.5) is the duration.
	int damage = 40;
	DamageState state = Hit(victim, damage, true, nullptr, psychic, &fx->them);
	Check("berserk: driven", state == DamageState::Unchanged && damage == 20 && victim.Berzerk
		&& victim.BerzerkDurationLeft == 20 && victim.Health == 200);
	Check("berserk: target dropped, hunting", victim.TargetsSet == 1 && victim.LastTargetSet == nullptr
		&& victim.Queues == 1 && victim.Queued == Mission::Hunt);
	damage = 60;
	Hit(victim, damage, true, nullptr, psychic, &fx->them);
	Check("berserk: again, only the duration", victim.BerzerkDurationLeft == 30 && victim.TargetsSet == 1
		&& victim.Queues == 1);
	// An allied house, a psionics-immune type: unaffected, damage kept.
	damage = 40;
	state = Hit(victim, damage, true, nullptr, psychic, &fx->me);
	Check("berserk: an ally's", state == DamageState::Unaffected && damage == 40 && victim.BerzerkDurationLeft == 30);
	fx->tank->ImmuneToPsionics = true;
	Tank calm;
	Ready(calm, 200);
	damage = 40;
	state = Hit(calm, damage, true, nullptr, psychic, &fx->them);
	Check("berserk: immune", state == DamageState::Unaffected && damage == 40 && !calm.Berzerk);
	fx->tank->ImmuneToPsionics = false;
	// No house: driven.
	damage = 40;
	state = Hit(calm, damage, true, nullptr, psychic, nullptr);
	Check("berserk: no house", state == DamageState::Unchanged && calm.Berzerk && calm.BerzerkDurationLeft == 20);
	// Defenses not ignored: the armor first (40 / 2), then the warhead.
	Tank third;
	Ready(third, 200);
	damage = 40;
	Hit(third, damage, false, nullptr, psychic, &fx->them);
	Check("berserk: through the armor", third.BerzerkDurationLeft == 10);
	// A building is never driven.
	Depot depot;
	Ready(depot, 300);
	damage = 40;
	state = Hit(depot, damage, true, nullptr, psychic, &fx->them);
	Check("berserk: not a building", state == DamageState::Unaffected && !depot.Berzerk && depot.Health == 300);
	// LIBRARY Delta6 [CombatDamage] AllowBerzerkOnAllies=yes (Phobos 0.5):
	// an ally's drives as well.
	CCINIClass ini;
	ini.WriteString("CombatDamage", "AllowBerzerkOnAllies", "yes");
	Tank fourth;
	Ready(fourth, 200);
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	Library::Read_General(&ini);
	damage = 40;
	state = Hit(fourth, damage, true, nullptr, psychic, &fx->me);
	Check("berserk: Delta5, an ally's still unaffected", state == DamageState::Unaffected && !fourth.Berzerk);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&ini);
	damage = 40;
	state = Hit(fourth, damage, true, nullptr, psychic, &fx->me);
	Check("berserk: AllowBerzerkOnAllies=yes, an ally's drives", state == DamageState::Unchanged && fourth.Berzerk
		&& fourth.BerzerkDurationLeft == 20 && fourth.Health == 200);
	Library::Clear();

	// LIBRARY Delta6 Psychedelic.StackingMode= (Phobos 0.5): 30 frames
	// left, a hit of 20.
	std::strcpy(psychic->ID, "W12UPSY");
	CCINIClass modes;
	auto stacked = [&](Library::Id id, char const * general, char const * own, bool berzerk) {
		modes.WriteString("CombatDamage", "Psychedelic.StackingMode", general);
		modes.WriteString("W12UPSY", "Psychedelic.StackingMode", own);
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&modes);
		Library::Read_Warhead_Type(psychic, &modes);
		Tank mad;
		Ready(mad, 200);
		mad.Berzerk = berzerk;
		mad.BerzerkDurationLeft = berzerk ? 30 : 0;
		int hit = 40;
		Hit(mad, hit, true, nullptr, psychic, &fx->them);
		return mad.BerzerkDurationLeft;
	};
	CheckIs("delta5 [CombatDamage] add: gamemd's override", stacked(Library::Id::Delta5, "add", "", true), 20);
	CheckIs("delta6 override", stacked(Library::Id::Delta6, "override", "", true), 20);
	CheckIs("delta6 add", stacked(Library::Id::Delta6, "add", "", true), 50);
	CheckIs("delta6 the warhead's max over it", stacked(Library::Id::Delta6, "add", "max", true), 30);
	CheckIs("delta6 min", stacked(Library::Id::Delta6, "min", "", true), 20);
	CheckIs("delta6 setifzero, berzerk: kept", stacked(Library::Id::Delta6, "setifzero", "", true), 30);
	CheckIs("delta6 setifzero, calm: set", stacked(Library::Id::Delta6, "setifzero", "", false), 20);
	CheckIs("delta6 subtract", stacked(Library::Id::Delta6, "subtract", "", true), 10);
	CheckIs("delta6 multiply", stacked(Library::Id::Delta6, "multiply", "", true), 600);
	CheckIs("delta6 divide", stacked(Library::Id::Delta6, "divide", "", true), 1);
	CheckIs("delta6 subtract, calm: the new one", stacked(Library::Id::Delta6, "subtract", "", false), 20);
	CheckIs("delta6 an unknown name: override", stacked(Library::Id::Delta6, "sideways", "", true), 20);
	Library::Clear();
	psychic->ID[0] = '\0';
}

// The death weapon's detonations: the flashes BulletClass::Detonate
// (0x4690B0) leaves, one per bright bullet that went off (taken off
// SpotlightClass::Array as they are counted).
struct Seams
{
	Seams() : Before(SpotlightClass::Array.Count) {}
	~Seams() { Take(); }
	// The flashes made since the last call; the last one's place.
	void Take()
	{
		while (SpotlightClass::Array.Count > Before) {
			SpotlightClass * const spot = SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1];
			if (Detonations == Taken) {
				At = spot->Coords;
				Flags = spot->DisableFlags;
			}
			++Detonations;
			delete spot;
		}
		Taken = Detonations;
	}
	int Before;
	int Detonations = 0;
	int Taken = 0;
	CoordStruct At{};
	unsigned Flags = 0;
};

// A live bomb stuck on `carrier`, an object in limbo: going off
// (0x438720) disarms it (Harmless, no target) and takes it off the
// carrier without damaging anything.
void Arm(BombClass & bomb, FakeUnit & carrier)
{
	carrier.InLimbo = true;
	carrier.AttachedBomb = &bomb;
	carrier.BombVisible = true;
	bomb.Target = &carrier;
	bomb.Harmless = false;
}

bool WentOff(BombClass const & bomb, FakeUnit const & carrier)
{
	return bomb.Harmless && bomb.Target == nullptr && carrier.AttachedBomb == nullptr && !carrier.BombVisible;
}

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
FakeBullet * nextBullet = nullptr;
int bulletsMade = 0;

long MakeBullet(ClassID const &, void ** out)
{
	++bulletsMade;
	*out = static_cast<BulletClass *>(nextBullet);
	return 0;
}

// LIBRARY Delta6 AffectsBelowPercent=, AffectsAbovePercent=,
// AffectsVeterancy= (Phobos 0.5): a warhead held off a techno.
void TestWarheadConditions()
{
	WarheadTypeClass * const finish = new WarheadTypeClass("D6WFINISH"); // kept
	CCINIClass ini;
	ini.WriteString("D6WFINISH", "AffectsBelowPercent", "50%");
	ini.WriteString("D6WFINISH", "AffectsAbovePercent", "0.1");
	ini.WriteString("D6WFINISH", "AffectsVeterancy", "rookie, veteran");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(finish, &ini);
	};
	Tank victim;
	Ready(victim, 200);
	read(Library::Id::Delta5);
	int damage = 10;
	DamageState state = Hit(victim, damage, true, nullptr, finish, &fx->them);
	Check("Delta5: at full health, hurt", state == DamageState::Unchanged && victim.Health == 190);
	read(Library::Id::Delta6);
	damage = 10;
	state = Hit(victim, damage, true, nullptr, finish, &fx->them);
	Check("AffectsBelowPercent=50%: above half, unaffected", state == DamageState::Unaffected && damage == 0
		&& victim.Health == 190);
	victim.Health = 100;
	damage = 10;
	state = Hit(victim, damage, true, nullptr, finish, &fx->them);
	Check("at half: hurt", state != DamageState::Unaffected && victim.Health == 90);
	victim.Health = 20;
	damage = 5;
	state = Hit(victim, damage, true, nullptr, finish, &fx->them);
	Check("AffectsAbovePercent=0.1: at a tenth, unaffected", state == DamageState::Unaffected && victim.Health == 20);
	victim.Health = 60;
	victim.Veterancy.Veterancy = 2.0f;
	damage = 10;
	state = Hit(victim, damage, true, nullptr, finish, &fx->them);
	Check("AffectsVeterancy= without elite: an elite unaffected", state == DamageState::Unaffected
		&& victim.Health == 60);
	victim.Veterancy.Veterancy = 1.0f;
	damage = 10;
	state = Hit(victim, damage, true, nullptr, finish, &fx->them);
	Check("a veteran: hurt", state != DamageState::Unaffected && victim.Health == 50);
	victim.Veterancy.Veterancy = 0.0f;
	Library::Clear();
}

// LIBRARY Delta6 damage multipliers (Phobos 0.5): before the armour (the
// country's 2.0 halves what is left).
void TestDamageMultipliers()
{
	WarheadTypeClass * const plain = new WarheadTypeClass("D6DMPLAIN"); // kept
	WarheadTypeClass * const heavy = new WarheadTypeClass("D6DMHEAVY"); // kept
	WarheadTypeClass * const gentle = new WarheadTypeClass("D6DMGENTLE"); // kept
	WarheadTypeClass * const health = new WarheadTypeClass("D6DMHEALTH"); // kept
	for (WarheadTypeClass * const warhead : {plain, heavy, gentle, health}) {
		for (double & verses : warhead->Verses) {
			verses = 1.0;
		}
		warhead->AffectsAllies = true;
	}
	CCINIClass ini;
	ini.WriteString("CombatDamage", "DamageOwnerMultiplier", "0.5");
	ini.WriteString("CombatDamage", "DamageAlliesMultiplier", "2.0");
	ini.WriteString("CombatDamage", "DamageEnemiesMultiplier", "1.5");
	ini.WriteString("CombatDamage", "DamageOwnerMultiplier.NotAffectsEnemies", "0.0");
	ini.WriteString("CombatDamage", "DamageOwnerMultiplier.Berzerk", "4.0");
	ini.WriteString("D6DMHEAVY", "DamageEnemiesMultiplier", "3");
	ini.WriteString("D6DMGENTLE", "AffectsEnemies", "no");
	ini.WriteString("D6DMHEALTH", "DamageTargetHealthMultiplier", "1.0");
	ini.WriteString("D6DMHEALTH", "DamageSourceHealthMultiplier", "2.0");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (WarheadTypeClass * const warhead : {plain, heavy, gentle, health}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	HouseClass & friendly = *new HouseClass; // kept
	friendly.Type = &fx->country;
	friendly.ArrayIndex = 2;
	friendly.Allies = 1u << 0;
	Tank victim;
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	FakeUnit own;
	Ready(own, &fx->me);
	FakeUnit ally;
	Ready(ally, &friendly);
	auto hit = [&](ObjectClass * attacker, WarheadTypeClass * warhead, int amount, HouseClass * house = nullptr) {
		Ready(victim, 200);
		int damage = amount;
		Hit(victim, damage, false, attacker, warhead, house);
		return damage;
	};

	read(Library::Id::Delta5);
	CheckIs("delta5: not read", hit(&enemy, plain, 100), 50);
	read(Library::Id::Delta6);
	CheckIs("delta6: an enemy's, 1.5", hit(&enemy, plain, 100), 75);
	CheckIs("delta6: the owner's, 0.5", hit(&own, plain, 100), 25);
	CheckIs("delta6: an ally's, 2.0", hit(&ally, plain, 100), 100);
	CheckIs("delta6: the house alone, an enemy's", hit(nullptr, plain, 100, &fx->them), 75);
	CheckIs("delta6: no house: 1.0", hit(nullptr, plain, 100), 50);
	CheckIs("delta6: the warhead's own 3 for enemies", hit(&enemy, heavy, 100), 150);
	CheckIs("delta6: ... the owner's still [CombatDamage]'s", hit(&own, heavy, 100), 25);
	Ready(victim, 200);
	int damage = 100;
	DamageState const state = Hit(victim, damage, false, &own, gentle);
	Check("delta6: AffectsEnemies=no: the owner's .NotAffectsEnemies= 0, nothing",
		state == DamageState::Unaffected && damage == 0 && victim.Health == 200);
	CheckIs("delta6: ... an ally's: the base 2.0 (no .NotAffectsEnemies=)", hit(&ally, gentle, 100), 100);
	own.Berzerk = true;
	CheckIs("delta6: a berserk firer: the owner's .Berzerk= 4", hit(&own, plain, 40), 80);
	own.Berzerk = false;
	victim.Health = 100;
	enemy.Health = 100;
	{
		int amount = 40;
		victim.Owner = &fx->me;
		Hit(victim, amount, false, &enemy, health);
		// 1.5 + 0.5 x 2.0 (the firer at half) + 0.5 x 1.0 (the target at
		// half) = 3.0: 120, halved 60.
		Check("delta6: the health terms added", amount == 60 && victim.Health == 40);
	}
	enemy.Health = 200;
	{
		Ready(victim, 200);
		int amount = 100;
		Hit(victim, amount, true, &enemy, plain);
		Check("delta6: defences ignored: as it comes", amount == 100 && victim.Health == 100);
	}
	CheckIs("delta6: 0 as it came: gamemd's 1 at least", hit(&enemy, plain, 0), 1);
	Library::Clear();
	Ready(victim, 200);
}

// LIBRARY Delta6 CombatAlert= (Phobos 0.5): the player's techno hurt
// raises a radar event; the frames between alerts, the view, an ally's
// damage and the warhead hold it back.
void TestCombatAlert()
{
	WarheadTypeClass * const quiet = new WarheadTypeClass("D6CAQUIET"); // kept
	for (double & verses : quiet->Verses) {
		verses = 1.0;
	}
	quiet->AffectsAllies = true;
	CCINIClass ini;
	ini.WriteString("AudioVisual", "CombatAlert", "yes");
	ini.WriteString("AudioVisual", "CombatAlert.SuppressIfInScreen", "no");
	ini.WriteString("AudioVisual", "CombatAlert.UseEVA", "no");
	ini.WriteString("D6CAQUIET", "CombatAlert.Suppress", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(quiet, &ini);
		Library::Read_Warhead_Type(fx->warhead, &ini);
	};
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &fx->me;
	int const savedFrame = Unsorted::CurrentFrame;
	Tank victim;
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	FakeUnit own;
	Ready(own, &fx->me);
	auto hit = [&](ObjectClass * attacker, WarheadTypeClass * warhead, int frame) {
		Unsorted::CurrentFrame = frame;
		Ready(victim, 200);
		int const before = RadarEventClass::Array.Count;
		int damage = 20;
		Hit(victim, damage, false, attacker, warhead);
		int const made = RadarEventClass::Array.Count - before;
		// Taken back (left as made, a new combat event near one still
		// shown is merged into it, gamemd's rule for the kind).
		while (RadarEventClass::Array.Count > before) {
			::operator delete(RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1]);
			--RadarEventClass::Array.Count;
		}
		return made;
	};

	read(Library::Id::Delta5);
	CheckIs("delta5: no event", hit(&enemy, nullptr, 1000), 0);
	read(Library::Id::Delta6);
	CheckIs("delta6: the player's tank hit by an enemy: an event", hit(&enemy, nullptr, 1000), 1);
	CheckIs("delta6: 100 frames on: within CombatAlert.Interval=150", hit(&enemy, nullptr, 1100), 0);
	CheckIs("delta6: 150 frames on: another", hit(&enemy, nullptr, 1150), 1);
	CheckIs("delta6: its own house's damage: held back", hit(&own, nullptr, 2000), 0);
	CheckIs("delta6: CombatAlert.Suppress=yes: held back", hit(&enemy, quiet, 2000), 0);
	CheckIs("delta6: ... the next warhead alerts", hit(&enemy, nullptr, 2000), 1);
	victim.Owner = &fx->them;
	{
		Unsorted::CurrentFrame = 4000;
		int const before = RadarEventClass::Array.Count;
		int damage = 20;
		Hit(victim, damage, false, &own);
		CheckIs("delta6: another player's: none", RadarEventClass::Array.Count - before, 0);
	}
	Library::Delta6::Reset_Alert();
	read(Library::Id::Delta6);
	Unsorted::CurrentFrame = 5000;
	Ready(victim, 200);
	CheckIs("delta6: the answer without voices or EVA: the event alone",
		Library::Delta6::Combat_Alert(&victim, fx->warhead, &enemy, nullptr), 1);
	ini.WriteString("AudioVisual", "CombatAlert.SuppressIfInScreen", "yes");
	read(Library::Id::Delta6);
	CheckIs("delta6: SuppressIfInScreen=yes: (5, 5) is in the view", hit(&enemy, nullptr, 6000), 0);
	ini.WriteString("AudioVisual", "CombatAlert.SuppressIfInScreen", "no");
	fx->tank->Insignificant = true;
	read(Library::Id::Delta6);
	CheckIs("delta6: an Insignificant type: none by default", hit(&enemy, nullptr, 7000), 0);
	fx->tank->Insignificant = false;
	{
		read(Library::Id::Delta6);
		Unsorted::CurrentFrame = 8000;
		Ready(victim, 10);
		int const before = RadarEventClass::Array.Count;
		int damage = 50;
		Hit(victim, damage, false, &enemy);
		CheckIs("delta6: killed: none", RadarEventClass::Array.Count - before, 0);
	}
	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	Unsorted::CurrentFrame = savedFrame;
	Ready(victim, 200);
}

void TestDeath()
{
	Seams seams;
	Platform_RegisterComClass(BulletClassId, MakeBullet);
	BulletTypeClass * const shell = new BulletTypeClass;
	WarheadTypeClass * const blast = new WarheadTypeClass;
	WeaponTypeClass * const boom = new WeaponTypeClass;
	boom->Damage = 100;
	boom->Projectile = shell;
	boom->Warhead = blast;
	boom->Bright = true;
	fx->tank->DeathWeapon = boom;
	fx->tank->DeathWeaponDamageModifier = 0.5f;
	fx->tank->Explodes = true;
	blast->ElectricAssault = true; // only a building is affected
	blast->CLDisableRed = true;    // the flash is made at any detail level

	Tank victim;
	Ready(victim, 30);
	FakeInfantry rider;
	rider.Owner = &fx->me;
	// A type for its death's statistics (RegisterDestruction 0x702D40 reads
	// it unchecked; FIX RegisterDestructionNoType).
	static InfantryTypeClass riderType;
	rider.Type = &riderType;
	victim.Passengers.AddPassenger(&rider);
	BombClass bomb;
	FakeUnit carrier;
	Arm(bomb, carrier);
	victim.AttachedBomb = &bomb;
	FakeBullet bullet;
	bullet.RefCount = 2;
	nextBullet = &bullet;
	bulletsMade = 0;

	// 50 against 30 left: 30 taken, dead.
	int damage = 50;
	DamageState const state = Hit(victim, damage, true);
	Check("death: dead", state == DamageState::NowDead && damage == 30 && victim.Health == 0);
	Check("death: stunned, not revealed", victim.Stuns == 1 && victim.Reveals == 0);
	Check("death: the passengers die with it", victim.Passengers.FirstPassenger == nullptr && rider.UnInits == 1);
	// The death weapon's damage: 100 x 0.5.
	Check("death weapon: the bullet made", bulletsMade == 1 && bullet.Type == shell && bullet.Owner == &victim
		&& bullet.Target == &victim && bullet.Health == 50 && bullet.WH == blast && bullet.Bright
		&& bullet.WeaponType == boom);
	seams.Take();
	Check("death weapon: limboed, detonated at the victim, released", bullet.Limbos == 1 && seams.Detonations == 1
		&& Same(seams.At, victim.Location) && seams.Flags == 2 && bullet.RefCount == 1);
	Check("death: the bomb goes off", WentOff(bomb, carrier));
	victim.AttachedBomb = nullptr; // the bomb goes before the victim

	// Not exploding: no death weapon; the bomb all the same.
	fx->tank->Explodes = false;
	Tank quiet;
	Ready(quiet, 30);
	BombClass second;
	FakeUnit secondCarrier;
	Arm(second, secondCarrier);
	quiet.AttachedBomb = &second;
	damage = 50;
	Hit(quiet, damage, true);
	seams.Take();
	Check("death: no Explodes, no weapon", bulletsMade == 1 && seams.Detonations == 1 && WentOff(second, secondCarrier));
	quiet.AttachedBomb = nullptr;

	// A suicide weapon in hand explodes as well; the death weapon then is
	// the type's (here the weapon itself when the type has none: the
	// turret weapon, 60 x 0.5).
	WeaponTypeClass * const charge = new WeaponTypeClass;
	charge->Damage = 60;
	charge->Projectile = shell;
	charge->Warhead = blast;
	charge->Suicide = true;
	charge->Bright = true;
	fx->tank->Weapon[0].WeaponType = charge;
	fx->tank->DeathWeapon = nullptr;
	Tank bomber;
	Ready(bomber, 30);
	bullet.RefCount = 2;
	damage = 50;
	Hit(bomber, damage, true);
	seams.Take();
	Check("death: a suicide weapon", bulletsMade == 2 && bullet.Health == 30 && bullet.WeaponType == charge
		&& seams.Detonations == 2);
	fx->tank->Weapon[0].WeaponType = nullptr;

	// FireDeathWeapon alone: no weapon of its own, the rules' one with
	// half the Strength (100), plus the extra.
	WeaponTypeClass * const rules = new WeaponTypeClass;
	rules->Projectile = shell;
	rules->Warhead = blast;
	rules->Bright = true;
	RulesClass::Instance->DeathWeapon = rules;
	Tank plain;
	Ready(plain, 200);
	bullet.RefCount = 2;
	int const fired = plain.FireDeathWeapon(7);
	Check("fire death weapon: the rules' weapon", fired == 107 && bullet.Health == 107 && bullet.WeaponType == rules
		&& bulletsMade == 3);
	RulesClass::Instance->DeathWeapon = nullptr;
	Check("fire death weapon: none at all", plain.FireDeathWeapon(7) == 0 && bulletsMade == 3);
	// No bullet made: the damage all the same.
	fx->tank->DeathWeapon = boom;
	nextBullet = nullptr;
	Platform_ClearComClasses();
	Check("fire death weapon: no bullet", plain.FireDeathWeapon(1) == 51);
	seams.Take();
	Check("fire death weapon: the rules' weapon's bullet went off, the other not made",
		seams.Detonations == 3 && Same(seams.At, plain.Location));
	fx->tank->DeathWeapon = nullptr;
}

void TestDelayKill()
{
	WarheadTypeClass * const c4 = new WarheadTypeClass;
	for (double & verses : c4->Verses) {
		verses = 1.0;
	}
	c4->AffectsAllies = true;
	c4->CausesDelayKill = true;
	c4->DelayKillFrames = 100;
	c4->DelayKillAtMax = 0.5f;
	c4->CellSpread = 2.0f;
	fx->depot->EligibleForDelayKill = true;
	Depot depot;
	Ready(depot, 10);
	// 100 at the centre, 50 at 2 cells: 75 at one.
	int damage = 50;
	DamageState state = Hit(depot, damage, true, nullptr, c4, nullptr, 256);
	Check("delay kill: kept at 1 on a timer", state == DamageState::PostMortem && depot.Health == 1 && depot.IsAlive
		&& depot.C4Applied && depot.C4Timer.StartTime == 100 && depot.C4Timer.TimeLeft == 75);
	// 20 frames on (55 left): 100 at the centre does not lengthen it.
	Unsorted::CurrentFrame = 120;
	damage = 50;
	state = Hit(depot, damage, true, nullptr, c4, nullptr, 0);
	Check("delay kill: never lengthened", state == DamageState::PostMortem && depot.C4Timer.StartTime == 100
		&& depot.C4Timer.TimeLeft == 75 && depot.Health == 1);
	// 50 at two cells shortens it.
	damage = 50;
	Hit(depot, damage, true, nullptr, c4, nullptr, 512);
	Check("delay kill: shortened", depot.C4Timer.StartTime == 120 && depot.C4Timer.TimeLeft == 50);
	Unsorted::CurrentFrame = 100;
	// A building that is not eligible dies.
	fx->depot->EligibleForDelayKill = false;
	Depot other;
	Ready(other, 10);
	damage = 50;
	state = Hit(other, damage, true, nullptr, c4, nullptr, 256);
	Check("delay kill: not eligible, dead", state == DamageState::NowDead && other.Health == 0 && !other.C4Applied);
	// A bunker: a penetrating warhead leaves the building alone.
	WarheadTypeClass * const piercing = new WarheadTypeClass;
	for (double & verses : piercing->Verses) {
		verses = 1.0;
	}
	piercing->AffectsAllies = true;
	piercing->PenetratesBunker = true;
	Depot bunker;
	Ready(bunker, 300);
	Tank inside;
	bunker.BunkerLinkedItem = &inside;
	damage = 50;
	state = Hit(bunker, damage, false, nullptr, piercing);
	Check("bunker: a penetrating warhead is for the occupant", state == DamageState::Unaffected && damage == 0
		&& bunker.Health == 300);
	damage = 50;
	state = Hit(bunker, damage, false, nullptr, fx->warhead);
	Check("bunker: any other hits the bunker", state == DamageState::Unchanged && bunker.Health == 250);
}

void TestYellowAndDisguise()
{
	Tank victim;
	Ready(victim, 120);
	fx->tank->CanDisguise = true;
	victim.Disguised = true;
	// 120 - 30 = 90, under half of 200.
	int damage = 30;
	DamageState state = Hit(victim, damage, true);
	Check("yellow: below half", state == DamageState::NowYellow && victim.Health == 90 && victim.Reveals == 1);
	Check("disguise: dropped, blinking for twice the damage", !victim.Disguised && victim.RadarFlashes == 1
		&& victim.InfantryBlinkTimer.StartTime == 100 && victim.InfantryBlinkTimer.TimeLeft == 60);
	// A permanent disguise stays.
	fx->tank->PermaDisguise = true;
	victim.Disguised = true;
	damage = 10;
	Hit(victim, damage, true);
	Check("disguise: permanent, kept", victim.Disguised && victim.InfantryBlinkTimer.TimeLeft == 60);
	fx->tank->PermaDisguise = false;
	fx->tank->CanDisguise = false;
	// Red: 80 - 40 crosses 50 (a quarter).
	damage = 40;
	state = Hit(victim, damage, true);
	Check("red: below a quarter", state == DamageState::NowRed && victim.Health == 40);
}

void TestRetaliate()
{
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	guard.Retaliate = true;
	guard.Scatter = false;
	WeaponTypeClass * const gun = new WeaponTypeClass;
	gun->Damage = 10;
	fx->tank->Weapon[0].WeaponType = gun;
	fx->tank->CanRetaliate = true;
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	{
		Tank victim;
		Ready(victim, 200);
		victim.Armed = true;
		int damage = 20;
		Hit(victim, damage, true, &enemy);
		Check("retaliate: an attack on the attacker", victim.Overrides == 1 && victim.Overridden == Mission::Attack
			&& victim.OverrideTarget == &enemy && victim.OverrideDestination == nullptr && victim.Scatters == 0);
		// With PlayerScatter, also a scatter.
		RulesClass::Instance->PlayerScatter = true;
		damage = 20;
		Hit(victim, damage, true, &enemy);
		Check("retaliate: and scatters", victim.Overrides == 2 && victim.Scatters == 1
			&& Same(victim.LastScatter, CoordStruct{0, 0, 0}) && victim.LastScatterIgnoreMission
			&& !victim.LastScatterIgnoreDestination);
		RulesClass::Instance->PlayerScatter = false;
		// Healing: no answer.
		damage = -20;
		Hit(victim, damage, true, &enemy);
		Check("retaliate: not when healed", victim.Overrides == 2);
	}
	// A human's: out of reach beyond its sight and a half. The attacker is
	// 1,448 leptons away (1024 across and down).
	fx->me.IsHumanPlayer = true;
	{
		Tank victim;
		Ready(victim, 200);
		victim.Armed = true;
		fx->tank->Sight = 5; // 1,408
		int damage = 20;
		Hit(victim, damage, true, &enemy);
		Check("human: out of sight, no answer", victim.Overrides == 0 && victim.CloseEnoughAsked == 1
			&& victim.LastCloseEnoughTarget == &enemy);
		fx->tank->Sight = 6; // 1,664
		damage = 20;
		Hit(victim, damage, true, &enemy);
		Check("human: within sight, answered", victim.Overrides == 1);
		fx->tank->Sight = 0;
		victim.CloseEnough = true;
		damage = 20;
		Hit(victim, damage, true, &enemy);
		Check("human: in range, answered", victim.Overrides == 2);
	}
	fx->me.IsHumanPlayer = false;
	fx->tank->CanRetaliate = false;
	fx->tank->Weapon[0].WeaponType = nullptr;
	guard.Retaliate = false;
}

void TestScatter()
{
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	guard.Scatter = true;
	Tank victim;
	Ready(victim, 200);
	int damage = 20;
	Hit(victim, damage, true);
	Check("scatter: a computer's", victim.Scatters == 1 && Same(victim.LastScatter, CoordStruct{0, 0, 0})
		&& victim.LastScatterIgnoreMission && !victim.LastScatterIgnoreDestination);
	fx->me.IsHumanPlayer = true;
	damage = 20;
	Hit(victim, damage, true);
	Check("scatter: a human's waits for PlayerScatter", victim.Scatters == 1);
	RulesClass::Instance->PlayerScatter = true;
	damage = 20;
	Hit(victim, damage, true);
	Check("scatter: PlayerScatter", victim.Scatters == 2);
	RulesClass::Instance->PlayerScatter = false;
	fx->me.IsHumanPlayer = false;
	victim.IsTether = true;
	damage = 20;
	Hit(victim, damage, true);
	Check("scatter: not tethered", victim.Scatters == 2);
	victim.IsTether = false;
	FakeUnit something;
	victim.Target = &something;
	damage = 20;
	Hit(victim, damage, true);
	Check("scatter: not with a target", victim.Scatters == 2);
	victim.Target = nullptr;
	damage = -20;
	Hit(victim, damage, true);
	Check("scatter: not when healed", victim.Scatters == 2);
	guard.Scatter = false;
}

void TestBaseCall()
{
	SessionClass::Instance.GameMode = 1;
	// (Left alive to the end: a team's destructor is not for a test.)
	TeamTypeClass * const lowType = new TeamTypeClass;
	lowType->Priority = 2;
	TeamClass & low = *new TeamClass;
	low.Type = lowType;
	low.Owner = &fx->me;
	RulesClass::Instance->SuspendPriority = 4;
	TeamClass * teams[] = {&low};
	LentArray<TeamClass *> lentTeams(TeamClass::Array, teams, 1);
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, nullptr, 0);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, nullptr, 0);
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	fx->tank->ToProtect = true;
	Tank victim;
	Ready(victim, 200);
	// A human's base does not call; a computer's does (the teams below
	// SuspendPriority are suspended).
	fx->me.IsHumanPlayer = true;
	int damage = 20;
	Hit(victim, damage, true, &enemy);
	Check("base: a human's does not call", !low.IsSuspended);
	fx->me.IsHumanPlayer = false;
	damage = 20;
	Hit(victim, damage, true);
	Check("base: no attacker, no call", !low.IsSuspended);
	damage = 20;
	Hit(victim, damage, true, &enemy);
	Check("base: a computer's calls", low.IsSuspended);
	// Only an Unchanged hit calls: a yellow one does not.
	low.IsSuspended = false;
	victim.Health = 110;
	damage = 20;
	DamageState const state = Hit(victim, damage, true, &enemy);
	Check("base: not on a yellow hit", state == DamageState::NowYellow && !low.IsSuspended);
	fx->tank->ToProtect = false;
	SessionClass::Instance.GameMode = 0;
}

} // namespace

// Library Alpha 5 (RockPatch 1.08, docs/LIBRARIES.md): a warhead whose
// ImmunityType the unit is immune to at its rank does nothing; a
// destroyer that gets bounties earns its owner the victim's bounty.
void TestLibraryImmunityAndBounty()
{
	char tankID[sizeof(fx->tank->ID)];
	char warheadID[sizeof(fx->warhead->ID)];
	std::memcpy(tankID, fx->tank->ID, sizeof(tankID));
	std::memcpy(warheadID, fx->warhead->ID, sizeof(warheadID));
	std::strcpy(fx->tank->ID, "W12UA5TANK");
	std::strcpy(fx->warhead->ID, "W12UA5WH");
	static AnimTypeClass bountyAnim("W12UBOUNTY");
	CCINIClass ini;
	ini.WriteString("ImmunityTypes", "0", "Fire");
	ini.WriteString("ImmunityTypes", "1", "Ice");
	ini.WriteString("W12UA5WH", "ImmunityType", "Fire");
	ini.WriteString("W12UA5TANK", "ImmuneTo", "Fire, Shock");
	ini.WriteString("W12UA5TANK", "EliteImmuneTo", "Ice");
	ini.WriteString("W12UA5TANK", "GetsBounty", "yes");
	ini.WriteString("W12UA5TANK", "EliteGetsBounty", "no");
	ini.WriteString("W12UA5TANK", "VeteranBounty", "77");
	ini.WriteString("CombatDamage", "BountyCostMult", "0.25");
	ini.WriteString("CombatDamage", "EliteBountyCostMult", "0.5");
	ini.WriteString("CombatDamage", "BountyAnim", "W12UBOUNTY");

	Tank victim;
	Ready(victim, 200);
	FakeUnit enemy;
	Ready(enemy, &fx->them);
	Library::Select(Library::Id::Alpha4);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(fx->warhead, &ini);
	Library::Read_Techno_Type(fx->tank, &ini);
	int damage = 50;
	Hit(victim, damage, false, &enemy);
	Check("alpha4: no immunity", victim.Health == 175);
	Library::Clear();

	Library::Select(Library::Id::Alpha5);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(fx->warhead, &ini);
	Library::Read_Techno_Type(fx->tank, &ini);
	victim.Health = 200;
	damage = 50;
	DamageState state = Hit(victim, damage, false, &enemy);
	Check("alpha5 immune: nothing", state == DamageState::Unaffected && damage == 0 && victim.Health == 200);
	damage = 50;
	Hit(victim, damage, true, &enemy);
	Check("alpha5 immune: not with the defenses ignored", victim.Health == 150);
	victim.Health = 200;
	victim.Veterancy.Veterancy = 1.0f;
	damage = 50;
	Hit(victim, damage, false, &enemy);
	Check("alpha5 veteran: the rookie's list kept", victim.Health == 200);
	victim.Veterancy.Veterancy = 2.0f;
	damage = 50;
	Hit(victim, damage, false, &enemy);
	Check("alpha5 elite: its own list, Fire no longer", victim.Health < 200);
	victim.Veterancy.Veterancy = 0.0f;
	fx->me.EnemyHouseIndex = -1;

	// Bounty: the enemy (a rookie of the same type) gets a quarter of the
	// victim's cost; a veteran victim its own 77; an elite killer none.
	int const cost = fx->tank->GetActualCost(&fx->me);
	int const anims = AnimClass::Array.Count;
	int balance = fx->them.Balance;
	Library::Alpha5::Give_Bounty(&victim, &enemy, cost);
	Check("bounty: a quarter of the cost", fx->them.Balance == balance + cost / 4);
	Check("bounty: its animation", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == &bountyAnim);
	balance = fx->them.Balance;
	victim.Veterancy.Veterancy = 1.0f;
	Library::Alpha5::Give_Bounty(&victim, &enemy, cost);
	Check("bounty: a veteran victim's own", fx->them.Balance == balance + 77);
	victim.Veterancy.Veterancy = 0.0f;
	enemy.Veterancy.Veterancy = 2.0f;
	balance = fx->them.Balance;
	Library::Alpha5::Give_Bounty(&victim, &enemy, cost);
	Check("bounty: an elite killer gets none (EliteGetsBounty=no)", fx->them.Balance == balance);
	enemy.Veterancy.Veterancy = 0.0f;
	FakeUnit twin;
	Ready(twin, &fx->me);
	balance = fx->me.Balance;
	Library::Alpha5::Give_Bounty(&victim, &twin, cost);
	Check("bounty: none for one's own", fx->me.Balance == balance);
	Library::Clear();
	balance = fx->them.Balance;
	Library::Alpha5::Give_Bounty(&victim, &enemy, cost);
	Check("no library: no bounty", fx->them.Balance == balance);

	std::memcpy(fx->tank->ID, tankID, sizeof(tankID));
	std::memcpy(fx->warhead->ID, warheadID, sizeof(warheadID));
}

// LIBRARY Delta6 PenetratesTransport.* (Phobos 0.5): a hit on a transport
// goes on into its passengers when the warhead's level is above the
// transport's and the passenger's.
void TestPenetrateTransport()
{
	ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static UnitTypeClass carrierType("D6PCARRY"), armouredType("D6PARMOUR");
	carrierType.Strength = armouredType.Strength = 200;
	static InfantryTypeClass riderType("D6PRIDER"), toughType("D6PTOUGH");
	riderType.Strength = toughType.Strength = 100;
	WarheadTypeClass * const plain = new WarheadTypeClass("D6PPLAIN"); // kept
	WarheadTypeClass * const pierce = new WarheadTypeClass("D6PPIERCE"); // kept
	WarheadTypeClass * const all = new WarheadTypeClass("D6PALL"); // kept
	WarheadTypeClass * const blunt = new WarheadTypeClass("D6PBLUNT"); // kept
	for (WarheadTypeClass * const warhead : {plain, pierce, all, blunt}) {
		for (double & verses : warhead->Verses) {
			verses = 1.0;
		}
		warhead->AffectsAllies = true;
	}
	CCINIClass ini;
	ini.WriteString("D6PPIERCE", "PenetratesTransport.Level", "20");
	ini.WriteString("D6PPIERCE", "PenetratesTransport.DamageMultiplier", "0.5");
	ini.WriteString("D6PALL", "PenetratesTransport.Level", "20");
	ini.WriteString("D6PALL", "PenetratesTransport.DamageAll", "yes");
	ini.WriteString("D6PALL", "PenetratesTransport.FatalRate", "0.5");
	ini.WriteString("D6PBLUNT", "PenetratesTransport.Level", "20");
	ini.WriteString("D6PBLUNT", "PenetratesTransport.PassThrough", "0");
	ini.WriteString("D6PCARRY", "PenetratesTransport.DamageMultiplier", "1.5");
	ini.WriteString("D6PCARRY", "PenetratesTransport.FatalRateMultiplier", "2");
	ini.WriteString("D6PARMOUR", "PenetratesTransport.Level", "25");
	ini.WriteString("D6PTOUGH", "PenetratesTransport.Level", "30");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (WarheadTypeClass * const warhead : {plain, pierce, all, blunt}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
		for (TechnoTypeClass * const type : std::initializer_list<TechnoTypeClass *>{&carrierType, &armouredType, &riderType, &toughType}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	// A transport of `type` with two passengers at full health.
	struct Load
	{
		Tank Carrier;
		FakeInfantry One;
		FakeInfantry Two;
	};
	auto board = [&](Load & load, UnitTypeClass * type, InfantryTypeClass * second) {
		Ready(load.Carrier, 200);
		load.Carrier.Type = type;
		int index = 0;
		for (FakeInfantry * rider : {&load.One, &load.Two}) {
			rider->Owner = &fx->me;
			rider->Type = index++ == 0 ? &riderType : second;
			rider->Health = 100;
			rider->IsAlive = true;
			load.Carrier.Passengers.AddPassenger(rider);
		}
	};
	auto hurt = [](Load const & load) {
		return (load.One.Health != 100 ? 1 : 0) + (load.Two.Health != 100 ? 1 : 0);
	};

	read(Library::Id::Delta5);
	{
		Load load;
		board(load, &carrierType, &riderType);
		int damage = 40;
		Hit(load.Carrier, damage, false, nullptr, pierce);
		Check("delta5 penetrates: the passengers untouched", hurt(load) == 0 && load.Carrier.Health < 200);
	}
	read(Library::Id::Delta6);
	{
		Load load;
		board(load, &carrierType, &riderType);
		int damage = 40;
		Hit(load.Carrier, damage, false, nullptr, plain);
		Check("delta6 penetrates: a plain warhead stays out", hurt(load) == 0);
		damage = 40;
		Hit(load.Carrier, damage, false, nullptr, pierce);
		// 40 x 0.5 (the warhead) x 1.5 (the transport) against Verses 1.0.
		Check("delta6 penetrates: one passenger, 30", hurt(load) == 1
			&& (load.One.Health == 70 || load.Two.Health == 70) && load.Carrier.Passengers.NumPassengers == 2);
		damage = 40;
		Hit(load.Carrier, damage, false, nullptr, blunt);
		Check("delta6 penetrates: PassThrough=0: never", hurt(load) == 1);
	}
	{
		Load load;
		board(load, &armouredType, &riderType);
		int damage = 40;
		Hit(load.Carrier, damage, false, nullptr, pierce);
		Check("delta6 penetrates: a transport of level 25 keeps 20 out", hurt(load) == 0);
	}
	{
		Load load;
		board(load, &carrierType, &toughType);
		for (int i = 0; i < 4; ++i) {
			int damage = 10;
			Hit(load.Carrier, damage, false, nullptr, pierce);
		}
		// 10 x 0.75 = 7 each time, the tough one never.
		Check("delta6 penetrates: a passenger of level 30 is spared", load.Two.Health == 100 && load.One.Health == 72);
	}
	{
		Load load;
		board(load, &carrierType, &riderType);
		int damage = 10;
		Hit(load.Carrier, damage, false, nullptr, all);
		// FatalRate 0.5 x the transport's 2: every one killed.
		Check("delta6 penetrates: DamageAll, fatal: both gone", load.One.UnInits == 1 && load.Two.UnInits == 1
			&& load.Carrier.Passengers.FirstPassenger == nullptr && load.Carrier.Passengers.NumPassengers == 0);
		Check("delta6 penetrates: the transport lives", load.Carrier.IsAlive && load.Carrier.Health < 200);
	}
	Library::Clear();
	ScenarioClass::Instance = oldScenario;
}

// LIBRARY Delta6 ApplyPerTargetEffectsOnDetonate= (Phobos 0.5): no puts a
// warhead's per-target effects (here a sure critical hit of 8) on the
// techno it hurts, through TechnoClass::ReceiveDamage, and not where it
// goes off (Delta 2's Detonated).
void TestPerTargetEffects()
{
	ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	// The crit's damage goes back through the real ReceiveDamage; one it
	// kills is gone, as UnInit leaves it.
	class Forwarder : public Tank
	{
	public:
		DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
			bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
		{
			++Nested;
			DamageState const result = TechnoClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
				preventPassengerEscape, attackingHouse);
			if (result == DamageState::NowDead) {
				IsAlive = false;
			}
			return result;
		}
		int Nested = 0;
	};
	WarheadTypeClass * const crit = new WarheadTypeClass("D6PTCRIT"); // kept
	WarheadTypeClass * const rule = new WarheadTypeClass("D6PTRULE"); // kept
	WarheadTypeClass * const keep = new WarheadTypeClass("D6PTKEEP"); // kept
	for (WarheadTypeClass * const warhead : {crit, rule, keep}) {
		for (double & verses : warhead->Verses) {
			verses = 1.0;
		}
		warhead->AffectsAllies = true;
	}
	CCINIClass ini;
	for (char const * section : {"D6PTCRIT", "D6PTRULE", "D6PTKEEP"}) {
		ini.WriteString(section, "Crit.Chance", "100%");
		ini.WriteString(section, "Crit.ExtraDamage", "8");
	}
	ini.WriteString("D6PTCRIT", "ApplyPerTargetEffectsOnDetonate", "no");
	ini.WriteString("D6PTKEEP", "ApplyPerTargetEffectsOnDetonate", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (WarheadTypeClass * const warhead : {crit, rule, keep}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	// 40 and the crit's 8 through the house's armour of 2: 20 and 4.
	auto hit = [&](Forwarder & victim, WarheadTypeClass * warhead, ObjectClass * attacker = nullptr) {
		Ready(victim, 200);
		victim.IsOnMap = true; // Delta 2's effects are for technos on the map
		victim.Nested = 0;
		int damage = 40;
		return Hit(victim, damage, false, attacker, warhead);
	};

	read(Library::Id::Delta5);
	{
		Forwarder victim;
		hit(victim, crit);
		Check("delta5 per target: no crit on the damage", victim.Health == 180 && victim.Nested == 0);
	}
	read(Library::Id::Delta6);
	{
		Forwarder victim;
		DamageState const state = hit(victim, crit);
		Check("delta6 per target: the crit on the damage", victim.Health == 176 && victim.Nested == 1);
		Check("delta6 per target: the hit's own answer", state == DamageState::Unchanged);
		hit(victim, keep);
		Check("delta6 per target: the warhead's yes: none", victim.Health == 180 && victim.Nested == 0);
		hit(victim, rule);
		Check("delta6 per target: [CombatDamage]'s yes: none", victim.Health == 180 && victim.Nested == 0);
	}
	ini.WriteString("CombatDamage", "ApplyPerTargetEffectsOnDetonate", "no");
	read(Library::Id::Delta6);
	{
		Forwarder victim;
		hit(victim, rule);
		Check("delta6 per target: [CombatDamage]'s no", victim.Health == 176 && victim.Nested == 1);
		hit(victim, keep);
		Check("delta6 per target: the warhead's yes over [CombatDamage]'s no", victim.Health == 180 && victim.Nested == 0);
		// Turned away: an ally's hit with AffectsAllies=no, an Immune= type.
		Tank friendly;
		Ready(friendly, &fx->me);
		crit->AffectsAllies = false;
		hit(victim, crit, &friendly);
		Check("delta6 per target: an ally's, AffectsAllies=no: none", victim.Health == 200 && victim.Nested == 0);
		crit->AffectsAllies = true;
		fx->tank->Immune = true;
		hit(victim, crit);
		Check("delta6 per target: Immune=yes: none", victim.Health == 200 && victim.Nested == 0);
		fx->tank->Immune = false;
		// Not where it goes off.
		Ready(victim, 200);
		victim.IsOnMap = true;
		victim.Nested = 0;
		Library::Delta2::Detonated(crit, victim.Location, nullptr, &victim);
		Check("delta6 per target: none at the detonation", victim.Health == 200 && victim.Nested == 0);
		Library::Delta2::Detonated(keep, victim.Location, nullptr, &victim);
		Check("delta6 per target: the warhead's yes at the detonation", victim.Health == 196 && victim.Nested == 1);
		// A crit that kills ends the hit.
		Ready(victim, 22);
		victim.IsOnMap = true;
		victim.Nested = 0;
		int damage = 40;
		DamageState const state = Hit(victim, damage, false, nullptr, crit);
		Check("delta6 per target: killed by the crit: PostMortem", state == DamageState::PostMortem && !victim.IsAlive
			&& victim.Nested == 1);
	}
	Library::Clear();
	ScenarioClass::Instance = oldScenario;
}

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	static Fixture fixture;
	fx = &fixture;
	TestArmor();
	TestTypeImmune();
	TestCurtainAndWarp();
	TestReadiness();
	TestImmunities();
	TestBerserk();
	TestWarheadConditions();
	TestDamageMultipliers();
	TestCombatAlert();
	TestDeath();
	TestDelayKill();
	TestYellowAndDisguise();
	TestRetaliate();
	TestScatter();
	TestBaseCall();
	TestLibraryImmunityAndBounty();
	TestPenetrateTransport();
	TestPerTargetEffects();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
