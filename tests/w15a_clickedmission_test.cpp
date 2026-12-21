// VERIFIES 0x6521C0 (EventClass::QueueStamped)
// VERIFIES 0x646E90 (EventClass::QueueMegaMission)
// VERIFIES 0x646F70 (EventClass::QueueMegaMissionF)
// VERIFIES 0x637DD0 (Planning::QueuePlannedEvent)
// VERIFIES 0x731BF0 (Game::AttackMoveRequested)
// VERIFIES 0x5F3E50 (ObjectClass::IsTypeNamed)
// VERIFIES 0x708E00 (TechnoClass::VoiceDeploy)
// VERIFIES 0x7090A0 (TechnoClass::VoiceAttack)
// VERIFIES 0x6FFBE0 (TechnoClass::ClickedMission)
// VERIFIES 0x417CA0 (AircraftClass::ClickedMission)
// A techno's mission from the player's click (slot 222) and the events and
// voices it gives (wave 15a). Expected values by hand from the
// disassembly; the random voices are checked against a twin of
// Randomizer::Global. The voices are read off QueuedVoiceIndex (the real
// QueueVoice, slot 213); the voice slots ClickedMission picks are recorders
// here and their bodies are run by their qualified names.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/typeselecting.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "planning/planningtokenclass.h"
#include "platform/keyboard.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "target/targetclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"

#include <cstring>
#include <string>

using namespace W10a;

namespace {

unsigned char const KindCell = 11;     // TargetClass's kind for a cell
unsigned char const KindAbstract = 52; // and for an object
short const Down = static_cast<short>(0x8000);

EventQueue<128> & Out()
{
	return EventClass::OutList;
}

void ClearOut()
{
	Out().Count = 0;
	Out().Head = 0;
	Out().Tail = 0;
}

bool Is(EventTarget const & target, int id, unsigned char kind)
{
	return target.ID == id && target.RTTI == kind;
}

// A techno type of no particular kind (TechnoTypeClass leaves WhatAmI pure).
class PlainTechnoType : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// A techno whose weapon choice and attack-move answer the test sets and
// whose voice slots (214 to 220) record which was asked.
class Probe : public FakeTechno
{
public:
	int SelectWeapon(AbstractClass *) const override { return WeaponChoice; }
	bool CanAttackOnTheMove() const override
	{
		++MoveAttackAsks;
		return CanAttackMove;
	}
	void VoiceEnter() override { Said = "enter"; }
	void VoiceHarvest() override { Said = "harvest"; }
	void VoiceCapture() override { Said = "capture"; }
	void VoiceMove() override { Said = "move"; }
	void VoiceDeploy() override { Said = "deploy"; }
	void VoiceAttack(AbstractClass * target) override
	{
		Said = "attack";
		AttackTarget = target;
	}
	int WeaponChoice = 0;
	bool CanAttackMove = false;
	mutable int MoveAttackAsks = 0;
	std::string Said;
	AbstractClass * AttackTarget = nullptr;
};

struct Keys
{
	Keys()
	{
		GameOptionsClass & options = GameOptionsClass::Instance;
		options.KeyForceFire1 = 0x46;
		options.KeyForceFire2 = 0x47;
		options.KeyForceSelect1 = 0x53;
		options.KeyForceSelect2 = 0x54;
		KeyStateMode = 0;
		Release();
	}
	~Keys() { Release(); }
	static void Release()
	{
		for (int key : {0x46, 0x47, 0x53, 0x54}) {
			Platform::Keyboard_AsyncStates[key] = 0;
		}
	}
};

void TestQueueStamped(HouseClass & house)
{
	ClearOut();
	Unsorted::CurrentFrame = 100;
	EventClass const idle(house.ArrayIndex, EventType::Idle, 77, KindAbstract);
	Unsorted::CurrentFrame = 250;
	Check("stamped: queued", EventClass::QueueStamped(idle));
	Check("stamped: one event, the copy", Out().Count == 1 && Out().Tail == 1 && Out()[0].Type == EventType::Idle
		&& Out()[0].HouseIndex == 3 && Is(Out()[0].Target.Whom, 77, KindAbstract));
	CheckIs("stamped: the current frame", Out()[0].Frame, 250);
	CheckIs("stamped: the caller's event as it was", idle.Frame, 100);
	Out().Count = 128;
	Out().Tail = 9;
	Check("stamped: a full queue refuses", !EventClass::QueueStamped(idle) && Out().Count == 128 && Out().Tail == 9);
	ClearOut();
}

void TestQueueMegaMission(World & world, Probe & probe)
{
	ClearOut();
	Unsorted::CurrentFrame = 300;
	CellClass & there = world.At(5, 7);
	CellClass & beyond = world.At(8, 6);
	Check("mega: queued", EventClass::QueueMegaMission(Mission::Move, TargetClass(&there), TargetClass(&probe),
		TargetClass(&beyond)));
	EventClass const & event = Out()[0];
	Check("mega: a MegaMission of the current player's house", Out().Count == 1
		&& event.Type == EventType::MegaMission && event.HouseIndex == 3 && event.Frame == 300);
	Check("mega: whom, mission, target, destination", Is(event.MegaMission.Whom, probe.Fetch_ID(), KindAbstract)
		&& event.MegaMission.Mission == 2 && Is(event.MegaMission.Target, 7005, KindCell)
		&& Is(event.MegaMission.Destination, 6008, KindCell));
	Check("mega: follows whom's id with no kind", Is(event.MegaMission.Follow, probe.Fetch_ID(), 0));
	Check("mega: not a planning event", !event.MegaMission.IsPlanningEvent);
	Out().Count = 128;
	Check("mega: a full queue refuses", !EventClass::QueueMegaMission(Mission::Move, TargetClass(&there),
		TargetClass(&probe), TargetClass(&beyond)) && Out().Count == 128);
	ClearOut();
}

// Wave 26 batch B03: the same with a speed (MegaMission_F).
void TestQueueMegaMissionF(World & world, Probe & probe)
{
	ClearOut();
	Unsorted::CurrentFrame = 301;
	CellClass & there = world.At(5, 7);
	CellClass & beyond = world.At(8, 6);
	Check("mega f: queued", EventClass::QueueMegaMissionF(Mission::Move, TargetClass(&there), TargetClass(&probe),
		TargetClass(&beyond), 4, 9));
	EventClass const & event = Out()[0];
	Check("mega f: a MegaMission_F of the current player's house", Out().Count == 1
		&& event.Type == EventType::MegaMissionF && event.HouseIndex == 3 && event.Frame == 301);
	Check("mega f: whom, mission, target, destination", Is(event.MegaMissionF.Whom, probe.Fetch_ID(), KindAbstract)
		&& event.MegaMissionF.Mission == 2 && Is(event.MegaMissionF.Target, 7005, KindCell)
		&& Is(event.MegaMissionF.Destination, 6008, KindCell));
	Check("mega f: the speeds", event.MegaMissionF.Speed == 4 && event.MegaMissionF.MaxSpeed == 9);
	Out().Count = 128;
	Check("mega f: a full queue refuses", !EventClass::QueueMegaMissionF(Mission::Move, TargetClass(&there),
		TargetClass(&probe), TargetClass(&beyond), 4, 9) && Out().Count == 128);
	ClearOut();
}

void TestQueuePlannedEvent(World & world, Probe & probe)
{
	ClearOut();
	Unsorted::CurrentFrame = 400;
	CellClass & there = world.At(5, 7);
	EventClass const mega(3, TargetClass(&probe), 2, TargetClass(&there), TargetClass(nullptr), TargetClass(nullptr));
	Unsorted::CurrentFrame = 420;
	Planning::QueuePlannedEvent(mega);
	Check("planned: queued as a planning event", Out().Count == 1 && Out()[0].Type == EventType::MegaMission
		&& Out()[0].MegaMission.IsPlanningEvent && Is(Out()[0].MegaMission.Target, 7005, KindCell));
	CheckIs("planned: stamped with the current frame", Out()[0].Frame, 420);
	Check("planned: the caller's event as it was", !mega.MegaMission.IsPlanningEvent && mega.Frame == 400);
	EventClass const idle(3, EventType::Idle, 77, KindAbstract);
	Planning::QueuePlannedEvent(idle);
	CheckIs("planned: anything but a MegaMission is dropped", Out().Count, 1);
	ClearOut();
}

void TestAttackMoveRequested(Probe & probe)
{
	Keys keys;
	Game::SelectionCommandFlag = true;
	Check("attack-move: the command flag alone", Game::AttackMoveRequested());
	Game::SelectionCommandFlag = false;
	Check("attack-move: no flag, no keys", !Game::AttackMoveRequested());

	ObjectClass * items[3] = {nullptr, nullptr, nullptr};
	LentArray<ObjectClass *> selected(ObjectClass::CurrentObjects, items, 0);
	Platform::Keyboard_AsyncStates[0x46] = Down;
	Check("attack-move: force-fire alone", !Game::AttackMoveRequested());
	Platform::Keyboard_AsyncStates[0x46] = 0;
	Platform::Keyboard_AsyncStates[0x54] = Down;
	Check("attack-move: force-select alone", !Game::AttackMoveRequested());
	Platform::Keyboard_AsyncStates[0x47] = Down;
	Check("attack-move: the second keys of both, nothing selected", Game::AttackMoveRequested());

	FakeObject plain(AbstractType::Terrain);
	Check("attack-move: the probe is a techno, the plain object not",
		(probe.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		&& (plain.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0);
	items[0] = &plain;
	items[1] = nullptr;
	items[2] = &probe;
	ObjectClass::CurrentObjects.Count = 3;
	probe.CanAttackMove = true;
	probe.MoveAttackAsks = 0;
	Check("attack-move: every techno can", Game::AttackMoveRequested() && probe.MoveAttackAsks == 1);
	probe.CanAttackMove = false;
	Check("attack-move: one techno cannot", !Game::AttackMoveRequested() && probe.MoveAttackAsks == 2);
	ObjectClass::CurrentObjects.Count = 2;
	Check("attack-move: a plain object and a null entry are passed over", Game::AttackMoveRequested());
	Platform::Keyboard_AsyncStates[0x47] = 0;
	Platform::Keyboard_AsyncStates[0x46] = Down;
	Platform::Keyboard_AsyncStates[0x54] = 0;
	Platform::Keyboard_AsyncStates[0x53] = Down;
	Check("attack-move: the first keys of both", Game::AttackMoveRequested());
}

void TestIsTypeNamed(Probe & probe, TechnoTypeClass & type)
{
	std::strcpy(type.ID, "FV");
	Check("named: the type's ID, any case", probe.IsTypeNamed("fv") && probe.IsTypeNamed("FV"));
	Check("named: another name", !probe.IsTypeNamed("FVX") && !probe.IsTypeNamed("F"));
	if constexpr (Fixes::Enabled) {
		// No type: the executable reads through it; with the fix not named.
		probe.TypePtr = nullptr;
		Check("named: no type (fix)", !probe.IsTypeNamed("FV"));
		probe.TypePtr = &type;
	}
}

void TestVoiceDeploy(Probe & probe, TechnoTypeClass & type, HouseClass & house)
{
	type.VoiceDeploy = 61;
	type.VoiceUndeploy = 62;
	probe.QueuedVoiceIndex = 0;
	probe.TechnoClass::VoiceDeploy();
	CheckIs("deploy voice: the type's VoiceDeploy", probe.QueuedVoiceIndex, 61);
	probe.QueuedVoiceIndex = 0;
	probe.unknown_bool_4F8 = true;
	probe.TechnoClass::VoiceDeploy();
	Check("deploy voice: held back once, then cleared", probe.QueuedVoiceIndex == 0 && !probe.unknown_bool_4F8);
	type.VoiceDeploy = -1;
	probe.TechnoClass::VoiceDeploy();
	CheckIs("deploy voice: none", probe.QueuedVoiceIndex, 0);
	type.VoiceDeploy = 61;

	InfantryTypeClass soldierType;
	soldierType.VoiceDeploy = 63;
	soldierType.VoiceUndeploy = 64;
	FakeInfantry soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &house;
	soldier.QueuedVoiceIndex = 0;
	soldier.SequenceAnim = Sequence::Deployed;
	soldier.TechnoClass::VoiceDeploy();
	CheckIs("deploy voice: deployed infantry undeploys", soldier.QueuedVoiceIndex, 64);
	soldier.QueuedVoiceIndex = 0;
	soldierType.VoiceUndeploy = -1;
	soldier.unknown_bool_4F8 = false;
	soldier.TechnoClass::VoiceDeploy();
	CheckIs("deploy voice: deployed infantry with no undeploy voice says nothing", soldier.QueuedVoiceIndex, 0);
	soldier.SequenceAnim = Sequence::Ready;
	soldier.TechnoClass::VoiceDeploy();
	CheckIs("deploy voice: standing infantry deploys", soldier.QueuedVoiceIndex, 63);
}

void TestVoiceAttack(World & world, Probe & probe, TechnoTypeClass & type)
{
	WeaponTypeClass gun;
	gun.Damage = 10;
	WeaponTypeClass repair;
	repair.Damage = -5;
	type.Weapon[0].WeaponType = &gun;
	type.Weapon[1].WeaponType = &gun;
	type.VoicePrimaryWeaponAttack = 71;
	type.VoiceSecondaryWeaponAttack = 72;
	type.VoicePrimaryEliteWeaponAttack = 73;
	type.VoiceSecondaryEliteWeaponAttack = 74;
	world.Rules.VoiceIFVRepair = 75;
	std::strcpy(type.ID, "TANK");
	auto say = [&](int weapon) {
		probe.WeaponChoice = weapon;
		probe.QueuedVoiceIndex = 0;
		probe.TechnoClass::VoiceAttack(&probe);
		return static_cast<int>(probe.QueuedVoiceIndex);
	};

	CheckIs("attack voice: primary", say(0), 71);
	CheckIs("attack voice: secondary", say(1), 72);
	probe.Veterancy.SetElite(true);
	CheckIs("attack voice: elite primary", say(0), 73);
	CheckIs("attack voice: elite secondary", say(1), 74);
	probe.Veterancy = VeterancyStruct(0.0f);
	type.Weapon[0].WeaponType = &repair;
	CheckIs("attack voice: a repair weapon of another type", say(0), 71);
	std::strcpy(type.ID, "fv");
	CheckIs("attack voice: the IFV repairing", say(0), 75);
	// Library Alpha 2 (RockPatch 1.05): IsIFV= makes another type the
	// IFV, VoiceIFVRepair= gives it its own repair voice.
	std::strcpy(type.ID, "W15AIFV");
	CheckIs("attack voice: another type repairing", say(0), 71);
	{
		VocClass * const sound = new VocClass("W15AIFVSND");
		char const * const soundName = VocClass::FindIndex("W15AIFVSND") != -1 ? "W15AIFVSND" : "Invalid Voc";
		int const own = VocClass::FindIndex(soundName);
		CCINIClass ini;
		ini.WriteString("W15AIFV", "IsIFV", "yes");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_Unit_Type(&type, &ini);
		CheckIs("alpha2 IsIFV: the rules' repair voice", say(0), 75);
		ini.WriteString("W15AIFV", "VoiceIFVRepair", soundName);
		Library::Alpha2::Read_Unit_Type(&type, &ini);
		CheckIs("alpha2 VoiceIFVRepair: its own", say(0), own);
		Library::Select(Library::Id::Alpha1);
		CheckIs("alpha1: no IsIFV", say(0), 71);
		Library::Clear();
		delete sound;
	}
	type.Weapon[0].WeaponType = nullptr;
	CheckIs("attack voice: no weapon, the primary voice", say(0), 71);
	type.Weapon[0].WeaponType = &gun;

	// LIBRARY Delta6 VoiceWeaponNAttack=, VoiceEliteWeaponNAttack= (Phobos
	// 0.5): weapon N's own voice (Weapon1= the first), the elite's or else
	// the rookie's, ahead of Primary/Secondary; the IFV's repair first.
	// Without the audio engine every sound is named "Invalid Voc" (as the
	// IFV case above): one sound stands for all the given voices.
	{
		std::strcpy(type.ID, "W15AMULTI");
		VocClass * const sound = new VocClass("W15AV");
		int const own = VocClass::FindIndex("Invalid Voc");
		int const savedCount = type.WeaponCount;
		type.WeaponCount = 3;
		type.Weapon[2].WeaponType = &gun;
		CCINIClass ini;
		ini.WriteString("W15AMULTI", "VoiceWeapon2Attack", "Invalid Voc");
		ini.WriteString("W15AMULTI", "VoiceEliteWeapon3Attack", "Invalid Voc");
		ini.WriteString("W15AMULTI", "VoiceWeapon1Attack", "W15ANOSUCH");
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_Techno_Type(&type, &ini);
		CheckIs("delta5 VoiceWeapon2Attack: the secondary's", say(1), 72);
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Techno_Type(&type, &ini);
		Check("delta6: the sound exists", own != -1);
		CheckIs("delta6 VoiceWeapon2Attack: weapon 2's (index 1)", say(1), own);
		CheckIs("delta6 weapon 3 without a rookie voice: the secondary's", say(2), 72);
		CheckIs("delta6 no sound by that name: the primary's", say(0), 71);
		probe.Veterancy.SetElite(true);
		CheckIs("delta6 elite without its own: weapon 2's rookie voice", say(1), own);
		CheckIs("delta6 VoiceEliteWeapon3Attack: the elite's", say(2), own);
		CheckIs("delta6 elite weapon 1: the elite primary's", say(0), 73);
		probe.Veterancy = VeterancyStruct(0.0f);
		std::strcpy(type.ID, "fv");
		type.Weapon[1].WeaponType = &repair;
		CheckIs("delta6: the IFV's repair first", say(1), 75);
		type.Weapon[1].WeaponType = &gun;
		Library::Clear();
		type.Weapon[2].WeaponType = nullptr;
		type.WeaponCount = savedCount;
		delete sound;
		std::strcpy(type.ID, "TANK");
	}

	// No voice for the weapon: one of the type's VoiceAttack list.
	type.VoicePrimaryWeaponAttack = -1;
	CheckIs("attack voice: none, no list", say(0), 0);
	type.VoiceAttack.AddItem(81);
	type.VoiceAttack.AddItem(82);
	Randomizer twin = Randomizer::Global;
	int const expected = 81 + static_cast<int>(static_cast<unsigned>(twin.Random()) % 2u);
	CheckIs("attack voice: one of the list", say(0), expected);
	twin = Randomizer::Global;
	int const next = 81 + static_cast<int>(static_cast<unsigned>(twin.Random()) % 2u);
	CheckIs("attack voice: one of the list again", say(0), next);
	type.VoiceAttack.Clear();
	type.VoicePrimaryWeaponAttack = 71;
	type.Weapon[0].WeaponType = nullptr;
	type.Weapon[1].WeaponType = nullptr;
	std::strcpy(type.ID, "TANK");
}

void TestClickedMission(World & world, Probe & probe, TechnoTypeClass & type)
{
	Keys keys;
	ObjectClass * none[1] = {nullptr};
	LentArray<ObjectClass *> selected(ObjectClass::CurrentObjects, none, 0);
	CellClass & there = world.At(5, 7);
	CellClass & near = world.At(6, 7);
	FakeObject victim(AbstractType::Terrain);
	Unsorted::CurrentFrame = 500;
	TechnoClass::MoveFeedback = true;
	Game::SelectionCommandFlag = false;

	auto click = [&](Mission mission, AbstractClass * target, CellClass * cell, CellClass * nearest) {
		ClearOut();
		probe.Said.clear();
		probe.AttackTarget = nullptr;
		probe.QueuedVoiceIndex = 0;
		return probe.TechnoClass::ClickedMission(mission, target, cell, nearest);
	};
	auto mega = [&](int mission, int targetId, unsigned char targetKind) {
		if (Out().Count != 1) {
			return false;
		}
		EventClass const & event = Out()[0];
		return event.Type == EventType::MegaMission && event.HouseIndex == 3 && event.Frame == 500
			&& Is(event.MegaMission.Whom, probe.Fetch_ID(), KindAbstract) && event.MegaMission.Mission == mission
			&& Is(event.MegaMission.Target, targetId, targetKind) && Is(event.MegaMission.Destination, 7005, KindCell)
			&& Is(event.MegaMission.Follow, probe.Fetch_ID(), 0) && !event.MegaMission.IsPlanningEvent;
	};

	Check("click: harvest", click(Mission::Harvest, &there, &there, &near) && probe.Said == "harvest"
		&& mega(10, 7005, KindCell));
	Check("click: attack", click(Mission::Attack, &victim, &there, &near) && probe.Said == "attack"
		&& probe.AttackTarget == &victim && mega(1, victim.Fetch_ID(), KindAbstract));
	Check("click: move", click(Mission::Move, &there, &there, nullptr) && probe.Said == "move"
		&& mega(2, 7005, KindCell));
	Check("click: attack-move", click(Mission::AttackMove, &there, &there, nullptr) && probe.Said == "move"
		&& mega(29, 7005, KindCell));
	Check("click: enter", click(Mission::Enter, &victim, &there, nullptr) && probe.Said == "enter"
		&& mega(7, victim.Fetch_ID(), KindAbstract));
	Check("click: capture", click(Mission::Capture, &victim, &there, nullptr) && probe.Said == "capture"
		&& mega(8, victim.Fetch_ID(), KindAbstract));
	Check("click: unload", click(Mission::Unload, nullptr, &there, nullptr) && probe.Said == "deploy"
		&& mega(16, 0, 0));

	// Anything else: one of the special-attack voices (nothing for none).
	Check("click: guard, no special voices", click(Mission::Guard, nullptr, &there, nullptr) && probe.Said.empty()
		&& probe.QueuedVoiceIndex == 0 && mega(5, 0, 0));
	type.VoiceSpecialAttack.AddItem(91);
	type.VoiceSpecialAttack.AddItem(92);
	type.VoiceSpecialAttack.AddItem(93);
	Randomizer twin = Randomizer::Global;
	int const special = 91 + static_cast<int>(static_cast<unsigned>(twin.Random()) % 3u);
	Check("click: guard, a special voice", click(Mission::Guard, nullptr, &there, nullptr) && probe.Said.empty()
		&& static_cast<int>(probe.QueuedVoiceIndex) == special && mega(5, 0, 0));
	type.VoiceSpecialAttack.Clear();

	TechnoClass::MoveFeedback = false;
	Check("click: no move feedback, no voice", click(Mission::Move, &there, &there, nullptr) && probe.Said.empty()
		&& mega(2, 7005, KindCell));
	TechnoClass::MoveFeedback = true;

	// Attack-move: asked for and allowed, Move and Attack become it.
	Game::SelectionCommandFlag = true;
	probe.CanAttackMove = true;
	Check("click: move as attack-move", click(Mission::Move, &there, &there, nullptr) && probe.Said == "move"
		&& mega(29, 7005, KindCell));
	Check("click: attack as attack-move", click(Mission::Attack, &victim, &there, nullptr) && probe.Said == "move"
		&& mega(29, victim.Fetch_ID(), KindAbstract));
	Check("click: enter stays enter", click(Mission::Enter, &victim, &there, nullptr) && probe.Said == "enter"
		&& mega(7, victim.Fetch_ID(), KindAbstract));
	probe.CanAttackMove = false;
	Check("click: not for a techno that cannot", click(Mission::Move, &there, &there, nullptr) && mega(2, 7005, KindCell));
	Game::SelectionCommandFlag = false;
	probe.CanAttackMove = true;
	probe.MoveAttackAsks = 0;
	Check("click: not when not asked for", click(Mission::Move, &there, &there, nullptr) && mega(2, 7005, KindCell)
		&& probe.MoveAttackAsks == 0);
	probe.CanAttackMove = false;

	// Planning mode: the event goes through the planning queue, no voice,
	// and the answer is false.
	PlanningNodeClass::PlanningModeActive = true;
	Check("click, planning: false", !click(Mission::Move, &victim, &there, &near));
	Check("click, planning: no voice", probe.Said.empty() && probe.QueuedVoiceIndex == 0);
	EventClass const & planned = Out()[0];
	Check("click, planning: one planning MegaMission", Out().Count == 1 && planned.Type == EventType::MegaMission
		&& planned.HouseIndex == 3 && planned.Frame == 500 && planned.MegaMission.IsPlanningEvent
		&& planned.MegaMission.Mission == 2);
	Check("click, planning: whom, target, cell, nearest cell",
		Is(planned.MegaMission.Whom, probe.Fetch_ID(), KindAbstract)
		&& Is(planned.MegaMission.Target, victim.Fetch_ID(), KindAbstract)
		&& Is(planned.MegaMission.Destination, 7005, KindCell) && Is(planned.MegaMission.Follow, 7006, KindCell));
	PlanningNodeClass::PlanningModeActive = false;
	ClearOut();
}

void TestAircraftClickedMission(World & world, HouseClass & house)
{
	TechnoClass::MoveFeedback = false;
	Game::SelectionCommandFlag = false;
	Unsorted::CurrentFrame = 600;
	ClearOut();
	AircraftTypeClass type("W15AJET");
	FakeAircraft jet;
	jet.Type = &type;
	jet.Owner = &house;
	CellClass & there = world.At(4, 9);
	Check("aircraft click: TechnoClass's answer",
		jet.AircraftClass::ClickedMission(Mission::Move, &there, &there, nullptr));
	EventClass const & event = Out()[0];
	Check("aircraft click: the MegaMission", Out().Count == 1 && event.Type == EventType::MegaMission
		&& Is(event.MegaMission.Whom, jet.Fetch_ID(), KindAbstract) && event.MegaMission.Mission == 2
		&& Is(event.MegaMission.Target, 9004, KindCell) && Is(event.MegaMission.Destination, 9004, KindCell));
	ClearOut();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	int const savedMode = SessionClass::Instance.GameMode;
	bool const savedFeedback = TechnoClass::MoveFeedback;
	SessionClass::Instance.GameMode = 1; // a house is the player's when it is CurrentPlayer
	{
		HouseTypeClass country;
		HouseClass house;
		house.Type = &country;
		house.ArrayIndex = 3;
		HouseClass::CurrentPlayer = &house;
		PlainTechnoType type;
		Probe probe;
		probe.TypePtr = &type;
		probe.Owner = &house;

		TestQueueStamped(house);
		TestQueueMegaMission(world, probe);
		TestQueueMegaMissionF(world, probe);
		TestQueuePlannedEvent(world, probe);
		TestAttackMoveRequested(probe);
		TestIsTypeNamed(probe, type);
		TechnoClass::MoveFeedback = true;
		TestVoiceDeploy(probe, type, house);
		TestVoiceAttack(world, probe, type);
		TestClickedMission(world, probe, type);
		TestAircraftClickedMission(world, house);

		probe.Owner = nullptr;
		probe.TypePtr = nullptr;
		HouseClass::CurrentPlayer = nullptr;
	}
	TechnoClass::MoveFeedback = savedFeedback;
	SessionClass::Instance.GameMode = savedMode;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
