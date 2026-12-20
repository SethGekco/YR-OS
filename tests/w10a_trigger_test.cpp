// VERIFIES 0x7265C0 (TriggerClass::FireActions),
// VERIFIES 0x6E53A0 (TagClass::RaiseEvent),
// VERIFIES 0x5F5390 (ObjectClass::ReceiveDamage),
// VERIFIES 0x74D5D0 (VeinholeMonsterClass::ReceiveDamage) and
// VERIFIES 0x6FBFA0 (TechnoClass::Select).
// Expected values worked out by hand from the pseudocode and the
// disassembly. TActionClass::Execute (0x6DD8B0) is real: the test's
// actions are of kind 7 (SpawnTeam), whose reinforcements (0x65D8E0,
// converted in wave 14a) ask the action's team type's probe vehicle type
// (w14a_teamprobe.h) for a vehicle: the answer is whether one was made
// (none only with the fixes: the executable faults then, see
// ReinforceSendNoGroup).
// Each action has a team type of its own, so the probe knows which action
// ran, records it and gives the answer. What reaches Execute
// besides is checked with other kinds: the trigger with kind 6 (all to hunt
// with 0x2325: the trigger's own house hunts), the house with kind 0x4C
// (SetRatioAITeam: the acting house takes Value), the cell with kind 0x20
// (DestroyAttached redraws the 256 x 256 pixels around where that cell's
// middle shows at bridge height). The object cannot be seen: no action of
// the game reads it.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w14a_teamprobe.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "team/teamtypeclass.h"
#include "terrain/veinholemonsterclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// What was seen of an action's Execute: the action, the trigger it is
// wired to in this test, and whether the watched tag was at work.
struct Call
{
	TActionClass * Action;
	TriggerClass * Trigger;
	bool TagExecuting;
};
std::vector<Call> calls;
bool executeAnswer = true;

// Whether the view's dirty list, `before` entries long earlier, gained the
// one rectangle an action of kind 0x20 asks for with the cell `cell`: 256
// x 256 pixels around where the cell's middle at bridge height shows. The
// list is cut back to `before`.
bool RedrawnAround(CellStruct cell, int before)
{
	bool const one = Drawing::DirtyAreas.Count == before + 1;
	RectangleStruct const got = one ? Drawing::DirtyAreas.Items[before].Rect : RectangleStruct{0, 0, 0, 0};
	Drawing::DirtyAreas.Count = before;
	CoordStruct const middle{cell.X * 256 + 128, cell.Y * 256 + 128, InitialValues::g_b0e6d4};
	Point2D client{0, 0};
	TacticalClass::Instance->CoordsToClient(&middle, &client);
	TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{client.X - 128, client.Y - 128, 256, 256}, false);
	bool const expectedOne = Drawing::DirtyAreas.Count == before + 1;
	RectangleStruct const expected = expectedOne ? Drawing::DirtyAreas.Items[before].Rect : RectangleStruct{1, 1, 1, 1};
	Drawing::DirtyAreas.Count = before;
	return one && expectedOne && got.X == expected.X && got.Y == expected.Y && got.Width == expected.Width
		&& got.Height == expected.Height;
}
TagClass * watchedTag = nullptr;
// Run by the handler after it recorded the call.
std::function<void(Call const &)> onExecute;

// The team types that tell the actions apart, and who has which.
constexpr int PoolSize = 16;
TeamTypeClass * Pool()
{
	static TeamTypeClass pool[PoolSize];
	return pool;
}
struct Armed
{
	TActionClass * Action;
	TriggerClass * Trigger;
};
Armed armed[PoolSize];
int armedCount = 0;

bool TeamHandler(int index);

// The probes of the pool's team types: pool entry i's vehicle type asks
// TeamHandler(i).
W14a::TeamProbe * Probes()
{
	static W14a::TeamProbe * const probes = [] {
		W14a::TeamProbe * const made = new W14a::TeamProbe[PoolSize];
		for (int i = 0; i < PoolSize; ++i) {
			made[i].Wire(Pool()[i]);
			made[i].Type->Answer = [i](W14a::ProbeType *) { return TeamHandler(i); };
		}
		return made;
	}();
	return probes;
}

// Makes `action` one this test can watch: kind 7 with its own team type.
void Arm(TActionClass & action, TriggerClass * trigger)
{
	Probes();
	action.ActionKind = 7;
	action.TeamType = &Pool()[armedCount];
	armed[armedCount++] = Armed{&action, trigger};
}

// What kind 7's reinforcements ask of the probe of pool entry `index`:
// records the action and answers executeAnswer.
bool TeamHandler(int index)
{
	Armed const & who = armed[index];
	Call const call{who.Action, who.Trigger, watchedTag != nullptr && watchedTag->IsExecuting};
	calls.push_back(call);
	if (onExecute) {
		onExecute(call);
	}
	return executeAnswer;
}

// A trigger type with one event of `kind` (none for -1) and one action.
struct Wired
{
	TriggerTypeClass Type;
	TEventClass Event;
	TActionClass Action;
	TriggerClass Trigger;
	explicit Wired(int kind)
	{
		if (kind != -1) {
			Event.EventKind = kind;
			Type.FirstEvent = &Event;
		}
		Type.FirstAction = &Action;
		Trigger.Type = &Type;
		Trigger.Enabled = true;
		Arm(Action, &Trigger);
	}
	// The type's destructor (wave 12t) deletes its chains: the members are
	// unlinked first.
	~Wired()
	{
		Type.FirstEvent = nullptr;
		Type.FirstAction = nullptr;
	}
};

// --- 0x7265C0 --------------------------------------------------------------

void TestFireActions()
{
	static TriggerTypeClass type;
	static TActionClass first, second;
	first.NextAction = &second;
	type.FirstAction = &first;
	static TriggerClass trigger;
	trigger.Type = &type;
	Arm(first, &trigger);
	Arm(second, &trigger);
	static FakeObject object;
	CellStruct const cell{7, 9};

	calls.clear();
	trigger.Enabled = false;
	Check("fire: a disabled trigger", !trigger.FireActions(&object, cell) && calls.empty());
	trigger.Enabled = true;
	trigger.Destroyed = true;
	Check("fire: a destroyed trigger", !trigger.FireActions(&object, cell) && calls.empty());
	trigger.Destroyed = false;

	// An action whose reinforcements make nothing answers false with the
	// fixes; the executable faults there (ReinforceSendNoGroup), so the
	// answers false are asked for only with the fixes.
	if constexpr (Fixes::Enabled) {
		executeAnswer = false;
		Check("fire: no action did anything", !trigger.FireActions(&object, cell));
		Check("fire: both actions ran, in chain order", calls.size() == 2 && calls[0].Action == &first
			&& calls[1].Action == &second);
		executeAnswer = true;
	} else {
		Check("fire: an action did something", trigger.FireActions(&object, cell));
		Check("fire: both actions ran, in chain order", calls.size() == 2 && calls[0].Action == &first
			&& calls[1].Action == &second);
	}

	// What reaches Execute. The trigger: an action of kind 6 naming 0x2325
	// sends the trigger's own house to hunt (HouseClass::All_To_Hunt is
	// converted; no techno of that house, so only its AllToHunt flag is
	// set). The house: an action of kind 0x4C (SetRatioAITeam) gives the
	// acting house Value, and nothing without one. (Kind 0x25, which this
	// test used while HouseClass::MakeAlly 0x4F9B70 was pending, calls the
	// acting house's MakeAlly unchecked: with no house it would run on a
	// null pointer.) The cell: an action of kind 0x20 has the place of
	// that cell redrawn. (The object reaches no action's code.)
	static HouseClass triggerHouse;
	trigger.House = &triggerHouse;
	first.NextAction = nullptr;
	first.ActionKind = 6;
	first.Value = 0x2325;
	triggerHouse.AllToHunt = false;
	Check("fire: an action that did something", trigger.FireActions(&object, cell));
	Check("fire: with the trigger", triggerHouse.AllToHunt);
	first.ActionKind = 0x4C;
	first.Value = 37;
	triggerHouse.RatioAITriggerTeam = 0;
	Check("fire: a type without a country passes no house", trigger.FireActions(&object, cell)
		&& triggerHouse.RatioAITriggerTeam == 0);
	first.Value = 0x2325;
	first.ActionKind = 0x20;
	int const savedDirty = Drawing::DirtyAreas.Count;
	Check("fire: an action that did nothing", !trigger.FireActions(&object, cell));
	Check("fire: with the cell", RedrawnAround(cell, savedDirty));
	first.ActionKind = 7;
	first.NextAction = &second;

	// True as soon as one action answers true; the others still run (one
	// answering false only with the fixes, as above).
	if constexpr (Fixes::Enabled) {
		calls.clear();
		onExecute = [](Call const & call) { executeAnswer = call.Action == &first; };
		executeAnswer = true;
		Check("fire: the first action did something", trigger.FireActions(nullptr, cell) && calls.size() == 2);
		calls.clear();
		onExecute = [](Call const & call) { executeAnswer = call.Action != &first; };
		executeAnswer = false;
		Check("fire: only the second did", trigger.FireActions(nullptr, cell) && calls.size() == 2);
		onExecute = nullptr;
		executeAnswer = true;
	}

	// The house of the type's country, by the country's index.
	static HouseTypeClass country;
	country.ArrayIndex = 5;
	country.TypeIndex = 5;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	HouseClass * houses[1] = {&house};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	type.House = &country;
	calls.clear();
	trigger.FireActions(nullptr, cell);
	Check("fire: both actions again", calls.size() == 2);
	first.NextAction = nullptr;
	first.ActionKind = 0x4C;
	first.Value = 37;
	house.RatioAITriggerTeam = 0;
	trigger.FireActions(nullptr, cell);
	Check("fire: the house of the type's country", house.RatioAITriggerTeam == 37
		&& triggerHouse.RatioAITriggerTeam == 0);
	first.Value = 0x2325;
	first.ActionKind = 7;
	first.NextAction = &second;
	trigger.House = nullptr;
	type.House = nullptr;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;

	// A type without actions.
	type.FirstAction = nullptr;
	calls.clear();
	Check("fire: no actions", !trigger.FireActions(nullptr, cell) && calls.empty());
	// The chain stays unlinked: the static type's destructor (wave 12t)
	// would delete the static actions.
}

// --- 0x6E53A0 --------------------------------------------------------------

void TestRaiseEvent()
{
	world.Reset();
	int const savedDestroyed = DestroyedObjects.Count;
	static TagTypeClass tagType;
	static Wired attacked(6);
	static Wired entered(0x2A);
	CellStruct const none{0, 0};
	executeAnswer = true;

	{
		TagClass tag;
		watchedTag = &tag;
		tag.Type = &tagType;
		tag.FirstTrigger = &attacked.Trigger;
		tag.InstanceCount = 1;
		FakeObject object;
		object.AttachedTag = &tag;
		CellClass & cell = world.At(5, 5);
		cell.AttachedTag = &tag;

		// Refusals.
		tagType.Persistence = 2;
		calls.clear();
		Unsorted::ArmageddonMode = true;
		Check("raise: not in Armageddon mode", !tag.RaiseEvent(6, &object, none, false, nullptr) && calls.empty());
		Unsorted::ArmageddonMode = false;
		tag.IsExecuting = true;
		Check("raise: not while the tag is at work", !tag.RaiseEvent(6, &object, none, false, nullptr) && calls.empty());
		tag.IsExecuting = false;
		tag.Destroyed = true;
		Check("raise: not a destroyed tag", !tag.RaiseEvent(6, &object, none, false, nullptr) && calls.empty());
		tag.Destroyed = false;
		tag.Type = nullptr;
		Check("raise: not without a type", !tag.RaiseEvent(6, &object, none, false, nullptr) && calls.empty());
		tag.Type = &tagType;

		// Persistent: fires, keeps everything.
		Check("persistent: another event does nothing", !tag.RaiseEvent(8, &object, CellStruct{5, 5}, false, nullptr) && calls.empty());
		Check("persistent: the event fires the trigger", tag.RaiseEvent(6, &object, CellStruct{5, 5}, false, nullptr));
		Check("persistent: the trigger's action ran, the tag at work", calls.size() == 1
			&& calls[0].Action == &attacked.Action && calls[0].Trigger == &attacked.Trigger && calls[0].TagExecuting);
		Check("persistent: nothing let go, nothing destroyed", !tag.IsExecuting && object.AttachedTag == &tag
			&& cell.AttachedTag == &tag && !attacked.Trigger.Destroyed && !tag.Destroyed
			&& DestroyedObjects.Count == savedDestroyed);
		attacked.Trigger.OccuredEvents = 0;
		// The event's cell reaches the action: one of kind 0x20 has the
		// place of that cell redrawn.
		{
			int const savedDirty = Drawing::DirtyAreas.Count;
			attacked.Action.ActionKind = 0x20;
			tag.RaiseEvent(6, &object, CellStruct{5, 5}, false, nullptr);
			Check("persistent: the event's cell reaches the action", RedrawnAround(CellStruct{5, 5}, savedDirty));
			attacked.Action.ActionKind = 7;
			attacked.Trigger.OccuredEvents = 0;
		}
		// forceFire passes for "all events occurred".
		calls.clear();
		Check("persistent: forced, any event fires", tag.RaiseEvent(8, &object, none, true, nullptr) && calls.size() == 1);
		attacked.Trigger.OccuredEvents = 0;
		// What an action answers does not matter (an answer false only
		// with the fixes: the executable faults there, ReinforceSendNoGroup).
		if constexpr (Fixes::Enabled) {
			executeAnswer = false;
			Check("persistent: fired even when no action did anything", tag.RaiseEvent(6, &object, none, false, nullptr));
			executeAnswer = true;
			attacked.Trigger.OccuredEvents = 0;
		}

		// Two triggers in the chain.
		attacked.Trigger.NextTrigger = &entered.Trigger;
		calls.clear();
		Check("chain: only the trigger whose event it is fires", tag.RaiseEvent(0x2A, &object, none, false, nullptr) && calls.size() == 1
			&& calls[0].Action == &entered.Action);
		entered.Trigger.OccuredEvents = 0;
		calls.clear();
		Check("chain: forced, both fire in chain order", tag.RaiseEvent(8, &object, none, true, nullptr) && calls.size() == 2
			&& calls[0].Action == &attacked.Action && calls[1].Action == &entered.Action);
		attacked.Trigger.OccuredEvents = 0;
		entered.Trigger.OccuredEvents = 0;
		attacked.Trigger.NextTrigger = nullptr;

		// Semi-persistent with other instances left: nothing fires, the
		// object and the cell let go of the tag.
		tagType.Persistence = 1;
		tag.InstanceCount = 2;
		calls.clear();
		Check("semi-persistent, not the last instance: nothing fires", !tag.RaiseEvent(6, &object, CellStruct{5, 5}, false, nullptr)
			&& calls.empty());
		Check("semi-persistent: the object and the cell let go of the tag", object.AttachedTag == nullptr && cell.AttachedTag == nullptr
			&& !attacked.Trigger.Destroyed && DestroyedObjects.Count == savedDestroyed);
		// The last instance: fires and destroys the trigger; the object
		// keeps the tag as far as RaiseEvent goes (the tag's announcement
		// is what takes it away).
		object.AttachedTag = &tag;
		cell.AttachedTag = &tag;
		tag.InstanceCount = 1;
		calls.clear();
		Check("semi-persistent, the last instance: fires", tag.RaiseEvent(6, &object, CellStruct{5, 5}, false, nullptr) && calls.size() == 1);
		Check("semi-persistent: the trigger is destroyed", attacked.Trigger.Destroyed);
		// The trigger and the tag are queued; the tag's death was
		// announced (removed), which every object carrying it hears.
		Check("semi-persistent: trigger and tag queued as destroyed", DestroyedObjects.Count == savedDestroyed + 2
			&& DestroyedObjects.Items[savedDestroyed] == &attacked.Trigger && DestroyedObjects.Items[savedDestroyed + 1] == &tag);
		Check("semi-persistent: the announcement took the tag off the object; the cell was not asked to let go",
			object.AttachedTag == nullptr && cell.AttachedTag != nullptr);
		DestroyedObjects.Count = savedDestroyed;
		attacked.Trigger.Destroyed = false;
		cell.AttachedTag = nullptr;
		// A destroyed trigger no longer registers events.
		attacked.Trigger.Destroyed = true;
		calls.clear();
		Check("a destroyed trigger does not fire", !tag.RaiseEvent(6, &object, none, false, nullptr) && calls.empty());
		attacked.Trigger.Destroyed = false;

		// Volatile: fires, destroys the trigger and lets go.
		tagType.Persistence = 0;
		FakeObject other;
		static TagClass * elsewhere = nullptr;
		(void)elsewhere;
		object.AttachedTag = &tag;
		cell.AttachedTag = &tag;
		tag.InstanceCount = 2;
		calls.clear();
		Check("volatile: fires", tag.RaiseEvent(6, &object, CellStruct{5, 5}, false, nullptr) && calls.size() == 1);
		Check("volatile: trigger destroyed, object and cell let go", attacked.Trigger.Destroyed && object.AttachedTag == nullptr
			&& cell.AttachedTag == nullptr);
		Check("volatile: trigger and tag queued", DestroyedObjects.Count == savedDestroyed + 2);
		DestroyedObjects.Count = savedDestroyed;
		attacked.Trigger.Destroyed = false;
		// An object carrying another tag is left alone; the zero cell
		// names no cell.
		TagClass otherTag;
		other.AttachedTag = &otherTag;
		world.At(0, 0).AttachedTag = &tag;
		calls.clear();
		Check("volatile: again", tag.RaiseEvent(6, &other, none, false, nullptr));
		Check("volatile: an object with another tag keeps it; the zero cell is no cell", other.AttachedTag == &otherTag
			&& world.At(0, 0).AttachedTag == &tag);
		world.At(0, 0).AttachedTag = nullptr;
		other.AttachedTag = nullptr;
		DestroyedObjects.Count = savedDestroyed;
		attacked.Trigger.Destroyed = false;
		// No object at all.
		Check("volatile: without an object", tag.RaiseEvent(6, nullptr, none, false, nullptr));
		DestroyedObjects.Count = savedDestroyed;
		attacked.Trigger.Destroyed = false;

		// An unknown persistence fires nothing.
		tagType.Persistence = 3;
		calls.clear();
		Check("persistence 3: nothing", !tag.RaiseEvent(6, &object, none, false, nullptr) && calls.empty());
		tagType.Persistence = 0;

		object.AttachedTag = nullptr;
		tag.FirstTrigger = nullptr;
		tag.Type = nullptr; // the tag's destructor then has no chain to walk
		watchedTag = nullptr;
	}
	DestroyedObjects.Count = savedDestroyed;
}

// --- 0x5F5390 --------------------------------------------------------------

// An object that records what ReceiveDamage does to it.
class Target : public FakeObject
{
public:
	using FakeObject::FakeObject;
	void Flash(int duration) override
	{
		++Flashes;
		LastFlash = duration;
	}
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		++Destructions;
		LastDestroyer = destroyer;
	}
	void RegisterKill(HouseClass * destroyer) override
	{
		++Kills;
		LastKiller = destroyer;
	}
	// The body under test, by its qualified name (the fake's own slot 91
	// stays a recorder).
	DamageState Hit(int & damage, ObjectClass * attacker = nullptr, bool ignoreDefenses = true, HouseClass * house = nullptr,
		WarheadTypeClass * warhead = nullptr, int distance = 0)
	{
		return ObjectClass::ReceiveDamage(&damage, distance, warhead, attacker, ignoreDefenses, false, house);
	}
	int Flashes = 0;
	int LastFlash = 0;
	int Destructions = 0;
	TechnoClass * LastDestroyer = nullptr;
	int Kills = 0;
	HouseClass * LastKiller = nullptr;
};

void TestReceiveDamage()
{
	world.Reset();
	RulesClass & rules = world.Rules;
	rules.ConditionRed = 0.25;
	rules.MaxDamage = 1000;
	int const savedDestroyed = DestroyedObjects.Count;
	static OverlayTypeClass type; // any concrete ObjectTypeClass
	type.ObjectTypeClass::Strength = 100;
	type.Armor = 0;
	Game::IsActive = false;

	// Nothing to do.
	{
		Target target;
		target.TypePtr = &type;
		target.Health = 0;
		int damage = 10;
		Check("no health: unaffected", target.Hit(damage) == DamageState::Unaffected && damage == 10 && target.Health == 0);
		target.Health = 50;
		damage = 0;
		Check("no damage: unaffected", target.Hit(damage) == DamageState::Unaffected && target.Health == 50);
		type.Immune = true;
		damage = 10;
		static WarheadTypeClass warhead;
		Check("an Immune type: unaffected", target.Hit(damage, nullptr, false, nullptr, &warhead) == DamageState::Unaffected
			&& target.Health == 50 && damage == 10);
		target.Health = 90;
		Check("an Immune type with defenses ignored is hit", target.Hit(damage) == DamageState::Unchanged && target.Health == 80);
		type.Immune = false;

		// With defenses the warhead decides the amount: half against this
		// armor here.
		warhead.Verses[0] = 0.5;
		target.Health = 80;
		damage = 40;
		DamageState const answer = target.Hit(damage, nullptr, false, nullptr, &warhead);
		Check("with defenses: the amount comes from MapClass::GetTotalDamage", damage == 20 && answer == DamageState::Unchanged
			&& target.Health == 60);
		// A warhead that does nothing to this armor: unaffected.
		warhead.Verses[0] = 0.0;
		damage = 40;
		Check("with defenses: no damage left is unaffected", target.Hit(damage, nullptr, false, nullptr, &warhead)
			== DamageState::Unaffected && damage == 0 && target.Health == 60);
	}

	// LIBRARY Delta6 CanKill=no (Phobos 0.5): health no lower than 1.
	{
		Target target;
		target.TypePtr = &type;
		target.Health = 30;
		WarheadTypeClass & spare = *new WarheadTypeClass("W10ANOKILL"); // kept
		CCINIClass rules;
		rules.WriteString("W10ANOKILL", "CanKill", "no");
		Library::Select(Library::Id::Delta6);
		Library::Delta6::Read_Keys_Warhead(&spare, &rules);
		int damage = 50;
		target.Hit(damage, nullptr, true, nullptr, &spare);
		Check("CanKill=no, delta6: 1 left", target.Health == 1 && damage == 29 && target.Destructions == 0);
		damage = 10;
		target.Hit(damage, nullptr, true, nullptr, &spare);
		Check("CanKill=no, delta6: at 1, nothing taken", target.Health == 1 && damage == 0);
		Library::Clear();
	}

	// Healing.
	{
		Target target;
		target.TypePtr = &type;
		target.Health = 50;
		int damage = -30;
		Check("heal: unaffected is the answer", target.Hit(damage) == DamageState::Unaffected && target.Health == 80);
		Check("heal: a 7-frame flash", target.Flashes == 1 && target.LastFlash == 7);
		damage = -30;
		target.Hit(damage);
		Check("heal: up to the type's Strength", target.Health == 100 && target.Flashes == 2);
		damage = -30;
		target.Hit(damage);
		Check("heal: nothing to heal, no flash", target.Health == 100 && target.Flashes == 2);
	}

	// The bands.
	{
		Target target;
		target.TypePtr = &type;
		struct Band { int health; int damage; DamageState answer; int left; int dealt; };
		for (Band const & b : {Band{100, 10, DamageState::Unchanged, 90, 10}, Band{60, 20, DamageState::NowYellow, 40, 20},
				Band{50, 1, DamageState::NowYellow, 49, 1},   // exactly half counts as above
				Band{49, 10, DamageState::Unchanged, 39, 10}, // already below half
				Band{60, 10, DamageState::Unchanged, 50, 10}, // down to exactly half: not below
				Band{30, 10, DamageState::NowRed, 20, 10},    // across a quarter
				Band{25, 5, DamageState::Unchanged, 20, 5},   // exactly a quarter is not above it
				Band{30, 5, DamageState::Unchanged, 25, 5},   // down to exactly a quarter: not below
				Band{60, 40, DamageState::NowRed, 20, 40}}) { // across both: red wins
			target.Health = b.health;
			target.IsAlive = true;
			int damage = b.damage;
			DamageState const answer = target.Hit(damage);
			bool const ok = answer == b.answer && target.Health == b.left && damage == b.dealt;
			if (!ok) {
				std::printf("  health %d damage %d: answer %d health %d dealt %d\n", b.health, b.damage, static_cast<int>(answer),
					target.Health, damage);
			}
			Check("bands: unchanged, yellow, red", ok);
		}
		Check("bands: no kill registered, never out of sight", target.Destructions == 0 && target.Kills == 0 && target.Disappears == 0);
		// A selected object is redrawn.
		target.Health = 100;
		target.IsSelected = true;
		target.InLimbo = false;
		int damage = 10;
		target.Marks = 0;
		target.Hit(damage);
		Check("a selected object is marked changed", target.Marks == 1 && target.LastMark == MarkType::Change);
		target.IsSelected = false;
		target.Marks = 0;
		damage = 10;
		target.Hit(damage);
		Check("an unselected one is not", target.Marks == 0);
		target.InLimbo = true;
	}

	// Death.
	{
		static HouseClass ownHouse, otherHouse;
		FakeTechno attacker;
		attacker.Owner = &ownHouse;
		{
			Target target;
			target.TypePtr = &type;
			target.Health = 30;
			int damage = 50;
			Check("death: the answer, the amount capped at the health left", target.Hit(damage) == DamageState::NowDead && damage == 30
				&& target.Health == 0);
			Check("death: registered with no destroyer, out of sight for good", target.Destructions == 1 && target.LastDestroyer == nullptr
				&& target.Kills == 0 && target.Disappears == 1 && target.LastDisappearPermanent);
		}
		{
			Target target;
			target.TypePtr = &type;
			target.Health = 30;
			int damage = 30;
			target.Hit(damage, &attacker);
			Check("death: by an attacker", target.Destructions == 1 && target.LastDestroyer == &attacker && target.Kills == 0);
		}
		{
			Target target;
			target.TypePtr = &type;
			target.Health = 30;
			int damage = 30;
			target.Hit(damage, &attacker, true, &ownHouse);
			Check("death: the attacking house is the attacker's own: still the attacker", target.Destructions == 1 && target.Kills == 0);
		}
		{
			Target target;
			target.TypePtr = &type;
			target.Health = 30;
			int damage = 30;
			target.Hit(damage, &attacker, true, &otherHouse);
			Check("death: another house than the attacker's gets the kill", target.Destructions == 0 && target.Kills == 1
				&& target.LastKiller == &otherHouse);
		}
		{
			Target target;
			target.TypePtr = &type;
			target.Health = 30;
			int damage = 30;
			target.Hit(damage, nullptr, true, &otherHouse);
			Check("death: a house without an attacker gets the kill", target.Destructions == 0 && target.Kills == 1);
		}
	}

	// A building whose type cannot be blown up with C4 always takes
	// something: even a healing amount becomes 1 point of damage.
	{
		static BuildingTypeClass buildingType;
		buildingType.Strength = 100;
		FakeBuilding building;
		building.Type = &buildingType;
		building.Health = 50;
		buildingType.CanC4 = false;
		int damage = -20;
		Check("not CanC4: a healing amount becomes 1 point of damage",
			building.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr) == DamageState::NowYellow
			&& damage == 1 && building.Health == 49);
		// The heal flashes the building, whose palette reads the owner it
		// does not have (FIX RemapColourNoOwner).
		if constexpr (Fixes::Enabled) {
			buildingType.CanC4 = true;
			damage = -20;
			Check("CanC4: heals", building.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr)
				== DamageState::Unaffected && building.Health == 69);
		}
	}

	// A cyborg loses its legs instead of dying.
	{
		static InfantryTypeClass infantryType;
		infantryType.Strength = 100;
		infantryType.Armor = 0;
		infantryType.Cyborg = true;
		static AnimTypeClass explode;
		explode.End = 4;
		explode.LoopEnd = 4;
		explode.MiddleFrameIndex = 2;
		rules.InfantryExplode = &explode;
		static WarheadTypeClass warhead;
		warhead.Verses[0] = 1.0;
		// A death counts the loss on the victim's owner, unchecked (FIX
		// VictimNoOwner): the soldiers have a house.
		// The cost is asked of the owner's country, unchecked (HouseClass
		// 0x50BDF0 reads Type): the house has one.
		static HouseClass soldiers;
		static HouseTypeClass soldiersCountry;
		soldiers.ArrayIndex = 0;
		soldiers.Type = &soldiersCountry;
		int const scaled = MapClass::GetTotalDamage(500, &warhead, 0, 0);
		if (scaled < 100) {
			std::printf("note: the default warhead deals %d of 500: the cyborg checks are skipped\n", scaled);
		} else {
			int const anims = AnimClass::Array.Count;
			FakeInfantry cyborg;
			cyborg.Owner = &soldiers;
			cyborg.Type = &infantryType;
			cyborg.Health = 60;
			cyborg.Location = CoordStruct{700, 800, 9};
			int damage = 500;
			DamageState const answer = cyborg.ObjectClass::ReceiveDamage(&damage, 0, &warhead, nullptr, false, false, nullptr);
			Check("cyborg: red, a quarter of the Strength left, legless", answer == DamageState::NowRed && cyborg.Health == 25
				&& cyborg.Crawling && damage == 60);
			Check("cyborg: the crawl sequence, forced", cyborg.AnimsPlayed == 1 && cyborg.LastAnimPlayed == Sequence::Crawl
				&& cyborg.LastAnimForced && !cyborg.LastAnimRandomStart);
			Check("cyborg: the InfantryExplode animation", AnimClass::Array.Count == anims + 1
				&& AnimClass::Array.Items[anims]->Type == &explode && AnimClass::Array.Items[anims]->AnimFlags == 0x600u);
			while (AnimClass::Array.Count > anims) {
				AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
				--AnimClass::Array.Count;
				delete anim;
			}
			// A legless one dies.
			cyborg.Health = 10;
			damage = 500;
			Check("cyborg: a legless one dies", cyborg.ObjectClass::ReceiveDamage(&damage, 0, &warhead, nullptr, false, false, nullptr)
				== DamageState::NowDead && cyborg.Health == 0 && AnimClass::Array.Count == anims);
			// A tiny type keeps at least 1.
			FakeInfantry tiny;
			tiny.Owner = &soldiers;
			static InfantryTypeClass tinyType;
			tinyType.Strength = 3;
			tinyType.Cyborg = true;
			tiny.Type = &tinyType;
			tiny.Health = 3;
			damage = 500;
			tiny.ObjectClass::ReceiveDamage(&damage, 0, &warhead, nullptr, false, false, nullptr);
			Check("cyborg: a quarter of 3 is 0, so 1", tiny.Health == 1 && tiny.Crawling);
			while (AnimClass::Array.Count > anims) {
				AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
				--AnimClass::Array.Count;
				delete anim;
			}
			// With defenses ignored there is no reprieve.
			FakeInfantry doomed;
			doomed.Owner = &soldiers;
			doomed.Type = &infantryType;
			doomed.Health = 60;
			damage = 500;
			Check("cyborg: defenses ignored, it dies", doomed.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr)
				== DamageState::NowDead && !doomed.Crawling);
			// A type that is no cyborg dies.
			infantryType.Cyborg = false;
			FakeInfantry plain;
			plain.Owner = &soldiers;
			plain.Type = &infantryType;
			plain.Health = 60;
			damage = 500;
			Check("an ordinary infantry dies", plain.ObjectClass::ReceiveDamage(&damage, 0, &warhead, nullptr, false, false, nullptr)
				== DamageState::NowDead && !plain.Crawling);
			infantryType.Cyborg = true;
		}
		rules.InfantryExplode = nullptr;
	}

	// The events: a persistent tag with one trigger per event kind; the
	// seam's handler notes which trigger fired.
	{
		static TagTypeClass tagType;
		tagType.Persistence = 2;
		static HouseClass attackerHouse;
		attackerHouse.ArrayIndex = 4;
		static int const kinds[8] = {0x27, 0x2A, 0x28, 0x2B, 0x26, 0x29, 6, 0x2C};
		static Wired wired[8] = {Wired(0x27), Wired(0x2A), Wired(0x28), Wired(0x2B), Wired(0x26), Wired(0x29), Wired(6), Wired(0x2C)};
		wired[7].Event.Value = 4; // "attacked by house" 4
		for (int i = 0; i < 7; ++i) {
			wired[i].Trigger.NextTrigger = &wired[i + 1].Trigger;
		}
		TagClass tag;
		tag.Type = &tagType;
		tag.FirstTrigger = &wired[0].Trigger;
		tag.InstanceCount = 1;
		FakeTechno attacker;
		attacker.Owner = &attackerHouse;

		std::vector<int> fired;
		int dieOn = -1;      // the event at which the object stops being alive
		int dieAt = 1;       // ... the how-manyth time that event fires
		int drainOn = -1;    // the event at which the rest of the health goes
		Target * victim = nullptr;
		onExecute = [&](Call const & call) {
			int kind = -1;
			for (int i = 0; i < 8; ++i) {
				if (call.Trigger == &wired[i].Trigger) {
					kind = kinds[i];
				}
				// One firing per raise: the occurred bits are not kept.
				wired[i].Trigger.OccuredEvents = 0;
			}
			fired.push_back(kind);
			int count = 0;
			for (int k : fired) {
				count += k == kind ? 1 : 0;
			}
			if (kind == dieOn && count == dieAt) {
				victim->IsAlive = false;
			}
			if (kind == drainOn) {
				victim->Health = 0;
			}
		};
		auto const run = [&](int health, int damage, ObjectClass * by, bool selected = false) {
			Target target;
			target.TypePtr = &type;
			target.Health = health;
			target.IsAlive = true;
			target.AttachedTag = &tag;
			target.IsSelected = selected;
			target.InLimbo = !selected;
			victim = &target;
			fired.clear();
			int amount = damage;
			DamageState const answer = target.Hit(amount, by);
			struct Result { DamageState Answer; int Marks; int Disappears; } const result{answer, target.Marks, target.Disappears};
			target.AttachedTag = nullptr;
			victim = nullptr;
			return result;
		};
		auto const firedIs = [&](std::initializer_list<int> expected) {
			if (fired == std::vector<int>(expected)) {
				return true;
			}
			std::printf("  fired:");
			for (int k : fired) {
				std::printf(" 0x%X", k);
			}
			std::printf("\n");
			return false;
		};

		// From full health, by an attacker: first-damage events, then
		// "attacked" and "attacked by house".
		Check("events: full health, small hit", run(100, 10, &attacker).Answer == DamageState::Unchanged
			&& firedIs({0x26, 0x29, 0x29, 6, 0x2C}));
		Check("events: the same without an attacker", run(100, 10, nullptr).Answer == DamageState::Unchanged && firedIs({0x29}));
		Check("events: not from full health", run(90, 10, &attacker).Answer == DamageState::Unchanged && firedIs({6, 0x2C}));
		Check("events: not from full health, no attacker", run(90, 10, nullptr).Answer == DamageState::Unchanged && firedIs({}));
		// Yellow and red.
		Check("events: yellow", run(60, 20, &attacker).Answer == DamageState::NowYellow && firedIs({0x27, 0x2A, 6, 0x2C}));
		Check("events: yellow without an attacker", run(60, 20, nullptr).Answer == DamageState::NowYellow && firedIs({0x2A}));
		Check("events: red", run(30, 10, &attacker).Answer == DamageState::NowRed && firedIs({0x28, 0x2B, 6, 0x2C}));
		Check("events: red without an attacker", run(30, 10, nullptr).Answer == DamageState::NowRed && firedIs({0x2B}));
		Check("events: from full health straight to red", run(100, 80, &attacker).Answer == DamageState::NowRed
			&& firedIs({0x28, 0x2B, 0x26, 0x29, 0x29, 6, 0x2C}));
		// Death: red events (the health crossed the red line), the
		// first-damage events from full health, but no "attacked".
		Check("events: killed from full health", run(100, 100, &attacker).Answer == DamageState::NowDead
			&& firedIs({0x28, 0x2B, 0x26, 0x29, 0x29}));
		Check("events: killed from below the red line", run(20, 20, &attacker).Answer == DamageState::NowDead && firedIs({}));
		// "Attacked by house" needs the attacker's house.
		attackerHouse.ArrayIndex = 5;
		Check("events: another house: no 0x2C", run(90, 10, &attacker).Answer == DamageState::Unchanged && firedIs({6}));
		attackerHouse.ArrayIndex = 4;

		// An object that stops being alive during an event.
		struct Death { int health; int damage; int on; int at; DamageState answer; std::initializer_list<int> log; };
		for (Death const & d : {Death{60, 20, 0x27, 1, DamageState::PostMortem, {0x27}},
				Death{60, 20, 0x2A, 1, DamageState::PostMortem, {0x27, 0x2A}},
				Death{30, 10, 0x28, 1, DamageState::PostMortem, {0x28}},
				Death{30, 10, 0x2B, 1, DamageState::PostMortem, {0x28, 0x2B}},
				Death{100, 10, 0x26, 1, DamageState::PostMortem, {0x26}},
				Death{100, 10, 0x29, 1, DamageState::PostMortem, {0x26, 0x29}},
				Death{100, 10, 0x29, 2, DamageState::PostMortem, {0x26, 0x29, 0x29}},
				// From "attacked" on the answer is the band, not PostMortem.
				Death{100, 10, 6, 1, DamageState::Unchanged, {0x26, 0x29, 0x29, 6}},
				Death{100, 10, 0x2C, 1, DamageState::Unchanged, {0x26, 0x29, 0x29, 6, 0x2C}}}) {
			dieOn = d.on;
			dieAt = d.at;
			auto const result = run(d.health, d.damage, &attacker, true);
			Check("events: an object that dies on the way", result.Answer == d.answer && firedIs(d.log) && result.Marks == 0);
		}
		dieOn = -1;
		// An event that takes the rest of the health: PostMortem, no kill.
		drainOn = 0x2A;
		Check("events: the health drained by an event", run(60, 20, &attacker).Answer == DamageState::PostMortem
			&& firedIs({0x27, 0x2A}));
		drainOn = -1;
		// Alive to the end and selected: redrawn.
		Check("events: selected, alive to the end: marked", run(100, 10, &attacker, true).Marks == 1);

		onExecute = nullptr;
		tag.FirstTrigger = nullptr;
		tag.Type = nullptr;
	}
	DestroyedObjects.Count = savedDestroyed;
}

// --- 0x74D5D0 --------------------------------------------------------------

void TestVeinhole()
{
	world.Reset();
	RulesClass & rules = world.Rules;
	rules.ConditionRed = 0.25;
	int const savedDestroyed = DestroyedObjects.Count;
	static TerrainTypeClass veinholeType;
	veinholeType.Strength = 100;
	rules.VeinholeTypeClass = &veinholeType;
	Unsorted::CurrentFrame = 900;
	{
		VeinholeMonsterClass monster;
		monster.Health = 100;
		monster.NextState = 0;
		monster.UpdateStateTimer = CDTimerClass{};
		int damage = 0;
		Check("veinhole: no damage changes nothing", monster.ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr)
			== DamageState::Unaffected && monster.NextState == 0 && monster.UpdateStateTimer.StartTime == -1);
		damage = 10;
		Check("veinhole: hurt", monster.ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr) == DamageState::Unchanged
			&& monster.Health == 90);
		Check("veinhole: hurt: state 2 next, for 120 frames from now", monster.NextState == 2
			&& monster.UpdateStateTimer.StartTime == 900 && monster.UpdateStateTimer.TimeLeft == 120);
		monster.NextState = 0;
		damage = 70;
		Check("veinhole: red is hurt too", monster.ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr) == DamageState::NowRed
			&& monster.NextState == 2);
		monster.UpdateStateTimer = CDTimerClass{};
		damage = 500;
		Check("veinhole: killed: state 3 next, the timer left alone",
			monster.ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr) == DamageState::NowDead && monster.NextState == 3
			&& monster.UpdateStateTimer.StartTime == -1 && monster.Health == 0);
		monster.NextState = 0;
		damage = 5;
		Check("veinhole: a dead one is unaffected", monster.ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr)
			== DamageState::Unaffected && monster.NextState == 0);
	}
	rules.VeinholeTypeClass = nullptr;
	DestroyedObjects.Count = savedDestroyed;
}

// --- 0x6FBFA0 --------------------------------------------------------------

// A techno that counts its select voice (slot 216).
class Voiced : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	bool CanBeSelected() const override { return true; }
	void VoiceSelect() override { ++Voices; }
	int Voices = 0;
};

void TestSelect()
{
	world.Reset();
	static UnitTypeClass technoType; // any concrete TechnoTypeClass
	technoType.Selectable = true;
	static HouseTypeClass country;
	static HouseClass mine, theirs;
	mine.Type = &country;
	theirs.Type = &country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &mine;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3; // not a campaign: the player's house is CurrentPlayer
	bool const savedFeedback = TechnoClass::MoveFeedback;
	void * const savedWindow = Game::hWnd;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	int const savedSelected = selected.Count;
	selected.Count = 0;
	int window = 0;

	auto const make = [&](Voiced & techno, HouseClass * owner) {
		techno.TypePtr = &technoType;
		techno.Owner = owner;
		techno.InLimbo = false;
		techno.IsSelected = false;
	};
	bool const controlled = mine.IsControlledByCurrentPlayer();
	if (!controlled) {
		std::printf("note: the test's house does not count as the player's; the voice checks are skipped\n");
	}

	{
		Voiced own;
		make(own, &mine);
		TechnoClass::MoveFeedback = true;
		Game::hWnd = &window;
		bool const did = own.TechnoClass::Select();
		Check("select: the player's own", did && own.IsSelected && selected.Count == 1);
		if (controlled) {
			Check("select: answers with its voice", own.Voices == 1);
		}
		MapClass::UnselectAll();
		TechnoClass::MoveFeedback = false;
		own.TechnoClass::Select();
		if (controlled) {
			Check("select: no voice without MoveFeedback", own.Voices == 1);
		}
		MapClass::UnselectAll();
		TechnoClass::MoveFeedback = true;
		// ObjectClass's refusal is passed on: in limbo.
		own.InLimbo = true;
		int const voices = own.Voices;
		Check("select: refused by ObjectClass::Select", !own.TechnoClass::Select() && !own.IsSelected && own.Voices == voices);
		own.InLimbo = false;
	}
	{
		// Somebody else's, not discovered: refused while there is a window.
		Voiced foreign;
		make(foreign, &theirs);
		bool const foreignControlled = theirs.IsControlledByCurrentPlayer();
		Game::hWnd = &window;
		foreign.DiscoveredByCurrentPlayer = false;
		if (!foreignControlled) {
			Check("select: an undiscovered foreign object is refused", !foreign.TechnoClass::Select() && !foreign.IsSelected
				&& selected.Count == 0);
			Game::hWnd = nullptr;
			Check("select: without a window anything goes", foreign.TechnoClass::Select() && foreign.IsSelected);
			MapClass::UnselectAll();
			Game::hWnd = &window;
			foreign.DiscoveredByCurrentPlayer = true;
			Check("select: a discovered one may be selected", foreign.TechnoClass::Select() && foreign.IsSelected);
			Check("select: a foreign object stays silent", foreign.Voices == 0);
			MapClass::UnselectAll();
			// The owner's country is MultiplayPassive: it answers.
			country.MultiplayPassive = true;
			foreign.TechnoClass::Select();
			Check("select: a passive country's object answers", foreign.Voices == 1);
			MapClass::UnselectAll();
			country.MultiplayPassive = false;
		} else {
			std::printf("note: the second house counts as the player's too; the foreign checks are skipped\n");
		}
	}
	{
		// The tag hears event 0x21, with the object and no cell.
		static TagTypeClass tagType;
		tagType.Persistence = 2;
		static Wired chosen(0x21);
		TagClass tag;
		tag.Type = &tagType;
		tag.FirstTrigger = &chosen.Trigger;
		tag.InstanceCount = 1;
		Voiced tagged;
		make(tagged, &mine);
		tagged.AttachedTag = &tag;
		calls.clear();
		Game::hWnd = nullptr;
		Check("select: a tagged object", tagged.TechnoClass::Select());
		Check("select: the tag heard event 0x21", calls.size() == 1 && calls[0].Action == &chosen.Action);
		MapClass::UnselectAll();
		// A refused selection raises nothing.
		tagged.InLimbo = true;
		calls.clear();
		tagged.TechnoClass::Select();
		Check("select: a refused selection raises nothing", calls.empty());
		tagged.AttachedTag = nullptr;
		tag.FirstTrigger = nullptr;
		tag.Type = nullptr;
	}
	{
		// No owner: not the player's, so refused while there is a window.
		// (Without a window ObjectClass::Select goes on to ask the owner
		// itself, as the executable does.)
		Voiced orphan;
		make(orphan, nullptr);
		Game::hWnd = &window;
		Check("select: an ownerless object counts as foreign", !orphan.TechnoClass::Select() && !orphan.IsSelected);
	}

	selected.Count = savedSelected;
	Game::hWnd = savedWindow;
	TechnoClass::MoveFeedback = savedFeedback;
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;

	TestFireActions();
	TestRaiseEvent();
	TestReceiveDamage();
	TestVeinhole();
	TestSelect();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
