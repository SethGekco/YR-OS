// TechnoClass::ShouldLookForTarget and Look_For_Target (wave 13b, upper
// range): a computer's aggressive team on the move, the passive-acquire
// gate, a balloon or simple deployer at its destination, opportunity
// fire, the guard mission's area-fire exception; and the look itself (the
// frame noted, the search asked at the techno's place with threat 1, the
// lose-target byte set when the target changed). Expected values by hand
// from the disassembly. CanPassiveAcquireTargets (0x7091D0) is converted;
// the search (slot 231), the weapon choices (slots 185, 249) and nothing
// else are scripted by a small subclass.
// VERIFIES 0x709290
// VERIFIES 0x709480
#include "w12n_common.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/weapontypeclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

struct Looker : FakeUnit
{
	int SelectWeapon(AbstractClass * target) const override
	{
		++Selections;
		SelectedFor = target;
		return Selected;
	}
	int IsNotSprayAttack() const override { return SprayIndex; }
	bool TargetAndEstimateDamage(CoordStruct * coords, unsigned threat) override
	{
		++Searches;
		SearchedAt = *coords;
		SearchThreat = threat;
		FrameAtSearch = unknown_4FC;
		if (Found != nullptr) {
			Target = Found;
		}
		return SearchAnswer;
	}
	int Selected = 0;
	int SprayIndex = 0;
	mutable int Selections = 0;
	mutable AbstractClass * SelectedFor = nullptr;
	int Searches = 0;
	CoordStruct SearchedAt{};
	unsigned SearchThreat = 0;
	unsigned FrameAtSearch = 0;
	AbstractClass * Found = nullptr;
	bool SearchAnswer = false;
};

struct Rig
{
	HouseClass House;
	UnitTypeClass Type;
	WeaponTypeClass Weapon;
	WeaponTypeClass AreaWeapon;
	TeamTypeClass TeamType;
	TeamClass * Team = new TeamClass(); // never deleted: its destructor tidies the game's lists
	Looker Unit;
	FakeUnit Other;
};

// A computer's armed vehicle that may acquire targets, on the Guard
// mission, at cell (5, 5), no team, no target.
void Arm(Rig & r)
{
	SessionClass::Instance.GameMode = 0;
	r.House.IsHumanPlayer = false;
	r.House.IsInPlayerControl = false;
	r.Type.CanPassiveAquire = true;
	r.Type.OpportunityFire = false;
	r.Type.BalloonHover = false;
	r.Type.IsSimpleDeployer = false;
	r.Type.Weapon[0].WeaponType = &r.Weapon;
	r.Type.Weapon[1].WeaponType = &r.AreaWeapon;
	r.Weapon.AreaFire = false;
	r.AreaWeapon.AreaFire = true;
	r.TeamType.Aggressive = true;
	r.TeamType.Suicide = false;
	r.Team->Type = &r.TeamType;
	r.Unit.Type = &r.Type;
	r.Unit.Owner = &r.House;
	r.Unit.Team = nullptr;
	r.Unit.Target = nullptr;
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	r.Unit.Destination = nullptr;
	r.Unit.PlanningToken = nullptr;
	r.Unit.SlaveOwner = nullptr;
	r.Unit.CaptureManager = nullptr;
	r.Unit.Selected = 0;
	r.Unit.SprayIndex = 0;
	r.Unit.Selections = 0;
	r.Unit.Searches = 0;
	r.Unit.Found = nullptr;
	r.Unit.SearchAnswer = false;
	r.Unit.unknown_4FC = 7;
	r.Unit.ShouldLoseTargetNow = 0x1200;
	Unsorted::CurrentFrame = 250;
}

void TestTeam(Rig & r)
{
	// A computer's foot of an aggressive team moving: true, whatever else
	// (even without passive acquiring).
	Arm(r);
	r.Unit.Team = r.Team;
	r.Unit.CurrentMission = Mission::Move;
	r.Type.CanPassiveAquire = false;
	Check("team: moving, aggressive", r.Unit.ShouldLookForTarget());
	// Not when it has a target, its team is suicidal or not aggressive,
	// it is not moving, or a human controls it: then the gate says no.
	r.Unit.Target = &r.Other;
	Check("team: with a target, the gate", !r.Unit.ShouldLookForTarget());
	r.Unit.Target = nullptr;
	r.TeamType.Suicide = true;
	Check("team: suicidal", !r.Unit.ShouldLookForTarget());
	r.TeamType.Suicide = false;
	r.TeamType.Aggressive = false;
	Check("team: not aggressive", !r.Unit.ShouldLookForTarget());
	r.TeamType.Aggressive = true;
	r.Unit.CurrentMission = Mission::Attack;
	Check("team: not moving", !r.Unit.ShouldLookForTarget());
	r.Unit.CurrentMission = Mission::Move;
	r.House.IsInPlayerControl = true; // a campaign: in player control is human
	Check("team: a human's", !r.Unit.ShouldLookForTarget());
	r.House.IsInPlayerControl = false;
	r.Unit.Team = nullptr;
	Check("team: none", !r.Unit.ShouldLookForTarget());
}

void TestMoving(Rig & r)
{
	CellClass * const here = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	CellClass * const there = MapClass::Instance.GetCellAt(CellStruct{6, 5});

	// Moving, nothing special: no (not on Guard).
	Arm(r);
	r.Unit.CurrentMission = Mission::Move;
	Check("move: plain", !r.Unit.ShouldLookForTarget());

	// A balloon at its destination cell: yes; elsewhere: no.
	r.Type.BalloonHover = true;
	r.Unit.Destination = here;
	Check("move: a balloon arrived", r.Unit.ShouldLookForTarget());
	r.Unit.Destination = there;
	Check("move: a balloon on the way", !r.Unit.ShouldLookForTarget());
	r.Type.BalloonHover = false;

	// A simple deployer at its destination: yes.
	r.Type.IsSimpleDeployer = true;
	r.Unit.Destination = here;
	Check("move: a simple deployer arrived", r.Unit.ShouldLookForTarget());
	r.Unit.Destination = there;
	Check("move: a simple deployer on the way", !r.Unit.ShouldLookForTarget());
	r.Type.IsSimpleDeployer = false;

	// Opportunity fire: yes on any mission.
	r.Type.OpportunityFire = true;
	Check("move: opportunity fire", r.Unit.ShouldLookForTarget());
	r.Unit.CurrentMission = Mission::Attack;
	Check("attack: opportunity fire", r.Unit.ShouldLookForTarget());
	r.Type.OpportunityFire = false;
	Check("attack: otherwise no", !r.Unit.ShouldLookForTarget());
}

void TestGuard(Rig & r)
{
	// The gate first: no passive acquiring, no.
	Arm(r);
	r.Type.CanPassiveAquire = false;
	Check("guard: the gate", !r.Unit.ShouldLookForTarget() && r.Unit.Selections == 0);

	// On guard with an ordinary weapon: yes; the weapon for the target is
	// still asked.
	Arm(r);
	r.Unit.Target = &r.Other;
	Check("guard: an ordinary weapon", r.Unit.ShouldLookForTarget() && r.Unit.Selections == 1
		&& r.Unit.SelectedFor == &r.Other);
	// An area-fire weapon that is the one for the target: no; another
	// index for the target: yes.
	r.Unit.SprayIndex = 1;
	r.Unit.Selected = 1;
	Check("guard: area fire, the same weapon", !r.Unit.ShouldLookForTarget());
	r.Unit.Selected = 0;
	Check("guard: area fire, another weapon", r.Unit.ShouldLookForTarget());
}

void TestLook(Rig & r)
{
	// No look: false, nothing touched.
	Arm(r);
	r.Unit.CurrentMission = Mission::Attack;
	Check("look: not wanted", !r.Unit.Look_For_Target() && r.Unit.Searches == 0 && r.Unit.unknown_4FC == 7);

	// A look that finds nothing: the frame noted, the search at its place
	// with threat 1; the byte left.
	Arm(r);
	Check("look: nothing found", !r.Unit.Look_For_Target() && r.Unit.Searches == 1 && r.Unit.SearchThreat == 1
		&& r.Unit.FrameAtSearch == 250 && r.Unit.unknown_4FC == 250);
	Check("look: at its place", r.Unit.SearchedAt.X == 5 * 256 + 128 && r.Unit.SearchedAt.Y == 5 * 256 + 128
		&& r.Unit.SearchedAt.Z == 0);
	Check("look: nothing found, the byte left", r.Unit.ShouldLoseTargetNow == 0x1200);

	// A new target: true, the low byte 1 (the rest kept).
	Arm(r);
	r.Unit.Found = &r.Other;
	r.Unit.SearchAnswer = true;
	Check("look: a new target", r.Unit.Look_For_Target() && r.Unit.ShouldLoseTargetNow == 0x1201);

	// Found, but the same target as before: true, the byte left.
	Arm(r);
	r.Unit.Target = &r.Other;
	r.Unit.Found = &r.Other;
	r.Unit.SearchAnswer = true;
	Check("look: the same target", r.Unit.Look_For_Target() && r.Unit.ShouldLoseTargetNow == 0x1200);
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	Rig & rig = *new Rig;
	TestTeam(rig);
	TestMoving(rig);
	TestGuard(rig);
	TestLook(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
