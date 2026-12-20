// The psychic dominator's blast and capture (wave 12a).
// VERIFIES 0x53B080 (PsyDom::Fire)
//
// Expected values by hand from the disassembly. The blast: one ion blast
// at the target cell's centre showing only the impact, the second
// animation there; DamageArea (0x489280, converted, separately verified)
// is asked with no warhead here, so it misses. The capture runs over the
// first CellSpread::NumCells[range] cells of the spread table (range 1: the
// target and its eight neighbours); in each cell from the techno
// FindTechnoNearestTo picks (0x47C3D0, converted: the low bytes of the
// position against the cell's corner) along the chain, stopping at the
// first object that is no techno. A techno is caught unless it is a
// building, ImmuneToPsionics, iron-curtained, of a BalloonHover type or in
// the air: its owner is set (slot 245, the double's recorder) with the
// announcement, it is marked as controlled by a unit and gets a ring
// animation (PermaControlledAnimationType at its position plus the type's
// MindControlRingOffset; the AnimClass constructor and SetOwnerObject are
// converted: the ring follows it at (0, 0, offset)). A computer house's
// catch is sent hunting (slot 122, MissionClass's converted body queues
// it).
#include "w10a_world.h"

#include "anim/animclass.h"
#include "capture/capturemanagerclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <initializer_list>
#include <new>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// The animations and ion blasts made after construction are deleted at the
// end of the scope.
struct Cleanup
{
	Cleanup() : Anims(AnimClass::Array.Count), Destroyed(DestroyedObjects.Count), Blasts(IonBlastClass::Array.Count) {}
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (anim->LastLayer != Layer::None) {
				DisplayClass::Instance.Remove(anim);
			}
			delete anim;
		}
		while (IonBlastClass::Array.Count > Blasts) {
			delete IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
		}
		DestroyedObjects.Count = Destroyed;
		PsyDom::Anim = nullptr;
	}
	int Anims;
	int Destroyed;
	int Blasts;
};

// A techno at `x`, `y` in leptons within cell (`cx`, `cy`).
void Put(FakeTechno & techno, UnitTypeClass & type, int cx, int cy, int x, int y)
{
	techno.TypePtr = &type;
	techno.Location = CoordStruct{cx * 256 + x, cy * 256 + y, 0};
	techno.CurrentMission = Mission::Guard;
	techno.QueuedMission = Mission::None;
}

// Puts `objects` on the cell in this order (FirstObject, then NextObject).
void Chain(CellClass & cell, std::initializer_list<ObjectClass *> objects)
{
	ObjectClass * previous = nullptr;
	for (ObjectClass * object : objects) {
		if (previous == nullptr) {
			cell.FirstObject = object;
		} else {
			previous->NextObject = object;
		}
		previous = object;
	}
	if (previous != nullptr) {
		previous->NextObject = nullptr;
	}
}

bool Caught(FakeTechno const & techno, HouseClass const * house, AnimTypeClass const * ring, int offset)
{
	AnimClass const * const anim = techno.MindControlRingAnim;
	return techno.OwningHousesSet == 1 && techno.LastOwningHouseSet == house && techno.LastOwningHouseAnnounce
		&& techno.MindControlledByAUnit && anim != nullptr && anim->Type == ring && anim->OwnerObject == &techno
		&& anim->Location.X == 0 && anim->Location.Y == 0 && anim->Location.Z == offset;
}

bool Free(FakeTechno const & techno)
{
	return techno.OwningHousesSet == 0 && !techno.MindControlledByAUnit && techno.MindControlRingAnim == nullptr
		&& techno.QueuedMission == Mission::None;
}

void TestFire(bool human)
{
	world.Reset();
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	static HouseTypeClass country;
	static HouseClass dominator;
	dominator.Type = &country;
	dominator.IsHumanPlayer = human;
	dominator.IsInPlayerControl = false;
	static AnimTypeClass second;
	static AnimTypeClass ring;
	world.Rules.DominatorSecondAnim = &second;
	world.Rules.PermaControlledAnimationType = &ring;
	world.Rules.DominatorCaptureRange = 1;
	world.Rules.DominatorDamage = 50;
	PsyDom::Owner = &dominator;
	PsyDom::Coords = CellStruct{5, 5};
	Unsorted::CurrentFrame = 100;

	static UnitTypeClass plain;
	plain.MindControlRingOffset = 40;
	static UnitTypeClass immune;
	immune.ImmuneToPsionics = true;
	static UnitTypeClass balloon;
	balloon.BalloonHover = true;

	FakeTechno distant(AbstractType::Unit), close(AbstractType::Unit);
	FakeTechno first(AbstractType::Infantry), behind(AbstractType::Infantry);
	FakeObject wall(AbstractType::Overlay);
	FakeTechno building(AbstractType::Building), shielded(AbstractType::Unit), floating(AbstractType::Unit);
	FakeTechno flying(AbstractType::Aircraft), slave(AbstractType::Infantry), master(AbstractType::Infantry);
	FakeTechno psionic(AbstractType::Unit), outside(AbstractType::Unit);

	// (5, 5): the walk starts at the techno nearest the corner, so one
	// before it in the chain is passed over.
	Put(distant, plain, 5, 5, 200, 200);
	Put(close, plain, 5, 5, 10, 10);
	Chain(world.At(5, 5), {&distant, &close});
	// (6, 5): the walk stops at an object that is no techno.
	Put(first, plain, 6, 5, 5, 5);
	Put(behind, plain, 6, 5, 250, 250);
	wall.Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	Chain(world.At(6, 5), {&first, &wall, &behind});
	// The excluded: a building (5, 4), ImmuneToPsionics (4, 4), iron-
	// curtained (6, 6), BalloonHover (4, 5), in the air (5, 6).
	Put(building, plain, 5, 4, 128, 128);
	Chain(world.At(5, 4), {&building});
	Put(psionic, immune, 4, 4, 128, 128);
	Chain(world.At(4, 4), {&psionic});
	Put(shielded, plain, 6, 6, 128, 128);
	shielded.IronCurtainTimer.StartTime = 100;
	shielded.IronCurtainTimer.TimeLeft = 10;
	Chain(world.At(6, 6), {&shielded});
	Put(floating, balloon, 4, 5, 128, 128);
	Chain(world.At(4, 5), {&floating});
	Put(flying, plain, 5, 6, 128, 128);
	flying.IsOnMap = true;
	flying.Height = 10000;
	Chain(world.At(5, 6), {&flying});
	// (4, 6): controlled by a techno whose capture manager holds no node
	// for it: caught all the same. (A controller always has a manager in
	// the game; the executable calls it unchecked, FIX
	// PsyDomNoCaptureManager. One with no nodes is lent.)
	Put(slave, plain, 4, 6, 128, 128);
	slave.MindControlledBy = &master;
	CaptureManagerClass lentManager(&master, 1, false);
	master.CaptureManager = &lentManager;
	Chain(world.At(4, 6), {&slave});
	// (7, 5) is outside range 1.
	Put(outside, plain, 7, 5, 128, 128);
	Chain(world.At(7, 5), {&outside});

	// The animations are put on the map only in a running game.
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	{
		Cleanup cleanup;
		int const blasts = IonBlastClass::Array.Count;
		PsyDom::Fire();
		IonBlastClass const * const blast = IonBlastClass::Array.Count == blasts + 1
			? IonBlastClass::Array.Items[blasts] : nullptr;
		Check("fire: one ion blast at the centre, impact only", blast != nullptr && blast->Location.X == 1408
			&& blast->Location.Y == 1408 && blast->Location.Z == 0 && blast->DisableIonBeam == 1);
		Check("fire: the second animation at the centre", PsyDom::Anim != nullptr && PsyDom::Anim->Type == &second
			&& PsyDom::Anim->Location.X == 1408 && PsyDom::Anim->Location.Y == 1408);
		Check("fire: the nearest is caught", Caught(close, &dominator, &ring, 40));
		Check("fire: the one before it in the chain is passed over", Free(distant));
		Check("fire: the first of a chain is caught", Caught(first, &dominator, &ring, 40));
		Check("fire: the walk stops at an object that is no techno", Free(behind));
		Check("fire: a building is not caught", Free(building));
		Check("fire: ImmuneToPsionics is not caught", Free(psionic));
		Check("fire: iron-curtained is not caught", Free(shielded));
		Check("fire: BalloonHover is not caught", Free(floating));
		Check("fire: in the air is not caught", Free(flying));
		Check("fire: a controlled techno is caught", Caught(slave, &dominator, &ring, 40));
		Check("fire: outside the range nothing", Free(outside));
		Check("fire: three rings", AnimClass::Array.Count == cleanup.Anims + 4);
		if (human) {
			Check("fire, human: nobody hunts", close.QueuedMission == Mission::None
				&& first.QueuedMission == Mission::None && slave.QueuedMission == Mission::None);
		} else {
			Check("fire, computer: the catch hunts", close.QueuedMission == Mission::Hunt
				&& first.QueuedMission == Mission::Hunt && slave.QueuedMission == Mission::Hunt);
		}
		close.MindControlRingAnim = nullptr;
		first.MindControlRingAnim = nullptr;
		slave.MindControlRingAnim = nullptr;
	}
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	slave.MindControlledBy = nullptr;
	master.CaptureManager = nullptr;
	world.Reset();
	world.Rules.DominatorSecondAnim = nullptr;
	world.Rules.PermaControlledAnimationType = nullptr;
	world.Rules.DominatorCaptureRange = 0;
	world.Rules.DominatorDamage = 0;
	PsyDom::Owner = nullptr;
	PsyDom::Coords = CellStruct{0, 0};
	SessionClass::Instance.GameMode = savedMode;
}

void TestNegativeRange()
{
	world.Reset();
	static HouseTypeClass country;
	static HouseClass dominator;
	dominator.Type = &country;
	static UnitTypeClass plain;
	world.Rules.DominatorCaptureRange = -1;
	PsyDom::Owner = &dominator;
	PsyDom::Coords = CellStruct{5, 5};
	FakeTechno target(AbstractType::Unit);
	Put(target, plain, 5, 5, 128, 128);
	Chain(world.At(5, 5), {&target});
	{
		Cleanup cleanup;
		PsyDom::Fire();
		Check("negative range: nothing caught, the blast all the same", Free(target)
			&& IonBlastClass::Array.Count == cleanup.Blasts + 1);
	}
	world.Reset();
	world.Rules.DominatorCaptureRange = 0;
	PsyDom::Owner = nullptr;
	PsyDom::Coords = CellStruct{0, 0};
}

// Library Alpha 3 (RockPatch 1.06): a Psychic Dominator clone's run with
// DomCapture=no catches nothing (the blast and its damage all the same);
// DomCapture=yes, or Alpha 2 (which does not read the key), catches.
void TestCloneCapture()
{
	static HouseTypeClass country;
	static HouseClass dominator;
	dominator.Type = &country;
	dominator.IsHumanPlayer = true;
	static UnitTypeClass plain;
	static AnimTypeClass ring;
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W12ADOMC"); // kept
	struct Outcome
	{
		bool Caught = false;
		bool Free = false;
		bool Blasted = false;
	};
	auto const fire = [&](Library::Id id, char const * capture) {
		world.Reset();
		world.Rules.DominatorCaptureRange = 1;
		world.Rules.PermaControlledAnimationType = &ring;
		PsyDom::Owner = &dominator;
		PsyDom::Coords = CellStruct{5, 5};
		Library::Clear();
		Library::Select(id);
		CCINIClass ini;
		ini.WriteString("W12ADOMC", "Type", "NewDominator");
		if (capture != nullptr) {
			ini.WriteString("W12ADOMC", "DomCapture", capture);
		}
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		FakeTechno target(AbstractType::Unit);
		Put(target, plain, 5, 5, 128, 128);
		Chain(world.At(5, 5), {&target});
		Game::IsActive = true;
		Unsorted::ScenarioInit = 1;
		Outcome outcome;
		{
			Cleanup cleanup;
			PsyDom::Fire();
			outcome.Blasted = IonBlastClass::Array.Count == cleanup.Blasts + 1;
			outcome.Caught = Caught(target, &dominator, &ring, 0);
			outcome.Free = Free(target);
			target.MindControlRingAnim = nullptr;
		}
		Game::IsActive = false;
		Unsorted::ScenarioInit = 0;
		Library::Clear();
		world.Reset();
		world.Rules.DominatorCaptureRange = 0;
		world.Rules.PermaControlledAnimationType = nullptr;
		PsyDom::Owner = nullptr;
		PsyDom::Coords = CellStruct{0, 0};
		return outcome;
	};
	Outcome const none = fire(Library::Id::Alpha3, "no");
	Check("alpha3 DomCapture=no: nothing caught, the blast all the same", none.Free && none.Blasted);
	Outcome const yes = fire(Library::Id::Alpha3, "yes");
	Check("alpha3 DomCapture=yes: caught", yes.Caught && yes.Blasted);
	Outcome const missing = fire(Library::Id::Alpha3, nullptr);
	Check("alpha3 without the key: caught", missing.Caught && missing.Blasted);
	Outcome const older = fire(Library::Id::Alpha2, "no");
	Check("alpha2 does not read DomCapture: caught", older.Caught && older.Blasted);
}

// Library Alpha 6 (RockPatch 1.08 SE): DomCaptureAll=yes catches an
// ImmuneToPsionics unit, DomCaptureBuildings=yes a building; without the
// keys, or in Alpha 5 (which does not read them), neither is caught.
void TestCloneCaptureAll()
{
	static HouseTypeClass country;
	static HouseClass dominator;
	dominator.Type = &country;
	dominator.IsHumanPlayer = true;
	static UnitTypeClass immune;
	immune.ImmuneToPsionics = true;
	static UnitTypeClass plain;
	static AnimTypeClass ring;
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W12ADOMA"); // kept
	struct Outcome
	{
		bool Immune = false;
		bool Building = false;
	};
	auto const fire = [&](Library::Id id, char const * all, char const * buildings) {
		world.Reset();
		world.Rules.DominatorCaptureRange = 1;
		world.Rules.PermaControlledAnimationType = &ring;
		PsyDom::Owner = &dominator;
		PsyDom::Coords = CellStruct{5, 5};
		Library::Clear();
		Library::Select(id);
		CCINIClass ini;
		ini.WriteString("W12ADOMA", "Type", "NewDominator");
		if (all != nullptr) {
			ini.WriteString("W12ADOMA", "DomCaptureAll", all);
		}
		if (buildings != nullptr) {
			ini.WriteString("W12ADOMA", "DomCaptureBuildings", buildings);
		}
		Library::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		FakeTechno unit(AbstractType::Unit);
		Put(unit, immune, 5, 5, 128, 128);
		FakeTechno building(AbstractType::Building);
		Put(building, plain, 6, 5, 128, 128);
		Chain(world.At(5, 5), {&unit});
		Chain(world.At(6, 5), {&building});
		Game::IsActive = true;
		Unsorted::ScenarioInit = 1;
		Outcome outcome;
		{
			Cleanup cleanup;
			PsyDom::Fire();
			outcome.Immune = Caught(unit, &dominator, &ring, 0);
			outcome.Building = Caught(building, &dominator, &ring, 0);
			unit.MindControlRingAnim = nullptr;
			building.MindControlRingAnim = nullptr;
		}
		Game::IsActive = false;
		Unsorted::ScenarioInit = 0;
		Library::Alpha2::Start_Dominator(nullptr);
		Library::Clear();
		world.Reset();
		world.Rules.DominatorCaptureRange = 0;
		world.Rules.PermaControlledAnimationType = nullptr;
		PsyDom::Owner = nullptr;
		PsyDom::Coords = CellStruct{0, 0};
		return outcome;
	};
	Outcome const both = fire(Library::Id::Alpha6, "yes", "yes");
	Check("alpha6 DomCaptureAll and DomCaptureBuildings: both caught", both.Immune && both.Building);
	Outcome const all = fire(Library::Id::Alpha6, "yes", nullptr);
	Check("alpha6 DomCaptureAll alone: the immune unit only", all.Immune && !all.Building);
	Outcome const none = fire(Library::Id::Alpha6, nullptr, nullptr);
	Check("alpha6 without the keys: neither", !none.Immune && !none.Building);
	Outcome const older = fire(Library::Id::Alpha5, "yes", "yes");
	Check("alpha5 does not read them: neither", !older.Immune && !older.Building);
}

} // namespace

// The player's own regular mind control replaced by the player's
// Psychic Dominator: the release gives the techno back to its first
// owner (the player's selection dropped), the catch to the player again.
// gamemd leaves it unselected; LIBRARY Delta6 (Phobos 0.5's fix) selects
// it again.
struct Selectable : FakeTechno
{
	using FakeTechno::FakeTechno;
	// TechnoClass's own drop of the player's selection, and the owner set.
	bool SetOwningHouse(HouseClass * house, bool announce) override
	{
		FakeTechno::SetOwningHouse(house, announce);
		if (house == Owner) {
			return false;
		}
		if (Owner == HouseClass::CurrentPlayer && IsSelected) {
			IsSelected = false;
		}
		Owner = house;
		return true;
	}
	bool Select() override
	{
		IsSelected = true;
		++Selects;
		return true;
	}
	int Selects = 0;
};

void TestKeepSelected()
{
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		world.Reset();
		int const savedMode = SessionClass::Instance.GameMode;
		SessionClass::Instance.GameMode = 0;
		static HouseTypeClass country;
		static HouseClass player;
		static HouseClass enemy;
		player.Type = &country;
		player.ArrayIndex = 0;
		enemy.Type = &country;
		enemy.ArrayIndex = 1;
		enemy.IsHumanPlayer = true; // the freed one's fate is not decided
		HouseClass::CurrentPlayer = &player;
		static AnimTypeClass ring;
		world.Rules.PermaControlledAnimationType = &ring;
		world.Rules.DominatorCaptureRange = 1;
		PsyDom::Owner = &player;
		PsyDom::Coords = CellStruct{5, 5};
		static UnitTypeClass plain;
		FakeTechno master(AbstractType::Infantry);
		master.Owner = &player;
		Selectable caught(AbstractType::Unit);
		Put(caught, plain, 5, 5, 128, 128);
		caught.Owner = &player;
		caught.IsAlive = true;
		caught.IsSelected = true;
		caught.MindControlledBy = &master;
		Chain(world.At(5, 5), {&caught});
		CaptureManagerClass manager(&master, 1, false);
		master.CaptureManager = &manager;
		ControlNode * const node = static_cast<ControlNode *>(::operator new(sizeof(ControlNode)));
		new (node) ControlNode{&caught, &enemy, {}};
		manager.ControlNodes.AddItem(node);
		Library::Select(id);
		{
			Cleanup cleanup;
			PsyDom::Fire();
			caught.MindControlRingAnim = nullptr;
		}
		Library::Clear();
		bool const delta6 = id == Library::Id::Delta6;
		Check(delta6 ? "selection, delta6: caught back, selected again" : "selection, delta5: caught back, not selected",
			caught.Owner == &player && manager.ControlNodes.Count == 0 && caught.IsSelected == delta6
			&& caught.Selects == (delta6 ? 1 : 0));
		master.CaptureManager = nullptr;
		HouseClass::CurrentPlayer = nullptr;
		PsyDom::Owner = nullptr;
		PsyDom::Coords = CellStruct{0, 0};
		world.Rules.PermaControlledAnimationType = nullptr;
		world.Rules.DominatorCaptureRange = 0;
		SessionClass::Instance.GameMode = savedMode;
		world.Reset();
	}
}

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestFire(false);
	TestFire(true);
	TestCloneCapture();
	TestCloneCaptureAll();
	TestKeepSelected();
	if constexpr (Fixes::Enabled) {
		// A negative range reads the word before the count table in the
		// executable (garbage): only the fix catches nothing (FIX
		// PsyDomRangeBelowZero).
		TestNegativeRange();
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
