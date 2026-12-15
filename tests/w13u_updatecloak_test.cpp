// TechnoClass slot 260, UpdateCloak (wave 13b, upper range): the uncloaked
// object's way into cloaking (the reasons it may not, the veteran ability,
// a WeaponsFactory link, the stage's step, the red-health chance), the
// cloaking object's look deciding (the darkened, badly hurt object's chance
// to uncloak; cloaked at the shadowy or hidden look, the aimers kept, a
// flag carrier revealed, a computer's unit scattering), the cloaked object
// uncloaking when it should not be cloaked, and the uncloaking object's end
// (the delay timer at CloakDelay x 900 rounded toward zero) or its return to
// cloaking. Expected values by hand from the disassembly; the delay
// (1/3 minute: 299 frames, where rounding to nearest would give 300) by the
// Python fractions model in /tmp/w13u/notes.md; the random draws by the
// converted randomizer on a copy of the scenario's. The body is called by
// its qualified name on the wave 10a world's fake unit with the predicates
// it asks scripted.
// VERIFIES 0x6FB740
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
std::vector<TechnoClass *> retargeted; // the aimers told to aim again, in order

struct Cloaker : FakeUnit
{
	bool IsCloakable() const override { return CloakableAnswer; }
	bool IsUnderEMP() const override { return EMPAnswer; }
	bool IsParalyzed() const override { return ParalyzedAnswer; }
	bool IsWarpingIn() const override { return WarpingInAnswer; }
	bool IsReadyToCloak() const override { return ReadyAnswer; }
	bool ShouldNotBeCloaked() const override { return ShouldNotAnswer; }
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override
	{
		++Looks;
		LastLookOwner = specificOwner;
		LastLookAsker = whoIsAsking;
		return Look;
	}
	void Reveal() override { ++Reveals; }
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}

	bool CloakableAnswer = true;
	bool EMPAnswer = false;
	bool ParalyzedAnswer = false;
	bool WarpingInAnswer = false;
	bool ReadyAnswer = true;
	bool ShouldNotAnswer = false;
	int Look = 0;
	mutable int Looks = 0;
	mutable short LastLookOwner = -1;
	mutable HouseClass * LastLookAsker = reinterpret_cast<HouseClass *>(1);
	int Reveals = 0;
	int Scatters = 0;
	CoordStruct LastScatter{1, 1, 1};
	bool LastScatterMission = false;
	bool LastScatterDestination = true;
};

struct Aimer : FakeUnit
{
	void SetTarget(AbstractClass * target) override
	{
		retargeted.push_back(this);
		LastTargetSet = target;
	}
};

struct Rig
{
	HouseClass House;
	HouseClass Other;
	UnitTypeClass Type;
	Cloaker Unit;
};

void Arm(Rig & r)
{
	RulesClass::Instance->ConditionRed = 0.25;
	RulesClass::Instance->CloakDelay = 0.0;
	r.House.ArrayIndex = 2;
	r.House.IsHumanPlayer = false;
	r.Other.ArrayIndex = 5;
	r.Type.Strength = 100;
	r.Type.VeteranAbilities.Flags[6] = false;
	r.Type.EliteAbilities.Flags[6] = false;
	Cloaker & u = r.Unit;
	u.Type = &r.Type;
	u.Owner = &r.House;
	u.InLimbo = true;
	u.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	u.Health = 100;
	u.Veterancy = VeterancyStruct(0.0f);
	u.BeingWarpedOut = false;
	u.CloakableAnswer = true;
	u.EMPAnswer = false;
	u.ParalyzedAnswer = false;
	u.WarpingInAnswer = false;
	u.ReadyAnswer = true;
	u.ShouldNotAnswer = false;
	u.Look = 0;
	u.Looks = 0;
	u.Reveals = 0;
	u.Scatters = 0;
	u.FlagHouseIndex = -1;
	u.CloakState = 0;
	u.CloakProgress = StageClass{};
	u.CloakDelayTimer = CDTimerClass{};
	u.RadioLinks.Items[0] = nullptr;
	u.Cloaks = 0;
	u.Uncloaks = 0;
	u.Marks = 0;
	u.Disappears = 0;
	u.LastCloakSilent = true;
	retargeted.clear();
}

// The scenario draw the next RandomRanged(0, 99) will give.
int NextDraw()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, 99);
}

// Seeds the scenario's randomizer until its next draw is (or is not) below
// `limit`.
void SeedDraw(int limit, bool below)
{
	for (unsigned seed = 1; seed < 100000; ++seed) {
		ScenarioClass::Instance->Random = Randomizer(seed);
		if ((NextDraw() < limit) == below) {
			return;
		}
	}
	Check("a seed for the draw", false);
}

void TestUncloaked(Rig & r)
{
	Cloaker & u = r.Unit;
	Arm(r);
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: healthy and ready cloaks with the sound", u.Cloaks == 1 && !u.LastCloakSilent);
	Check("uncloaked: the stage without a rate does not step", !u.CloakProgress.HasChanged && u.CloakProgress.Value == 0);

	// Each reason it cannot cloak by itself stops it, the stage untouched.
	struct Reason
	{
		char const * what;
		void (*set)(Cloaker &);
	};
	Reason const reasons[] = {
		{"uncloaked: not cloakable", [](Cloaker & c) { c.CloakableAnswer = false; }},
		{"uncloaked: under EMP", [](Cloaker & c) { c.EMPAnswer = true; }},
		{"uncloaked: paralyzed", [](Cloaker & c) { c.ParalyzedAnswer = true; }},
		{"uncloaked: being warped out", [](Cloaker & c) { c.BeingWarpedOut = true; }},
		{"uncloaked: warping in", [](Cloaker & c) { c.WarpingInAnswer = true; }},
	};
	for (Reason const & reason : reasons) {
		Arm(r);
		reason.set(u);
		u.CloakProgress.HasChanged = true;
		u.TechnoClass::UpdateCloak(false);
		Check(reason.what, u.Cloaks == 0 && u.CloakProgress.HasChanged);
	}

	// The CLOAK ability (6) lets a veteran or elite go on regardless.
	Arm(r);
	u.EMPAnswer = true;
	u.Veterancy = VeterancyStruct(1.0f);
	r.Type.EliteAbilities.Flags[6] = true;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: a veteran has no elite ability", u.Cloaks == 0);
	r.Type.VeteranAbilities.Flags[6] = true;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: a veteran with the ability", u.Cloaks == 1);
	r.Type.VeteranAbilities.Flags[6] = false;
	u.Veterancy = VeterancyStruct(2.0f);
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: an elite with the elite ability", u.Cloaks == 2);
	r.Type.EliteAbilities.Flags[6] = false;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: an elite without either", u.Cloaks == 2);

	// A first link that is a WeaponsFactory building stops it; another
	// building does not.
	Arm(r);
	static BuildingTypeClass factoryType;
	FakeBuilding factory;
	factory.Type = &factoryType;
	factoryType.WeaponsFactory = true;
	u.RadioLinks.Items[0] = &factory;
	u.CloakProgress.HasChanged = true;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: linked to a weapons factory", u.Cloaks == 0 && u.CloakProgress.HasChanged);
	factoryType.WeaponsFactory = false;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: linked to another building", u.Cloaks == 1);
	u.RadioLinks.Items[0] = nullptr;
	Retire(factory);

	// The stage steps once its timer has run out and it has a rate.
	Arm(r);
	u.ReadyAnswer = false;
	u.CloakProgress.Value = 3;
	u.CloakProgress.Step = 2;
	u.CloakProgress.Rate = 5;
	u.CloakProgress.Timer.StartTime = Unsorted::CurrentFrame - 10;
	u.CloakProgress.Timer.TimeLeft = 4;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: the stage steps", u.CloakProgress.HasChanged && u.CloakProgress.Value == 5);
	Check("uncloaked: its timer restarts with the rate",
		u.CloakProgress.Timer.StartTime == Unsorted::CurrentFrame && u.CloakProgress.Timer.TimeLeft == 5);
	Check("uncloaked: not ready, no cloak", u.Cloaks == 0);
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: the timer still running, no step", !u.CloakProgress.HasChanged && u.CloakProgress.Value == 5);

	// At ConditionRed or below it cloaks only on a draw below 4.
	Arm(r);
	u.Health = 25;
	SeedDraw(4, true);
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: at red, a draw below 4 cloaks", u.Cloaks == 1 && !u.LastCloakSilent);
	SeedDraw(4, false);
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaked: at red, a draw of 4 or more does not", u.Cloaks == 1);
}

void TestCloaking(Rig & r)
{
	Cloaker & u = r.Unit;

	// A stage without a rate gets rate 1; the look is asked for its owner.
	Arm(r);
	u.CloakState = 1;
	u.Look = 4;
	u.CloakProgress.Value = -3;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: marked changed", u.Marks == 1 && u.LastMark == MarkType::Change);
	Check("cloaking: rate 1, timer at 1", u.CloakProgress.Rate == 1
		&& u.CloakProgress.Timer.StartTime == Unsorted::CurrentFrame && u.CloakProgress.Timer.TimeLeft == 1);
	Check("cloaking: a stage below 0 is kept at 0", u.CloakProgress.Value == 0);
	Check("cloaking: the look asked as (1, null)", u.Looks == 1 && u.LastLookOwner == 1 && u.LastLookAsker == nullptr);
	Check("cloaking: look 4 leaves it cloaking", u.CloakState == 1 && u.Uncloaks == 0 && u.Disappears == 0);

	// Darkened (2): a healthy object goes on; a badly hurt one uncloaks
	// silently on a draw below 10.
	Arm(r);
	u.CloakState = 1;
	u.Look = 2;
	SeedDraw(10, true);
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: darkened and healthy", u.Uncloaks == 0 && u.CloakState == 1);
	u.Health = 25;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: darkened at red, a draw below 10 uncloaks", u.Uncloaks == 1);
	SeedDraw(10, false);
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: darkened at red, a draw of 10 or more does not", u.Uncloaks == 1);

	// Shadowy (3): cloaked. The aimers whose house senses its cell, or of
	// its own house, aim at it again after it disappears, last collected
	// first (collected from the end of the techno array).
	Arm(r);
	CellClass & cell = world->At(5, 5);
	cell.SensorsOfHouses[5] = 1;
	Aimer sensing;   // the other house, sensing the cell
	Aimer own;       // its own house
	Aimer blind;     // a house that does not sense the cell
	Aimer idle;      // aims elsewhere
	HouseClass third;
	third.ArrayIndex = 7;
	sensing.Owner = &r.Other;
	own.Owner = &r.House;
	blind.Owner = &third;
	idle.Owner = &r.Other;
	sensing.Target = &u;
	own.Target = &u;
	blind.Target = &u;
	idle.Target = nullptr;
	u.CloakState = 1;
	u.Look = 3;
	u.CloakProgress.Value = 6;
	u.CloakProgress.Rate = 4;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: shadowy is cloaked", u.CloakState == 2);
	Check("cloaking: the stage at 0 without a rate", u.CloakProgress.Value == 0 && u.CloakProgress.Rate == 0
		&& u.CloakProgress.Timer.StartTime == Unsorted::CurrentFrame && u.CloakProgress.Timer.TimeLeft == 0);
	Check("cloaking: marked changed twice", u.Marks == 2);
	Check("cloaking: disappears for the moment", u.Disappears == 1 && !u.LastDisappearPermanent);
	Check("cloaking: two aimers aim again", retargeted.size() == 2);
	if (retargeted.size() == 2) {
		// The array holds the cloaker, then sensing, own, blind, idle: own
		// is collected first, so sensing is told first.
		Check("cloaking: the earlier aimer is told first", retargeted[0] == &sensing && retargeted[1] == &own);
		Check("cloaking: they aim at it", sensing.LastTargetSet == &u && own.LastTargetSet == &u);
	}
	Check("cloaking: a computer's unit scatters", u.Scatters == 1 && u.LastScatter == CoordStruct{0, 0, 0}
		&& u.LastScatterMission && !u.LastScatterDestination);
	Check("cloaking: not revealed", u.Reveals == 0);

	// Hidden (5), a human's unit: cloaked, no scatter.
	Arm(r);
	r.House.IsHumanPlayer = true;
	u.CloakState = 1;
	u.Look = 5;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: hidden is cloaked", u.CloakState == 2 && u.Disappears == 1);
	Check("cloaking: a human's unit does not scatter", u.Scatters == 0);

	// A flag carrier is revealed instead of disappearing; it still scatters.
	Arm(r);
	u.CloakState = 1;
	u.Look = 3;
	u.FlagHouseIndex = 4;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaking: a flag carrier is revealed", u.CloakState == 2 && u.Reveals == 1 && u.Disappears == 0);
	Check("cloaking: no aimers asked", retargeted.empty());
	Check("cloaking: the flag carrier scatters", u.Scatters == 1);

	// Library Delta 4 (Phobos 0.4): a computer's unit stays.
	Arm(r);
	u.CloakState = 1;
	u.Look = 5;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	u.TechnoClass::UpdateCloak(false);
	Library::Clear();
	Check("delta4 cloaking: a computer's unit cloaks, no scatter", u.CloakState == 2 && u.Scatters == 0);

	cell.SensorsOfHouses[5] = 0;
	sensing.Target = own.Target = blind.Target = nullptr;
	Arm(r);
}

void TestCloakedAndUncloaking(Rig & r)
{
	Cloaker & u = r.Unit;

	// Cloaked (2).
	Arm(r);
	u.CloakState = 2;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaked: stays cloaked", u.Uncloaks == 0 && u.Looks == 0 && u.Marks == 0);
	u.ShouldNotAnswer = true;
	u.TechnoClass::UpdateCloak(false);
	Check("cloaked: uncloaks when it should not be cloaked", u.Uncloaks == 1);

	// Uncloaking (3), looking normal: uncloaked, the delay at 1/3 minute
	// = 299 frames (the product rounded toward zero below 300).
	Arm(r);
	RulesClass::Instance->CloakDelay = 1.0 / 3.0;
	u.CloakState = 3;
	u.Look = 0;
	u.CloakProgress.Value = 7;
	u.CloakProgress.Rate = 3;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaking: normal is uncloaked", u.CloakState == 0);
	Check("uncloaking: the stage at 0 without a rate", u.CloakProgress.Value == 0 && u.CloakProgress.Rate == 0
		&& u.CloakProgress.Timer.TimeLeft == 0);
	CheckIs("uncloaking: the delay, rounded toward zero", u.CloakDelayTimer.TimeLeft, 299);
	CheckIs("uncloaking: the delay starts now", u.CloakDelayTimer.StartTime, Unsorted::CurrentFrame);
	CheckIs("uncloaking: marked changed twice", u.Marks, 2);

	// Indistinct (1): back to cloaking, silently, when ready.
	Arm(r);
	u.CloakState = 3;
	u.Look = 1;
	u.ReadyAnswer = false;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaking: indistinct, not ready", u.Cloaks == 0 && u.CloakState == 3 && u.Marks == 1);
	u.ReadyAnswer = true;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaking: indistinct and ready cloaks silently", u.Cloaks == 1 && u.LastCloakSilent);
	u.Look = 2;
	u.TechnoClass::UpdateCloak(false);
	Check("uncloaking: another look does nothing", u.Cloaks == 1 && u.CloakState == 3);
	Arm(r);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Rig & rig = *new Rig;
	TestUncloaked(rig);
	TestCloaking(rig);
	TestCloakedAndUncloaking(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
