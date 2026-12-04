// VERIFIES 0x6EAE60
// VERIFIES 0x6F1030
// VERIFIES 0x6F1C40
// VERIFIES 0x6F20B0
// VERIFIES 0x6E87E0
// VERIFIES 0x727090
// VERIFIES 0x727BB0
// VERIFIES 0x727CB0
// VERIFIES 0x7220A0
// VERIFIES 0x722140
// VERIFIES 0x71B1B0
// VERIFIES 0x71A5D0 (TemporalClass::~TemporalClass, the complete form of 0x71B1B0: the same body)
// VERIFIES 0x72A660
// VERIFIES 0x700D10
// The expired-pointer slots of TeamClass, TeamTypeClass, TriggerTypeClass
// and TiberiumClass, the class ids and sizes next to them, TiberiumClass's
// stream size, TemporalClass's destructor, TextLabelClass::SetText and
// TechnoClass slot 196. Expected values worked out by hand from the
// pseudocode (slot 196 from the disassembly).
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"
#include "ui/textlabelclass.h"
#include "rules/rulesclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Dwords(ClassID const & id, unsigned a, unsigned b, unsigned c, unsigned d)
{
	unsigned words[4];
	std::memcpy(words, &id, sizeof words);
	return words[0] == a && words[1] == b && words[2] == c && words[3] == d;
}

// A script type that records what it is told.
struct RecordingScript : ScriptTypeClass
{
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Calls;
		LastObject = object;
		LastRemoved = removed;
	}
	int Calls = 0;
	AbstractClass * LastObject = nullptr;
	bool LastRemoved = false;
};

// An action and an event that record what they are told and then do what
// the real ones do.
struct RecordingAction : TActionClass
{
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Calls;
		LastRemoved = removed;
		TActionClass::PointerExpired(object, removed);
	}
	int Calls = 0;
	bool LastRemoved = false;
};

struct RecordingEvent : TEventClass
{
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Calls;
		LastRemoved = removed;
		TEventClass::PointerExpired(object, removed);
	}
	int Calls = 0;
	bool LastRemoved = false;
};

// A unit in a tunnel that can (or cannot) deploy.
struct TubeFoot : FakeFoot
{
	TubeFoot() : FakeFoot(AbstractType::Unit) {}
	bool CanDeployNow() const override
	{
		++Asked;
		return Deployable;
	}
	bool Deployable = false;
	mutable int Asked = 0;
};

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	// 0x6EAE60.
	{
		static TagClass tag;
		static HouseClass owner;
		static HouseClass enemy;
		static TeamTypeClass type;
		ScriptClass script;
		CellClass cell;
		FakeFoot first(AbstractType::Unit);
		FakeFoot second(AbstractType::Unit);
		FakeFoot closest(AbstractType::Infantry);
		FakeFoot focus(AbstractType::Unit);
		FakeFoot queued(AbstractType::Unit);
		FakeFoot stranger(AbstractType::Unit);
		first.NextTeamMember = &second;

		TeamClass team;
		auto fill = [&] {
			team.Tag = &tag;
			team.FirstUnit = &first;
			team.Owner = &owner;
			team.CurrentScript = &script;
			team.Focus = &focus;
			team.QueuedFocus = &queued;
			team.SpawnCell = &cell;
			team.Type = &type;
			team.ClosestMember = &closest;
			team.unknown_44 = 77;
			team.Target = &enemy;
		};
		// How many of the eleven are still set.
		auto set = [&] {
			return (team.Tag != nullptr) + (team.FirstUnit != nullptr) + (team.Owner != nullptr)
				+ (team.CurrentScript != nullptr) + (team.Focus != nullptr) + (team.QueuedFocus != nullptr)
				+ (team.SpawnCell != nullptr) + (team.Type != nullptr) + (team.ClosestMember != nullptr)
				+ (team.unknown_44 != 0) + (team.Target != nullptr);
		};

		fill();
		team.PointerExpired(&stranger, true);
		Check("team: a stranger changes nothing", set() == 11 && team.FirstUnit == &first);
		team.PointerExpired(nullptr, true);
		Check("team: nothing changes for null either", set() == 11 && team.FirstUnit == &first);

		team.PointerExpired(&tag, false);
		Check("team: the tag", team.Tag == nullptr && set() == 10);
		fill();
		team.PointerExpired(&owner, false);
		Check("team: the owner", team.Owner == nullptr && set() == 10 && team.Target == &enemy);
		fill();
		team.PointerExpired(&enemy, false);
		Check("team: the house it is after", team.Target == nullptr && set() == 10 && team.Owner == &owner);
		fill();
		team.PointerExpired(&script, false);
		Check("team: the script", team.CurrentScript == nullptr && set() == 10);
		fill();
		team.PointerExpired(&focus, false);
		Check("team: the focus", team.Focus == nullptr && set() == 10 && team.QueuedFocus == &queued);
		fill();
		team.PointerExpired(&queued, false);
		Check("team: the queued focus", team.QueuedFocus == nullptr && set() == 10 && team.Focus == &focus);
		fill();
		team.PointerExpired(&cell, false);
		Check("team: the spawn cell", team.SpawnCell == nullptr && set() == 10);
		fill();
		team.PointerExpired(&type, false);
		Check("team: the type", team.Type == nullptr && set() == 10);
		fill();
		team.PointerExpired(&closest, false);
		Check("team: the closest member", team.ClosestMember == nullptr && set() == 10);
		fill();
		team.PointerExpired(reinterpret_cast<AbstractClass *>(std::uintptr_t{77}), false);
		Check("team: the word at +0x44 is compared like a pointer", team.unknown_44 == 0 && set() == 10);

		// The first member: only a removed one moves the head on.
		fill();
		team.PointerExpired(&first, false);
		Check("team: a first member that is only hidden stays", team.FirstUnit == &first && set() == 11);
		team.PointerExpired(&first, true);
		Check("team: a removed first member hands over to the next", team.FirstUnit == &second && set() == 11);
		team.PointerExpired(&second, true);
		Check("team: the last member leaves none", team.FirstUnit == nullptr && set() == 10);
		// Later members are not this function's business.
		fill();
		team.PointerExpired(&second, true);
		Check("team: a later member is left to the list", team.FirstUnit == &first && first.NextTeamMember == &second);

		// One object in several places goes from all of them.
		fill();
		team.Focus = &first;
		team.QueuedFocus = &first;
		team.ClosestMember = &first;
		team.PointerExpired(&first, true);
		Check("team: one object in four fields", team.Focus == nullptr && team.QueuedFocus == nullptr
			&& team.ClosestMember == nullptr && team.FirstUnit == &second && set() == 8);

		// An empty team and a null object (the executable reads address
		// 0x5D8 with `removed` set): nothing to do.
		TeamClass empty;
		empty.PointerExpired(nullptr, true);
		empty.PointerExpired(nullptr, false);
		Check("team: an empty team and null", empty.FirstUnit == nullptr && empty.unknown_44 == 0 && empty.Tag == nullptr);
	}

	// 0x6F1030, 0x6F1C40, 0x6F20B0, 0x6E87E0.
	{
		static TeamTypeClass type;
		static TagTypeClass tag;
		static HouseClass owner;
		static TaskForceClass force;
		static RecordingScript script;
		FakeFoot stranger(AbstractType::Unit);
		auto fill = [&] {
			type.Tag = &tag;
			type.Owner = &owner;
			type.TaskForce = &force;
			type.ScriptType = &script;
		};
		auto set = [&] {
			return (type.Tag != nullptr) + (type.Owner != nullptr) + (type.TaskForce != nullptr)
				+ (type.ScriptType != nullptr);
		};

		fill();
		type.PointerExpired(&stranger, true);
		Check("team type: a stranger clears nothing and is passed to the script type",
			set() == 4 && script.Calls == 1 && script.LastObject == &stranger && script.LastRemoved);
		type.PointerExpired(&stranger, false);
		Check("team type: `removed` is passed on as given", script.Calls == 2 && !script.LastRemoved);

		type.PointerExpired(&tag, true);
		Check("team type: the tag", type.Tag == nullptr && set() == 3 && script.Calls == 3 && script.LastObject == &tag);
		fill();
		type.PointerExpired(&owner, true);
		Check("team type: the owner", type.Owner == nullptr && set() == 3 && script.Calls == 4);
		fill();
		type.PointerExpired(&force, true);
		Check("team type: the task force", type.TaskForce == nullptr && set() == 3 && script.Calls == 5);
		fill();
		type.PointerExpired(&script, true);
		Check("team type: a dead script type is dropped and not told", type.ScriptType == nullptr && set() == 3
			&& script.Calls == 5);
		type.PointerExpired(&stranger, true);
		Check("team type: no script type, nobody to tell", script.Calls == 5 && set() == 3);

		// Through a real script type: a dead team type renumbers the
		// arguments of action 18 (indexes into TeamTypeClass::Array).
		static TeamTypeClass a;
		static TeamTypeClass dead;
		static TeamTypeClass b;
		static TeamTypeClass c;
		static ScriptTypeClass real;
		TeamTypeClass * list[4] = {&a, &dead, &b, &c};
		auto & array = TeamTypeClass::Array;
		TeamTypeClass ** const savedItems = array.Items;
		int const savedCount = array.Count;
		int const savedCapacity = array.Capacity;
		array.Items = list;
		array.Count = 4;
		array.Capacity = 4;
		real.ActionsCount = 3;
		real.ScriptActions[0] = {18, 3};
		real.ScriptActions[1] = {5, 3};
		real.ScriptActions[2] = {18, 1};
		fill();
		type.ScriptType = &real;
		type.PointerExpired(&dead, true);
		Check("team type: the script type renumbers its team indexes", real.ScriptActions[0].Argument == 2
			&& real.ScriptActions[1].Argument == 3 && real.ScriptActions[2].Argument == 0 && set() == 4);
		array.Items = savedItems;
		array.Count = savedCount;
		array.Capacity = savedCapacity;
		type.Tag = nullptr;
		type.Owner = nullptr;
		type.TaskForce = nullptr;
		type.ScriptType = nullptr;

		ClassID id{};
		Check("TeamTypeClass::GetClassID", type.GetClassID(&id) == 0
			&& Dwords(id, 0xD1DBA64Eu, 0x11D20778u, 0x6000A5ACu, 0xB55B0508u));
		Check("TeamTypeClass::GetClassID without a place", type.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TeamTypeClass::Size", type.Size() == 0xF8);
		Check("TaskForceClass::Size", force.Size() == 0xD4);
	}

	// 0x727090, 0x727BB0, 0x727CB0. The actions and events are static:
	// their constructors register them.
	{
		static TriggerTypeClass type;
		static TriggerTypeClass second;
		static TriggerTypeClass third;
		static RecordingAction a1;
		static RecordingAction a2;
		static RecordingAction a3;
		static RecordingEvent e1;
		static RecordingEvent e2;
		static TeamTypeClass teamType;
		a1.NextAction = &a2;
		a2.NextAction = &a3;
		e1.NextEvent = &e2;
		type.FirstAction = &a1;
		type.FirstEvent = &e1;
		type.NextTrigger = &second;
		second.NextTrigger = &third;

		// A dead action in the middle: its predecessor drops it before the
		// walk gets there, so it is never told; `removed` arrives as true
		// whatever the caller passed.
		type.PointerExpired(&a2, false);
		Check("trigger type: a dead middle action is unlinked by the one before it", type.FirstAction == &a1
			&& a1.NextAction == &a3 && a1.Calls == 1 && a2.Calls == 0 && a3.Calls == 1 && a1.LastRemoved && a3.LastRemoved);
		Check("trigger type: the events are told as well", e1.Calls == 1 && e2.Calls == 1 && e1.LastRemoved
			&& type.FirstEvent == &e1 && e1.NextEvent == &e2 && type.NextTrigger == &second);

		// A dead first action: told like the others, then the head moves.
		type.PointerExpired(&a1, true);
		Check("trigger type: a dead first action moves the head", type.FirstAction == &a3 && a1.Calls == 2
			&& a3.Calls == 2 && type.FirstEvent == &e1);
		// A dead first event.
		type.PointerExpired(&e1, true);
		Check("trigger type: a dead first event moves the head", type.FirstEvent == &e2 && e1.Calls == 3
			&& e2.Calls == 3 && type.FirstAction == &a3 && a3.Calls == 3);

		// A dead team type goes from the actions and events that name it.
		a3.TeamType = &teamType;
		e2.TeamType = &teamType;
		type.PointerExpired(&teamType, true);
		Check("trigger type: a dead team type leaves its actions and events", a3.TeamType == nullptr
			&& e2.TeamType == nullptr && type.FirstAction == &a3 && type.FirstEvent == &e2);

		// The next type of the chain.
		type.PointerExpired(&second, true);
		Check("trigger type: a dead next type is skipped", type.NextTrigger == &third);
		type.PointerExpired(&third, true);
		Check("trigger type: the last of the chain leaves none", type.NextTrigger == nullptr);

		// The last action and event.
		type.PointerExpired(&a3, true);
		type.PointerExpired(&e2, true);
		Check("trigger type: the last action and event leave empty chains", type.FirstAction == nullptr
			&& type.FirstEvent == nullptr);
		// Empty chains and null (the executable reads address 0x28).
		type.PointerExpired(nullptr, true);
		Check("trigger type: empty chains and null", type.FirstAction == nullptr && type.FirstEvent == nullptr
			&& type.NextTrigger == nullptr);

		ClassID id{};
		Check("TriggerTypeClass::GetClassID", type.GetClassID(&id) == 0
			&& Dwords(id, 0xC02D1591u, 0x11D20A2Au, 0x6000A7ACu, 0xB55B0508u));
		Check("TriggerTypeClass::GetClassID without a place", type.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TriggerTypeClass::Size", type.Size() == 0xB4);
	}

	// 0x7220A0, 0x722140. The debris list holds stand-in addresses: the
	// functions compare and count them, they never look inside.
	{
		static TiberiumClass ore;
		auto standIn = [](std::uintptr_t n) { return reinterpret_cast<AnimTypeClass *>(n * 0x100); };
		AnimTypeClass * list[5] = {standIn(1), standIn(2), standIn(1), standIn(3), standIn(1)};
		ore.Debris.Items = list;
		ore.Debris.Capacity = 5;
		ore.Debris.Count = 5;
		ore.Image = reinterpret_cast<OverlayTypeClass *>(std::uintptr_t{0x900});

		unsigned long long size = 0xFFFFFFFFFFFFFFFFull;
		Check("TiberiumClass::GetSizeMax without a place", ore.GetSizeMax(nullptr) == static_cast<long>(0x80004003u));
		// 0x128 + 4 from the base, a count and five pointers of four bytes.
		Check("TiberiumClass::GetSizeMax", ore.GetSizeMax(&size) == 0 && size == 0x128u + 4u + 4u + 20u);
		ore.Debris.Count = 3;
		Check("TiberiumClass::GetSizeMax, three entries", ore.GetSizeMax(&size) == 0 && size == 0x13Cu);
		ore.Debris.Count = 0;
		Check("TiberiumClass::GetSizeMax, none", ore.GetSizeMax(&size) == 0 && size == 0x130u);
		// Only the low dword is added to: 0x12C + 0xFFFFFFFC + 4 wraps.
		ore.Debris.Count = 0x3FFFFFFF;
		Check("TiberiumClass::GetSizeMax does not carry", ore.GetSizeMax(&size) == 0 && size == 0x12Cu);
		ore.Debris.Count = 5;

		ore.PointerExpired(reinterpret_cast<AbstractClass *>(std::uintptr_t{0x700}), true);
		Check("tiberium: a stranger changes nothing", ore.Debris.Count == 5 && list[0] == standIn(1)
			&& list[4] == standIn(1) && ore.Image != nullptr);
		ore.PointerExpired(reinterpret_cast<AbstractClass *>(std::uintptr_t{0x100}), false);
		Check("tiberium: every entry that is the dead type goes", ore.Debris.Count == 2 && list[0] == standIn(2)
			&& list[1] == standIn(3) && ore.Image != nullptr);
		ore.PointerExpired(reinterpret_cast<AbstractClass *>(std::uintptr_t{0x300}), false);
		Check("tiberium: the last entry", ore.Debris.Count == 1 && list[0] == standIn(2));
		ore.PointerExpired(reinterpret_cast<AbstractClass *>(std::uintptr_t{0x900}), false);
		Check("tiberium: the image", ore.Image == nullptr && ore.Debris.Count == 1);
		ore.PointerExpired(reinterpret_cast<AbstractClass *>(std::uintptr_t{0x200}), false);
		Check("tiberium: the only entry", ore.Debris.Count == 0);
		ore.PointerExpired(nullptr, false);
		Check("tiberium: an empty list and null", ore.Debris.Count == 0 && ore.Image == nullptr);

		ore.Debris.Items = nullptr;
		ore.Debris.Capacity = 0;
		ore.Debris.Count = 0;
	}

	// 0x71B1B0.
	{
		FakeTechno owner(AbstractType::Unit);
		auto & array = TemporalClass::Array;
		int const before = array.Count;
		TemporalClass * const a = new TemporalClass(&owner);
		TemporalClass * const b = new TemporalClass(&owner);
		TemporalClass * const c = new TemporalClass(&owner);
		Check("temporal: three weapons registered", array.Count == before + 3 && array.Items[before] == a
			&& array.Items[before + 1] == b && array.Items[before + 2] == c);
		delete b;
		Check("temporal: a destroyed weapon leaves the list and the later ones move down",
			array.Count == before + 2 && array.Items[before] == a && array.Items[before + 1] == c);
		{
			// One that never was in the list takes nothing out of it.
			TemporalClass plain;
		}
		Check("temporal: an unlisted weapon removes nothing", array.Count == before + 2 && array.Items[before] == a
			&& array.Items[before + 1] == c);
		delete a;
		Check("temporal: the first goes", array.Count == before + 1 && array.Items[before] == c);
		delete c;
		Check("temporal: the list is as it was", array.Count == before);
	}

	// 0x72A660.
	{
		WideChar caption[] = u"Caption";
		WideChar other[] = u"Other";
		TextLabelClass label(caption, 5, 6, 7, 0x1234);
		label.SetText(other);
		Check("text label: the text is replaced, nothing else", label.Text == other && label.X == 5 && label.Y == 6
			&& label.ColorSchemeIndex == 7 && label.Style == 0x1234 && label.PixWidth == -1 && !label.SkipDraw);
		label.SetText(nullptr);
		Check("text label: no text", label.Text == nullptr);
	}

	// 0x700D10. Only units are looked at; a unit is a FootClass.
	{
		FakeTechno building(AbstractType::Building);
		Check("slot 196: a building", building.vt_entry_310());
		building.EMPLockRemaining = 5;
		Check("slot 196: a building under EMP all the same", building.vt_entry_310());
		FakeFoot soldier(AbstractType::Infantry);
		soldier.TubeIndex = 0;
		soldier.EMPLockRemaining = 5;
		Check("slot 196: an infantryman in a tunnel under EMP", soldier.vt_entry_310());

		TubeFoot unit;
		Check("slot 196: a unit on the ground", unit.TubeIndex == -1 && unit.vt_entry_310() && unit.Asked == 0);
		unit.Deployable = true;
		Check("slot 196: outside a tunnel deploying is not asked about", unit.vt_entry_310() && unit.Asked == 0);
		unit.EMPLockRemaining = 5;
		Check("slot 196: a unit under EMP", !unit.vt_entry_310() && unit.Asked == 0);
		unit.EMPLockRemaining = 0;
		unit.TubeIndex = 0;
		Check("slot 196: a deployable unit in a tunnel", !unit.vt_entry_310() && unit.Asked == 1);
		unit.Deployable = false;
		Check("slot 196: a unit in a tunnel that cannot deploy", unit.vt_entry_310() && unit.Asked == 2);
		unit.EMPLockRemaining = 1;
		Check("slot 196: the same under EMP", !unit.vt_entry_310() && unit.Asked == 3);
		unit.EMPLockRemaining = 0x80000000u;  // the count is read as signed
		Check("slot 196: a negative EMP count is none", unit.vt_entry_310());
		unit.TubeIndex = 127;
		unit.Deployable = true;
		Check("slot 196: the highest tunnel index", !unit.vt_entry_310());
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
