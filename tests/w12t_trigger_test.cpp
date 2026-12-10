// The trigger leftovers of wave 12t: the tag and trigger types' loading,
// saving and deletion, and PrintMessage.
// VERIFIES 0x6E5CA0
// VERIFIES 0x6E64C0
// VERIFIES 0x6E5ED0
// VERIFIES 0x6E6080
// VERIFIES 0x6E6410
// VERIFIES 0x726E00
// VERIFIES 0x727CD0
// VERIFIES 0x727190
// VERIFIES 0x7276A0
// VERIFIES 0x727BF0
// VERIFIES 0x730A90
// Expected values worked out by hand from the pseudocode; the action
// field of the [Actions] line is the converted TActionClass writer
// (0x6DD300, tested on its own) after the count and a comma.
#include "runtime/fixes.h"
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/printmessage.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"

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

void CheckStr(char const * what, std::string const & got, std::string const & expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got \"%s\", expected \"%s\"\n", what, got.c_str(), expected.c_str());
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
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

// A font of blank glyphs, 4 pixels wide for every character (the message
// list needs a font to measure the line).
std::vector<unsigned short> symbols(0x10000, 1);
unsigned char bitmaps[2 * 4] = {
	4, 0, 0, 0,
	4, 0, 0, 0,
};
BitFont::InternalData data{};

void Make_Font(BitFont & font)
{
	data.SymbolDataSize = 4;
	data.FontHeight = 3;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

void TestTagTypes()
{
	// LoadFromINI: atoi of the line's start; the name; the first trigger
	// type found or made.
	INIClass ini;
	ini.WriteString("Tags", "01000001", "2,Bridge Tag,01000002");
	ini.WriteString("Tags", "01000003", ",Comma First,01000002");
	ini.WriteString("Tags", "01000004", "1,No Trigger");
	ini.WriteString("Tags", "01000005", "<none>");
	TagTypeClass * const first = new TagTypeClass("01000001");
	Check("tag type: loaded", first->LoadFromINI(&ini));
	Check("tag type: persistence and name", first->Persistence == 2 && std::strcmp(first->Name, "Bridge Tag") == 0);
	TriggerTypeClass * const linked = first->FirstTrigger;
	Check("tag type: the trigger type made", linked != nullptr && std::strcmp(linked->ID, "01000002") == 0);
	TagTypeClass * const comma = new TagTypeClass("01000003");
	TagTypeClass * const bare = new TagTypeClass("01000004");
	if constexpr (Fixes::Enabled) {
		// Both lines lack the trigger type field, which the executable
		// looks up through null (FIX TagTypeMissingTrigger).
		comma->Persistence = 5;
		Check("tag type: a line starting with a comma reads persistence 0", comma->LoadFromINI(&ini) && comma->Persistence == 0
			&& std::strcmp(comma->Name, "01000002") == 0 && comma->FirstTrigger == nullptr);
		Check("tag type: no trigger field", bare->LoadFromINI(&ini) && bare->FirstTrigger == nullptr && bare->Persistence == 1);
	}
	TagTypeClass * const missing = new TagTypeClass("0100FFFF");
	Check("tag type: no line", !missing->LoadFromINI(&ini));

	// LoadFromINIList: each key found or made, announced under its hex
	// value, read; "<none>" values and empty ones as listed.
	INIClass list;
	list.WriteString("Tags", "0A000001", "0,Listed,0A000002");
	list.WriteString("Tags", "0A000003", "");
	ForgetSwizzles();
	int const types = TagTypeClass::Array.Count;
	TagTypeClass::LoadFromINIList(&list);
	TagTypeClass * const listed = TagTypeClass::Array.Items[TagTypeClass::Array.Count - 1];
	Check("tag list: one made", TagTypeClass::Array.Count == types + 1 && std::strcmp(listed->ID, "0A000001") == 0
		&& std::strcmp(listed->Name, "Listed") == 0 && listed->FirstTrigger != nullptr);
	DynamicVectorClass<SwizzlePointerClass> const & announced = SwizzleManagerClass::Instance.Swizzles_New;
	Check("tag list: announced under its hex value", announced.Count == 1 && announced.Items[0].ID == 0x0A000001
		&& announced.Items[0].Pointer == listed);
	ForgetSwizzles();

	// Load: the first trigger type is swizzled.
	MemStream stream;
	first->UIName = StaleUIName;
	Check("tag type: saved", first->Save(&stream, 0) == 0);
	static TagTypeClass back;
	ForgetSwizzles();
	Check("tag type: loaded from the stream", back.Load(&stream) == 0 && Resolved(back) && back.Persistence == 2
		&& Swizzled(&back.FirstTrigger, Id(linked)) && back.FirstTrigger == nullptr);
	ForgetSwizzles();
	MemStream empty;
	Check("tag type: a failed read", static_cast<int>(back.Load(&empty)) < 0);

	// The destructor: the trigger types of the chain and the tags of the
	// type are deleted, the type leaves its array.
	TriggerTypeClass * const second = new TriggerTypeClass("01000009");
	linked->NextTrigger = second;
	TagClass * const tagA = new TagClass(first);
	TagClass * const tagB = new TagClass(bare);
	TagClass * const tagC = new TagClass(first);
	int const triggerTypes = TriggerTypeClass::Array.Count;
	int const tags = TagClass::Array.Count;
	int const tagTypes = TagTypeClass::Array.Count;
	delete first;
	Check("tag type deleted: its chain", TriggerTypeClass::Array.Count == triggerTypes - 2);
	// Quirk kept: the announcement that opens the destructor already took
	// the type off its tags (TagClass::PointerExpired nulls Type, marks the
	// tag destroyed and queues it), so the walk over the tags finds none.
	CheckIs("tag type deleted: its tags are not deleted here", TagClass::Array.Count, tags);
	Check("tag type deleted: they lost the type and wait to be destroyed", tagA->Type == nullptr && tagC->Type == nullptr
		&& tagA->Destroyed && tagC->Destroyed && tagB->Type == bare && !tagB->Destroyed);
	bool queued = false;
	for (int i = 0; i < DestroyedObjects.Count; ++i) {
		queued = queued || DestroyedObjects.Items[i] == tagA;
	}
	Check("tag type deleted: queued", queued);
	Check("tag type deleted: out of the array", TagTypeClass::Array.Count == tagTypes - 1);
}

void TestTriggerTypes()
{
	Check("persistence: the three names", TriggerTypeClass::PersistenceFromName("volatile") == 0
		&& TriggerTypeClass::PersistenceFromName("SEMI-PERSISTANT") == 1
		&& TriggerTypeClass::PersistenceFromName("Persistent") == 2);
	Check("persistence: another name is 0", TriggerTypeClass::PersistenceFromName("Semi-persistent") == 0);

	// SaveToINI: the [Triggers] line, then [Events] and [Actions] with
	// the count first.
	static HouseTypeClass house;
	std::strcpy(house.ID, "Americans");
	TriggerTypeClass * const type = new TriggerTypeClass("02000001");
	TriggerTypeClass * const next = new TriggerTypeClass("02000002");
	std::strcpy(type->Name, "Saved");
	type->House = &house;
	type->NextTrigger = next;
	type->Enabled = false;
	// The constructor enables every difficulty.
	type->Difficulty[0] = true;
	type->Difficulty[1] = false;
	type->Difficulty[2] = true;
	type->MustTransfer = true;
	TEventClass * const eventA = new TEventClass();
	eventA->EventKind = 13;
	eventA->Value = 5;
	TEventClass * const eventB = new TEventClass();
	eventB->EventKind = 7;
	eventA->NextEvent = eventB;
	type->FirstEvent = eventA;
	TActionClass * const action = new TActionClass();
	action->ActionKind = 1;
	type->FirstAction = action;
	INIClass out;
	Check("trigger type: saved", type->SaveToINI(&out));
	CheckStr("trigger type: the line", Read(out, "Triggers", "02000001"), "Americans,02000002,Saved,1,1,0,1,1");
	Check("trigger type: the events", Read(out, "Events", "02000001") == "2,13,0,5,7,0,0");
	char actionText[0x100] = "";
	action->PrepareSaveToINI(actionText);
	Check("trigger type: the actions", Read(out, "Actions", "02000001") == std::string("1,") + actionText);
	next->Enabled = true;
	Check("trigger type: none of either saved", next->SaveToINI(&out));
	CheckStr("trigger type: none of either", Read(out, "Triggers", "02000002"), "<none>,<none>,02000002,0,1,1,1,0");
	Check("trigger type: no events or actions", Read(out, "Events", "02000002") == "0" && Read(out, "Actions", "02000002") == "0");

	// Load: four pointers swizzled.
	MemStream stream;
	type->UIName = StaleUIName;
	Check("trigger type: saved to a stream", type->Save(&stream, 0) == 0);
	static TriggerTypeClass back;
	ForgetSwizzles();
	Check("trigger type: loaded", back.Load(&stream) == 0 && Resolved(back) && back.MustTransfer && back.Difficulty[2]);
	Check("trigger type: swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 4
		&& Swizzled(&back.NextTrigger, Id(next)) && Swizzled(&back.FirstEvent, Id(eventA))
		&& Swizzled(&back.FirstAction, Id(action)) && Swizzled(&back.House, Id(&house)));
	ForgetSwizzles();

	// The destructor: the actions and events go, the next type stays.
	int const events = TEventClass::Array.Count;
	int const actions = TActionClass::Array.Count;
	int const types = TriggerTypeClass::Array.Count;
	delete type;
	Check("trigger type deleted: events and actions", TEventClass::Array.Count == events - 2
		&& TActionClass::Array.Count == actions - 1);
	Check("trigger type deleted: out of the array, the next kept", TriggerTypeClass::Array.Count == types - 1
		&& TriggerTypeClass::FindOrAllocate("02000002") == next);
}

void TestPrintMessage()
{
	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);
	HouseClass::CurrentPlayer = nullptr;
	int const before = TickStopwatch::Instance.Value();
	PrintMessage(u"Hello", -1);
	int const after = TickStopwatch::Instance.Value();
	TextLabelClass * const label = list.MessageList;
	Check("message: added", label != nullptr && label->Text != nullptr && label->Text[0] == u'H');
	Check("message: color 3 without a player, the style", label != nullptr && label->ColorSchemeIndex == 3
		&& label->Style == (0x4046u | 0x8000u));
	int const deadline = label != nullptr ? static_cast<int>(reinterpret_cast<std::intptr_t>(label->UserData1)) : 0;
	Check("message: -1 becomes 240 ticks", deadline >= before + 0xF0 && deadline <= after + 0xF0);
	static HouseClass player;
	player.ColorSchemeIndex = 7;
	HouseClass::CurrentPlayer = &player;
	PrintMessage(u"Again", 50);
	TextLabelClass * second = nullptr;
	for (LinkClass * line = list.MessageList; line != nullptr; line = line->GetNext()) {
		second = static_cast<TextLabelClass *>(line);
	}
	Check("message: the player's color", second != nullptr && second != label && second->ColorSchemeIndex == 7
		&& second->Text[0] == u'A');
	HouseClass::CurrentPlayer = nullptr;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	Game::IsActive = false;
	// The triggers a tag makes ask the scenario's difficulty.
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	TestTagTypes();
	TestTriggerTypes();
	TestPrintMessage();
	if (failures == 0) {
		std::printf("w12t trigger: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
