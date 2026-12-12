// VERIFIES 0x6980C0
// SessionClass::Read_Settings (wave 22u, upper range): the countries of the
// rules INI read first (the side's name finds its country's index), the old
// init strings and phone entries freed, the port settings read the first
// time only (PortBase, ForcePortBase, PortPool with its drawn default,
// FirewallHelperClass::Read_Settings), the [MultiPlayer] values, the game
// mode (the first mode for an unknown index), the three option sections,
// [SerialDefaults] (IRQ 0 clearing the port, DialMethod case-blind),
// [InitStrings] upper-cased with InitStringIndex overwritten, [PhoneBook]
// lines (strtok's fields: an empty field skipped, missing ones' defaults;
// the name kept wide, so Write_Settings_To prints its first letter), and
// [SyncBug] only while a recording plays back (Type case-blind, Target
// split, a Cell number left out taken from Coord). Expected values by hand
// from the disassembly.

#include "cell/cellclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "winsock/firewallhelperclass.h"

#include <cstdio>
#include <cstring>
#include <new>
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

struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	int RandomAICountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
};

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[256];
	ini.ReadString(section, key, "(none)", buffer, sizeof(buffer));
	return buffer;
}

bool Wide_Name_Is(PhoneEntryType const * entry, char16_t const * name)
{
	char16_t units[sizeof(entry->Name) / 2];
	std::memcpy(units, entry->Name, sizeof(units));
	return std::u16string(units) == name;
}

bool Settings_Are(SerialSettingsType const & s, int port, int irq, int baud, int compression, int error, int dial,
	int init, int wait, char const * waitString)
{
	return s.Port == port && s.IRQ == irq && s.Baud == baud && s.Compression == compression
		&& s.ErrorCorrection == error && s.DialMethod == dial && s.InitStringIndex == init
		&& s.CallWaitStringIndex == wait && std::strcmp(s.CallWaitString, waitString) == 0;
}

void Free_Lists(SessionClass & session)
{
	for (int i = 0; i < session.InitStrings.Count; ++i) {
		::operator delete(session.InitStrings.Items[i]);
	}
	session.InitStrings.Clear();
	for (int i = 0; i < session.PhoneBook.Count; ++i) {
		::operator delete(session.PhoneBook.Items[i]);
	}
	session.PhoneBook.Clear();
}

} // namespace

int main()
{
	SessionClass & session = SessionClass::Instance;
	CCINIClass & ini = CCINIClass::INI_RA2MD;

	RulesClass rules;
	RulesClass::Instance = &rules;
	rules.Money = 10000;
	CCINIClass rulesIni;
	rulesIni.WriteString("Countries", "0", "Americans");
	rulesIni.WriteString("Countries", "1", "Russians");
	CCINIClass::INI_Rules = &rulesIni;
	static Mode first;
	static Mode sixth;
	first.MPModeIndex = 1;
	sixth.MPModeIndex = 6;
	MPGameModeClass::ModeList()->Clear();
	MPGameModeClass::ModeList()->AddItem(&first);
	MPGameModeClass::ModeList()->AddItem(&sixth);
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();

	// The old lists: one init string, a null phone entry and a real one.
	session.InitStrings.AddItem(static_cast<char *>(::operator new(0x29)));
	session.PhoneBook.AddItem(nullptr);
	session.PhoneBook.AddItem(new (::operator new(sizeof(PhoneEntryType))) PhoneEntryType);

	char const * const multi = "MultiPlayer";
	ini.WriteInteger(multi, "PortBase", 1400, 0);
	ini.WriteInteger(multi, "ForcePortBase", 7, 0);
	ini.WriteInteger(multi, "FirewallSettings", 5, 0);
	ini.WriteBool(multi, "SendDelay", true);
	ini.WriteInteger(multi, "PortNumberOverride", 4321, 0);
	ini.WriteInteger(multi, "PhoneIndex", 2, 0);
	ini.WriteInteger(multi, "CheckHeap", 1, 0);
	ini.WriteBool(multi, "WOLLimitResolution", true);
	ini.WriteInteger(multi, "LastNickSlot", 3, 0);
	ini.WriteUnicodeString(multi, "Handle", u"Tester");
	ini.WriteInteger(multi, "Color", 5, 0);
	ini.WriteInteger(multi, "ColorEx", -1, 0);
	ini.WriteString(multi, "Side", "Russians");
	ini.WriteInteger(multi, "SideEx", -1, 0);
	ini.WriteBool(multi, "WOLTaunts", true);
	ini.WriteBool(multi, "LANTaunts", false);
	ini.WriteBool(multi, "WOLScrollText", true);
	ini.WriteBool(multi, "LANScrollText", false);
	ini.WriteInteger(multi, "GameMode", 6, 0);
	ini.WriteInteger("Skirmish", "Credits", 12345, 0);
	ini.WriteInteger("LAN", "Credits", 222, 0);
	ini.WriteInteger("WonlinePref", "Credits", 333, 0);
	char const * const serial = "SerialDefaults";
	ini.WriteString(serial, "ModemName", "MyModem");
	ini.WriteInteger(serial, "Port", 3, 0);
	ini.WriteInteger(serial, "IRQ", 0, 0);
	ini.WriteInteger(serial, "Baud", 9600, 0);
	ini.WriteInteger(serial, "Compression", 1, 0);
	ini.WriteInteger(serial, "ErrorCorrection", 1, 0);
	ini.WriteString(serial, "DialMethod", "p");
	ini.WriteInteger(serial, "InitStringIndex", 5, 0);
	ini.WriteInteger(serial, "CallWaitStringIndex", 2, 0);
	ini.WriteString(serial, "CallWaitString", "*71");
	ini.WriteString("InitStrings", "000", "atz");
	ini.WriteString("InitStrings", "001", "at&f");
	ini.WriteString("PhoneBook", "000", "joe|555-abc|3f8|4|9600|1|2|p|2|1|*70");
	ini.WriteString("PhoneBook", "001", "ann");
	ini.WriteString("PhoneBook", "002", "bob||7f");
	ini.WriteInteger("SyncBug", "Frame", 100, 0);

	session.unknown_30AC = 77;
	Unsorted::RecordingFlag = 0;
	Randomizer::Global.Disabled = true; // the pool's draw gives its minimum
	session.PortSettingsRead = false;
	session.Read_Settings();

	Check("countries first: Russians is country 1", session.Side == 1 && session.idxSide == 1
		&& session.Side2 == -1 && session.idxSide2 == -1);
	Check("ports read: base, forced base, the pool's default (0 + 4096), the firewall's",
		session.unknown_2FF0 == 1400 && session.unknown_2FF4 == 7 && FirewallHelperClass::Instance.PortPool == 0x1000
		&& FirewallHelperClass::Instance.SavedBehavior == 5 && session.PortSettingsRead);
	Check("multiplayer values", session.unknown_2F48 && session.unknown_301C == 4321 && session.PhoneIndex == 2
		&& session.unknown_30D0 == 1 && session.WOLLimitResolution && session.LastNickSlot == 3
		&& std::strcmp(session.Handle, "Tester") == 0 && session.Color == 5 && session.Color2 == -1);
	Check("chat values", session.WOLTaunts && !session.LANTaunts && session.AnimateInternetMessages
		&& !session.AnimateLanMessages);
	Check("the game mode of index 6", session.MPGameMode == &sixth);
	Check("the three option sections", session.Skirmish.Credits == 12345 && session.LAN.Credits == 222
		&& session.WOL.Credits == 333);
	Check("serial defaults: IRQ 0 clears the port, p is pulse, the index overwritten",
		std::strcmp(session.SerialDefaults.ModemName, "MyModem") == 0
		&& Settings_Are(session.SerialDefaults, 0, -1, -1, 1, 1, 1, 0, 2, "*71"));
	Check("init strings upper-cased, the old ones gone", session.InitStrings.Count == 2
		&& std::strcmp(session.InitStrings.Items[0], "ATZ") == 0 && std::strcmp(session.InitStrings.Items[1], "AT&F") == 0);
	Check("three phone entries", session.PhoneBook.Count == 3);
	if (session.PhoneBook.Count == 3) {
		PhoneEntryType const * const joe = session.PhoneBook.Items[0];
		PhoneEntryType const * const ann = session.PhoneBook.Items[1];
		PhoneEntryType const * const bob = session.PhoneBook.Items[2];
		Check("phone: a full line", Wide_Name_Is(joe, u"JOE") && std::strcmp(joe->Number, "555-ABC") == 0
			&& Settings_Are(joe->Settings, 0x3F8, 4, 9600, 1, 2, 1, 2, 1, "*70"));
		Check("phone: a name alone, the defaults", Wide_Name_Is(ann, u"ANN") && ann->Number[0] == 0
			&& Settings_Are(ann->Settings, 0, -1, -1, -1, 0, 0, -1, 3, ""));
		Check("phone: the empty field skipped", Wide_Name_Is(bob, u"BOB") && std::strcmp(bob->Number, "7F") == 0
			&& bob->Settings.Port == 0);
		CCINIClass out;
		session.Write_Settings_To(out);
		Check("phone: written back with the name's first letter", Read(out, "PhoneBook", "000")
			== "J|555-ABC|3f8|4|9600|1|2|P|2|1|*70");
	}
	Check("no sync bug without playback", session.unknown_30AC == 77);

	// Again, playing a recording back: the ports are not read again.
	ini.WriteInteger(multi, "PortBase", 1500, 0);
	ini.WriteInteger(multi, "PortPool", 9000, 0);
	ini.WriteInteger(multi, "FirewallSettings", 9, 0);
	ini.WriteInteger(multi, "GameMode", 9, 0);
	ini.Clear(multi, "Side"); // the side kept as it is: random
	session.Side = -2;
	ini.WriteInteger(serial, "IRQ", 4, 0);
	ini.Clear("InitStrings", nullptr);
	ini.WriteString("SyncBug", "Type", "infantry");
	ini.WriteString("SyncBug", "Coord", "1,2,3");
	ini.WriteInteger("SyncBug", "Target", -16777211, 0); // 0xFF000005
	ini.WriteString("SyncBug", "Cell", "5");
	ini.WriteInteger("SyncBug", "PrintCRC", 300, 0);
	Unsorted::RecordingFlag = 2;
	session.Read_Settings();
	Check("again: the ports kept", session.unknown_2FF0 == 1400 && FirewallHelperClass::Instance.PortPool == 0x1000
		&& FirewallHelperClass::Instance.SavedBehavior == 5);
	Check("again: an unknown mode gives the first", session.MPGameMode == &first);
	Check("again: a random side, idxSide 0", session.Side == -2 && session.idxSide == 0);
	Check("again: serial values kept, no init strings (-1)", Settings_Are(session.SerialDefaults, 3, 4, 9600, 1, 1, 1,
		-1, 2, "*71") && session.InitStrings.Count == 0 && session.PhoneBook.Count == 3);
	Check("sync bug: frame, type, target split", session.unknown_30AC == 100 && session.unknown_30B0 == 0xF
		&& session.unknown_30C4 == 5 && session.unknown_30C8 == -1 && session.PrintCRCFrame == 300);
	Check("sync bug: the cell 5,2 (Coord's y)", session.unknown_30CC == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords.X == 5 && MapClass::InvalidCell.MapCoords.Y == 2);

	// Cell 0,0 leaves the cell alone; an unknown type gives 0.
	session.unknown_30CC = nullptr;
	ini.WriteString("SyncBug", "Cell", "0,0");
	ini.WriteString("SyncBug", "Type", "TERRAIN");
	session.Read_Settings();
	Check("sync bug: cell 0,0 not taken, other types 0", session.unknown_30CC == nullptr && session.unknown_30B0 == 0);

	Free_Lists(session);
	ini.Clear(nullptr, nullptr);
	session.PortSettingsRead = false;
	session.MPGameMode = nullptr;
	session.unknown_30CC = nullptr;
	Unsorted::RecordingFlag = 0;
	Randomizer::Global.Disabled = false;
	MapClass::Instance.Cells.Items = savedCells;
	MPGameModeClass::ModeList()->Clear();
	CCINIClass::INI_Rules = nullptr;
	RulesClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("w22u_b_settings: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
