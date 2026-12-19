// UnitClass's notice slot (wave 26, batch 12): the interface at +0x08 of a
// vehicle, modelled as ObjectClass::Receive_Notice. Code 0x117B for a
// BalloonHover or JumpJet type with a radio link tells the link
// NotifyUnloaded and heads for the ArchiveTarget (or aborts its motion and
// scatters); code 0x117C for a Crashable type puts it on the ground and
// explodes it (FireDeathWeapon for a BalloonHover type), then UnInit;
// otherwise a vehicle held by a magnetron asks for two death-weapon
// bullets, credits its manipulator or the house that chrono-warped it, and
// goes. The bullet class is registered with a creator that counts the
// requests and fails them, so no bullet is made. Expected values by hand
// from the disassembly. Library Delta 4 (Phobos 0.4): a jumpjet
// harvester or weeder that tells its war factory it is out is given
// Harvest (Mines_On_Leaving) instead of heading off or scattering.
// VERIFIES 0x746100
#include "w12a_typerules.h"

#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include "fakes.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Log;

struct Vehicle : FakeUnit
{
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Log += command == RadioCommand::NotifyUnloaded ? "unloaded;" : "other-command;";
		return RadioCommand::AnswerPositive;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Log += unknown ? "dest+;" : "dest-;";
		Headed = destination;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		Log += "scatter;";
		ScatterFrom = coords;
		ScatterMission = ignoreMission;
		ScatterDestination = ignoreDestination;
	}
	void SetHeight(int height) override
	{
		Log += "height;";
		Height = height;
	}
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		Log += destroyer == nullptr ? "destroyed-;" : "destroyed+;";
		Destroyer = destroyer;
	}
	void RegisterKill(HouseClass * destroyer) override
	{
		Log += "kill;";
		Killer = destroyer;
	}
	void UnInit() override { Log += "uninit;"; }
	void QueueMission(Mission mission, bool start) override
	{
		Log += mission == Mission::Harvest ? (start ? "harvest+;" : "harvest-;") : "queue-other;";
	}
	// No map: the height above the ground is the test's.
	int GetHeight() const override { return 0; }
	AbstractClass * Headed = nullptr;
	CoordStruct ScatterFrom{-1, -1, -1};
	bool ScatterMission = false;
	bool ScatterDestination = true;
	int Height = -1;
	TechnoClass * Destroyer = nullptr;
	HouseClass * Killer = nullptr;
};

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
int bulletsAsked = 0;

long RefuseBullet(ClassID const &, void ** out)
{
	++bulletsAsked;
	*out = nullptr;
	return static_cast<long>(0x80004005u); // E_FAIL
}

void Reset()
{
	Log.clear();
	bulletsAsked = 0;
}

} // namespace

int main()
{
	RulesToTheEnd();
	if (ScenarioClass::Instance == nullptr) {
		ScenarioClass::Instance = new ScenarioClass; // never deleted
	}
	RulesClass & rules = *RulesClass::Instance;
	BulletTypeClass * const shell = new BulletTypeClass; // never deleted
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	weapon->Projectile = shell;
	weapon->Warhead = new WarheadTypeClass; // never deleted
	rules.DeathWeapon = weapon;
	rules.C4Warhead = new WarheadTypeClass;    // never deleted
	rules.CrushWarhead = new WarheadTypeClass; // never deleted
	Platform_RegisterComClass(BulletClassId, RefuseBullet);

	UnitTypeClass * const type = new UnitTypeClass; // never deleted
	type->Strength = 200;
	Vehicle * const unit = new Vehicle; // never deleted
	unit->Type = type;
	unit->Health = 80;
	Vehicle * const other = new Vehicle; // never deleted
	other->Type = type;
	Vehicle * const target = new Vehicle; // never deleted
	target->Type = type;

	// Nothing applies: false, nothing done.
	Check("plain: ignored", !unit->Receive_Notice(0x117B, 0) && !unit->Receive_Notice(0x117C, 0)
		&& !unit->Receive_Notice(7, 1) && Log.empty() && bulletsAsked == 0);

	// 0x117B for a jumpjet without a link: falls through (no magnetron).
	type->JumpJet = true;
	Check("jumpjet, no link: ignored", !unit->Receive_Notice(0x117B, 0) && Log.empty());

	// With a link and an ArchiveTarget other than its Destination: heads there.
	unit->RadioLinks.Items[0] = other;
	unit->ArchiveTarget = target;
	unit->Destination = other;
	Check("jumpjet: handled", unit->Receive_Notice(0x117B, 5));
	Check("jumpjet: told, heads for the archive target", Log == "unloaded;dest+;" && unit->Headed == target);

	// Another code: no.
	Reset();
	Check("jumpjet, other code: ignored", !unit->Receive_Notice(0x117C, 0) && Log.empty());

	// The ArchiveTarget is the Destination: motion aborted, scatters from zero.
	Reset();
	unit->Destination = target;
	Check("jumpjet at its target: handled", unit->Receive_Notice(0x117B, 0));
	Check("jumpjet at its target: scatters", Log == "unloaded;scatter;" && unit->Destination == nullptr
		&& unit->ScatterFrom.X == 0 && unit->ScatterFrom.Y == 0 && unit->ScatterFrom.Z == 0 && unit->ScatterMission && !unit->ScatterDestination);

	// No ArchiveTarget: the same.
	Reset();
	unit->ArchiveTarget = nullptr;
	unit->Destination = other;
	Check("jumpjet, no archive: handled", unit->Receive_Notice(0x117B, 0)
		&& Log == "unloaded;scatter;" && unit->Destination == nullptr);

	// BalloonHover alone takes the same path.
	Reset();
	type->JumpJet = false;
	type->BalloonHover = true;
	Check("balloon: handled", unit->Receive_Notice(0x117B, 0) && Log == "unloaded;scatter;");
	unit->RadioLinks.Items[0] = nullptr;

	// 0x117C for a Crashable BalloonHover type: on the ground, its death
	// weapon (the rules', one bullet asked for), gone.
	Reset();
	type->Crashable = true;
	unit->Height = -1;
	Check("crash, balloon: handled", unit->Receive_Notice(0x117C, 0));
	Check("crash, balloon: ground, death weapon, gone", Log == "height;uninit;" && unit->Height == 0
		&& bulletsAsked == 1);

	// Not BalloonHover: Explode (no explosion animations: nothing seen).
	Reset();
	type->BalloonHover = false;
	Check("crash: handled", unit->Receive_Notice(0x117C, 0));
	Check("crash: ground, exploded, gone", Log == "height;uninit;" && bulletsAsked == 0);
	type->Crashable = false;

	// Held by a magnetron, any code: two bullets, nobody credited, gone.
	Reset();
	unit->IsAttackedByLocomotor = true;
	Check("held: handled", unit->Receive_Notice(42, 0));
	Check("held: two bullets, gone", bulletsAsked == 2 && Log == "uninit;");

	// The manipulator is credited before the warping house.
	HouseClass * const warper = new HouseClass; // never deleted
	unit->BeingManipulatedBy = other;
	unit->ChronoWarpedByHouse = warper;
	Reset();
	Check("manipulated: handled", unit->Receive_Notice(0x117B, -1));
	Check("manipulated: the manipulator credited", Log == "destroyed+;uninit;" && unit->Destroyer == other
		&& bulletsAsked == 2);

	// Without a manipulator, the house that warped it.
	unit->BeingManipulatedBy = nullptr;
	Reset();
	Check("warped: handled", unit->Receive_Notice(0x117C, 0));
	Check("warped: the house credited", Log == "kill;uninit;" && unit->Killer == warper && bulletsAsked == 2);

	// A jumpjet with a link that is held takes the 0x117B case first.
	Reset();
	type->JumpJet = true;
	unit->RadioLinks.Items[0] = other;
	unit->ArchiveTarget = nullptr;
	Check("jumpjet held: the 0x117B case", unit->Receive_Notice(0x117B, 0) && Log == "unloaded;scatter;"
		&& bulletsAsked == 0);
	unit->RadioLinks.Items[0] = nullptr;

	// LIBRARY Delta4 (Phobos 0.4): a jumpjet harvester (or weeder) out of
	// its factory is given Harvest at once, nothing else; before Delta 4,
	// or a vehicle that harvests nothing, gamemd's way.
	unit->IsAttackedByLocomotor = false;
	unit->RadioLinks.Items[0] = other;
	type->Harvester = true;
	auto const leaves = [&](Library::Id id, bool select) {
		Reset();
		Library::Clear();
		if (select) {
			Library::Select(id);
		}
		unit->RadioLinks.Items[0] = other;
		unit->ArchiveTarget = target;
		unit->Destination = other;
		unit->Headed = nullptr;
		return unit->Receive_Notice(0x117B, 0);
	};
	Check("delta4 harvester: none, heads for the archive target (gamemd)",
		leaves(Library::Id::Delta4, false) && Log == "unloaded;dest+;" && unit->Headed == target);
	Check("delta4 harvester: Delta3, the same", leaves(Library::Id::Delta3, true) && Log == "unloaded;dest+;");
	Check("delta4 harvester: goes mining", leaves(Library::Id::Delta4, true) && Log == "unloaded;harvest+;"
		&& unit->Headed == nullptr && unit->Destination == other);
	type->Harvester = false;
	type->Weeder = true;
	Check("delta4 weeder: goes mining", leaves(Library::Id::Delta4, true) && Log == "unloaded;harvest+;");
	type->Weeder = false;
	Check("delta4 not a harvester: heads off", leaves(Library::Id::Delta4, true) && Log == "unloaded;dest+;");
	unit->ArchiveTarget = nullptr;
	Reset();
	Check("delta4 not a harvester, no archive: scatters", unit->Receive_Notice(0x117B, 0) && Log == "unloaded;scatter;");
	type->Harvester = true;
	unit->RadioLinks.Items[0] = nullptr;
	Reset();
	Check("delta4 harvester, no link: ignored", !unit->Receive_Notice(0x117B, 0) && Log.empty());
	type->Harvester = false;
	Library::Clear();

	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
