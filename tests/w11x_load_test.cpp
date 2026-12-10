// The trigger classes' Load slots and small members.
// VERIFIES 0x6E3DB0 (TActionClass::Load)
// VERIFIES 0x71F8C0 (TEventClass::Load)
// VERIFIES 0x6E5730 (TagClass::Load)
// VERIFIES 0x726860 (TriggerClass::Load)
// VERIFIES 0x6E52F0 (TagClass::GetDefaultCoords)
// VERIFIES 0x6E5560 (TagClass::SetDefaultCoords)
// VERIFIES 0x727B30 (TriggerTypeClass::ComputeCRC)
// VERIFIES 0x727AA0 (TriggerTypeClass::FindOrAllocate)
// VERIFIES 0x6E5FE0 (TagTypeClass::SaveToINIList)
// VERIFIES 0x727880 (TriggerTypeClass::SaveToINIList)
// VERIFIES 0x71F390 (TEventClass::PrepareSaveToINI)
// Expected values worked out by hand from the pseudocode: the offsets of
// the saved image are the executable's, the pointers its four-byte ids.
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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
		if (Fail || Cursor + count > Bytes.size()) {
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
	bool Fail = false;
};

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8
		| static_cast<unsigned>(bytes[offset + 2]) << 16 | static_cast<unsigned>(bytes[offset + 3]) << 24;
}

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

// Whether the swizzle manager was handed `field` holding the saved id.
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

void TestAction()
{
	static TActionClass saved, other, loaded;
	static TeamTypeClass team;
	static TagTypeClass tagType;
	static TriggerTypeClass triggerType;
	saved.NextAction = &other;
	saved.ActionKind = 0x2A;
	saved.TeamType = &team;
	saved.Param3 = 3;
	saved.Param4 = 4;
	saved.Param5 = 5;
	saved.Param6 = 6;
	saved.Waypoint = 17;
	saved.Value2 = 99;
	saved.TagType = &tagType;
	saved.TriggerType = &triggerType;
	std::strcpy(saved.TechnoID, "HTNK");
	std::strcpy(saved.Text, "TXT_HELLO");
	saved.Value = -7;
	int const index = saved.ArrayIndex;

	// The image Save writes: 0x94 bytes with the fields at the
	// executable's offsets.
	MemStream stream;
	Check("action: saved", saved.Save(&stream, 0) == 0 && stream.Bytes.size() >= 0x94);
	std::size_t const base = stream.Bytes.size() - 0x94;
	Check("action: the image's words", static_cast<int>(Word(stream.Bytes, base + 0x24)) == index
		&& Word(stream.Bytes, base + 0x28) == Id(&other) && Word(stream.Bytes, base + 0x2C) == 0x2A
		&& Word(stream.Bytes, base + 0x30) == Id(&team) && Word(stream.Bytes, base + 0x34) == 3
		&& Word(stream.Bytes, base + 0x40) == 6 && Word(stream.Bytes, base + 0x44) == 17 && Word(stream.Bytes, base + 0x48) == 99
		&& Word(stream.Bytes, base + 0x4C) == Id(&tagType) && Word(stream.Bytes, base + 0x50) == Id(&triggerType)
		&& static_cast<int>(Word(stream.Bytes, base + 0x90)) == -7);
	Check("action: the image's texts", std::memcmp(stream.Bytes.data() + base + 0x54, "HTNK", 5) == 0
		&& std::memcmp(stream.Bytes.data() + base + 0x6D, "TXT_HELLO", 10) == 0);

	// Load: the fields come back; the four pointers are handed to the
	// swizzle manager with their saved ids and cleared.
	ForgetSwizzles();
	Check("action: loaded", loaded.Load(&stream) == 0);
	Check("action: the numbers and texts", loaded.ActionKind == 0x2A && loaded.Param3 == 3 && loaded.Param4 == 4
		&& loaded.Param5 == 5 && loaded.Param6 == 6 && loaded.Waypoint == 17 && loaded.Value2 == 99 && loaded.Value == -7
		&& std::strcmp(loaded.TechnoID, "HTNK") == 0 && std::strcmp(loaded.Text, "TXT_HELLO") == 0
		&& loaded.ArrayIndex == index);
	Check("action: four pointers swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 4
		&& Swizzled(&loaded.NextAction, Id(&other)) && Swizzled(&loaded.TeamType, Id(&team))
		&& Swizzled(&loaded.TagType, Id(&tagType)) && Swizzled(&loaded.TriggerType, Id(&triggerType)));
	Check("action: the pointers wait for the manager", loaded.NextAction == nullptr && loaded.TeamType == nullptr
		&& loaded.TagType == nullptr && loaded.TriggerType == nullptr);
	ForgetSwizzles();

	// A failed read: the failure is handed on and nothing is swizzled.
	MemStream empty;
	loaded.Value = 5;
	Check("action: a failed read", static_cast<int>(loaded.Load(&empty)) < 0 && loaded.Value == 5
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	saved.NextAction = nullptr;
	saved.TeamType = nullptr;
	saved.TagType = nullptr;
	saved.TriggerType = nullptr;
}

void TestEvent()
{
	static TEventClass saved, other, loaded;
	static TeamTypeClass team;
	static HouseClass house;
	saved.NextEvent = &other;
	saved.EventKind = 0x1F;
	saved.TeamType = &team;
	saved.Value = 44;
	std::strcpy(saved.String, "GAPOWR");
	saved.House = &house;
	MemStream stream;
	Check("event: saved", saved.Save(&stream, 0) == 0 && stream.Bytes.size() >= 0x58);
	std::size_t const base = stream.Bytes.size() - 0x58;
	Check("event: the image's words", Word(stream.Bytes, base + 0x28) == Id(&other) && Word(stream.Bytes, base + 0x2C) == 0x1F
		&& Word(stream.Bytes, base + 0x30) == Id(&team) && Word(stream.Bytes, base + 0x34) == 44
		&& Word(stream.Bytes, base + 0x54) == Id(&house) && std::memcmp(stream.Bytes.data() + base + 0x38, "GAPOWR", 7) == 0);
	ForgetSwizzles();
	Check("event: loaded", loaded.Load(&stream) == 0);
	Check("event: the numbers and the text", loaded.EventKind == 0x1F && loaded.Value == 44
		&& std::strcmp(loaded.String, "GAPOWR") == 0);
	Check("event: three pointers swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 3
		&& Swizzled(&loaded.NextEvent, Id(&other)) && Swizzled(&loaded.TeamType, Id(&team))
		&& Swizzled(&loaded.House, Id(&house)) && loaded.NextEvent == nullptr && loaded.House == nullptr);
	ForgetSwizzles();
	MemStream empty;
	Check("event: a failed read", static_cast<int>(loaded.Load(&empty)) < 0
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	saved.NextEvent = nullptr;
	saved.TeamType = nullptr;
	saved.House = nullptr;
}

void TestTag()
{
	static TagTypeClass tagType;
	static TriggerClass trigger;
	TagClass saved, loaded;
	saved.Type = &tagType;
	saved.FirstTrigger = &trigger;
	saved.InstanceCount = 3;
	saved.Destroyed = true;

	// The two small members: the cell at +0x30.
	saved.SetDefaultCoords(CellStruct{12, -5});
	Check("tag: SetDefaultCoords stores the cell", saved.DefaultCoords.X == 12 && saved.DefaultCoords.Y == -5);
	CellStruct out{0, 0};
	Check("tag: GetDefaultCoords writes it out and answers the buffer", saved.GetDefaultCoords(&out) == &out && out.X == 12
		&& out.Y == -5);

	MemStream stream;
	Check("tag: saved", saved.Save(&stream, 0) == 0 && stream.Bytes.size() >= 0x38);
	std::size_t const base = stream.Bytes.size() - 0x38;
	Check("tag: the image", Word(stream.Bytes, base + 0x24) == Id(&tagType) && Word(stream.Bytes, base + 0x28) == Id(&trigger)
		&& Word(stream.Bytes, base + 0x2C) == 3 && stream.Bytes[base + 0x30] == 12 && stream.Bytes[base + 0x31] == 0
		&& stream.Bytes[base + 0x32] == 0xFB && stream.Bytes[base + 0x33] == 0xFF && stream.Bytes[base + 0x34] == 1
		&& stream.Bytes[base + 0x35] == 0);
	ForgetSwizzles();
	Check("tag: loaded", loaded.Load(&stream) == 0);
	Check("tag: the fields", loaded.InstanceCount == 3 && loaded.DefaultCoords.X == 12 && loaded.DefaultCoords.Y == -5
		&& loaded.Destroyed && !loaded.IsExecuting);
	Check("tag: two pointers swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 2
		&& Swizzled(&loaded.Type, Id(&tagType)) && Swizzled(&loaded.FirstTrigger, Id(&trigger))
		&& loaded.Type == nullptr && loaded.FirstTrigger == nullptr);
	ForgetSwizzles();
	MemStream empty;
	Check("tag: a failed read", static_cast<int>(loaded.Load(&empty)) < 0
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	// Neither tag may look attached or typed when it goes.
	saved.Type = nullptr;
	saved.FirstTrigger = nullptr;
	saved.InstanceCount = 0;
	saved.Destroyed = false;
	loaded.InstanceCount = 0;
	loaded.Destroyed = false;
}

void TestTrigger()
{
	static TriggerTypeClass type;
	static TriggerClass saved, next, loaded;
	static HouseClass house;
	saved.Type = &type;
	saved.NextTrigger = &next;
	saved.House = &house;
	saved.Destroyed = true;
	saved.Timer.StartTime = 120;
	saved.Timer.TimeLeft = 45;
	saved.OccuredEvents = 0x15;
	saved.Enabled = true;
	MemStream stream;
	Check("trigger: saved", saved.Save(&stream, 0) == 0 && stream.Bytes.size() >= 0x48);
	std::size_t const base = stream.Bytes.size() - 0x48;
	Check("trigger: the image", Word(stream.Bytes, base + 0x24) == Id(&type) && Word(stream.Bytes, base + 0x28) == Id(&next)
		&& Word(stream.Bytes, base + 0x2C) == Id(&house) && stream.Bytes[base + 0x30] == 1
		&& Word(stream.Bytes, base + 0x34) == 120 && Word(stream.Bytes, base + 0x3C) == 45
		&& Word(stream.Bytes, base + 0x40) == 0x15 && stream.Bytes[base + 0x44] == 1);
	ForgetSwizzles();
	Check("trigger: loaded", loaded.Load(&stream) == 0);
	Check("trigger: the fields", loaded.Destroyed && loaded.Timer.StartTime == 120 && loaded.Timer.TimeLeft == 45
		&& loaded.OccuredEvents == 0x15 && loaded.Enabled);
	Check("trigger: three pointers swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 3
		&& Swizzled(&loaded.Type, Id(&type)) && Swizzled(&loaded.NextTrigger, Id(&next))
		&& Swizzled(&loaded.House, Id(&house)) && loaded.Type == nullptr && loaded.NextTrigger == nullptr
		&& loaded.House == nullptr);
	ForgetSwizzles();
	MemStream empty;
	Check("trigger: a failed read", static_cast<int>(loaded.Load(&empty)) < 0
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	saved.Type = nullptr;
	saved.NextTrigger = nullptr;
	saved.House = nullptr;
	saved.Destroyed = false;
	loaded.Destroyed = false;
}

void TestTriggerType()
{
	// ComputeCRC: the type's own words, then the ids of the house, the
	// next type, the first event and the first action, each when there is
	// one: the same sum as doing it by hand.
	static TriggerTypeClass type("ALPHA");
	static TriggerTypeClass next;
	static HouseTypeClass country;
	static TEventClass event;
	static TActionClass action;
	// Ids that differ, so that the order shows in the sum.
	country.UniqueID = 1101;
	next.UniqueID = 2202;
	event.UniqueID = 3303;
	action.UniqueID = 4404;
	auto sum = [](TriggerTypeClass const & what) {
		CRCEngine crc;
		what.ComputeCRC(crc);
		return crc();
	};
	auto byHand = [](TriggerTypeClass const & what, std::initializer_list<AbstractClass const *> parts) {
		CRCEngine crc;
		what.AbstractTypeClass::ComputeCRC(crc);
		for (AbstractClass const * part : parts) {
			crc(part->Fetch_ID());
		}
		return crc();
	};
	Check("crc: a type with nothing attached", sum(type) == byHand(type, {}));
	type.House = &country;
	type.NextTrigger = &next;
	type.FirstEvent = &event;
	type.FirstAction = &action;
	Check("crc: house, next type, first event, first action, in that order",
		sum(type) == byHand(type, {&country, &next, &event, &action}));
	Check("crc: the order matters", byHand(type, {&country, &next, &event, &action}) != byHand(type, {&next, &country, &event, &action}));
	type.NextTrigger = nullptr;
	type.FirstEvent = nullptr;
	Check("crc: absent parts are left out", sum(type) == byHand(type, {&country, &action}));
	type.House = nullptr;
	type.FirstAction = nullptr;

	// FindOrAllocate: the listed type of that name, whatever the case; a
	// new, listed one for an unknown name; nothing for the two "no type"
	// names.
	int const count = TriggerTypeClass::Array.Count;
	Check("find: the listed type, case ignored", TriggerTypeClass::FindOrAllocate("alpha") == &type
		&& TriggerTypeClass::Array.Count == count);
	Check("find: <none> and none are no type", TriggerTypeClass::FindOrAllocate("<none>") == nullptr
		&& TriggerTypeClass::FindOrAllocate("NONE") == nullptr && TriggerTypeClass::FindOrAllocate("<NONE>") == nullptr
		&& TriggerTypeClass::Array.Count == count);
	TriggerTypeClass * const made = TriggerTypeClass::FindOrAllocate("BETA");
	Check("find: an unknown name makes a type of that name", made != nullptr && made != &type
		&& std::strcmp(made->ID, "BETA") == 0 && TriggerTypeClass::Array.Count == count + 1
		&& TriggerTypeClass::Array.Items[count] == made);
	Check("find: and finds it afterwards", TriggerTypeClass::FindOrAllocate("beta") == made
		&& TriggerTypeClass::Array.Count == count + 1);
	// The made type stays listed: trigger types never leave their lists.
}

void TestEventLine()
{
	static TEventClass event;
	static TeamTypeClass team;
	std::strcpy(team.ID, "TEAM7");
	char line[128];

	// No team type: "kind,0,Value", appended to what the buffer holds.
	std::strcpy(line, "A,");
	event.EventKind = 0x0D;
	event.Value = 150;
	event.TeamType = nullptr;
	event.PrepareSaveToINI(line);
	Check("event line: kind,0,Value appended", std::strcmp(line, "A,13,0,150") == 0);
	// A number and a text for kinds 0x3C and 0x3D only.
	std::strcpy(event.String, "GAPOWR");
	line[0] = '\0';
	event.EventKind = 0x3C;
	event.PrepareSaveToINI(line);
	Check("event line: kind 0x3C writes the number and the text", std::strcmp(line, "60,2,150,GAPOWR") == 0);
	line[0] = '\0';
	event.EventKind = 0x3D;
	event.Value = -3;
	event.PrepareSaveToINI(line);
	Check("event line: kind 0x3D too", std::strcmp(line, "61,2,-3,GAPOWR") == 0);
	line[0] = '\0';
	event.EventKind = 0x3B;
	event.PrepareSaveToINI(line);
	Check("event line: kind 0x3B does not", std::strcmp(line, "59,0,-3") == 0);
	// A team type goes first, whatever the kind.
	line[0] = '\0';
	event.EventKind = 0x3C;
	event.TeamType = &team;
	event.PrepareSaveToINI(line);
	Check("event line: kind,1,team type's ID", std::strcmp(line, "60,1,TEAM7") == 0);
	event.TeamType = nullptr;
	event.String[0] = '\0';
}

bool Has(INIClass & ini, char const * section, char const * key)
{
	char value[64];
	ini.ReadString(section, key, "?", value, sizeof value);
	return std::strcmp(value, "?") != 0;
}

void TestSaveLists()
{
	// Tag types: the sections the values of [Tags] name go, then [Tags],
	// then every tag type writes its own line.
	static TagTypeClass first, second;
	std::strcpy(first.ID, "01000001");
	std::strcpy(second.ID, "01000002");
	TagTypeClass * tagTypes[2] = {&first, &second};
	TagTypeClass ** const savedTags = TagTypeClass::ArrayItems;
	int const savedTagCount = TagTypeClass::ArrayCount;
	TagTypeClass::ArrayItems = tagTypes;
	TagTypeClass::ArrayCount = 2;
	{
		INIClass ini;
		ini.WriteString("Tags", "OLD1", "Doomed");
		ini.WriteString("Tags", "OLD2", "Other");
		ini.WriteString("Doomed", "x", "1");
		ini.WriteString("Other", "y", "2");
		ini.WriteString("Kept", "z", "3");
		TagTypeClass::SaveToINIList(&ini);
		Check("tag list: the sections the old values named are gone", !Has(ini, "Doomed", "x") && !Has(ini, "Other", "y"));
		Check("tag list: other sections stay", Has(ini, "Kept", "z"));
		Check("tag list: the old lines are gone", !Has(ini, "Tags", "OLD1") && !Has(ini, "Tags", "OLD2"));
		Check("tag list: every tag type wrote its line", Has(ini, "Tags", "01000001") && Has(ini, "Tags", "01000002")
			&& ini.GetKeyCount("Tags") == 2);
	}
	TagTypeClass::ArrayItems = savedTags;
	TagTypeClass::ArrayCount = savedTagCount;

	// Trigger types: [Triggers], [Events] and [Actions] are emptied; the
	// sections named by the values go. For the keys of [Events] and
	// [Actions] the value is looked up in [Triggers] (quirk): the section
	// an [Events] value names stays unless [Triggers] has that key too.
	int const savedCount = TriggerTypeClass::ArrayCount;
	TriggerTypeClass::ArrayCount = 0; // no type writes anything here
	{
		INIClass ini;
		ini.WriteString("Triggers", "T1", "SecA");
		ini.WriteString("Events", "T1", "SecB");
		ini.WriteString("Events", "E9", "SecC");
		ini.WriteString("Actions", "A9", "SecD");
		ini.WriteString("SecA", "k", "1");
		ini.WriteString("SecB", "k", "1");
		ini.WriteString("SecC", "k", "1");
		ini.WriteString("SecD", "k", "1");
		TriggerTypeClass::SaveToINIList(&ini);
		Check("trigger list: the three sections are emptied", ini.GetKeyCount("Triggers") == 0
			&& ini.GetKeyCount("Events") == 0 && ini.GetKeyCount("Actions") == 0);
		Check("trigger list: the section a [Triggers] value named is gone", !Has(ini, "SecA", "k"));
		Check("trigger list: the values of [Events] and [Actions] are not what is looked up", Has(ini, "SecB", "k")
			&& Has(ini, "SecC", "k") && Has(ini, "SecD", "k"));
	}
	TriggerTypeClass::ArrayCount = savedCount;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestAction();
	TestEvent();
	TestTag();
	TestTrigger();
	TestTriggerType();
	TestEventLine();
	TestSaveLists();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
