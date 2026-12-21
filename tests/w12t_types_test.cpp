// The type classes of the AI teams (wave 12t): AI triggers, task forces,
// scripts and team types, their INI and save paths.
// VERIFIES 0x412610
// VERIFIES 0x41E540
// VERIFIES 0x41E5C0
// VERIFIES 0x41E5E0
// VERIFIES 0x41E720
// VERIFIES 0x41F080
// VERIFIES 0x41FD30
// VERIFIES 0x41FD40
// VERIFIES 0x41FD50
// VERIFIES 0x41EC90
// VERIFIES 0x41F580
// VERIFIES 0x41FB10
// VERIFIES 0x41FCA0
// VERIFIES 0x41FEE0
// VERIFIES 0x41FFF0
// VERIFIES 0x41E480 (AITriggerTypeClass::~AITriggerTypeClass, the plain destructor: the same body)
// VERIFIES 0x4C4EF0
// VERIFIES 0x4C4F90
// VERIFIES 0x691630
// VERIFIES 0x6917F0
// VERIFIES 0x6918A0
// VERIFIES 0x691970
// VERIFIES 0x691B30
// VERIFIES 0x691B40
// VERIFIES 0x691BB0
// VERIFIES 0x691D90
// VERIFIES 0x691EE0
// VERIFIES 0x691FA0
// VERIFIES 0x6E8160
// VERIFIES 0x6E8180
// VERIFIES 0x6E81D0
// VERIFIES 0x6E8220
// VERIFIES 0x6E8340
// VERIFIES 0x6E8420
// VERIFIES 0x6E8510
// VERIFIES 0x6E85F0
// VERIFIES 0x6E86A0
// VERIFIES 0x6E8780
// VERIFIES 0x6E87F0
// VERIFIES 0x6F0680
// VERIFIES 0x6F1090
// VERIFIES 0x6F1320
// VERIFIES 0x6F1550
// VERIFIES 0x6F19B0
// VERIFIES 0x6F1AB0
// VERIFIES 0x6F1BB0
// VERIFIES 0x6F1C80
// VERIFIES 0x6F1E20
// VERIFIES 0x6F1FA0
// VERIFIES 0x6F2040
// VERIFIES 0x6F20D0
// VERIFIES 0x723CA0
// VERIFIES 0x723CE0
// Expected values worked out by hand from the pseudocode (the INI lines,
// the hex values and the comparator bytes); the CRC checks compare two
// objects that differ in one field instead of a modelled value. The
// shared movement zone of ProcessTaskForce is MapClass::SharedMovementZone
// (0x5889F0, tested on its own) applied in the order the loop applies it.
#include "fakes.h"
#include "w12a_typerules.h"

#include "aitrigger/aitriggertypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/hexid.h"
#include "trigger/tagtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A stream over a byte vector: written at the end, read from the start.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Cursor + count > Bytes.size()) {
			if (read != nullptr) {
				*read = 0;
			}
			return static_cast<long>(0x80004005u);
		}
		std::memcpy(buffer, Bytes.data() + Cursor, count);
		Cursor += count;
		if (read != nullptr) {
			*read = count;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Cursor = 0;
};

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

bool Swizzled(void * field, unsigned id)
{
	DynamicVectorClass<SwizzlePointerClass> const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		if (old.Items[i].Pointer == field && old.Items[i].ID == id) {
			return true;
		}
	}
	return false;
}

void ForgetSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[0x200] = {};
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

// The no-init constructor (AbstractTypeClass::ConstructNoInit, 0x410960)
// resolves a loaded type's UIName afresh; with no label it is the empty
// string. A type saved with a stale UIName shows whether it ran.
WideChar const StaleUIName[] = u"stale";

bool Resolved(AbstractTypeClass const & type)
{
	return type.UIName != nullptr && type.UIName != StaleUIName && type.UIName[0] == 0;
}

// The unit types the lookups find; the infantry and aircraft lookups
// (InfantryTypeClass::FindIndex, AircraftTypeClass::FindIndex) know none.
UnitTypeClass * mtnk = nullptr;
UnitTypeClass * htnk = nullptr;

void TestHexAndNodes()
{
	// 0x412610 and TeamTypeClass's copy: hex digits of either case until
	// the first other character.
	Check("hex: digits and letters", HexIDValue("1A") == 26 && HexIDValue("ff") == 255);
	Check("hex: stops at a non-digit", HexIDValue("12G4") == 0x12 && HexIDValue("") == 0);
	Check("hex: null is 0", HexIDValue(nullptr) == 0);
	Check("hex: the multiply wraps", HexIDValue("123456789") == static_cast<int>(0x23456789u));
	Check("team type hex", TeamTypeClass::HexIDValue("7fF") == 0x7FF && TeamTypeClass::HexIDValue("x1") == 0);

	ScriptActionNode node{1, 2};
	node.FromString("5,7");
	Check("node: read", node.Action == 5 && node.Argument == 7);
	node.FromString("9");
	// An unread argument keeps the node's address (its low 32 bits; 0
	// under FIX ScriptNodeUnreadNumber).
	int const unread = Fixes::Enabled ? 0 : static_cast<int>(reinterpret_cast<std::uintptr_t>(&node));
	Check("node: an unread argument", node.Action == 9 && node.Argument == unread);
	node.FromString(nullptr);
	Check("node: null changes nothing", node.Action == 9 && node.Argument == unread);
	char buffer[16];
	node = ScriptActionNode{12, -3};
	Check("node: written", node.ToString(buffer) == 5 && std::strcmp(buffer, "12,-3") == 0);
	Check("node: no buffer", node.ToString(nullptr) == 0);

	TaskForceEntryStruct entry{};
	entry.FromString("3,MTNK");
	Check("entry: a vehicle type", entry.Amount == 3 && entry.Type == mtnk);
	entry.FromString("2,NOPE");
	Check("entry: an unknown type", entry.Amount == 2 && entry.Type == nullptr);
	if constexpr (Fixes::Enabled) {
		// The executable reads the ID of the null type (a fault).
		Check("entry: written without a type (fix)", std::strcmp(entry.ToString(), "2,") == 0);
	}
	entry = TaskForceEntryStruct{4, htnk};
	Check("entry: written", std::strcmp(entry.ToString(), "4,HTNK") == 0);
}

void TestTaskForce()
{
	// Find, FindByName, FindOrAllocate.
	TaskForceClass * const alpha = new TaskForceClass("TFALPHA");
	std::strcpy(alpha->Name, "Alpha Force");
	Check("find: by ID without case", TaskForceClass::Find("tfalpha") == alpha && TaskForceClass::Find("TFBETA") == nullptr
		&& TaskForceClass::Find(nullptr) == nullptr);
	Check("find by name", TaskForceClass::FindByName("ALPHA FORCE") == alpha && TaskForceClass::FindByName("TFALPHA") == nullptr
		&& TaskForceClass::FindByName(nullptr) == nullptr);
	Check("find or allocate: none", TaskForceClass::FindOrAllocate("<none>") == nullptr
		&& TaskForceClass::FindOrAllocate("NONE") == nullptr);
	Check("find or allocate: found", TaskForceClass::FindOrAllocate("TfAlpha") == alpha);
	int const before = TaskForceClass::Array.Count;
	TaskForceClass * const made = TaskForceClass::FindOrAllocate("TFNEW");
	Check("find or allocate: made", made != nullptr && std::strcmp(made->ID, "TFNEW") == 0
		&& TaskForceClass::Array.Count == before + 1 && TaskForceClass::Array.Items[before] == made);

	// GetTotalAmount and GetTechLevel.
	mtnk->TechLevel = 3;
	htnk->TechLevel = -1;
	alpha->CountEntries = 2;
	alpha->Entries[0] = TaskForceEntryStruct{3, mtnk};
	alpha->Entries[1] = TaskForceEntryStruct{4, htnk};
	alpha->Entries[2] = TaskForceEntryStruct{50, mtnk}; // past the count
	Check("total amount", alpha->GetTotalAmount() == 7);
	SessionClass::Instance.GameMode = 0;
	Check("tech level in the campaign", alpha->GetTechLevel() == 3);
	SessionClass::Instance.GameMode = 5;
	Check("an unbuildable entry outside the campaign: 11", alpha->GetTechLevel() == 11);
	htnk->TechLevel = 5;
	Check("the highest", alpha->GetTechLevel() == 5);

	// LoadFromINI: an unknown type is read into the next free entry and
	// stays there uncounted until overwritten.
	INIClass ini;
	ini.WriteString("TFLOAD", "0", "3,MTNK");
	ini.WriteString("TFLOAD", "1", "1,NOPE");
	ini.WriteString("TFLOAD", "2", "2,HTNK");
	ini.WriteString("TFLOAD", "3", "6,NOPE");
	ini.WriteString("TFLOAD", "6", "9,MTNK"); // past the six keys
	ini.WriteString("TFLOAD", "Group", "4");
	ini.WriteString("TFLOAD", "Name", "Loaded");
	TaskForceClass * const loaded = new TaskForceClass("TFLOAD");
	Check("task force: loaded", loaded->LoadFromINI(&ini));
	Check("task force: the entries", loaded->CountEntries == 2 && loaded->Entries[0].Amount == 3 && loaded->Entries[0].Type == mtnk
		&& loaded->Entries[1].Amount == 2 && loaded->Entries[1].Type == htnk);
	Check("task force: the unknown last one waits in the next entry", loaded->Entries[2].Amount == 6
		&& loaded->Entries[2].Type == nullptr);
	Check("task force: group and name", loaded->Group == 4 && std::strcmp(loaded->Name, "Loaded") == 0);
	TaskForceClass * const missing = new TaskForceClass("TFMISSING");
	Check("task force: no section", !missing->LoadFromINI(&ini));

	// SaveToINI: the counted entries, the other keys of the six cleared.
	INIClass out;
	out.WriteString("TFLOAD", "4", "stale");
	Check("task force: saved", loaded->SaveToINI(&out));
	Check("task force: the written entries", Read(out, "TFLOAD", "0") == "3,MTNK" && Read(out, "TFLOAD", "1") == "2,HTNK"
		&& Read(out, "TFLOAD", "4") == "" && Read(out, "TFLOAD", "Group") == "4");

	// LoadFromINIList: each listed force found or made, read, flagged.
	INIClass list;
	list.WriteString("TaskForces", "0", "TFLIST");
	if constexpr (Fixes::Enabled) {
		// The executable calls slot 25 on the null answer for it (FIX
		// TaskForceListNoneEntry).
		list.WriteString("TaskForces", "1", "<none>");
	}
	list.WriteString("TFLIST", "0", "5,HTNK");
	ForgetSwizzles();
	TaskForceClass::LoadFromINIList(&list, 1);
	TaskForceClass * const listed = TaskForceClass::Find("TFLIST");
	Check("list: made and read", listed != nullptr && listed->CountEntries == 1 && listed->Entries[0].Amount == 5
		&& listed->IsGlobal == 1);
	ForgetSwizzles();

	// SaveToINIList: the old list's sections go, the forces of that
	// globality are listed and saved.
	INIClass saved;
	saved.WriteString("TaskForces", "0", "OLDTF");
	saved.WriteString("OLDTF", "0", "1,MTNK");
	alpha->IsGlobal = 0;
	loaded->IsGlobal = 0;
	made->IsGlobal = 0;
	missing->IsGlobal = 0;
	TaskForceClass::SaveToINIList(&saved, true);
	Check("list saved: the old section removed", saved.GetSection("OLDTF") == nullptr);
	Check("list saved: only the global force", saved.GetKeyCount("TaskForces") == 1 && Read(saved, "TaskForces", "0") == "TFLIST"
		&& Read(saved, "TFLIST", "0") == "5,HTNK");

	// Save and Load: the entries' types are handed to the swizzle manager.
	MemStream stream;
	alpha->UIName = StaleUIName;
	Check("task force: saved to a stream", alpha->Save(&stream, 0) == 0);
	static TaskForceClass back;
	ForgetSwizzles();
	Check("task force: loaded from it", back.Load(&stream) == 0 && Resolved(back));
	Check("task force: entries back", back.CountEntries == 2 && back.Entries[0].Amount == 3 && back.Entries[1].Amount == 4
		&& Swizzled(&back.Entries[0].Type, Id(mtnk)) && Swizzled(&back.Entries[1].Type, Id(htnk))
		&& Swizzled(&back.Entries[2].Type, Id(mtnk))
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 3); // the null types are not asked for
	ForgetSwizzles();
	MemStream empty;
	back.UIName = StaleUIName;
	Check("task force: a failed read", static_cast<int>(back.Load(&empty)) < 0 && back.UIName == StaleUIName);

	// The destructor takes the force out of the array.
	int const count = TaskForceClass::Array.Count;
	delete missing;
	Check("task force: deleted", TaskForceClass::Array.Count == count - 1 && TaskForceClass::Find("TFMISSING") == nullptr);
}

void TestScripts()
{
	ScriptTypeClass * const first = new ScriptTypeClass("SCFIRST");
	std::strcpy(first->Name, "Patrol");
	Check("script: by ID or name", ScriptTypeClass::FindByIDOrName("scfirst") == first
		&& ScriptTypeClass::FindByIDOrName("PATROL") == first && ScriptTypeClass::FindByIDOrName("x") == nullptr
		&& ScriptTypeClass::FindByIDOrName(nullptr) == nullptr);
	Check("script: by name only", ScriptTypeClass::FindByName("patrol") == first && ScriptTypeClass::FindByName("SCFIRST") == nullptr
		&& ScriptTypeClass::FindByName(nullptr) == nullptr);

	// LoadFromINI: the keys "0" to "49" in order, the gaps skipped.
	INIClass ini;
	ini.WriteString("SCFIRST", "0", "8,1");
	ini.WriteString("SCFIRST", "3", "11,22");
	ini.WriteString("SCFIRST", "49", "3,4");
	ini.WriteString("SCFIRST", "50", "9,9");
	Check("script: loaded", first->LoadFromINI(&ini));
	Check("script: the steps", first->ActionsCount == 3 && first->ScriptActions[0].Action == 8
		&& first->ScriptActions[1].Action == 11 && first->ScriptActions[1].Argument == 22
		&& first->ScriptActions[2].Action == 3 && first->ScriptActions[2].Argument == 4);
	ScriptTypeClass * const loose = new ScriptTypeClass("SCLOOSE");
	Check("script: no section", !loose->LoadFromINI(&ini));

	INIClass out;
	out.WriteString("SCFIRST", "7", "stale");
	Check("script: saved", first->SaveToINI(&out));
	Check("script: the written steps", Read(out, "SCFIRST", "0") == "8,1" && Read(out, "SCFIRST", "1") == "11,22"
		&& Read(out, "SCFIRST", "2") == "3,4" && Read(out, "SCFIRST", "7") == "");

	INIClass list;
	list.WriteString("ScriptTypes", "0", "SCLIST");
	if constexpr (Fixes::Enabled) {
		// The executable calls slot 25 on the null answer for it (FIX
		// ScriptListNoneEntry).
		list.WriteString("ScriptTypes", "1", "none");
	}
	list.WriteString("SCLIST", "0", "1,2");
	ScriptTypeClass::LoadFromINIList(&list, 1);
	ScriptTypeClass * const listed = ScriptTypeClass::FindByIDOrName("SCLIST");
	Check("script list: made and read", listed != nullptr && listed->ActionsCount == 1 && listed->IsGlobal == 1);
	// SaveToINIList is empty: the INI keeps what it had.
	ScriptTypeClass::SaveToINIList(&list, 1);
	Check("script list: nothing saved", list.GetKeyCount("ScriptTypes") == (Fixes::Enabled ? 2 : 1)
		&& Read(list, "SCLIST", "0") == "1,2");

	// Load: AbstractTypeClass's part and the no-init constructor.
	MemStream stream;
	first->UIName = StaleUIName;
	Check("script type: saved", first->Save(&stream, 0) == 0);
	static ScriptTypeClass back;
	ForgetSwizzles();
	Check("script type: loaded", back.Load(&stream) == 0 && Resolved(back) && back.ActionsCount == 3
		&& back.ScriptActions[1].Argument == 22);
	ForgetSwizzles();

	// ScriptClass: its type is swizzled; deleting it takes it out.
	ScriptClass * const script = new ScriptClass(first);
	MemStream scriptStream;
	Check("script: saved", script->Save(&scriptStream, 0) == 0);
	static ScriptClass scriptBack;
	ForgetSwizzles();
	Check("script: loaded", scriptBack.Load(&scriptStream) == 0 && Swizzled(&scriptBack.Type, Id(first))
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 1);
	ForgetSwizzles();
	int const scripts = ScriptClass::Array.Count;
	delete script;
	Check("script: deleted", ScriptClass::Array.Count == scripts - 1);

	int const types = ScriptTypeClass::Array.Count;
	delete loose;
	Check("script type: deleted", ScriptTypeClass::Array.Count == types - 1
		&& ScriptTypeClass::FindByIDOrName("SCLOOSE") == nullptr);
}

void TestTeamTypes()
{
	static HouseTypeClass countryType;
	countryType.ArrayIndex = 2;
	static HouseClass country;
	country.Type = &countryType;

	TaskForceClass * const force = new TaskForceClass("TTFORCE");
	ScriptTypeClass * const script = new ScriptTypeClass("TTSCRIPT");
	TeamTypeClass * const type = new TeamTypeClass("TTONE");
	type->Owner = &country;

	// LoadFromINI: the house is asked with the owner's country as default.
	INIClass ini;
	ini.WriteString("TTONE", "VeteranLevel", "2");
	ini.WriteString("TTONE", "Priority", "7");
	ini.WriteString("TTONE", "Max", "3");
	ini.WriteString("TTONE", "TechLevel", "4");
	ini.WriteString("TTONE", "Group", "6");
	ini.WriteString("TTONE", "Autocreate", "yes");
	ini.WriteString("TTONE", "OnlyTargetHouseEnemy", "yes");
	ini.WriteString("TTONE", "TransportsReturnOnUnload", "yes");
	ini.WriteString("TTONE", "Waypoint", "B");
	ini.WriteString("TTONE", "Tag", "TAGONE");
	ini.WriteString("TTONE", "Script", "TTSCRIPT");
	ini.WriteString("TTONE", "TaskForce", "TTFORCE");
	// The house reader (INIClass::ReadHouseType, 0x475540) answers the
	// owner's country index (2) without a House key; the house of that
	// country is the owner again.
	HouseClass * houses[1] = {&country};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	Check("team type: loaded", type->LoadFromINI(&ini));
	Check("team type: the house kept by its country's index", type->Owner == &country && type->idxHouse == -1);
	Check("team type: numbers", type->VeteranLevel == 2 && type->Priority == 7 && type->Max == 3 && type->TechLevel == 4
		&& type->Group == 6);
	Check("team type: flags", type->Autocreate && type->OnlyTargetHouseEnemy && type->TransportsReturnOnUnload && !type->Droppod);
	Check("team type: waypoint B", type->Waypoint == 1);
	Check("team type: the tag, script and task force", type->Tag != nullptr && std::strcmp(type->Tag->ID, "TAGONE") == 0
		&& type->ScriptType == script && type->TaskForce == force);

	// Without a task force the first one is taken; none at all fails.
	TeamTypeClass * const bare = new TeamTypeClass("TTBARE");
	ini.WriteString("TTBARE", "Priority", "1");
	Check("team type: defaults to the first force and script", bare->LoadFromINI(&ini)
		&& bare->TaskForce == TaskForceClass::Array.Items[0] && bare->ScriptType == ScriptTypeClass::Array.Items[0]);

	// SaveToINI: the house written through the INI's house writer
	// (INIClass::WriteHouseType, 0x475610): the ID of country 2.
	HouseTypeClass otherCountry;
	std::strcpy(countryType.ID, "TTLAND");
	HouseTypeClass * countries[3] = {&otherCountry, &otherCountry, &countryType};
	HouseTypeClass ** const savedCountries = HouseTypeClass::Array.Items;
	int const savedCountryCount = HouseTypeClass::Array.Count;
	HouseTypeClass::Array.Items = countries;
	HouseTypeClass::Array.Count = 3;
	INIClass out;
	Check("team type: saved", type->SaveToINI(&out));
	Check("team type: the house", Read(out, "TTONE", "House") == "TTLAND");
	HouseTypeClass::Array.Items = savedCountries;
	HouseTypeClass::Array.Count = savedCountryCount;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	Check("team type: values", Read(out, "TTONE", "Priority") == "7" && Read(out, "TTONE", "Max") == "3"
		&& Read(out, "TTONE", "Waypoint") == "B" && Read(out, "TTONE", "Tag") == "TAGONE"
		&& Read(out, "TTONE", "Script") == "TTSCRIPT" && Read(out, "TTONE", "TaskForce") == "TTFORCE"
		&& Read(out, "TTONE", "Autocreate") == "yes" && Read(out, "TTONE", "Loadable") == "no");

	// The lists.
	INIClass list;
	list.WriteString("TeamTypes", "0", "TTLIST");
	list.WriteString("TTLIST", "Priority", "9");
	TeamTypeClass::LoadFromINIList(&list, 1);
	TeamTypeClass * const listed = TeamTypeClass::FindByNameOrID("TTLIST");
	Check("team type list: made and read", listed != nullptr && listed->Priority == 9 && listed->IsGlobal == 1);
	INIClass saved;
	saved.WriteString("TeamTypes", "0", "OLDTT");
	saved.WriteString("OLDTT", "Max", "1");
	TeamTypeClass::SaveToINIList(&saved, 1);
	Check("team type list: saved", saved.GetSection("OLDTT") == nullptr && saved.GetKeyCount("TeamTypes") == 1
		&& Read(saved, "TeamTypes", "0") == "TTLIST" && Read(saved, "TTLIST", "Priority") == "9");

	// Load: four pointers swizzled.
	MemStream stream;
	type->UIName = StaleUIName;
	Check("team type: saved to a stream", type->Save(&stream, 0) == 0);
	static TeamTypeClass back;
	ForgetSwizzles();
	Check("team type: loaded", back.Load(&stream) == 0 && Resolved(back) && back.Priority == 7);
	Check("team type: swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 4 && Swizzled(&back.Owner, Id(&country))
		&& Swizzled(&back.Tag, Id(type->Tag)) && Swizzled(&back.ScriptType, Id(script))
		&& Swizzled(&back.TaskForce, Id(force)));
	ForgetSwizzles();

	// ComputeCRC: field_BC counts, VeteranLevel does not.
	TeamTypeClass left{};
	TeamTypeClass right{};
	auto crcOf = [](TeamTypeClass const & t) {
		CRCEngine crc;
		t.ComputeCRC(crc);
		return crc();
	};
	right.VeteranLevel = 3;
	Check("team type crc: VeteranLevel not counted", crcOf(left) == crcOf(right));
	right.field_BC = 1;
	Check("team type crc: field_BC counted", crcOf(left) != crcOf(right));

	// ProcessTaskForce: F0 cleared by a naval type without passengers, F1
	// set by one with; the zones shared in order; IsBaseDefense clears F0.
	static UnitTypeClass boat;
	boat.Naval = true;
	boat.Passengers = 2;
	boat.MovementZone = 6;
	static UnitTypeClass gunboat;
	gunboat.Naval = true;
	gunboat.MovementZone = 2;
	TaskForceClass sea{};
	sea.CountEntries = 1;
	sea.Entries[0] = TaskForceEntryStruct{1, &boat};
	TeamTypeClass naval{};
	naval.TaskForce = &sea;
	naval.ProcessTaskForce();
	MovementZone const one = MapClass::SharedMovementZone(static_cast<MovementZone>(6), static_cast<MovementZone>(9));
	Check("process: a carrying boat", naval.field_F0 && naval.field_F1 && naval.field_EC == static_cast<int>(one));
	sea.CountEntries = 2;
	sea.Entries[1] = TaskForceEntryStruct{1, &gunboat};
	naval.ProcessTaskForce();
	MovementZone const two = MapClass::SharedMovementZone(static_cast<MovementZone>(2), one);
	Check("process: a boat without room", !naval.field_F0 && naval.field_F1 && naval.field_EC == static_cast<int>(two));
	sea.CountEntries = 0;
	naval.IsBaseDefense = true;
	naval.ProcessTaskForce();
	Check("process: no entries, base defense", !naval.field_F0 && !naval.field_F1 && naval.field_EC == 9);

	// ProcessAllTaskforces walks the array.
	for (int i = 0; i < TeamTypeClass::Array.Count; ++i) {
		TeamTypeClass::Array.Items[i]->field_EC = -5;
		TeamTypeClass::Array.Items[i]->TaskForce->CountEntries = 0;
	}
	TeamTypeClass::ProcessAllTaskforces();
	bool all = true;
	for (int i = 0; i < TeamTypeClass::Array.Count; ++i) {
		all = all && TeamTypeClass::Array.Items[i]->field_EC == 9 && TeamTypeClass::Array.Items[i]->field_F0;
	}
	Check("process all", all && TeamTypeClass::Array.Count >= 3);

	// The destructor leaves the array and the invalid-type notification.
	int const count = TeamTypeClass::Array.Count;
	delete bare;
	Check("team type: deleted", TeamTypeClass::Array.Count == count - 1 && TeamTypeClass::FindByNameOrID("TTBARE") == nullptr);
}

void TestCanRecruit()
{
	static HouseClass house;
	static HouseClass other;
	TeamTypeClass type{};
	type.Priority = 5;
	TeamTypeClass weaker{};
	weaker.Priority = 5;
	TeamClass weakTeam{};
	weakTeam.Type = &weaker;
	static FakeUnit unit;
	unit.Type = mtnk;
	unit.Owner = &house;
	unit.Health = 10;
	unit.IsAlive = true;
	unit.InLimbo = false;
	unit.RecruitableA = true;
	unit.RecruitableB = true;
	unit.CurrentMission = Mission::Guard;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = true;
	MissionControlClass::Array[static_cast<int>(Mission::Attack)].Recruitable = false;
	Check("recruit: a free unit", type.CanRecruitUnit(&unit, &house));
	Check("recruit: another house's", !type.CanRecruitUnit(&unit, &other));
	unit.CurrentMission = Mission::Attack;
	Check("recruit: a mission that is not recruitable", !type.CanRecruitUnit(&unit, &house));
	unit.CurrentMission = Mission::None;
	Check("recruit: no mission", type.CanRecruitUnit(&unit, &house));
	unit.Health = 0;
	Check("recruit: dead", !type.CanRecruitUnit(&unit, &house));
	unit.Health = 10;
	// LIBRARY Delta6 (Phobos 0.6): not while crashing or sinking.
	unit.IsSinking = true;
	Check("recruit: sinking, before Delta 6", type.CanRecruitUnit(&unit, &house));
	Library::Select(Library::Id::Delta6);
	Check("delta6 recruit: sinking, refused", !type.CanRecruitUnit(&unit, &house));
	unit.IsSinking = false;
	unit.IsCrashing = true;
	Check("delta6 recruit: crashing, refused", !type.CanRecruitUnit(&unit, &house));
	unit.IsCrashing = false;
	Library::Clear();
	unit.InLimbo = true;
	Check("recruit: in limbo", !type.CanRecruitUnit(&unit, &house));
	unit.InLimbo = false;
	unit.RecruitableA = false;
	Check("recruit: not RecruitableA", !type.CanRecruitUnit(&unit, &house));
	type.Autocreate = true;
	Check("recruit: an Autocreate type asks RecruitableB", type.CanRecruitUnit(&unit, &house));
	unit.RecruitableB = false;
	Check("recruit: not RecruitableB", !type.CanRecruitUnit(&unit, &house));
	unit.RecruitableB = true;
	type.Autocreate = false;
	unit.RecruitableA = true;
	unit.Team = &weakTeam;
	Check("recruit: a team of equal priority keeps it", !type.CanRecruitUnit(&unit, &house));
	weaker.Priority = 4;
	Check("recruit: a weaker team gives it up", type.CanRecruitUnit(&unit, &house));
	weakTeam.Type = &type;
	Check("recruit: already in a team of this type", !type.CanRecruitUnit(&unit, &house));
	unit.Team = nullptr;
}

void TestAITriggers()
{
	SessionClass::Instance.GameMode = 5;
	TaskForceClass * const force = new TaskForceClass("AIFORCE");
	force->CountEntries = 1;
	force->Entries[0] = TaskForceEntryStruct{1, mtnk};
	mtnk->TechLevel = 7;
	TeamTypeClass * const team = new TeamTypeClass("AITEAM");
	team->TaskForce = force;
	team->Max = -1;

	// FindOrAllocate.
	AITriggerTypeClass * const trigger = new AITriggerTypeClass("AITRIG");
	Check("ai: none", AITriggerTypeClass::FindOrAllocate("<NONE>") == nullptr && AITriggerTypeClass::FindOrAllocate("none") == nullptr);
	Check("ai: found", AITriggerTypeClass::FindOrAllocate("aitrig") == trigger);
	int const count = AITriggerTypeClass::Array.Count;
	AITriggerTypeClass * const made = AITriggerTypeClass::FindOrAllocate("AINEW");
	Check("ai: made", made != nullptr && AITriggerTypeClass::Array.Count == count + 1 && std::strcmp(made->ID, "AINEW") == 0);

	// LoadFromINI: the 18 fields; the tech level comes from the teams.
	INIClass ini;
	ini.WriteString("AITriggerTypes", "AITRIG",
		"My Trigger,AITEAM,<all>,5,0,MTNK,"
		"0100000003000000000000000000000000000000000000000000000000000000,"
		"50.7,10.000000,-1,1,0,2,1,<none>,1,0,1");
	Check("ai: loaded", trigger->LoadFromINI(&ini));
	Check("ai: the name and teams", std::strcmp(trigger->Name, "My Trigger") == 0 && trigger->Team1 == team
		&& trigger->Team2 == nullptr);
	Check("ai: any house", trigger->OwnerHouseType == 2 && trigger->HouseIndex == -1);
	Check("ai: the condition", trigger->ConditionType == 0 && trigger->ConditionObject == mtnk && trigger->Conditions[0] == 1
		&& trigger->Conditions[1] == 3 && trigger->Conditions[2] == 0);
	Check("ai: the weights, whole and unsigned", trigger->Weight_Current == 50.0 && trigger->Weight_Minimum == 10.0
		&& trigger->Weight_Maximum == 4294967295.0);
	Check("ai: the flags", trigger->IsForSkirmish && trigger->SideIndex == 2 && trigger->IsForBaseDefense
		&& trigger->Enabled_Easy && !trigger->Enabled_Normal && trigger->Enabled_Hard);
	Check("ai: the tech level of the task force", trigger->TechLevel == 7);
	ini.WriteString("AITriggerTypes", "AISHORT", "Short,AITEAM,<none>");
	AITriggerTypeClass * const shortLine = new AITriggerTypeClass("AISHORT");
	Check("ai: a short line fails", !shortLine->LoadFromINI(&ini) && shortLine->OwnerHouseType == 0
		&& shortLine->Team1 == team);
	Check("ai: no line", !made->LoadFromINI(&ini));

	// SaveToINI.
	trigger->Weight_Maximum = 100.0;
	INIClass out;
	Check("ai: saved", trigger->SaveToINI(&out));
	Check("ai: the line", Read(out, "AITriggerTypes", "AITRIG") ==
		"My Trigger,AITEAM,<all>,7,0,MTNK,"
		"0100000003000000000000000000000000000000000000000000000000000000,"
		"50.000000,10.000000,100.000000,1,0,2,1,<none>,1,0,1");

	// ComputeCRC: the comparators count for the kinds 0, 1, 4 and 7 only.
	AITriggerTypeClass left{};
	AITriggerTypeClass right{};
	auto crcOf = [](AITriggerTypeClass const & t) {
		CRCEngine crc;
		t.ComputeCRC(crc);
		return crc();
	};
	left.ConditionType = right.ConditionType = 2;
	right.Conditions[0] = 5;
	Check("ai crc: comparators of kind 2 not counted", crcOf(left) == crcOf(right));
	left.ConditionType = right.ConditionType = 7;
	Check("ai crc: comparators of kind 7 counted", crcOf(left) != crcOf(right));
	right.Conditions[0] = 0;
	right.Weight_Current = 1.0;
	Check("ai crc: the weight counted", crcOf(left) != crcOf(right));

	// Save and Load.
	MemStream stream;
	Check("ai: saved to a stream", trigger->Save(&stream, 0) == 0 && !stream.Bytes.empty());
	static AITriggerTypeClass back;
	ForgetSwizzles();
	// The no-init constructor (0x410960) is real for AI trigger types: it
	// resolves UIName afresh, the empty label giving the empty string.
	back.UIName = nullptr;
	Check("ai: loaded", back.Load(&stream) == 0 && back.ConditionType == 0 && back.SideIndex == 2);
	Check("ai: the no-init constructor resolved UIName", back.UIName != nullptr && back.UIName[0] == 0);
	Check("ai: swizzled (Team2 is null)", SwizzleManagerClass::Instance.Swizzles_Old.Count == 2
		&& Swizzled(&back.ConditionObject, Id(mtnk)) && Swizzled(&back.Team1, Id(team)));
	ForgetSwizzles();
	Check("ai: save to nothing", static_cast<int>(trigger->Save(nullptr, 0)) < 0);

	// The destructor leaves the array.
	int const before = AITriggerTypeClass::Array.Count;
	delete shortLine;
	Check("ai: deleted", AITriggerTypeClass::Array.Count == before - 1 && AITriggerTypeClass::FindOrAllocate("AISHORT") != nullptr);

	// TeamTypeCanReach: a type that need not reach, or no enemy.
	static HouseClass owner;
	static HouseClass enemy;
	team->field_F0 = false;
	Check("reach: no need", trigger->TeamTypeCanReach(team, &owner, &enemy));
	team->field_F0 = true;
	Check("reach: no enemy", trigger->TeamTypeCanReach(team, &owner, nullptr));
	team->field_F0 = false;

	// CivilianHouseOwns: the first house of the Civilian side counts the
	// condition object (none here: 0) against the comparator.
	static SideClass allies("Allies");
	static SideClass civilians("Civilian");
	static HouseTypeClass alliedType;
	alliedType.SideIndex = SideClass::FindIndex("Allies");
	static HouseTypeClass civilianType;
	civilianType.SideIndex = SideClass::FindIndex("Civilian");
	static HouseClass allied;
	allied.Type = &alliedType;
	static HouseClass civilian;
	civilian.Type = &civilianType;
	HouseClass * houses[2] = {&allied, &civilian};
	HouseClass ** const oldItems = HouseClass::ArrayItems;
	int const oldCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	AITriggerTypeClass civil{};
	civil.ConditionObject = nullptr;
	civil.Conditions[0] = 0;
	civil.Conditions[1] = 2; // equal
	Check("civilian: no civilian house", !civil.CivilianHouseOwns(&owner, &enemy));
	HouseClass::ArrayCount = 2;
	Check("civilian: none of nothing equals 0", civil.CivilianHouseOwns(&owner, &enemy));
	civil.Conditions[1] = 4; // greater
	Check("civilian: 0 is not more than 0", !civil.CivilianHouseOwns(&owner, &enemy));

	// ConditionMet.
	static HouseTypeClass ownerType;
	ownerType.ArrayIndex = 3;
	owner.Type = &ownerType;
	owner.SideIndex = 1;
	owner.TechLevel = 10;
	owner.AIDifficulty = 1; // normal
	AITriggerTypeClass met{};
	met.Team1 = team;
	met.IsEnabled = true;
	met.IsForSkirmish = true;
	met.Enabled_Normal = true;
	met.OwnerHouseType = 2;
	met.SideIndex = 2; // the owner's side 1
	met.TechLevel = 10;
	met.ConditionType = -1;
	// HouseClass::CanFillTaskForce (0x509610) is real: a force without
	// entries can always be filled, a team type without a force never.
	force->CountEntries = 0;
	TeamClass ** const oldTeams = TeamClass::ArrayItems;
	int const oldTeamCount = TeamClass::ArrayCount;
	TeamClass::ArrayCount = 0;
	// The rules' UseMinDefenseRule is the constructor's true: one
	// MinimumAIDefensiveTeams entry of 0 per difficulty, which no house
	// is below.
	while (RulesClass::Instance->MinimumAIDefensiveTeams.Count < 3) {
		RulesClass::Instance->MinimumAIDefensiveTeams.AddItem(0);
	}
	Check("met: always", met.ConditionMet(&owner, &enemy, false));
	met.Team1 = nullptr;
	Check("met: no first team", !met.ConditionMet(&owner, &enemy, false));
	met.Team1 = team;
	Check("met: no enemy, not base defense", !met.ConditionMet(&owner, nullptr, false));
	team->IsBaseDefense = true;
	Check("met: base defense without an enemy", met.ConditionMet(&owner, nullptr, false));
	Check("met: base defense already enough", !met.ConditionMet(&owner, &enemy, true));
	team->IsBaseDefense = false;
	met.IsEnabled = false;
	Check("met: disabled", !met.ConditionMet(&owner, &enemy, false));
	met.IsEnabled = true;
	owner.AIDifficulty = 0; // hard
	Check("met: not for hard", !met.ConditionMet(&owner, &enemy, false));
	owner.AIDifficulty = 1;
	met.IsForSkirmish = false;
	Check("met: not for skirmish", !met.ConditionMet(&owner, &enemy, false));
	SessionClass::Instance.GameMode = 0;
	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Difficulty1 = 1;
	Check("met: the campaign's normal", met.ConditionMet(&owner, &enemy, false));
	scenario.Difficulty1 = 0;
	Check("met: the campaign's easy", !met.ConditionMet(&owner, &enemy, false));
	ScenarioClass::Instance = oldScenario;
	SessionClass::Instance.GameMode = 5;
	met.IsForSkirmish = true;
	met.OwnerHouseType = 0;
	Check("met: no house", !met.ConditionMet(&owner, &enemy, false));
	met.OwnerHouseType = 1;
	met.HouseIndex = 4;
	Check("met: another country", !met.ConditionMet(&owner, &enemy, false));
	met.HouseIndex = 3;
	Check("met: this country", met.ConditionMet(&owner, &enemy, false));
	met.SideIndex = 1;
	Check("met: another side", !met.ConditionMet(&owner, &enemy, false));
	met.SideIndex = 0;
	met.TechLevel = 11;
	Check("met: tech level too high", !met.ConditionMet(&owner, &enemy, false));
	met.TechLevel = 1;
	// Kind 2: the enemy's power surplus below 100.
	// The enemy's power (HouseClass::Power_Output, Power_Drain: 0x4F6A00,
	// 0x4F6A10) is its PowerOutput and PowerDrain.
	enemy.PowerOutput = 150;
	enemy.PowerDrain = 60;
	met.ConditionType = 2;
	Check("met: power 90 below 100", met.ConditionMet(&owner, &enemy, false));
	enemy.PowerDrain = 50;
	Check("met: power 100 not below 100", !met.ConditionMet(&owner, &enemy, false));
	met.ConditionType = 3;
	enemy.PowerDrain = 151;
	Check("met: power below 0", met.ConditionMet(&owner, &enemy, false));
	// The two power kinds out of line (wave 25b: 0x41F030, no function of
	// the ledger, and 0x41F080).
	Check("red power: -1 below 0", met.EnemyRedPower(&owner, &enemy) && met.EnemyYellowPower(&owner, &enemy));
	enemy.PowerDrain = 60;
	Check("yellow power: 90 below 100", met.EnemyYellowPower(&owner, &enemy) && !met.EnemyRedPower(&owner, &enemy));
	enemy.PowerDrain = 50;
	Check("yellow power: 100 not below 100", !met.EnemyYellowPower(&owner, &enemy));
	Check("power kinds: no enemy", !met.EnemyYellowPower(&owner, nullptr) && !met.EnemyRedPower(&owner, nullptr));
	enemy.PowerDrain = 151;
	{
		// The three setters (0x41FD30, 0x41FD40, 0x41FD50).
		AITriggerTypeClass probe;
		TechnoTypeClass * const object = reinterpret_cast<TechnoTypeClass *>(&probe);
		TeamTypeClass * const one = reinterpret_cast<TeamTypeClass *>(&owner);
		TeamTypeClass * const two = reinterpret_cast<TeamTypeClass *>(&enemy);
		probe.SetConditionObject(object);
		probe.SetTeam1(one);
		probe.SetTeam2(two);
		Check("setters", probe.ConditionObject == object && probe.Team1 == one && probe.Team2 == two);
		probe.SetConditionObject(nullptr);
		probe.SetTeam1(nullptr);
		probe.SetTeam2(nullptr);
	}
	met.ConditionType = 8;
	Check("met: an unknown kind", !met.ConditionMet(&owner, &enemy, false));
	met.ConditionType = -1;
	team->TaskForce = nullptr;
	Check("met: the house cannot fill the team", !met.ConditionMet(&owner, &enemy, false));
	team->TaskForce = force;
	team->Max = 1;
	static TeamClass running;
	running.Owner = &owner;
	running.Type = team;
	TeamClass * teams[1] = {&running};
	TeamClass::ArrayItems = teams;
	TeamClass::ArrayCount = 1;
	Check("met: Max teams already", !met.ConditionMet(&owner, &enemy, false));
	team->Max = 2;
	Check("met: room for one more", met.ConditionMet(&owner, &enemy, false));
	TeamClass::ArrayItems = oldTeams;
	TeamClass::ArrayCount = oldTeamCount;
	HouseClass::ArrayItems = oldItems;
	HouseClass::ArrayCount = oldCount;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	RulesClass::Instance = new RulesClass;
	mtnk = new UnitTypeClass("MTNK");
	htnk = new UnitTypeClass("HTNK");

	TestHexAndNodes();
	TestTaskForce();
	TestScripts();
	TestTeamTypes();
	TestCanRecruit();
	TestAITriggers();

	if (failures == 0) {
		std::printf("w12t types: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
