// The map file's trigger lines: the readers and writers of the trigger
// types, their events and actions ([Triggers], [Events], [Actions]), and
// the destructors of events and triggers.

#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/waypointname.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "ini/iniclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "team/teamtypeclass.h"
#include "theme/themeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// The separator the readers hand strtok (0x817F70).
char const Separator[] = ",";

// atoi (0x7C9BFD) of a field. A missing one is strtok's null, which the
// executable hands atoi unchecked.
// FIX TriggerIniMissingNumber: the executable's atoi reads a missing field
// of a map's [Events] or [Actions] line (or of a short [Triggers] count)
// through null (a fault); this reads it as 0.
int ReadNumber(char const * token)
{
	if constexpr (Fixes::Enabled) {
		if (token == nullptr) {
			return 0;
		}
	}
	return std::atoi(token);
}

// A field as the executable passes it on to a lookup: null when missing.
// FIX TActionMissingArgument: the executable takes the length of, and
// looks up, a missing argument through null (a fault; under the fixes its
// number reads as 0 first); this counts it as an index and looks up an
// empty name.
char const * Lookup_Name(char const * token)
{
	if constexpr (Fixes::Enabled) {
		if (token == nullptr) {
			return "";
		}
	}
	return token;
}

// The original's copy of a field into a fixed buffer: strncpy of `size`
// characters into a local buffer whose next byte is cleared, then all
// size + 1 bytes copied. Modelling: a missing field clears only the first
// byte of the local buffer and copies the rest (the last byte too) as the
// stack held them; zero here, since this stack's leftovers would not be
// the executable's anyway. No mod sees it: the bytes lie after the
// terminator, where nothing reads them.
void CopyField(char * target, char const * token, std::size_t size)
{
	char buffer[0x31] = {};
	if (token != nullptr) {
		std::strncpy(buffer, token, size); // 0x7C91D0
	}
	buffer[size] = '\0';
	std::memcpy(target, buffer, size + 1);
}

// An index read from a map line into a type array (the callers make -1
// none where the executable does).
// FIX TriggerIniIndexBound: the executable reads any other value
// unchecked, so an index past the array (or the -1 of a house name
// nothing knows, the entry before it) reads outside the array (a fault);
// this makes one outside the array none.
template<class T>
T * ItemAt(T * const * items, int count, int index)
{
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= count) {
			return nullptr;
		}
	}
	(void)count;
	return items[index];
}

} // namespace

// gamemd 0x71E830 TEventClass::~TEventClass()
// gamemd 0x71FA80 TEventClass::~TEventClass() (deleting)
TEventClass::~TEventClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined three times, each after the
	// search (slot 4).
	AbstractClass * const self = this;
	DynamicVectorClass<AbstractClass *> & events = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array; // 0xB0F658
	int index = events.FindItemIndex(self);
	if (index != -1 && index < events.Count) {
		events.RemoveItem(index);
	}
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	index = types.FindItemIndex(self);
	if (index != -1 && index < types.Count) {
		types.RemoveItem(index);
	}
	TEventClass * const event = this;
	index = Array.FindItemIndex(event); // 0xB0F1A0
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractClass's destructor (0x4101F0) follows.
}

// gamemd 0x71F4E0 TEventClass::LoadFromINI()
void TEventClass::LoadFromINI()
{
	Value = 0; // +0x34
	EventKind = ReadNumber(std::strtok(nullptr, Separator)); // 0x7C9CC2; +0x2C
	int const how = ReadNumber(std::strtok(nullptr, Separator));
	char const * const argument = std::strtok(nullptr, Separator);
	int const number = ReadNumber(argument);
	char const * text = nullptr;
	if (how == 2) {
		text = std::strtok(nullptr, Separator);
	}
	if (how == 0) {
		Value = number;
	} else if (how == 1) {
		TeamType = TeamTypeClass::FindByNameOrID(argument); // 0x6F0FC0; +0x30
	} else if (how == 2) {
		Value = number;
		CopyField(String, text, 0x18); // +0x38
	}
}

// gamemd 0x6DD5B0 TActionClass::LoadFromINI()
void TActionClass::LoadFromINI()
{
	Value = 0; // +0x90
	ActionKind = ReadNumber(std::strtok(nullptr, Separator)); // +0x2C
	int const how = ReadNumber(std::strtok(nullptr, Separator));
	char const * argument = std::strtok(nullptr, Separator);
	int const number = ReadNumber(argument);
	// Under three characters the argument is an index into the type array
	// (strlen, in line in each case that asks).
	auto const isIndex = [argument]() {
		if constexpr (Fixes::Enabled) {
			if (argument == nullptr) { // FIX TActionMissingArgument
				return true;
			}
		}
		return std::strlen(argument) < 3;
	};
	switch (how) {
	case 0:
	case 11:
		Value = number;
		break;
	case 1:
	case 5:
		if (number == -1) {
			TeamType = nullptr; // +0x30
		} else if (isIndex()) {
			TeamType = ItemAt(TeamTypeClass::Array.Items, TeamTypeClass::Array.Count, number); // 0xA8ECA4
		} else {
			TeamType = TeamTypeClass::FindOrAllocate(argument); // 0x6F1920
		}
		break;
	case 2:
		if (number == -1) {
			TriggerType = nullptr; // +0x50
		} else if (isIndex()) {
			TriggerType = ItemAt(TriggerTypeClass::ArrayItems, TriggerTypeClass::ArrayCount, number); // 0x8B417C
		} else {
			TriggerType = TriggerTypeClass::FindOrAllocate(argument); // 0x727AA0
		}
		break;
	case 3:
		if (number == -1) {
			TagType = nullptr; // +0x4C
		} else if (isIndex()) {
			TagType = ItemAt(TagTypeClass::ArrayItems, TagTypeClass::ArrayCount, number); // 0xB0E784
		} else {
			TagType = TagTypeClass::FindOrAllocate(argument); // 0x6E6310
		}
		break;
	case 4:
		Text[0] = '\0'; // +0x6D
		if (number != -1 && argument != nullptr) {
			// Leading bytes up to 0x20 are skipped; at most 31 characters
			// are kept and trailing bytes up to 0x20 dropped.
			while (*argument != '\0' && static_cast<unsigned char>(*argument) <= 0x20) {
				++argument;
			}
			if (*argument != '\0') {
				std::strncpy(Text, argument, 0x1F);
				Text[0x1F] = '\0'; // +0x8C
				std::size_t length = std::strlen(Text);
				while (length != 0 && static_cast<unsigned char>(Text[length - 1]) <= 0x20) {
					--length;
				}
				Text[length] = '\0';
			}
		}
		break;
	case 6:
		Value = VoxClass::FindIndex(Lookup_Name(argument)); // 0x753250
		break;
	case 7:
		Value = VocClass::FindIndex(Lookup_Name(argument)); // 0x7514D0
		break;
	case 8:
		Value = ThemeClass::Instance.FindIndex(Lookup_Name(argument)); // 0x721210 on 0xA83D10
		break;
	case 9:
	case 10:
		CopyField(TechnoID, argument, 0x18); // +0x54
		break;
	default:
		break;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 action 511's building type (Phobos 0.5).
		Library::Delta6::Read_Action_Argument(this, argument);
	}
	Param3 = ReadNumber(std::strtok(nullptr, Separator)); // +0x34
	Param4 = ReadNumber(std::strtok(nullptr, Separator)); // +0x38
	Param5 = ReadNumber(std::strtok(nullptr, Separator)); // +0x3C
	Param6 = ReadNumber(std::strtok(nullptr, Separator)); // +0x40
	char const * const last = std::strtok(nullptr, Separator);
	if (last != nullptr) {
		if (how == 5 || how == 9) {
			Value = std::atoi(last);
		} else if (how == 11) {
			Value2 = std::atoi(last); // +0x48
		} else {
			Waypoint = Waypoint::Index(last); // 0x763690; +0x44
		}
	}
}

// gamemd 0x6DD300 TActionClass::PrepareSaveToINI(char*)
void TActionClass::PrepareSaveToINI(char * buffer) const
{
	int const mode = GetMode(ActionKind); // 0x6E3B60; +0x2C
	// How the argument is written (LoadFromINI's second field), the
	// argument as text, and the numbers of how 11. (The executable also
	// reads a found type's ArrayIndex into a local nothing prints.)
	int how = 0;
	char const * text = nullptr;
	int eleventhValue = 0;
	int eleventhLast = 0;
	if (mode == 0x2F || mode == 0x2B) {
		how = 9;
		text = TechnoID; // +0x54
	} else if (mode == 0x2E) {
		how = 11;
		eleventhValue = Value; // +0x90
		eleventhLast = Value2; // +0x48
	} else if (mode == 0x2D) {
		how = 10;
		text = TechnoID;
	} else if (TeamType != nullptr && mode == 0x28) { // +0x30
		how = 5;
		text = TeamType->ID; // +0x24
	} else if (TeamType != nullptr && (mode == 0x0C || mode == 0x22)) {
		how = 1;
		text = TeamType->ID;
	} else if (TriggerType != nullptr && mode == 0x0B) { // +0x50
		how = 2;
		text = TriggerType->ID;
	} else if (TagType != nullptr && mode == 0x1A) { // +0x4C
		how = 3;
		text = TagType->ID;
	} else if (mode == 0x27) {
		how = 4;
		text = Text[0] != '\0' ? Text : "-1"; // +0x6D; 0x842BF4
	} else if (mode == 4) {
		how = 6;
		text = VoxClass::GetNameOrNone(Value); // 0x752460
	} else if (mode == 3 || mode == 0x26) {
		how = 7;
		text = VocClass::GetName(Value); // 0x751590
	} else if (mode == 1) {
		how = 8;
		text = ThemeClass::Instance.GetID(Value); // 0x721270 on 0xA83D10
	}
	// wsprintfA (user32) in the executable, which prints "(null)" for a
	// null text; at most 1,024 characters, which these lines never reach.
	if (text == nullptr) {
		text = "(null)";
	}
	char * const end = buffer + std::strlen(buffer);
	if (how == 11) {
		std::sprintf(end, "%d,%d,%d,%d,%d,%d,%d,%d", ActionKind, 11, eleventhValue, // 0x842BDC
			Param3, Param4, Param5, Param6, eleventhLast);
	} else if (how == 5 || how == 9) {
		std::sprintf(end, "%d,%d,%s,%d,%d,%d,%d,%d", ActionKind, how, text, // 0x842B94
			Param3, Param4, Param5, Param6, Value);
	} else if (how == 0) {
		std::sprintf(end, "%d,%d,%d,%d,%d,%d,%d,%s", ActionKind, 0, Value, // 0x842BAC
			Param3, Param4, Param5, Param6, Waypoint::Name(Waypoint)); // 0x763610; +0x44
	} else {
		std::sprintf(end, "%d,%d,%s,%d,%d,%d,%d,%s", ActionKind, how, text, // 0x842BC4
			Param3, Param4, Param5, Param6, Waypoint::Name(Waypoint));
	}
}

// gamemd 0x727240 TriggerTypeClass::LoadFromINI(CCINIClass *)
bool TriggerTypeClass::LoadFromINI(INIClass * ini)
{
	char line[0x200];
	ini->Reset(); // 0x526B00
	if (ini->ReadString("Triggers", ID, "", line, sizeof(line)) == 0) { // 0x7F58C8; 0x528A10; 0x889F64
		return false;
	}
	// The house: "<none>" is the first country; a name nothing knows reads
	// the entry before the array (index -1; none under
	// TriggerIniIndexBound). A missing field (strtok's null) is compared
	// unchecked, as is a missing next trigger type below.
	// FIX TriggerLineMissingField: the executable compares a missing house
	// or next trigger type field (null) with "<none>" (_stricmp reads
	// through it: a fault); this reads a missing house as a name nothing
	// knows and a missing next type as none.
	bool constexpr guarded = Fixes::Enabled;
	char const * const house = std::strtok(line, Separator);
	if ((!guarded || house != nullptr) && Platform_Stricmp(house, "<none>") == 0) { // 0x817474
		House = HouseTypeClass::ArrayItems[0]; // 0xA83C9C; +0xA4
	} else {
		int const index = !guarded || house != nullptr ? HouseTypeClass::FindIndexOfName(house) : -1; // 0x5117D0
		House = ItemAt(HouseTypeClass::ArrayItems, HouseTypeClass::ArrayCount, index);
	}
	// The next trigger type (FindOrAllocate inlined after its own test).
	char const * const next = std::strtok(nullptr, Separator);
	NextTrigger = nullptr; // +0xA8
	if ((!guarded || next != nullptr) && Platform_Stricmp(next, "<none>") != 0) {
		NextTrigger = FindOrAllocate(next);
	}
	CopyField(Name, std::strtok(nullptr, Separator), 0x30); // +0x64
	// The fourth field is "disabled".
	char const * field = std::strtok(nullptr, Separator);
	Enabled = field != nullptr && std::atoi(field) == 0; // +0x9F
	for (int level = 0; level < 3; ++level) {
		field = std::strtok(nullptr, Separator);
		Difficulty[level] = field != nullptr && std::atoi(field) != 0; // +0x9C, +0x9D, +0x9E
	}
	field = std::strtok(nullptr, Separator);
	if (field != nullptr && std::atoi(field) != 0) {
		MustTransfer = true; // +0xA0; not cleared otherwise
	}
	// The events, each pushed in front of the chain (so the chain is the
	// line's reversed). The count runs down to 0: one below 0 counts down
	// through every int (the fields run out first: see ReadNumber).
	// FIX TriggerLineNegativeCount: the executable counts a negative event
	// or action count down through every int, making an event or action
	// each time until the line's fields run out (then atoi reads through
	// null: a fault); this reads none.
	// FIX TriggerLineEventNotMade: the executable reads an event or action
	// into the block operator new could not make (null: a fault); this
	// passes it over.
	auto const more = [](int count) {
		return Fixes::Enabled ? count > 0 : count != 0;
	};
	if (ini->ReadString("Events", ID, "", line, sizeof(line)) != 0) { // 0x844A2C
		for (int count = ReadNumber(std::strtok(line, Separator)); more(count); --count) {
			TEventClass * const event = GameNew<TEventClass>(); // 0x58 bytes; 0x71E6A0
			if constexpr (Fixes::Enabled) {
				if (event == nullptr) { // FIX TriggerLineEventNotMade
					continue;
				}
			}
			event->LoadFromINI(); // 0x71F4E0
			event->NextEvent = FirstEvent; // +0x28; +0xAC
			FirstEvent = event;
		}
	}
	// The actions, in the line's order.
	if (ini->ReadString("Actions", ID, "", line, sizeof(line)) != 0) { // 0x844A34
		int count = ReadNumber(std::strtok(line, Separator));
		FirstAction = nullptr; // +0xB0
		TActionClass * previous = nullptr;
		for (; more(count); --count) {
			TActionClass * const action = GameNew<TActionClass>(); // 0x94 bytes; 0x6DD000
			if constexpr (Fixes::Enabled) {
				if (action == nullptr) { // FIX TriggerLineEventNotMade
					continue;
				}
			}
			action->LoadFromINI(); // 0x6DD5B0
			if (FirstAction == nullptr) {
				FirstAction = action;
			} else {
				previous->NextAction = action; // +0x28
			}
			previous = action;
		}
	}
	return true;
}

// gamemd 0x7275D0 TriggerTypeClass::LoadFromINIList(CCINIClass*)
void TriggerTypeClass::LoadFromINIList(INIClass * ini)
{
	int const count = ini->GetKeyCount("Triggers"); // 0x526960; 0x7F58C8
	for (int i = 0; i < count; ++i) {
		char const * const id = ini->GetKeyName("Triggers", i); // 0x526CC0
		// FindOrAllocate inlined; slot 25 is called on its answer
		// unchecked.
		TriggerTypeClass * const type = FindOrAllocate(id);
		if constexpr (Fixes::Enabled) {
			// FIX TriggerTypeListNoneEntry: the executable calls slot 25
			// on the null answer for "<none>" and "none" (or a failed
			// allocation: a fault); this passes the key over.
			if (type == nullptr) {
				continue;
			}
		}
		type->LoadFromINI(ini); // slot 25
	}
}

// gamemd 0x7276A0 TriggerTypeClass::SaveToINI(CCINIClass *)
bool TriggerTypeClass::SaveToINI(INIClass * ini)
{
	char line[0x200];
	// The format at 0x844A48; "<none>" (0x817474) for no house type or
	// next type. The fourth field is "disabled".
	std::sprintf(line, "%s,%s,%s,%d,%d,%d,%d,%d", // 0x7C8EF4
		House != nullptr ? House->ID : "<none>", // +0xA4
		NextTrigger != nullptr ? NextTrigger->ID : "<none>", // +0xA8
		Name, // +0x64
		Enabled ? 0 : 1, // +0x9F
		Difficulty[0] ? 1 : 0, Difficulty[1] ? 1 : 0, Difficulty[2] ? 1 : 0, // +0x9C..+0x9E
		MustTransfer ? 1 : 0); // +0xA0
	ini->WriteString("Triggers", ID, line); // 0x528660; 0x844A3C
	// The events: the count ("%d", 0x817F6C), then for each event a comma
	// (0x817F70, strcat inlined) and its fields appended.
	int count = 0;
	for (TEventClass const * event = FirstEvent; event != nullptr; event = event->NextEvent) { // +0xAC; +0x28
		++count;
	}
	std::sprintf(line, "%d", count);
	for (TEventClass const * event = FirstEvent; event != nullptr; event = event->NextEvent) {
		std::strcat(line, Separator);
		event->PrepareSaveToINI(line); // 0x71F390
	}
	ini->WriteString("Events", ID, line); // 0x844A2C
	// The actions the same way.
	count = 0;
	for (TActionClass const * action = FirstAction; action != nullptr; action = action->NextAction) { // +0xB0; +0x28
		++count;
	}
	std::sprintf(line, "%d", count);
	for (TActionClass const * action = FirstAction; action != nullptr; action = action->NextAction) {
		std::strcat(line, Separator);
		action->PrepareSaveToINI(line); // 0x6DD300
	}
	ini->WriteString("Actions", ID, line); // 0x844A34
	return true;
}

// gamemd 0x6E6080 TagTypeClass::LoadFromINI(CCINIClass *)
bool TagTypeClass::LoadFromINI(INIClass * ini)
{
	char line[0x80];
	ini->Reset(); // 0x526B00
	// The section is "Tags" (0x842C3C).
	if (ini->ReadString("Tags", ID, "", line, sizeof(line)) == 0) { // 0x528A10; 0x889F64
		return false;
	}
	std::strtok(line, Separator); // 0x7C9CC2
	// atoi of the line's start, not of the token strtok answered: a line
	// that starts with a comma reads persistence 0.
	Persistence = std::atoi(line); // 0x7C9BFD; +0x9C
	CopyField(Name, std::strtok(nullptr, Separator), 0x30); // +0x64
	// The first trigger type (0x727AA0 with the token). A missing field
	// hands FindOrAllocate a null name, which _stricmp reads through.
	char const * const trigger = std::strtok(nullptr, Separator);
	if constexpr (Fixes::Enabled) {
		// FIX TagTypeMissingTrigger: the executable looks a missing
		// trigger type field (null) up (_stricmp reads through it: a
		// fault); this makes it no type.
		if (trigger == nullptr) {
			FirstTrigger = nullptr; // +0xA0
			return true;
		}
	}
	FirstTrigger = TriggerTypeClass::FindOrAllocate(trigger); // +0xA0
	return true;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/hexid.h"

// gamemd 0x6E5ED0 TagTypeClass::LoadFromINIList(CCINIClass*)
void TagTypeClass::LoadFromINIList(INIClass * ini)
{
	// The section's name is the string the pointer at 0x7F4550 names.
	char const * const section = "Tags";
	int const count = ini->GetKeyCount(section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const id = ini->GetKeyName(section, i); // 0x526CC0
		char value[0x18];
		if (ini->ReadString(section, id, "", value, sizeof(value)) <= 0) { // 0x528A10
			continue;
		}
		// FindOrAllocate inlined (0x817474, 0x817694, then the array; a new
		// type of 0xA4 bytes).
		TagTypeClass * const type = FindOrAllocate(id);
		SwizzleManagerClass::Instance.Here_I_Am(HexIDValue(id), type); // 0x412610; 0x6CF2C0 on 0xB0C110
		if constexpr (Fixes::Enabled) {
			// FIX TagTypeListNoneEntry: the executable calls slot 25 on
			// the null answer for "<none>" and "none" (or a failed
			// allocation: a fault); this passes the key over.
			if (type == nullptr) {
				continue;
			}
		}
		type->LoadFromINI(ini); // slot 25 (+0x64)
	}
}

// gamemd 0x726140 TriggerClass::~TriggerClass()
// gamemd 0x726950 TriggerClass::~TriggerClass() (deleting)
TriggerClass::~TriggerClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined three times, each after the
	// search (slot 4).
	TriggerClass * const trigger = this;
	int index = Array.FindItemIndex(trigger); // 0xA8EAE8
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	AbstractClass * const self = this;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	index = types.FindItemIndex(self);
	if (index != -1 && index < types.Count) {
		types.RemoveItem(index);
	}
	DynamicVectorClass<AbstractClass *> & triggers = PointerExpiredNotification::NotifyInvalidTrigger.Array; // 0xB0F708
	index = triggers.FindItemIndex(self);
	if (index != -1 && index < triggers.Count) {
		triggers.RemoveItem(index);
	}
	// AbstractClass's destructor (0x4101F0) follows.
}
