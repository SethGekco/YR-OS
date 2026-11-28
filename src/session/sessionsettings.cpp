// The session's settings read from RA2MD.INI (wave 22u, upper range;
// sessionclass.h).

#include "session/sessionclass.h"

#include "runtime/fixes.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "winsock/firewallhelperclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

bool SessionClass::PortSettingsRead = false; // 0xB07788

namespace {

// The two dial methods by their letters (the pointers at 0x83ECFC: "T",
// "P"); compared without regard to case. 0 for any other text, as the
// executable's search gives 2 and then 0.
int Dial_Method_Of(char const * text)
{
	static char const * const names[2] = {"T", "P"}; // 0x83ED5C, 0x83ED58
	for (int i = 0; i < 2; ++i) {
		if (Platform_Stricmp(text, names[i]) == 0) { // 0x7C8D20
			return i;
		}
	}
	return 0;
}

// _strupr (0x7DCFC4): the C locale's fast path, a to z only.
void Upper(char * text)
{
	for (char * c = text; *c != 0; ++c) {
		if (*c >= 'a' && *c <= 'z') {
			*c = static_cast<char>(*c - 0x20);
		}
	}
}

// _wcsupr (0x7DDCD6), the same for wide text.
void Upper(WideChar * text)
{
	for (WideChar * c = text; *c != 0; ++c) {
		if (*c >= u'a' && *c <= u'z') {
			*c = static_cast<WideChar>(*c - 0x20);
		}
	}
}

// strcpy into a field of `size` bytes, unbounded as in the executable
// (see FIX PhoneEntryFieldBound in Read_Settings).
void Copy(char * field, std::size_t size, char const * text)
{
	if constexpr (Fixes::Enabled) {
		std::strncpy(field, text, size - 1); // FIX PhoneEntryFieldBound
		field[size - 1] = 0;
	} else {
		(void)size;
		std::strcpy(field, text);
	}
}

// The next "|"-separated field of the phone book line strtok holds
// (0x7C9CC2, the delimiter at 0x832630).
char * Next_Field(char * line)
{
	return std::strtok(line, "|");
}

// The next field as a number (atoi 0x7C9BFD), `missing` without one.
int Next_Number(int missing)
{
	char const * const field = Next_Field(nullptr);
	return field != nullptr ? std::atoi(field) : missing;
}

// One [PhoneBook] line into a new entry. The executable allocates 0xB0
// bytes (operator new, unchecked) and writes the fields below only (the
// modem name stays as the heap left it; zero here).
PhoneEntryType * Read_Phone_Entry(char * line)
{
	PhoneEntryType * const entry = new (::operator new(sizeof(PhoneEntryType))) PhoneEntryType; // 0x7C8E17
	SerialSettingsType & settings = entry->Settings;

	// The name widened (CharToWideString with no limit) and upper-cased in
	// the Name bytes (+0x70; wide text in what Write_Settings prints as
	// narrow, quirk kept): a name past 20 characters (the field's 0x2A
	// bytes) runs on over Number and past the entry (see FIX
	// PhoneEntryNameBound in Read_Settings).
	char const * field = Next_Field(line);
	if constexpr (Fixes::Enabled) {
		WideChar name[sizeof(entry->Name) / sizeof(WideChar)] = {};
		if (field != nullptr) {
			CharToWideString(name, field, static_cast<int>(sizeof(name) / sizeof(WideChar)) - 1); // 0x735060
			Upper(name); // 0x7DDCD6
		}
		std::memcpy(entry->Name, name, sizeof(name)); // a null name: its first unit 0
	} else if (field != nullptr) {
		CharToWideString(entry->Name, field, -1); // 0x735060, no limit
		Upper(entry->Name); // 0x7DDCD6
	} else {
		entry->Name[0] = 0;
	}

	field = Next_Field(nullptr);
	if (field != nullptr) {
		Copy(entry->Number, sizeof(entry->Number), field); // +0x9A
		Upper(entry->Number); // 0x7DCFC4
	} else {
		entry->Number[0] = 0;
	}

	field = Next_Field(nullptr);
	if (field != nullptr) {
		unsigned port = 0;
		if (std::sscanf(field, "%x", &port) == 1) { // 0x7CA530; 0x825BD4
			settings.Port = static_cast<int>(port);
		}
	} else {
		settings.Port = 0;
	}
	settings.IRQ = Next_Number(-1);            // +0x04
	settings.Baud = Next_Number(-1);           // +0x08
	settings.Compression = Next_Number(-1);    // +0x18
	settings.ErrorCorrection = Next_Number(0); // +0x1C
	field = Next_Field(nullptr);
	// The executable copies the field to the start of the line's buffer
	// first (behind what strtok still reads) and compares that copy.
	settings.DialMethod = field != nullptr ? Dial_Method_Of(field) : 0; // +0x0C
	settings.InitStringIndex = Next_Number(-1);    // +0x10
	settings.CallWaitStringIndex = Next_Number(3); // +0x14
	field = Next_Field(nullptr);
	if (field != nullptr) {
		Copy(settings.CallWaitString, sizeof(settings.CallWaitString), field); // +0x20
	} else {
		settings.CallWaitString[0] = 0;
	}
	return entry;
}

} // namespace

// gamemd 0x6980C0 SessionClass::Read_Settings() (?)
void SessionClass::Read_Settings()
{
	RulesClass::Instance->Read_Countries(CCINIClass::INI_Rules); // 0x8871E0, 0x887048; 0x6722F0

	for (int i = 0; i < InitStrings.Count; ++i) { // +0x2924
		::operator delete(InitStrings.Items[i]); // +0x2918; 0x7C8B3D, unchecked
	}
	InitStrings.Clear(); // slot 3
	for (int i = 0; i < PhoneBook.Count; ++i) { // +0x290C
		if (PhoneBook.Items[i] != nullptr) { // +0x2900
			::operator delete(PhoneBook.Items[i]); // 0x7C8B3D
		}
	}
	PhoneBook.Clear(); // slot 3

	// Made and destroyed; nothing is read through it (the INI object holds
	// the file already).
	CCFileClass const file("RA2MD.INI"); // 0x4739F0; 0x826444
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	char const * const multi = "MultiPlayer"; // 0x82642C

	if (!PortSettingsRead) { // 0xB07788
		unknown_2FF0 = ini.ReadInteger(multi, "PortBase", 0x4E2); // +0x2FF0; 0x5276D0
		unknown_2FF4 = ini.ReadInteger(multi, "ForcePortBase", 0); // +0x2FF4
		// The default is drawn whether or not the key is there.
		int const pool = Randomizer::Global.RandomRanged(0, 0x8000) + 0x1000; // 0x886B88; 0x65C7E0
		FirewallHelperClass::Instance.PortPool = ini.ReadInteger(multi, "PortPool", pool); // 0xABFED8
		PortSettingsRead = true;
		FirewallHelperClass::Instance.Read_Settings(); // 0xABFEC8; 0x5D93D0
	}
	unknown_2F48 = ini.ReadBool(multi, "SendDelay", false); // +0x2F48, 0xA8E180; 0x5295F0
	unknown_301C = ini.ReadInteger(multi, "PortNumberOverride", 0); // +0x301C, 0xA8E254
	char text[0x400];
	text[0] = 0; // the empty default of ModemName below
	PhoneIndex = ini.ReadInteger(multi, "PhoneIndex", -1); // +0x2884
	unknown_30D0 = ini.ReadInteger(multi, "CheckHeap", 0); // +0x30D0
	WOLLimitResolution = ini.ReadBool(multi, "WOLLimitResolution", WOLLimitResolution); // +0x308
	LastNickSlot = ini.ReadInteger(multi, "LastNickSlot", -1); // +0x30C
	WideChar handle[0x14];
	ini.ReadUnicodeString(multi, "Handle", // 0x528F00
		StringTable::LoadString("TXT_NONAME", nullptr, "D:\\ra2mdpost\\Session.CPP", 0x4EE), // 0x734E60; 0x83676C
		handle, 0x14);
	WideToCharString(Handle, handle, -1); // +0x148; 0x735090
	Color = ini.ReadInteger(multi, "Color", Color);       // +0x17C
	Color2 = ini.ReadInteger(multi, "ColorEx", Color2);   // +0x180
	Side = ini.ReadHouseType(multi, "Side", Side);        // +0x184; 0x475540
	Side2 = ini.ReadInteger(multi, "SideEx", Side2);      // +0x188
	WOLTaunts = ini.ReadBool(multi, "WOLTaunts", WOLTaunts); // +0x1ED9
	LANTaunts = ini.ReadBool(multi, "LANTaunts", LANTaunts); // +0x1ED8
	AnimateInternetMessages = ini.ReadBool(multi, "WOLScrollText", AnimateInternetMessages); // +0x1FC1
	AnimateLanMessages = ini.ReadBool(multi, "LANScrollText", AnimateLanMessages);           // +0x1FC0
	idxSide = Side; // +0x174
	if (Side == -2) {
		idxSide = 0;
	}
	idxSide2 = Side2; // +0x178
	MPGameMode = MPGameModeClass::Get(ini.ReadInteger(multi, "GameMode", 1)); // +0x04; 0x5D5F30
	if (MPGameMode == nullptr) {
		MPGameMode = MPGameModeClass::FirstMode(); // 0x5D5E10
	}
	Skirmish.Read(&ini, "Skirmish", 1, 6); // +0x18C; 0x697F10
	LAN.Read(&ini, "LAN", 2, 2);           // +0x208
	WOL.Read(&ini, "WonlinePref", 2, 2);   // +0x284

	char const * const serial = "SerialDefaults"; // 0x83F0D8
	SerialSettingsType & settings = SerialDefaults; // +0x2888
	ini.ReadString(serial, "ModemName", text, settings.ModemName, 0x3F); // +0x28B8; 0x528A10
	// A name equal to the (empty) default is emptied: no change.
	if (std::strcmp(settings.ModemName, text) == 0) {
		settings.ModemName[0] = 0;
	}
	settings.Port = ini.ReadInteger(serial, "Port", 0);              // +0x2888
	settings.IRQ = ini.ReadInteger(serial, "IRQ", -1);               // +0x288C
	settings.Baud = ini.ReadInteger(serial, "Baud", -1);             // +0x2890
	settings.Compression = ini.ReadInteger(serial, "Compression", 0);         // +0x28A0
	settings.ErrorCorrection = ini.ReadInteger(serial, "ErrorCorrection", 0); // +0x28A4
	ini.ReadString(serial, "DialMethod", "T", text, 2); // 0x83ED5C
	settings.DialMethod = Dial_Method_Of(text); // +0x2894
	settings.InitStringIndex = ini.ReadInteger(serial, "InitStringIndex", -1);        // +0x2898
	settings.CallWaitStringIndex = ini.ReadInteger(serial, "CallWaitStringIndex", 3); // +0x289C
	ini.ReadString(serial, "CallWaitString", "", settings.CallWaitString, 0x10); // +0x28A8; 0x889F64
	if (settings.IRQ == 0 || settings.Baud == 0) {
		settings.Port = 0;
		settings.IRQ = -1;
		settings.Baud = -1;
	}

	char const * const inits = "InitStrings"; // 0x83F05C
	int const initCount = ini.GetKeyCount(inits); // 0x526960
	for (int i = 0; i < initCount; ++i) {
		char * const value = static_cast<char *>(::operator new(0x29)); // 0x7C8E17
		value[0] = 0;
		ini.ReadString(inits, ini.GetKeyName(inits, i), nullptr, value, 0x29); // 0x526CC0
		Upper(value); // 0x7DCFC4
		// Inline AddItem; a string the list cannot take is lost (quirk kept).
		InitStrings.AddItem(value);
	}
	// Whatever was read: 0 with any init strings, -1 without (quirk kept).
	settings.InitStringIndex = initCount != 0 ? 0 : -1;

	char const * const phones = "PhoneBook"; // 0x83F050
	int const phoneCount = ini.GetKeyCount(phones);
	for (int i = 0; i < phoneCount; ++i) {
		ini.ReadString(phones, ini.GetKeyName(phones, i), nullptr, text, sizeof(text));
		// FIX PhoneEntryFieldBound: the executable strcpy's the number and
		// the call-wait text unbounded into their fields (Read_Phone_Entry);
		// this cuts them to fit.
		// FIX PhoneEntryNameBound: the executable widens the name with no
		// limit into the entry's 21 units (a longer one runs on over Number
		// and past the entry); this widens at most 20 characters.
		PhoneEntryType * const entry = Read_Phone_Entry(text);
		// Inline AddItem; an entry the list cannot take is lost (quirk kept).
		PhoneBook.AddItem(entry);
	}

	if ((Unsorted::RecordingFlag & 2) != 0) { // 0xA8D5F8, a recording played back
		char const * const sync = "SyncBug"; // 0x83F040
		unknown_30AC = ini.ReadInteger(sync, "Frame", 0x7FFFFFFF); // +0x30AC
		char kind[0x50];
		ini.ReadString(sync, "Type", "NONE", kind, sizeof(kind)); // 0x824314, 0x83F038
		struct Kind { char const * Name; int Type; };
		static Kind const kinds[6] = {
			{"AIRCRAFT", 2}, {"ANIM", 4}, {"BUILDING", 6}, {"BULLET", 8}, {"INFANTRY", 0xF}, {"UNIT", 1},
		};
		unknown_30B0 = 0; // +0x30B0
		for (Kind const & entry : kinds) {
			if (Platform_Stricmp(kind, entry.Name) == 0) { // 0x7C8D20
				unknown_30B0 = entry.Type;
				break;
			}
		}
		// Coord's three numbers go to locals Cell then reads into again: a
		// number Cell leaves out keeps Coord's, and one neither gives is
		// whatever the stack held.
		int x;
		int y;
		int z;
		if constexpr (Fixes::Enabled) {
			// FIX SyncBugCoordZeroed: the executable leaves the three locals
			// as the stack held them when Coord and Cell give fewer numbers
			// (garbage C++ cannot reproduce); this starts them at 0.
			x = 0;
			y = 0;
			z = 0;
		}
		char value[0x50];
		ini.ReadString(sync, "Coord", "0", value, sizeof(value)); // 0x83EFF4, 0x82BFAC
		std::sscanf(value, "%d,%d,%d", &x, &y, &z); // 0x7CA530; 0x8189B0
		int const target = ini.ReadInteger(sync, "Target", -1); // 0x83EFEC
		unknown_30C8 = static_cast<signed char>(target >> 24); // +0x30C8, a byte
		unknown_30C4 = target & 0xFFFFFF; // +0x30C4
		ini.ReadString(sync, "Cell", "0,0", value, sizeof(value)); // 0x8173F8, 0x83EFE8
		std::sscanf(value, "%d,%d", &x, &y); // 0x81C000
		CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
		if (cell.X != InitialValues::g_b057e0 || cell.Y != InitialValues::g_b057e2) { // 0xB057E0, 0xB057E2
			unknown_30CC = MapClass::Instance.GetCellAt(cell); // 0x87F7E8; 0x5657A0
		}
		PrintCRCFrame = ini.ReadInteger(sync, "PrintCRC", 0x7FFFFFFF); // +0x30D4
	}
	// The file's destructor (inline: the buffer, 0x43AE50, then
	// 0x431B80).
}
