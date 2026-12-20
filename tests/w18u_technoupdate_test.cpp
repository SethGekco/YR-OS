// TechnoClass::Update (wave 18b, upper range): one logic frame of a techno,
// called by its qualified name on the wave 10a world's fake vehicles. The
// berserk spell running out, the estimated health, a promotion's flash,
// money drained and a drain on an ally stopped, the unload timer and the
// byte counter at +0x41E, targets given up (a mission that does not fight,
// a fire error every sixteenth frame, a target out of reach), the house's
// self-healing, sensing in a cloaking field, damage sparks (their random
// draws) and the end of an EMP; Library Delta 6's drain per drainer type
// and its credits shown. Each case sets the vehicle up so the other
// steps of the frame do nothing: the targeting and mission timers run, the
// health is full, the frame number avoids the periodic steps. Expected
// values by hand from the pseudocode and the disassembly.
// VERIFIES 0x6F9E50
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle that counts what it is sensed (slot 264).
struct Subject : Vehicle
{
	void Sensed() override { ++SensedCount; }
	int SensedCount = 0;
};

// A locomotor that counts being powered on (slot 22).
struct Switch : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Power_On() override
	{
		++PowerOns;
		return LocomotionClass::Power_On();
	}
	int PowerOns = 0;
};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country;
	UnitTypeClass Type;
	UnitTypeClass OtherType;
	Subject Unit;
	Subject Victim;
	Switch Loco;
	LentLocomotor VictimLegs{Victim}; // a target asked for its destination
};

// A frame on which no periodic step runs: bit 2 clear (the estimated
// health), not a multiple of 16 (fire errors), 100 (the drain) or 1000
// (self-healing).
constexpr int QuietFrame = 97;

// The vehicle at (5, 5) at full health, owned by a computer house in a
// campaign, nothing targeted, the targeting and mission timers running.
void Arm(Rig & r)
{
	Unsorted::CurrentFrame = QuietFrame;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	r.House.ArrayIndex = 0;
	r.House.IsHumanPlayer = false;
	r.House.IsInPlayerControl = false;
	r.House.Type = &r.Country;
	r.House.Balance = 0;
	r.House.UnitsSelfHeal = 0;
	r.House.InfantrySelfHeal = 0;
	r.House.RecheckPower = false;
	r.Enemy.ArrayIndex = 1;
	r.Enemy.Type = &r.Country;
	r.Enemy.Balance = 0;
	r.Type.Strength = 200;
	r.Type.Organic = false;
	r.Type.ResourceDestination = false;
	r.Type.DamageSparks = false;
	r.OtherType.Strength = 100;

	r.Unit.Type = &r.Type;
	r.Unit.Owner = &r.House;
	r.Unit.Locomotor = &r.Loco;
	r.Loco.Link_To_Object(&r.Unit); // the destination asked of it (radar tracking) is the unit's place
	Place(r.Unit, Centre(5, 5));
	r.Unit.Health = 200;
	r.Unit.EstimatedHealth = 200;
	r.Unit.Target = nullptr;
	r.Unit.Destination = nullptr;
	r.Unit.Team = nullptr;
	r.Unit.Berzerk = false;
	r.Unit.BerzerkDurationLeft = 0;
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.QueuedMission = Mission::None;
	r.Unit.TargetingTimer.Start(1000);
	r.Unit.UpdateTimer.Start(1000);
	r.Unit.Veterancy.Veterancy = 0.0f;
	r.Unit.CurrentRanking = 2;
	r.Unit.Flashing.DurationRemaining = 0;
	r.Unit.DrainingMe = nullptr;
	r.Unit.DrainTarget = nullptr;
	r.Unit.DrainAnim = nullptr;
	r.Unit.ShouldLoseTargetNow = 0;
	r.Unit.unknown_bool_41E = 0;
	r.Unit.EMPLockRemaining = 0;
	r.Unit.CloakState = 0;
	r.Unit.DiscoveredByCurrentPlayer = true;
	r.Unit.InOpenToppedTransport = false;
	r.Unit.SparkParticleSystem = nullptr;
	r.Unit.ErrorScripted = false;
	r.Unit.SameZone = true;
	r.Unit.CloseEnough = true;
	r.Unit.TargetsSet = 0;
	r.Unit.LastTargetSet = reinterpret_cast<AbstractClass *>(&r.Victim); // so a null set shows
	r.Unit.SensedCount = 0;
	r.Unit.Approaches = 0;
	r.Unit.SameZoneAsked = 0;
	r.Unit.CloseEnoughAsked = 0;
	r.Unit.FireErrorsAsked = 0;
	r.Loco.PowerOns = 0;

	r.Victim.Type = &r.OtherType;
	r.Victim.Owner = &r.Enemy;
	Place(r.Victim, Centre(6, 5));
	r.Victim.DrainingMe = nullptr;
	MapClass::Instance.GetCellAt(CellStruct{5, 5})->CloakedByHouses = 0;
}

void Run(Rig & r)
{
	r.Unit.TechnoClass::Update();
}

void TestBerzerk(Rig & r)
{
	Arm(r);
	r.Unit.Berzerk = true;
	r.Unit.BerzerkDurationLeft = 3;
	Run(r);
	Check("berzerk: counts down", r.Unit.Berzerk && r.Unit.BerzerkDurationLeft == 2 && r.Unit.TargetsSet == 0);

	r.Unit.BerzerkDurationLeft = 1;
	Run(r);
	Check("berzerk: over, the target dropped", !r.Unit.Berzerk && r.Unit.BerzerkDurationLeft == 0
		&& r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	Check("berzerk: a computer's object hunts", r.Unit.QueuedMission == Mission::Hunt);

	Arm(r);
	r.House.IsHumanPlayer = true;
	r.Unit.CurrentMission = Mission::Sleep; // guarding already, Guard would not queue
	r.Unit.Berzerk = true;
	r.Unit.BerzerkDurationLeft = 0; // already out: one more frame ends it
	Run(r);
	Check("berzerk: a human's object guards", !r.Unit.Berzerk && r.Unit.QueuedMission == Mission::Guard);
}

void TestEstimatedHealth(Rig & r)
{
	Arm(r);
	r.Unit.Health = 150;
	r.Unit.EstimatedHealth = 180;
	Run(r);
	CheckIs("estimate: held to the health", r.Unit.EstimatedHealth, 150);

	Arm(r);
	r.Unit.Health = 150;
	r.Unit.EstimatedHealth = 100;
	Run(r);
	CheckIs("estimate: no step without frame bit 2", r.Unit.EstimatedHealth, 100);
	Unsorted::CurrentFrame = 101; // bit 2 set
	r.Unit.Health = 150;
	r.Unit.Type->Strength = 150; // full: no self-healing on the way
	r.Unit.TechnoClass::Update();
	CheckIs("estimate: one point up", r.Unit.EstimatedHealth, 101);
	r.Unit.EstimatedHealth = -40;
	r.Unit.TechnoClass::Update();
	CheckIs("estimate: below -30 raised to -30 first", r.Unit.EstimatedHealth, -29);
	r.Type.Strength = 200;
}

void TestPromotion(Rig & r)
{
	RulesClass::Instance->EliteFlashTimer = 40;
	Arm(r);
	r.Unit.Veterancy.Veterancy = 2.0f;
	Run(r);
	// The flash starts at 40 and its update counts it down in the same
	// frame.
	Check("promotion: elite flashes", r.Unit.Flashing.DurationRemaining == 39 && r.Unit.Flashing.FlashingNow);
	CheckIs("promotion: the elite rank remembered", r.Unit.CurrentRanking, 0);

	Arm(r);
	r.Unit.Veterancy.Veterancy = 1.0f;
	Run(r);
	Check("promotion: a veteran does not flash", r.Unit.Flashing.DurationRemaining == 0 && r.Unit.CurrentRanking == 1);

	Arm(r);
	r.Unit.CurrentRanking = -1;
	r.Unit.Veterancy.Veterancy = 2.0f;
	Run(r);
	Check("promotion: from no rank, no flash", r.Unit.Flashing.DurationRemaining == 0 && r.Unit.CurrentRanking == 0);
	RulesClass::Instance->EliteFlashTimer = 100;
}

// Library Alpha 6 (RockPatch 1.08 SE): a promotion of a
// UseNewUpgradeSystem=yes type makes the unit its NextStage type (the
// health kept up to the new Strength, the tech tree rechecked); without
// the key, in Alpha 5, or from no rank, the type stays.
void TestNewUpgrade(Rig & r)
{
	UnitTypeClass * const rookie = new UnitTypeClass("W18URK");   // never deleted
	UnitTypeClass * const veteran = new UnitTypeClass("W18UVET"); // never deleted
	for (UnitTypeClass * type : {rookie, veteran}) {
		type->Organic = false;
		type->ResourceDestination = false;
		type->DamageSparks = false;
	}
	rookie->Strength = 200;
	veteran->Strength = 150;
	CCINIClass ini;
	ini.WriteString("W18URK", "UseNewUpgradeSystem", "yes");
	ini.WriteString("W18URK", "NextStage", "W18UVET");
	auto const promote = [&](Library::Id id, int ranking) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(rookie, &ini);
		Arm(r);
		r.Unit.Type = rookie;
		r.Unit.CurrentRanking = ranking;
		r.Unit.Veterancy.Veterancy = 1.0f;
		r.House.RecheckTechTree = false;
		Run(r);
		bool const changed = r.Unit.Type == veteran;
		Library::Clear();
		return changed;
	};
	Check("alpha6: a veteran now, of the NextStage type", promote(Library::Id::Alpha6, 2));
	Check("alpha6: the health kept up to the new Strength, the tech tree rechecked", r.Unit.Health == 150
		&& r.House.RecheckTechTree);
	Check("alpha6: from no rank, the type kept", !promote(Library::Id::Alpha6, -1));
	Check("alpha5 does not read the keys: the type kept", !promote(Library::Id::Alpha5, 2));
	ini.WriteString("W18URK", "UseNewUpgradeSystem", "no");
	Check("alpha6 UseNewUpgradeSystem=no: the type kept", !promote(Library::Id::Alpha6, 2));
	r.Unit.Type = &r.Type;
}

void TestDrain(Rig & r)
{
	RulesClass & rules = *RulesClass::Instance;
	rules.DrainMoneyFrameDelay = 100;
	rules.DrainMoneyAmount = 50;
	Arm(r);
	r.Type.ResourceDestination = true;
	r.Unit.DrainingMe = &r.Victim;
	r.House.Balance = 30;
	Run(r);
	Check("drain: not on a frame off the delay", r.House.Balance == 30 && r.Enemy.Balance == 0);
	Unsorted::CurrentFrame = 200;
	Run(r);
	Check("drain: what the owner has, to the drainer's owner", r.House.Balance == 0 && r.Enemy.Balance == 30);
	r.House.Balance = 120;
	Run(r);
	Check("drain: DrainMoneyAmount", r.House.Balance == 70 && r.Enemy.Balance == 80);
	r.Type.ResourceDestination = false;
	Run(r);
	Check("drain: only from a refinery", r.House.Balance == 70 && r.Enemy.Balance == 80);

	// A drain on an ally's object stops.
	Arm(r);
	r.Unit.DrainTarget = &r.Victim;
	r.Victim.DrainingMe = &r.Unit;
	Run(r);
	Check("drain: an enemy's object stays drained", r.Unit.DrainTarget == &r.Victim && r.Victim.DrainingMe == &r.Unit
		&& !r.Enemy.RecheckPower);
	r.Victim.Owner = &r.House;
	Run(r);
	Check("drain: an ally's object is let go", r.Unit.DrainTarget == nullptr && r.Victim.DrainingMe == nullptr
		&& r.House.RecheckPower);
	r.Victim.Owner = &r.Enemy;

	// LIBRARY Delta6 DrainMoneyFrameDelay=, DrainMoneyAmount=,
	// DrainMoneyDisplay= and .OnTarget= on the drainer's type (Phobos 0.5).
	UnitTypeClass & disc = *new UnitTypeClass("W18DISC"); // kept
	disc.Strength = 100;
	UnitTypeClass & quiet = *new UnitTypeClass("W18QUIET"); // kept
	quiet.Strength = 100;
	CCINIClass ini;
	ini.WriteString("W18QUIET", "DrainMoneyFrameDelay", "0");
	ini.WriteString("W18QUIET", "DrainAnimationType", "none");
	ini.WriteString("W18DISC", "DrainAnimationType", "W18GLOW");
	ini.WriteString("W18DISC", "DrainMoneyFrameDelay", "7");
	ini.WriteString("W18DISC", "DrainMoneyAmount", "20");
	ini.WriteString("W18DISC", "DrainMoneyDisplay", "yes");
	ini.WriteString("W18DISC", "DrainMoneyDisplay.OnTarget", "yes");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(&disc, &ini);
		Library::Read_Techno_Type(&quiet, &ini);
	};
	read(Library::Id::Delta5);
	Arm(r);
	r.Victim.Type = &disc;
	r.Type.ResourceDestination = true;
	r.Unit.DrainingMe = &r.Victim;
	r.House.Balance = 100;
	Unsorted::CurrentFrame = 600;
	Run(r);
	Check("delta5: [CombatDamage]'s 100 frames and 50", r.House.Balance == 50 && r.Enemy.Balance == 50);
	read(Library::Id::Delta6);
	HouseClass::CurrentPlayer = &r.Enemy;
	int const texts = Library::Gamma7::Cash_Texts();
	Unsorted::CurrentFrame = 707;
	Run(r);
	Check("delta6: the disc's own 7 frames and 20", r.House.Balance == 30 && r.Enemy.Balance == 70);
	int amount = 0;
	unsigned color = 0;
	CheckIs("delta6: shown over the disc and the refinery", Library::Gamma7::Cash_Texts(), texts + 2);
	Check("delta6: the refinery's last, less 20", Library::Gamma7::Last_Shown_Text(&amount, &color) && amount == -20);
	Unsorted::CurrentFrame = 712;
	Run(r);
	Check("delta6: not on a frame off its delay", r.House.Balance == 30 && r.Enemy.Balance == 70);
	r.House.Balance = 5;
	Unsorted::CurrentFrame = 714;
	Run(r);
	Check("delta6: what the owner has", r.House.Balance == 0 && r.Enemy.Balance == 75);
	Check("delta6: within 15 frames: added to the texts", Library::Gamma7::Cash_Texts() == texts + 2
		&& Library::Gamma7::Last_Shown_Text(&amount, &color) && amount == -25);
	Unsorted::CurrentFrame = 763; // past the 15 frames: a new text if any
	Run(r);
	CheckIs("delta6: nothing left to drain: no text", Library::Gamma7::Cash_Texts(), texts + 2);
	AnimTypeClass stock;
	Check("delta6: DrainAnimationType= named", Library::Delta6::Drain_Anim(&r.Victim, &stock) != nullptr
		&& Library::Delta6::Drain_Anim(&r.Victim, &stock) != &stock);
	r.Victim.Type = &quiet;
	CheckIs("delta6: a delay below 1 is 1", Library::Delta6::Drain_Delay(&r.Victim, 100), 1);
	Check("delta6: DrainAnimationType=none: none", Library::Delta6::Drain_Anim(&r.Victim, &stock) == nullptr);
	CheckIs("delta6: no amount given: [CombatDamage]'s", Library::Delta6::Drain_Amount(&r.Victim, 50), 50);
	r.Victim.Type = &r.OtherType;
	Check("delta6: a type with none: [CombatDamage]'s", Library::Delta6::Drain_Anim(&r.Victim, &stock) == &stock
		&& Library::Delta6::Drain_Delay(&r.Victim, 100) == 100);
	HouseClass::CurrentPlayer = nullptr;
	Library::Clear();
	r.Unit.DrainingMe = nullptr;
	r.Victim.Type = &r.OtherType;
	r.Type.ResourceDestination = false;
}

void TestTimers(Rig & r)
{
	Arm(r);
	r.Unit.UnloadTimer.State1 = true;
	r.Unit.UnloadTimer.State2 = true;
	r.Unit.UnloadTimer.Rate2 = 0;
	r.Unit.unknown_bool_41E = 3;
	Run(r);
	Check("unload timer: done", !r.Unit.UnloadTimer.State1 && r.Unit.UnloadTimer.State2);
	CheckIs("+0x41E: counts down", r.Unit.unknown_bool_41E, 2);
	r.Unit.UnloadTimer.State1 = true;
	r.Unit.UnloadTimer.State2 = false;
	r.Unit.unknown_bool_41E = 0;
	Run(r);
	Check("unload timer: closed", !r.Unit.UnloadTimer.State1 && !r.Unit.UnloadTimer.State2);
	CheckIs("+0x41E: stays at 0", r.Unit.unknown_bool_41E, 0);
	r.Unit.UnloadTimer.State1 = false;
}

// Arm for the target steps: a human owner (no overpower or campaign
// check), the victim targeted, a destination (no out-of-reach step).
void ArmTarget(Rig & r)
{
	Arm(r);
	r.House.IsHumanPlayer = true;
	r.Unit.Target = &r.Victim;
	r.Unit.Destination = &r.Victim;
}

void TestTargets(Rig & r)
{
	// A computer gives up a target it can overpower (its own object
	// here), unless berserk.
	Arm(r);
	r.Unit.Target = &r.Victim;
	r.Unit.Destination = &r.Victim;
	r.Victim.Owner = &r.House;
	Run(r);
	Check("overpower: a computer's own object", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	r.Unit.Berzerk = true;
	r.Unit.BerzerkDurationLeft = 5;
	Run(r);
	CheckIs("overpower: kept while berserk", r.Unit.TargetsSet, 1);
	r.Unit.Berzerk = false;
	r.House.IsHumanPlayer = true;
	Run(r);
	CheckIs("overpower: a human's object keeps it", r.Unit.TargetsSet, 1);
	r.Victim.Owner = &r.Enemy;
	r.House.IsHumanPlayer = false;
	Run(r);
	CheckIs("overpower: an enemy cannot be overpowered", r.Unit.TargetsSet, 1);

	// Library Delta 4 (Phobos 0.4): AttackFriendlies= keeps an allied
	// target; gamemd drops it every frame.
	Arm(r);
	r.Unit.Target = &r.Victim;
	r.Unit.Destination = &r.Victim;
	r.Victim.Owner = &r.House;
	r.Type.AttackFriendlies = true;
	Run(r);
	Check("overpower: AttackFriendlies, gamemd drops it", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	Arm(r);
	r.Unit.Target = &r.Victim;
	r.Unit.Destination = &r.Victim;
	r.Victim.Owner = &r.House;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Run(r);
	Library::Clear();
	CheckIs("delta4 overpower: AttackFriendlies keeps it", r.Unit.TargetsSet, 0);
	r.Type.AttackFriendlies = false;

	// A healer (negative damage) gives up what it cannot overpower: a
	// computer's in a campaign, a human's in a multiplayer game.
	WeaponTypeClass & medic = *new WeaponTypeClass;
	medic.Damage = -50;
	Arm(r);
	r.Type.Weapon[0].WeaponType = &medic;
	r.Unit.Target = &r.Victim;
	r.Unit.Destination = &r.Victim;
	Run(r);
	Check("healer: a computer's, in a campaign", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	r.House.IsHumanPlayer = true;
	Run(r);
	CheckIs("healer: not a human's in a campaign", r.Unit.TargetsSet, 1);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Run(r);
	CheckIs("healer: a human's in a multiplayer game", r.Unit.TargetsSet, 2);
	r.Victim.Owner = &r.House;
	Run(r);
	CheckIs("healer: kept on what it can overpower", r.Unit.TargetsSet, 2);
	r.Victim.Owner = &r.Enemy;
	SessionClass::Instance.GameMode = 0;
	r.Type.Weapon[0].WeaponType = nullptr;

	// A target found anew is given up in a mission that does not fight.
	ArmTarget(r);
	r.Unit.ShouldLoseTargetNow = 1;
	r.Unit.CurrentMission = Mission::Sleep;
	Run(r);
	Check("lose now: asleep", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	r.Unit.TargetsSet = 0;
	r.Unit.CurrentMission = Mission::Guard;
	Run(r);
	CheckIs("lose now: not while guarding", r.Unit.TargetsSet, 0);
	r.Unit.CurrentMission = Mission::Wait;
	Run(r);
	CheckIs("lose now: waiting", r.Unit.TargetsSet, 1);
	r.Unit.TargetsSet = 0;
	r.Unit.ShouldLoseTargetNow = 0x100; // only the low byte counts
	Run(r);
	CheckIs("lose now: the byte clear", r.Unit.TargetsSet, 0);

	// Every sixteenth frame, fire errors 5 and 6 drop the target.
	ArmTarget(r);
	r.Unit.ErrorScripted = true;
	r.Unit.FireError = 5;
	Run(r);
	Check("fire error: not asked off the sixteenth frame", r.Unit.FireErrorsAsked == 0 && r.Unit.TargetsSet == 0);
	Unsorted::CurrentFrame = 112;
	Run(r);
	Check("fire error: illegal", r.Unit.FireErrorsAsked == 1 && r.Unit.TargetsSet == 1);
	r.Unit.FireError = 6;
	Run(r);
	CheckIs("fire error: cannot", r.Unit.TargetsSet, 2);
	r.Unit.FireError = 8;
	Run(r);
	CheckIs("fire error: out of range keeps it", r.Unit.TargetsSet, 2);
	r.Unit.FireError = 5;
	r.Unit.CurrentMission = Mission::Capture;
	Run(r);
	Check("fire error: not asked while capturing", r.Unit.FireErrorsAsked == 3 && r.Unit.TargetsSet == 2);

	// Out of reach: another zone (or riding open-topped) has a foot
	// without a destination approach; still without one and not close
	// enough, it gives up.
	ArmTarget(r);
	r.Unit.Destination = nullptr;
	Run(r);
	Check("reach: same zone, nothing", r.Unit.SameZoneAsked == 1 && r.Unit.Approaches == 0 && r.Unit.TargetsSet == 0);
	r.Unit.SameZone = false;
	Run(r);
	Check("reach: approached; close enough", r.Unit.Approaches == 1 && r.Unit.CloseEnoughAsked == 1
		&& r.Unit.TargetsSet == 0);
	r.Unit.CloseEnough = false;
	Run(r);
	Check("reach: too far, given up", r.Unit.Approaches == 2 && r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	r.Unit.SameZone = true;
	r.Unit.InOpenToppedTransport = true;
	Run(r);
	Check("reach: riding open-topped", r.Unit.Approaches == 3 && r.Unit.TargetsSet == 2);
	r.Unit.InOpenToppedTransport = false;
	r.Unit.SameZone = false;
	r.Unit.Destination = &r.Victim;
	int const asked = r.Unit.SameZoneAsked;
	Run(r);
	Check("reach: a foot with a destination is left alone", r.Unit.SameZoneAsked == asked && r.Unit.Approaches == 3);
	r.Unit.Destination = nullptr;
	// Only compared with null: a team member is left alone too.
	r.Unit.Team = reinterpret_cast<TeamClass *>(&r.Victim);
	Run(r);
	Check("reach: a team member is left alone", r.Unit.SameZoneAsked == asked && r.Unit.Approaches == 3);
	r.Unit.Team = nullptr;
}

void TestSelfHeal(Rig & r)
{
	RulesClass & rules = *RulesClass::Instance;
	rules.SelfHealUnitFrames = 1000;
	rules.SelfHealUnitAmount = 10;
	rules.SelfHealInfantryFrames = 500;
	rules.SelfHealInfantryAmount = 3;
	Arm(r);
	r.Unit.Health = 150;
	r.House.UnitsSelfHeal = 2;
	Run(r);
	CheckIs("self-heal: not off the frame", r.Unit.Health, 150);
	Unsorted::CurrentFrame = 1000;
	Run(r);
	CheckIs("self-heal: the house's step", r.Unit.Health, 170);
	r.Unit.Health = 195;
	Run(r);
	CheckIs("self-heal: held to the strength", r.Unit.Health, 200);
	r.House.UnitsSelfHeal = 0;
	r.Unit.Health = 150;
	Run(r);
	CheckIs("self-heal: not without the house's buildings", r.Unit.Health, 150);
	// An organic vehicle heals like infantry.
	r.Type.Organic = true;
	r.House.UnitsSelfHeal = 2;
	r.House.InfantrySelfHeal = 1;
	Run(r);
	CheckIs("self-heal: organic, the infantry step", r.Unit.Health, 153);
	r.Type.Organic = false;
}

void TestSensing(Rig & r)
{
	Arm(r);
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	Run(r);
	CheckIs("sensing: no field", r.Unit.SensedCount, 0);
	cell->CloakedByHouses = 1u << 0; // the owner's
	Run(r);
	CheckIs("sensing: uncloaked in its owner's field", r.Unit.SensedCount, 1);
	r.Unit.CloakState = 2;
	Run(r);
	CheckIs("sensing: cloaked inside", r.Unit.SensedCount, 1);
	cell->CloakedByHouses = 1u << 1; // another house's
	Run(r);
	CheckIs("sensing: cloaked outside its owner's field", r.Unit.SensedCount, 2);
	r.Unit.CloakState = 1;
	Run(r);
	CheckIs("sensing: cloaking", r.Unit.SensedCount, 2);
	cell->CloakedByHouses = 0;
}

void TestSparks(Rig & r)
{
	RulesClass & rules = *RulesClass::Instance;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	rules.ConditionYellowSparkingProbability = 2.0; // always
	rules.ConditionRedSparkingProbability = 0.0;    // never
	ParticleSystemTypeClass & smoke = *new ParticleSystemTypeClass;
	ParticleSystemTypeClass & sparks = *new ParticleSystemTypeClass;
	smoke.BehavesLike = 1;
	sparks.BehavesLike = 3;
	r.Type.DamageParticleSystems.AddItem(&smoke);
	r.Type.DamageParticleSystems.AddItem(&sparks);

	Arm(r);
	r.Type.DamageSparks = true;
	r.Unit.Health = 80; // 0.4: yellow
	Randomizer expected = ScenarioClass::Instance->Random;
	Run(r);
	// Two draws: the chance and the pick among the one spark system.
	expected.RandomRanged(0, 0x7FFFFFFE);
	expected.RandomRanged(0, 0);
	Check("sparks: the chance and the pick drawn",
		ScenarioClass::Instance->Random.RandomRanged(0, 1 << 20) == expected.RandomRanged(0, 1 << 20));
	ParticleSystemClass * const made = r.Unit.SparkParticleSystem;
	Check("sparks: a system of the spark type, owned by the vehicle", made != nullptr && made->Type == &sparks
		&& made->Owner == &r.Unit);

	delete made; // leaves ParticleSystemClass::Array as it was
	r.Unit.SparkParticleSystem = nullptr;
	r.Unit.Health = 40; // 0.2: red, never
	expected = ScenarioClass::Instance->Random;
	Run(r);
	expected.RandomRanged(0, 0x7FFFFFFE);
	Check("sparks: red, the chance drawn and missed", r.Unit.SparkParticleSystem == nullptr
		&& ScenarioClass::Instance->Random.RandomRanged(0, 1 << 20) == expected.RandomRanged(0, 1 << 20));

	r.Unit.Health = 120; // 0.6: above yellow
	expected = ScenarioClass::Instance->Random;
	Run(r);
	Check("sparks: none above yellow, nothing drawn", r.Unit.SparkParticleSystem == nullptr
		&& ScenarioClass::Instance->Random.RandomRanged(0, 1 << 20) == expected.RandomRanged(0, 1 << 20));

	r.Type.DamageParticleSystems.Clear();
	r.Type.DamageParticleSystems.AddItem(&smoke);
	r.Unit.Health = 80;
	expected = ScenarioClass::Instance->Random;
	Run(r);
	Check("sparks: no spark system, nothing drawn", r.Unit.SparkParticleSystem == nullptr
		&& ScenarioClass::Instance->Random.RandomRanged(0, 1 << 20) == expected.RandomRanged(0, 1 << 20));
	r.Type.DamageParticleSystems.Clear();
	r.Type.DamageSparks = false;
}

void TestEmp(Rig & r)
{
	AnimTypeClass & sparkles = *new AnimTypeClass;
	AnimTypeClass & other = *new AnimTypeClass;
	RulesClass::Instance->EMPulseSparkles = &sparkles;
	FakeAnim & mine = *new FakeAnim;
	FakeAnim & elsewhere = *new FakeAnim;
	FakeAnim & different = *new FakeAnim;
	mine.Type = &sparkles;
	elsewhere.Type = &sparkles;
	different.Type = &other;
	Arm(r);
	mine.OwnerObject = &r.Unit;
	elsewhere.OwnerObject = &r.Victim;
	different.OwnerObject = &r.Unit;
	for (FakeAnim * anim : {&mine, &elsewhere, &different}) {
		anim->RemainingIterations = 5;
		AnimClass::Array.AddItem(anim);
	}

	r.Unit.EMPLockRemaining = 2;
	Run(r);
	Check("emp: counts down", r.Unit.EMPLockRemaining == 1 && r.Loco.PowerOns == 0 && mine.RemainingIterations == 5);
	Run(r);
	Check("emp: over, the locomotor powered on", r.Unit.EMPLockRemaining == 0 && r.Loco.PowerOns == 1);
	Check("emp: its own sparkles stop repeating", mine.RemainingIterations == 0 && elsewhere.RemainingIterations == 5
		&& different.RemainingIterations == 5);
	Run(r);
	CheckIs("emp: nothing more at 0", r.Loco.PowerOns, 1);

	for (FakeAnim * anim : {&mine, &elsewhere, &different}) {
		AnimClass::Array.RemoveItem(AnimClass::Array.FindItemIndex(anim));
	}
	RulesClass::Instance->EMPulseSparkles = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Rig & rig = *new Rig;
	TestBerzerk(rig);
	TestEstimatedHealth(rig);
	TestPromotion(rig);
	TestNewUpgrade(rig);
	TestDrain(rig);
	TestTimers(rig);
	TestTargets(rig);
	TestSelfHeal(rig);
	TestSensing(rig);
	TestSparks(rig);
	TestEmp(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
