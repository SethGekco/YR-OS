// A techno's own answers to its radio (wave 12a).
// VERIFIES 0x6F4AB0 (TechnoClass::ReceiveCommand)
//
// Expected values by hand from the disassembly (the switch's byte and jump
// tables at 0x6F4E88 / 0x6F4E5C read out). The sender is a visitor that
// records what it hears and answers from a field; RadioClass's body
// (converted) records each new command in LastCommands, which the tests
// set to -1 first, so a recorded command shows that RadioClass was asked.
// The repair costs: Cost 400, Strength 100, [General] RepairStep 10 and
// RepairPercent 0.25 give 400 / (100 / 10) = 40 * 0.25 = 10 credits for
// 10 health (TechnoTypeClass's converted bodies); the health fraction is
// compared with the rules' double at +0x16F8 (1.0 here) and ConditionYellow
// (0.5).
#include "w10a_world.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "housetype/housetypeclass.h"
#include "parasite/parasiteclass.h"
#include "particle/particlesystemclass.h"
#include "runtime/fixes.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

RadioCommand const Positive = RadioCommand::AnswerPositive;
RadioCommand const Negative = RadioCommand::AnswerNegative;
RadioCommand const Invalid = RadioCommand::AnswerInvalid;

RadioCommand Command(int value)
{
	return static_cast<RadioCommand>(value);
}

// The sender: records what it heard and from whom.
class Visitor : public FakeTechno
{
public:
	Visitor() : FakeTechno(AbstractType::Infantry) {}
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *&) override
	{
		Heard.push_back(static_cast<int>(command));
		From = from;
		return Answer;
	}
	std::vector<int> Heard;
	TechnoClass * From = nullptr;
	RadioCommand Answer = RadioCommand::AnswerPositive;
};

// A particle system that only counts being told to go.
class Smoke : public ParticleSystemClass
{
public:
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
	void UnInit() override { ++Gone; }
	int Gone = 0;
};

// A techno whose turret weapon the test chooses.
class Gunner : public FakeTechno
{
public:
	Gunner() : FakeTechno(AbstractType::Infantry) {}
	WeaponStruct * GetTurretWeapon() override
	{
		++TurretAsked;
		return Turret;
	}
	WeaponStruct * Turret = nullptr;
	int TurretAsked = 0;
};

// Asks `self` through TechnoClass's body, RadioClass's record cleared
// first.
template<class T>
RadioCommand Ask(T & self, TechnoClass * from, RadioCommand command, AbstractClass * data = nullptr)
{
	self.LastCommands[0] = -1;
	AbstractClass * value = data;
	return self.TechnoClass::ReceiveCommand(from, command, value);
}

bool Reached(RadioClass const & self, RadioCommand command)
{
	return self.LastCommands[0] == static_cast<int>(command);
}

void TestLinks()
{
	Visitor from;
	FakeTechno self(AbstractType::Infantry);
	self.RadioLinks.SetCapacity(1, nullptr);
	self.RadioLinks.Items[0] = &from;

	// NotifyUnlink: RadioClass forgets the sender; a tethered pair also
	// sends RequestUntether back. The answer is positive either way.
	Check("unlink: positive", Ask(self, &from, RadioCommand::NotifyUnlink) == Positive);
	Check("unlink: RadioClass forgot the link", Reached(self, RadioCommand::NotifyUnlink)
		&& self.RadioLinks.Items[0] == nullptr);
	Check("unlink: nothing sent untethered", from.Heard.empty());
	self.IsTether = true;
	Ask(self, &from, RadioCommand::NotifyUnlink);
	Check("unlink, only this one tethered: nothing sent", from.Heard.empty());
	from.IsTether = true;
	Ask(self, &from, RadioCommand::NotifyUnlink);
	Check("unlink, both tethered: RequestUntether to the sender", from.Heard.size() == 1 && from.Heard[0] == 25
		&& from.From == &self && self.IsTether && from.IsTether);
	from.Heard.clear();
	self.IsTether = false;
	from.IsTether = false;

	// NotifyBeginLoad, RequestUnload, RequestDockRefinery: RequestTether to
	// the sender, then RadioClass; positive whatever the sender answers.
	from.Answer = Negative;
	int const loaders[3] = {7, 9, 22};
	for (int command : loaders) {
		from.Heard.clear();
		bool const positive = Ask(self, &from, Command(command)) == Positive;
		Check("load: positive, RequestTether sent, RadioClass asked", positive && from.Heard.size() == 1
			&& from.Heard[0] == 24 && Reached(self, Command(command)));
	}
	from.Answer = Positive;

	// NotifyUnloaded: RequestUntether, then NotifyUnlink, whose answer is
	// the answer; RadioClass is not asked.
	from.Heard.clear();
	from.Answer = Command(33);
	Check("unloaded: the sender's answer to NotifyUnlink", Ask(self, &from, RadioCommand::NotifyUnloaded) == Command(33));
	Check("unloaded: untether, then unlink", from.Heard.size() == 2 && from.Heard[0] == 25 && from.Heard[1] == 3
		&& !Reached(self, RadioCommand::NotifyUnloaded));
	from.Answer = Positive;
}

void TestTethers()
{
	Visitor from;
	FakeTechno self(AbstractType::Infantry);

	// Each request switches its flag and echoes the command; asked again
	// it goes to RadioClass (which answers invalid).
	Check("tether: positive", Ask(self, &from, RadioCommand::RequestTether) == Positive && self.IsTether);
	Check("tether: echoed, RadioClass not asked", from.Heard.size() == 1 && from.Heard[0] == 24
		&& !Reached(self, RadioCommand::RequestTether));
	Check("tether again: RadioClass's answer", Ask(self, &from, RadioCommand::RequestTether) == Invalid
		&& Reached(self, RadioCommand::RequestTether) && from.Heard.size() == 1);
	Check("untether: positive", Ask(self, &from, RadioCommand::RequestUntether) == Positive && !self.IsTether
		&& from.Heard.size() == 2 && from.Heard[1] == 25);
	Check("untether again: RadioClass's answer", Ask(self, &from, RadioCommand::RequestUntether) == Invalid
		&& Reached(self, RadioCommand::RequestUntether));
	from.Heard.clear();
	Check("alternative tether: positive", Ask(self, &from, RadioCommand::RequestAlternativeTether) == Positive
		&& self.IsAlternativeTether && !self.IsTether && from.Heard.size() == 1 && from.Heard[0] == 26);
	Check("alternative tether again: RadioClass's answer",
		Ask(self, &from, RadioCommand::RequestAlternativeTether) == Invalid && from.Heard.size() == 1);
	Check("alternative untether: positive", Ask(self, &from, RadioCommand::RequestAlternativeUntether) == Positive
		&& !self.IsAlternativeTether && from.Heard.size() == 2 && from.Heard[1] == 27);
	Check("alternative untether again: RadioClass's answer",
		Ask(self, &from, RadioCommand::RequestAlternativeUntether) == Invalid);

	// An aircraft of an AirportBound type leaves RequestTether to
	// RadioClass (0x6F4B23: kind 2, +0x6C4, +0xE0D); of another type it
	// tethers, as does a unit of a CrateGoodie type (a harvester).
	static AircraftTypeClass bound;
	bound.AirportBound = true;
	FakeAircraft plane;
	plane.Type = &bound;
	from.Heard.clear();
	Check("tether, airport bound: RadioClass's answer", Ask(plane, &from, RadioCommand::RequestTether) == Invalid
		&& !plane.IsTether && from.Heard.empty());
	bound.AirportBound = false;
	Check("tether, another aircraft: tethered", Ask(plane, &from, RadioCommand::RequestTether) == Positive
		&& plane.IsTether && from.Heard.size() == 1);
	plane.Type = nullptr;
	static UnitTypeClass goodie;
	goodie.CrateGoodie = true;
	FakeUnit unit;
	unit.Type = &goodie;
	from.Heard.clear();
	Check("tether, crate goodie unit: tethered", Ask(unit, &from, RadioCommand::RequestTether) == Positive
		&& unit.IsTether && from.Heard.size() == 1);
	unit.Type = nullptr;
}

// A damaged vehicle of house `house` at the repair bay.
struct Repair
{
	Repair()
	{
		world.Rules.RepairStep = 10;
		world.Rules.RepairPercent = 0.25;
		world.Rules.unknown_double_16F8 = 1.0;
		world.Rules.ConditionYellow = 0.5;
		Type.Strength = 100;
		Type.Cost = 400;
		House.Type = &Country;
		House.Balance = 100;
		Self.TypePtr = &Type;
		Self.Owner = &House;
		Self.Health = 50;
		Self.EstimatedHealth = 50;
		Self.DamageParticleSystem = &Smoke;
	}
	~Repair()
	{
		Self.DamageParticleSystem = nullptr;
		world.Rules.RepairStep = 0;
		world.Rules.RepairPercent = 0.0;
		world.Rules.unknown_double_16F8 = 0.0;
		world.Rules.ConditionYellow = 0.0;
	}
	RadioCommand Ask() { return ::Ask(Self, &From, RadioCommand::RequestRepair); }
	HouseTypeClass Country;
	HouseClass House;
	UnitTypeClass Type;
	Visitor From;
	class Smoke Smoke;
	FakeFoot Self{AbstractType::Unit};
};

void TestRepair()
{
	{
		Repair bay;
		bay.Self.Health = 100;
		Check("repair, full: negative, nothing paid", bay.Ask() == Negative && bay.House.Balance == 100
			&& bay.Self.Health == 100);
		bay.Self.Health = 50;
		bay.House.Balance = 9;
		Check("repair, 9 credits for 10: blocked", bay.Ask() == Command(32) && bay.House.Balance == 9
			&& bay.Self.Health == 50 && bay.Self.EstimatedHealth == 50);
		bay.House.Balance = 100;
		Check("repair, a step: positive", bay.Ask() == Positive);
		Check("repair, a step: 10 credits for 10 health", bay.House.Balance == 90 && bay.Self.Health == 60
			&& bay.Self.EstimatedHealth == 60);
		Check("repair, above yellow (0.6): the smoke goes", bay.Smoke.Gone == 1);
		Check("repair: RadioClass not asked", !Reached(bay.Self, RadioCommand::RequestRepair));
	}
	{
		// Exactly yellow afterwards (0.5) keeps the smoke, unless more than
		// 10 leptons under the ground.
		Repair bay;
		bay.Self.Health = 40;
		bay.Self.EstimatedHealth = 7;
		bay.Self.Height = -10;
		Check("repair to yellow: positive", bay.Ask() == Positive && bay.Self.Health == 50
			&& bay.Self.EstimatedHealth == 17);
		Check("repair to yellow, 10 under: the smoke stays", bay.Smoke.Gone == 0);
		bay.Self.Health = 30;
		bay.Self.Height = -11;
		bay.Ask();
		Check("repair to 0.4, 11 under: the smoke goes", bay.Smoke.Gone == 1 && bay.Self.Health == 40);
		bay.Self.DamageParticleSystem = nullptr;
		bay.Self.Health = 60;
		Check("repair, no smoke: positive", bay.Ask() == Positive && bay.Self.Health == 70);
	}
	{
		// Through full: both healths become Strength, done.
		Repair bay;
		bay.Self.Health = 95;
		bay.Self.EstimatedHealth = 95;
		Check("repair through full: done", bay.Ask() == Command(33) && bay.Self.Health == 100
			&& bay.Self.EstimatedHealth == 100 && bay.House.Balance == 90);
		// Exactly full: done as well.
		bay.Self.Health = 90;
		Check("repair to full: done", bay.Ask() == Command(33) && bay.Self.Health == 100);
	}
	if constexpr (Fixes::Enabled) {
		// No repair step in the rules: 1 credit, and the step taken as 1
		// (the executable divides by zero for the cost).
		Repair bay;
		world.Rules.RepairStep = 0;
		Check("repair, step 0: positive (fix)", bay.Ask() == Positive && bay.House.Balance == 99 && bay.Self.Health == 51);
	}
	{
		// A terror drone inside is shaken out: 50 frames of suppression,
		// so it dies on the spot and the vehicle is let go.
		Repair bay;
		Unsorted::CurrentFrame = 300;
		static UnitTypeClass droneType;
		FakeFoot drone(AbstractType::Unit);
		drone.TypePtr = &droneType;
		drone.Health = 40;
		ParasiteClass * const parasite = new ParasiteClass(&drone);
		parasite->Victim = &bay.Self;
		drone.ParasiteImUsing = parasite;
		bay.Self.ParasiteEatingMe = &drone;
		Check("repair, eaten: positive", bay.Ask() == Positive && bay.Self.Health == 60);
		Check("repair, eaten: the parasite suppressed for 50 frames", parasite->SuppressionTimer.StartTime == 300
			&& parasite->SuppressionTimer.TimeLeft == 50);
		Check("repair, eaten: the drone dies, the vehicle is let go", drone.Health == 0 && drone.UnInits == 1
			&& bay.Self.ParasiteEatingMe == nullptr && parasite->Victim == nullptr
			&& bay.Self.ParalysisTimer.StartTime == 300 && bay.Self.ParalysisTimer.TimeLeft == 0);
		// FootClass's destructor would delete it again.
		drone.ParasiteImUsing = nullptr;
		delete parasite;
		Unsorted::CurrentFrame = 100;
	}
}

void TestAttackAndReload()
{
	Visitor target;
	Gunner self;
	self.QueuedMission = Mission::None;
	self.CurrentMission = Mission::Guard;
	// No turret weapon, or one without a type: RadioClass's answer.
	Check("attack, no weapon: RadioClass's answer", Ask(self, nullptr, RadioCommand::RequestAttack, &target) == Invalid
		&& Reached(self, RadioCommand::RequestAttack) && self.TargetsSet == 0);
	WeaponStruct weapon{};
	self.Turret = &weapon;
	Check("attack, a weapon without a type: RadioClass's answer",
		Ask(self, nullptr, RadioCommand::RequestAttack, &target) == Invalid && self.TargetsSet == 0);
	static WeaponTypeClass gun;
	weapon.WeaponType = &gun;
	Check("attack: positive", Ask(self, nullptr, RadioCommand::RequestAttack, &target) == Positive);
	Check("attack: the data is the target, Attack queued", self.TargetsSet == 1 && self.LastTargetSet == &target
		&& self.QueuedMission == Mission::Attack && !Reached(self, RadioCommand::RequestAttack));

	// Reload: a round more until the type's Ammo.
	static UnitTypeClass type;
	type.Ammo = 2;
	FakeTechno loader(AbstractType::Aircraft);
	loader.TypePtr = &type;
	loader.Ammo = 1;
	Check("reload: positive, one more", Ask(loader, nullptr, RadioCommand::RequestReload) == Positive && loader.Ammo == 2);
	Check("reload, full: negative", Ask(loader, nullptr, RadioCommand::RequestReload) == Negative && loader.Ammo == 2
		&& !Reached(loader, RadioCommand::RequestReload));
	loader.Ammo = 5;
	Check("reload, above the type's: one more still", Ask(loader, nullptr, RadioCommand::RequestReload) == Positive
		&& loader.Ammo == 6);
}

void TestOthers()
{
	Visitor from;
	FakeTechno self(AbstractType::Infantry);
	// Everything else is RadioClass's: a redraw is positive, an unknown
	// command invalid, a request for a link from an ally positive.
	Check("redraw: RadioClass's answer", Ask(self, &from, RadioCommand::RequestRedraw) == Positive
		&& Reached(self, RadioCommand::RequestRedraw));
	Check("command 4: RadioClass's answer", Ask(self, &from, Command(4)) == Invalid && Reached(self, Command(4)));
	Check("command 40: RadioClass's answer", Ask(self, &from, Command(40)) == Invalid && Reached(self, Command(40)));
	Check("command 23: RadioClass's answer", Ask(self, &from, Command(23)) == Invalid && Reached(self, Command(23)));
	Check("nothing sent", from.Heard.empty());
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	int const parasites = ParasiteClass::Array.Count;
	TestLinks();
	TestTethers();
	TestRepair();
	TestAttackAndReload();
	TestOthers();
	Check("every parasite gone again", ParasiteClass::Array.Count == parasites);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
