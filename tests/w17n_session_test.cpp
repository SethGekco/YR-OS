// The session's settings and its helpers, wave 17a network pass: the
// loading progress told to the other players (SessionClass::SetProgress)
// over the serial manager's connection, as a global message and as named
// messages, with its waits; the settings written to an INI object
// (SessionOptionsClass::Write, SessionClass::Write_Settings_To and
// Write_Settings, which writes the game's INI object, CCINIClass::
// INI_RA2MD, to RA2MD.INI through CCINIClass::WriteCCFile, real since wave
// 17b: the test runs it in a directory of its own, w17n_session.d, and
// reads the file back); no computer players
// (GameOptionsType::Clear_AI_Players); the colours taken and drawn and the
// side drawn; a node's picked colour; a tournament game (WOL); a
// multiplayer map's checks (MultiMission); the options read back
// (SessionOptionsClass::Read, with the rules' defaults), the chat settings
// written, the lobby's random sides and colours made (Process_Random_
// Assignments, with and without a game mode). The callback (0x48D080, real
// since wave 19a: seen at its in-game movie question,
// tests/w19l_callbackprobe.h) and Sleep are recorders; the loading screen's progress (0x643C50, real since
// wave 17b) is checked by its effect on ProgressScreenClass::Instance.
// Expected values by hand from the pseudocode; the random draws replayed
// from a captured Randomizer twin.
// VERIFIES 0x69AE90 (SessionClass::SetProgress(int))
// VERIFIES 0x698F90 (SessionOptionsClass::Write(INIClass *, char const *) const)
// VERIFIES 0x6990A0 (SessionClass::Write_Settings())
// VERIFIES 0x69B540 (GameOptionsType::Clear_AI_Players())
// VERIFIES 0x69B600 (SessionClass::Is_Color_Taken(int) const)
// VERIFIES 0x69B670 (SessionClass::Random_Side())
// VERIFIES 0x69B690 (SessionClass::Random_Color() const)
// VERIFIES 0x696F30 (NodeNameType::GetPickedColor() const)
// VERIFIES 0x77D940 (WOL::IsTournamentGame())
// VERIFIES 0x69ADF0 (MultiMission::Is_Random_Map() const)
// VERIFIES 0x69AC30 (MultiMission::Allows_Players(int) const)
// VERIFIES 0x69ACC0 (MultiMission::First_Players() const)
// VERIFIES 0x69AD80 (MultiMission::Set_Digest(char const *))
// VERIFIES 0x69AE10 (MultiMission::Allows_Mode(Wstring const &) const)
// VERIFIES 0x697F10 (SessionOptionsClass::Read(INIClass *, char const *, int, int))
// VERIFIES 0x699450 (SessionClass::Write_Chat_Settings())
// VERIFIES 0x69B8C0 (SessionClass::Process_Random_Assignments())
// VERIFIES 0x69ACD0 (MultiMission::Set_Description(wchar_t const *))
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemconnclass.h"
#include "library/alpha1.h"
#include "library/library.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/sleep.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/progressscreenclass.h"
#include "serial/winmodemclass.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};
unsigned short const Product = 0x1234;

int Callbacks = 0;
std::function<void()> OnCallback;
std::vector<unsigned> Sleeps;
std::function<void()> OnSleep;

void Record_Sleep(unsigned milliseconds)
{
	Sleeps.push_back(milliseconds);
	if (OnSleep) {
		OnSleep();
	}
}

// Runs `write` (Write_Settings or Write_Chat_Settings) in a directory of
// its own and answers what it wrote to RA2MD.INI ("" for no file); the
// game's INI object is emptied after.
std::string Written_RA2MD(void (SessionClass::*write)())
{
	mkdir("w17n_session.d", 0755);
	if (chdir("w17n_session.d") != 0) {
		std::printf("FAIL cannot enter w17n_session.d\n");
		++failures;
		return "";
	}
	std::remove("RA2MD.INI");
	(SessionClass::Instance.*write)();
	std::string text;
	if (std::FILE * const file = std::fopen("RA2MD.INI", "rb")) {
		char buffer[4096];
		std::size_t got;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) != 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	std::remove("RA2MD.INI");
	if (chdir("..") == 0) {
		rmdir("w17n_session.d");
	}
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
	return text;
}

bool Holds(std::string const & text, char const * part)
{
	return text.find(part) != std::string::npos;
}

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[256];
	ini.ReadString(section, key, "(none)", buffer, sizeof(buffer));
	return buffer;
}

int Read_Int(void const * bytes)
{
	int value = 0;
	std::memcpy(&value, bytes, 4);
	return value;
}

// The game over IPX: the global channel's real queue (nothing leaves it),
// this computer's node and Bob's.
struct Lobby
{
	IPXGlobalConnClass Global{8, 4, 0x300, Product, 0x5555};
	NodeNameType Me{};
	NodeNameType Bob{};

	Lobby()
	{
		Global.Init();
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = &Global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		std::memcpy(Me.Name, u"Me", sizeof(u"Me"));
		std::memcpy(Bob.Name, u"Bob", sizeof(u"Bob"));
		IPXAddressClass const a(Net, NodeA, 0);
		IPXAddressClass const b(Net, NodeB, 0);
		std::memcpy(Me.Address, &a, 12);
		std::memcpy(Bob.Address, &b, 12);
		NodeNameType::Array.AddItem(&Me);
		NodeNameType::Array.AddItem(&Bob);
		SessionClass::Instance.Ports[1] = 0x1F91;
	}
	~Lobby()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.SendOverflows = 0;
		NodeNameType::Array.Clear();
		SessionClass::Instance.Ports[1] = 0;
	}

	CommBufferClass::SendEntry const * Sent(int index) const { return Global.Queue->Get_Send(index); }
};

void Set_Share(double done, double whole)
{
	ProgressScreenClass & screen = ProgressScreenClass::Instance;
	screen.field_60 = false; // not running: SetPlayerProgress draws nothing
	screen.hWnd = nullptr;
	screen.LoadManager = nullptr;
	screen.TotalPlayers = 2;
	screen.PlayerProgresses[0] = done;
	screen.MainProgress = whole;
}

void TestProgress()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	// The own progress is ProgressScreenClass::Instance.PlayerProgresses[0]
	// (SetPlayerProgress, real since wave 17b).
	double const & own = ProgressScreenClass::Instance.PlayerProgresses[0];
	SessionClass & session = SessionClass::Instance;
	Set_Share(50.0, 200.0); // a quarter: 25 per cent

	// Armageddon: nothing at all.
	Unsorted::ArmageddonMode = true;
	session.SetProgress(90);
	Check("SetProgress: Armageddon", own == 50.0 && Callbacks == 0);
	Unsorted::ArmageddonMode = false;

	// One node: the own progress raised to 30 per cent (200 x 0.01 x 30 =
	// 60, exact when chopped), nothing sent, no callback.
	NodeNameType me{};
	NodeNameType::Array.AddItem(&me);
	session.GameMode = 3;
	session.SetProgress(30);
	Check("SetProgress: the own progress raised", own == 60.0 && Callbacks == 0);
	session.SetProgress(20);
	Check("SetProgress: not lowered", own == 60.0);
	NodeNameType::Array.Clear();
	Set_Share(50.0, 200.0); // a quarter again

	{
		// A LAN game: a global message of 0x33 bytes (kind 15, the first
		// node's name, the own 25 per cent) needing no acknowledgement.
		Lobby lobby;
		session.SetProgress(10);
		CommBufferClass::SendEntry const * sent = lobby.Sent(0);
		Check("SetProgress: a global message", lobby.Global.Queue->SendQueued == 1 && sent->BufLen == 0x10 + 0x33
			&& sent->Buffer[2] == CommHeaderType::PACKET_DATA_NOACK);
		char const * data = sent->Buffer + 0x10;
		Check("SetProgress: kind, name, percent", Read_Int(data) == 0x0F && std::strcmp(data + 4, "Me") == 0
			&& Read_Int(data + 0x2F) == 25);
		Check("SetProgress: called back twice, not raised", Callbacks == 2 && Sleeps.empty() && own == 50.0);

		// All done (100 per cent): to each other node by name, an
		// acknowledgement asked, to its port.
		lobby.Global.Queue->Init();
		Callbacks = 0;
		Set_Share(200.0, 200.0);
		session.GameMode = 4;
		session.SetProgress(100);
		sent = lobby.Sent(0);
		Check("SetProgress: named", lobby.Global.Queue->SendQueued == 1
			&& sent->Buffer[2] == CommHeaderType::PACKET_DATA_ACK && sent->Port == 0x1F91
			&& Read_Int(sent->Buffer + 0x10 + 0x2F) == 100);
		Check("SetProgress: named, called back twice, not raised", Callbacks == 2 && own == 200.0);

		// More than 5 packets waiting: the game waits (Sleep 20, the
		// messages, the callback) until they are sent.
		lobby.Global.Queue->Init();
		Callbacks = 0;
		Set_Share(50.0, 200.0);
		session.GameMode = 3;
		for (int i = 0; i < 5; ++i) {
			IPXManagerClass::Instance.Send_Global_Message("w", 1, 0, nullptr, 0, 0);
		}
		OnCallback = [&lobby]() {
			if (Callbacks == 2) {
				lobby.Global.Queue->Init();
			}
		};
		session.SetProgress(10);
		Check("SetProgress: the wait", Sleeps == std::vector<unsigned>{20} && Callbacks == 3);
		OnCallback = nullptr;
		Sleeps.clear();
	}

	{
		// A serial game: a 0xFA-byte packet (kind 0x6C, the byte of
		// unknown_28F8, the own percent) through the serial manager.
		NullModemClass & modem = NullModemClass::Instance;
		NullModemConnClass * connection = new NullModemConnClass(8, 8, 0x200, 0x4444);
		connection->Init(0);
		modem.Connection = connection;
		modem.Connected = 1;
		// NullModemClass::Service reads through the serial port object
		// unchecked (FIX NullModemServiceUnready guards it): one with no port.
		WinModemClass * const serialPort = WinModemClass::Instance == nullptr ? new WinModemClass : nullptr;
		if (serialPort != nullptr) {
			WinModemClass::Instance = serialPort;
		}
		NodeNameType me{};
		NodeNameType other{};
		NodeNameType::Array.AddItem(&me);
		NodeNameType::Array.AddItem(&other);
		session.GameMode = 1;
		session.unknown_28F8 = 0x142;
		Callbacks = 0;
		session.SetProgress(10);
		CommBufferClass::SendEntry const * sent = connection->Queue->Get_Send(0);
		Check("SetProgress: serial", connection->Queue->SendQueued == 1 && sent->BufLen == 0x0E + 0xFA);
		char const * data = sent->Buffer + 0x0E;
		Check("SetProgress: serial kind, byte, percent", Read_Int(data) == 0x6C
			&& static_cast<unsigned char>(data[0x18]) == 0x42 && Read_Int(data + 0x19) == 25);
		Check("SetProgress: serial, called back once", Callbacks == 1 && Sleeps.empty());

		// Waiting: Sleep 20 and the serial service until 5 or fewer wait.
		for (int i = 0; i < 5; ++i) {
			modem.Send_Message("w", 1, 0);
		}
		OnSleep = [connection]() { connection->Queue->Init(); };
		Callbacks = 0;
		session.GameMode = 2;
		session.SetProgress(10);
		Check("SetProgress: serial wait", Sleeps == std::vector<unsigned>{20} && Callbacks == 1);
		OnSleep = nullptr;
		Sleeps.clear();

		// Another game mode: nothing sent, the callback.
		connection->Queue->Init();
		Callbacks = 0;
		session.GameMode = 5;
		session.SetProgress(10);
		Check("SetProgress: a skirmish", connection->Queue->SendQueued == 0 && Callbacks == 1);

		if (serialPort != nullptr) {
			WinModemClass::Instance = nullptr;
			delete serialPort;
		}
		modem.Connection = nullptr;
		modem.Connected = 0;
		modem.SendOverflows = 0;
		delete connection;
		NodeNameType::Array.Clear();
		session.unknown_28F8 = 0;
	}
	session.GameMode = 0;
	ScenarioClass::Instance = nullptr;
}

void TestOptions()
{
	SessionOptionsClass options;
	options.MPGameMode = 1;
	options.ScenIndex = 7;
	options.GameSpeed = 2;
	options.Credits = 10000;
	options.UnitCount = 5;
	options.ShortGame = true;
	options.BuildOffAlly = true;
	options.CratesAppear = true;
	options.SlotData[0][0] = 9;
	options.SlotData[1][0] = 1;
	options.SlotData[1][1] = 2;
	options.SlotData[1][2] = 3;
	options.SlotData[7][0] = 7;
	options.SlotData[7][1] = -8;
	options.SlotData[7][2] = 9;
	INIClass ini;
	options.Write(&ini, "LAN");
	Check("SessionOptionsClass::Write: the integers", Read(ini, "LAN", "GameMode") == "1"
		&& Read(ini, "LAN", "ScenIndex") == "7" && Read(ini, "LAN", "GameSpeed") == "2"
		&& Read(ini, "LAN", "Credits") == "10000" && Read(ini, "LAN", "UnitCount") == "5");
	Check("SessionOptionsClass::Write: the flags", Read(ini, "LAN", "ShortGame") == "yes"
		&& Read(ini, "LAN", "SuperWeaponsAllowed") == "yes" && Read(ini, "LAN", "BuildOffAlly") == "yes"
		&& Read(ini, "LAN", "MCVRepacks") == "yes" && Read(ini, "LAN", "CratesAppear") == "yes"); // the constructor's (0x697050)
	Check("SessionOptionsClass::Write: the slots from 1", Read(ini, "LAN", "Slot00") == "(none)"
		&& Read(ini, "LAN", "Slot01") == "1,2,3" && Read(ini, "LAN", "Slot02") == "0,0,0"
		&& Read(ini, "LAN", "Slot07") == "7,-8,9" && ini.GetKeyCount("LAN") == 17);
	Check("SessionOptionsClass::Write: in order", std::strcmp(ini.GetKeyName("LAN", 0), "GameMode") == 0
		&& std::strcmp(ini.GetKeyName("LAN", 9), "CratesAppear") == 0
		&& std::strcmp(ini.GetKeyName("LAN", 10), "Slot01") == 0);
}

void TestSettings()
{
	SessionClass & session = SessionClass::Instance;
	session.PhoneIndex = 2;
	session.WOLLimitResolution = true;
	session.LastNickSlot = 1;
	std::strcpy(session.Handle, "Ada");
	session.Color = 3;
	session.Color2 = -1;
	session.Side = -2;
	session.Side2 = -2;
	session.Skirmish.Credits = 5000;
	session.LAN.GameSpeed = 4;
	session.WOL.UnitCount = 9;
	SerialSettingsType & serial = session.SerialDefaults;
	serial.Port = 0x2F8;
	serial.IRQ = 3;
	serial.Baud = 57600;
	serial.DialMethod = 0;
	serial.InitStringIndex = 1;
	serial.CallWaitStringIndex = 2;
	serial.Compression = 1;
	serial.ErrorCorrection = 1;
	std::strcpy(serial.CallWaitString, "*70");
	std::strcpy(serial.ModemName, "Hayes");
	char atz[] = "ATZ";
	char atf[] = "AT&F";
	session.InitStrings.AddItem(atz);
	session.InitStrings.AddItem(atf);
	PhoneEntryType home;
	std::memcpy(home.Name, "Home", sizeof "Home"); // narrow bytes in the wide name, as Write_Settings prints them
	std::strcpy(home.Number, "555-1234");
	home.Settings.Port = 0x3F8;
	home.Settings.IRQ = 4;
	home.Settings.Baud = 19200;
	home.Settings.Compression = 1;
	home.Settings.DialMethod = 1;
	home.Settings.InitStringIndex = 2;
	home.Settings.CallWaitStringIndex = 3;
	std::strcpy(home.Settings.CallWaitString, "*70");
	PhoneEntryType work;
	std::memcpy(work.Name, "Work", sizeof "Work"); // narrow bytes in the wide name, as Write_Settings prints them
	std::strcpy(work.Number, "9");
	// Past T and P: the executable reads on in the table (the modelled
	// call-wait names: index 5 is TXT_CUSTOM); under FIX
	// DialMethodNameBound no letter.
	work.Settings.DialMethod = 5;
	session.PhoneBook.AddItem(&home);
	session.PhoneBook.AddItem(&work);

	CCINIClass ini;
	ini.WriteString("InitStrings", "009", "old");
	ini.WriteString("SerialDefaults", "Old", "x");
	session.Write_Settings_To(ini);
	Check("Write_Settings: MultiPlayer", Read(ini, "MultiPlayer", "PhoneIndex") == "2"
		&& Read(ini, "MultiPlayer", "WOLLimitResolution") == "yes" && Read(ini, "MultiPlayer", "LastNickSlot") == "1"
		&& Read(ini, "MultiPlayer", "Handle") == "52,65,78," && Read(ini, "MultiPlayer", "Color") == "3"
		&& Read(ini, "MultiPlayer", "ColorEx") == "-1" && Read(ini, "MultiPlayer", "Side") == "<random>"
		&& Read(ini, "MultiPlayer", "SideEx") == "-2" && Read(ini, "MultiPlayer", "GameMode") == "0");
	Check("Write_Settings: the three option sets", Read(ini, "Skirmish", "Credits") == "5000"
		&& Read(ini, "LAN", "GameSpeed") == "4" && Read(ini, "WonlinePref", "UnitCount") == "9");
	Check("Write_Settings: SerialDefaults", Read(ini, "SerialDefaults", "Old") == "(none)"
		&& Read(ini, "SerialDefaults", "CallWaitString") == "*70"
		&& Read(ini, "SerialDefaults", "CallWaitStringIndex") == "2"
		&& Read(ini, "SerialDefaults", "InitStringIndex") == "1" && Read(ini, "SerialDefaults", "DialMethod") == "T"
		&& Read(ini, "SerialDefaults", "Baud") == "57600" && Read(ini, "SerialDefaults", "IRQ") == "3"
		&& Read(ini, "SerialDefaults", "Port") == "2F8h" && Read(ini, "SerialDefaults", "Compression") == "1"
		&& Read(ini, "SerialDefaults", "ErrorCorrection") == "1" && Read(ini, "SerialDefaults", "ModemName") == "Hayes");
	Check("Write_Settings: InitStrings", Read(ini, "InitStrings", "009") == "(none)"
		&& Read(ini, "InitStrings", "000") == "ATZ" && Read(ini, "InitStrings", "001") == "AT&F");
	Check("Write_Settings: PhoneBook", Read(ini, "PhoneBook", "000") == "Home|555-1234|3f8|4|19200|1|0|P|2|3|*70"
		&& Read(ini, "PhoneBook", "001") == (Fixes::Enabled ? "Work|9|0|0|0|0|0||0|0|" : "Work|9|0|0|0|0|0|TXT_CUSTOM|0|0|"));
	Check("Write_Settings: PhoneBook from the last", std::strcmp(ini.GetKeyName("PhoneBook", 0), "001") == 0);

	// The game's own INI object gets the same and is written to RA2MD.INI
	// (no digest: no [Digest] section).
	std::string const written = Written_RA2MD(&SessionClass::Write_Settings);
	Check("Write_Settings: written", Holds(written, "[MultiPlayer]") && Holds(written, "PhoneIndex=2")
		&& Holds(written, "[SerialDefaults]") && Holds(written, "Baud=57600") && Holds(written, "[PhoneBook]")
		&& !Holds(written, "[Digest]"));

	session.InitStrings.Clear();
	session.PhoneBook.Clear();
	session.SerialDefaults = SerialSettingsType();
	session.Handle[0] = '\0';
	session.Skirmish = SessionOptionsClass();
	session.LAN = SessionOptionsClass();
	session.WOL = SessionOptionsClass();
}

void TestColors()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType options;
	options.AIPlayers = 3;
	for (int slot = 0; slot < 8; ++slot) {
		options.AISlots.Countries[slot] = slot;
		options.AISlots.Colors[slot] = slot + 1;
	}
	options.Clear_AI_Players();
	bool cleared = options.AIPlayers == 0;
	for (int slot = 0; slot < 8; ++slot) {
		cleared = cleared && options.AISlots.Countries[slot] == -1 && options.AISlots.Colors[slot] == -1;
	}
	Check("Clear_AI_Players", cleared);

	NodeNameType chosen{};
	chosen.InitialColor = -2;
	chosen.Color = -1;
	Check("GetPickedColor: random, none yet", chosen.GetPickedColor() == -2);
	chosen.Color = 4;
	Check("GetPickedColor: random, drawn", chosen.GetPickedColor() == 4);
	chosen.InitialColor = 1;
	chosen.Color = -1;
	Check("GetPickedColor: chosen", chosen.GetPickedColor() == -1);

	NodeNameType me{};
	me.InitialColor = 3;
	me.Color = 3;
	NodeNameType random{};
	random.InitialColor = -2;
	random.Color = -1;
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&random);
	session.Config.Clear_AI_Players();
	session.Config.AISlots.Colors[6] = 5;
	Check("Is_Color_Taken: a node's", session.Is_Color_Taken(3));
	Check("Is_Color_Taken: a computer's", session.Is_Color_Taken(5));
	Check("Is_Color_Taken: free", !session.Is_Color_Taken(6) && !session.Is_Color_Taken(0));
	// An empty computer slot holds -1: that colour counts as taken.
	Check("Is_Color_Taken: -1, the empty slots'", session.Is_Color_Taken(-1));
	Check("Is_Color_Taken: random never", !session.Is_Color_Taken(-2));

	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(0x1234567u);
	Randomizer twin = scenario.Random;
	Check("Random_Side", SessionClass::Random_Side() == twin.RandomRanged(0, 9)
		&& scenario.Random.Random() == twin.Random());
	// Library Alpha 1 (RockPatch 1.02): NewPlayableCountries widens the
	// draw; a negative count narrows it, to 0 at least.
	Library::Select(Library::Id::Alpha1);
	Library::Alpha1::General.NewPlayableCountries = 5;
	Check("alpha1 Random_Side: 0 to 14", SessionClass::Random_Side() == twin.RandomRanged(0, 14)
		&& scenario.Random.Random() == twin.Random());
	Library::Alpha1::General.NewPlayableCountries = -30;
	Check("alpha1 Random_Side: 0 at least", SessionClass::Random_Side() == twin.RandomRanged(0, 0)
		&& scenario.Random.Random() == twin.Random());
	Library::Alpha1::General.NewPlayableCountries = 2;
	SessionClass::Instance.SetSide(-2, true);
	Check("alpha1 SetSide random: 0 to 11", SessionClass::Instance.Side == twin.RandomRanged(0, 11)
		&& SessionClass::Instance.Side2 == -2 && scenario.Random.Random() == twin.Random());
	Library::Clear();

	// The draws: the first two taken (a node's and a computer's), the
	// answer the first after them that is free.
	Randomizer draws = scenario.Random;
	int seen[16];
	for (int & value : seen) {
		value = draws.RandomRanged(0, 7);
	}
	me.Color = seen[0];
	session.Config.AISlots.Colors[6] = seen[1];
	int index = 2;
	while (index < 15 && (seen[index] == seen[0] || seen[index] == seen[1])) {
		++index;
	}
	Randomizer after = scenario.Random;
	for (int i = 0; i <= index; ++i) {
		after.RandomRanged(0, 7);
	}
	Check("Random_Color: the first free draw", session.Random_Color() == seen[index]);
	Check("Random_Color: as many draws", scenario.Random.Random() == after.Random());

	NodeNameType::Array.Clear();
	session.Config.Clear_AI_Players();
	ScenarioClass::Instance = nullptr;
}

void TestTournament()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	WOL::GameTournament = 1;
	Check("IsTournamentGame: not on the internet", !WOL::IsTournamentGame());
	session.GameMode = 4;
	Check("IsTournamentGame: a tournament", WOL::IsTournamentGame());
	WOL::GameTournament = 0;
	WOL::GameFlags = 0x200;
	Check("IsTournamentGame: no", !WOL::IsTournamentGame());
	WOL::GameFlags = 0x100;
	Check("IsTournamentGame: the flag", WOL::IsTournamentGame());
	WOL::GameFlags = 0;
	session.GameMode = 0;
}

void TestMission()
{
	MultiMission mission;
	std::strcpy(mission.FileName, "RANDMAP.SED");
	Check("Is_Random_Map", mission.Is_Random_Map());
	std::strcpy(mission.FileName, "randmap.sed2");
	Check("Is_Random_Map: another", !mission.Is_Random_Map());

	// No list at all: the executable reads through null (FIX
	// MultiMissionNoPlayers).
	if constexpr (Fixes::Enabled) {
		Check("First_Players: none", mission.First_Players() == 0);
	}
	mission.Players.AddItem(2);
	mission.Players.AddItem(4);
	Check("Allows_Players", mission.Allows_Players(4) && mission.Allows_Players(2) && !mission.Allows_Players(3));
	Check("First_Players", mission.First_Players() == 2);
	mission.Players.AddItem(-1);
	Check("Allows_Players: any", mission.Allows_Players(3));

	// -2: whether the map's file exists.
	char const * const path = "/tmp/w17n_mission_test.map";
	std::remove(path);
	std::strcpy(mission.FileName, path);
	Check("Allows_Players: no file", !mission.Allows_Players(-2));
	if (std::FILE * file = std::fopen(path, "wb")) {
		std::fputs("map", file);
		std::fclose(file);
	}
	Check("Allows_Players: the file", mission.Allows_Players(-2));
	std::remove(path);

	mission.Set_Digest("abc");
	Check("Set_Digest", std::strcmp(mission.Digest, "abc") == 0);
	mission.Set_Digest("0123456789012345678901234567890123456789");
	Check("Set_Digest: 31 characters", std::strcmp(mission.Digest, "0123456789012345678901234567890") == 0);
	mission.Set_Digest(nullptr);
	Check("Set_Digest: none", std::strcmp(mission.Digest, "No Digest") == 0);

	for (WideChar & c : mission.Description) {
		c = u'#';
	}
	mission.Set_Description(u"Hill");
	bool padded = std::u16string(mission.Description) == u"Hill";
	for (int i = 4; i < 0x2C; ++i) {
		padded = padded && mission.Description[i] == 0;
	}
	Check("Set_Description: padded", padded);
	std::u16string const longText(60, u'L');
	mission.Set_Description(longText.c_str());
	Check("Set_Description: 43 characters", std::u16string(mission.Description) == longText.substr(0, 43));
	// No string table loaded: its fatal text, whole (56 characters: the
	// executable's wcscpy runs on into FileName); under FIX
	// MultiMissionDescriptionBound cut at the field's end.
	mission.Set_Description(nullptr);
	Check("Set_Description: the string table's", std::u16string(mission.Description)
		== std::u16string(StringTable::FatalText).substr(0, Fixes::Enabled ? 43 : std::u16string::npos));

	Check("Allows_Mode: standard only", mission.Allows_Mode(Wstring("standard"))
		&& !mission.Allows_Mode(Wstring("Standard")) && !mission.Allows_Mode(Wstring("unholy")));
	// The vector's own growth takes raw storage (as the executable's
	// does): the modes are given a block of constructed strings instead.
	Wstring modes[2] = {Wstring("meat"), Wstring("unholy")};
	mission.Modes.Items = modes;
	mission.Modes.Capacity = 2;
	mission.Modes.Count = 2;
	Check("Allows_Mode: listed", mission.Allows_Mode(Wstring("unholy")) && mission.Allows_Mode(Wstring("meat"))
		&& !mission.Allows_Mode(Wstring("standard")));
	mission.Modes.Items = nullptr;
	mission.Modes.Capacity = 0;
	mission.Modes.Count = 0;
}

// A game mode with every abstract slot answered; its random sides fixed.
struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 4; }
	int RandomAICountryIndex() override { return 7; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

bool Same(SessionOptionsClass const & a, SessionOptionsClass const & b)
{
	bool same = a.MPGameMode == b.MPGameMode && a.ScenIndex == b.ScenIndex && a.GameSpeed == b.GameSpeed
		&& a.Credits == b.Credits && a.UnitCount == b.UnitCount && a.ShortGame == b.ShortGame
		&& a.SuperWeaponsAllowed == b.SuperWeaponsAllowed && a.BuildOffAlly == b.BuildOffAlly
		&& a.MCVRepacks == b.MCVRepacks && a.CratesAppear == b.CratesAppear;
	for (int slot = 1; slot < 8; ++slot) {
		for (int i = 0; i < 3; ++i) {
			same = same && a.SlotData[slot][i] == b.SlotData[slot][i];
		}
	}
	return same;
}

void TestRead()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.GameSpeed = 4;
	rules.Money = 7777;
	rules.UnitCount = 11;
	rules.ShortGame = false;
	rules.SuperWeaponsAllowed = true;
	rules.BuildOffAlly = false;
	rules.MCVRedeploys = true;
	rules.Crates = false;
	MPGameModeClass::ModeList()->Clear();
	static Mode first;
	static Mode second;
	first.MPModeIndex = 5;
	second.MPModeIndex = 6;
	MPGameModeClass::ModeList()->AddItem(&first);
	MPGameModeClass::ModeList()->AddItem(&second);

	INIClass ini;
	ini.WriteString("LAN", "GameSpeed", "3");
	ini.WriteString("LAN", "ShortGame", "yes");
	ini.WriteString("LAN", "Slot01", "4,5,6");
	ini.WriteString("LAN", "Slot03", "9");
	ini.WriteString("LAN", "Slot00", "8,8,8");
	SessionOptionsClass options;
	options.SlotData[0][0] = 77;
	options.Read(&ini, "LAN", 1, 6);
	Check("SessionOptionsClass::Read: the first mode's index", options.MPGameMode == 5 && options.ScenIndex == 0);
	Check("SessionOptionsClass::Read: the rules' defaults", options.GameSpeed == 3 && options.Credits == 7777
		&& options.UnitCount == 11 && options.ShortGame && options.SuperWeaponsAllowed && !options.BuildOffAlly
		&& options.MCVRepacks && !options.CratesAppear);
	Check("SessionOptionsClass::Read: slot 1", options.SlotData[1][0] == 4 && options.SlotData[1][1] == 5
		&& options.SlotData[1][2] == 6);
	Check("SessionOptionsClass::Read: the defaults of the others", options.SlotData[2][0] == 1
		&& options.SlotData[2][1] == -2 && options.SlotData[2][2] == -2 && options.SlotData[3][0] == 9
		&& options.SlotData[3][1] == -2 && options.SlotData[7][0] == 1 && options.SlotData[7][2] == -2);
	Check("SessionOptionsClass::Read: not slot 0", options.SlotData[0][0] == 77);
	ini.WriteString("Skirmish", "Slot02", "1,1,1");
	SessionOptionsClass slots;
	slots.Read(&ini, "Skirmish", 3, 6);
	Check("SessionOptionsClass::Read: the first slot's default", slots.SlotData[1][0] == 6 && slots.SlotData[2][0] == 1
		&& slots.SlotData[4][0] == 3);

	// Written and read back alike.
	options.MPGameMode = 2;
	options.ScenIndex = 12;
	options.SlotData[5][1] = 3;
	INIClass other;
	options.Write(&other, "WonlinePref");
	SessionOptionsClass back;
	back.Read(&other, "WonlinePref", 0, 0);
	Check("SessionOptionsClass::Read: what Write wrote", Same(options, back));

	// No game mode: the executable reads the first mode through null
	// (FIX SessionOptionsNoMode, which takes GameMode 0): only under Fixes.
	MPGameModeClass::ModeList()->Clear();
	if constexpr (Fixes::Enabled) {
		INIClass empty;
		SessionOptionsClass none;
		none.MPGameMode = 9;
		none.Read(&empty, "LAN", 2, 2);
		Check("SessionOptionsClass::Read: no game mode", none.MPGameMode == 0 && none.SlotData[1][0] == 2);
	}
	RulesClass::Instance = nullptr;
}

void TestChat()
{
	SessionClass & session = SessionClass::Instance;
	session.WOLTaunts = true;
	session.LANTaunts = false;
	session.AnimateInternetMessages = false;
	session.AnimateLanMessages = true;
	CCINIClass ini;
	session.Write_Chat_Settings_To(ini);
	Check("Write_Chat_Settings: the values", Read(ini, "MultiPlayer", "WOLTaunts") == "yes"
		&& Read(ini, "MultiPlayer", "LANTaunts") == "no" && Read(ini, "MultiPlayer", "WOLScrollText") == "no"
		&& Read(ini, "MultiPlayer", "LANScrollText") == "yes" && ini.GetKeyCount("MultiPlayer") == 4);
	Check("Write_Chat_Settings: in order", std::strcmp(ini.GetKeyName("MultiPlayer", 0), "WOLTaunts") == 0
		&& std::strcmp(ini.GetKeyName("MultiPlayer", 1), "LANTaunts") == 0
		&& std::strcmp(ini.GetKeyName("MultiPlayer", 2), "WOLScrollText") == 0
		&& std::strcmp(ini.GetKeyName("MultiPlayer", 3), "LANScrollText") == 0);
	std::string const written = Written_RA2MD(&SessionClass::Write_Chat_Settings);
	Check("Write_Chat_Settings: written", Holds(written, "[MultiPlayer]") && Holds(written, "WOLTaunts=yes")
		&& Holds(written, "LANScrollText=yes") && !Holds(written, "[Digest]"));
	session.WOLTaunts = false;
	session.AnimateLanMessages = false;
}

// The next draw 0 to 7 of `twin` that `taken` does not hold.
int Free_Draw(Randomizer & twin, std::set<int> const & taken)
{
	for (;;) {
		int const value = twin.RandomRanged(0, 7);
		if (taken.count(value) == 0) {
			return value;
		}
	}
}

void TestRandomAssignments()
{
	SessionClass & session = SessionClass::Instance;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(0x2468ACEu);
	Randomizer twin = scenario.Random;

	// Without a game mode: the generator draws everything.
	NodeNameType a{};
	a.InitialCountry = -2;
	a.Country = -1;
	a.InitialColor = -2;
	a.Color = -1;
	NodeNameType b{};
	b.Country = -3;
	b.InitialCountry = 5;
	b.Color = 2;
	b.InitialColor = 2;
	NodeNameType c{};
	c.InitialCountry = 2;
	c.Country = 2;
	c.InitialColor = 1;
	c.Color = 1;
	NodeNameType::Array.AddItem(&a);
	NodeNameType::Array.AddItem(&b);
	NodeNameType::Array.AddItem(&c);
	session.MPGameMode = nullptr;
	session.Config.Clear_AI_Players();
	session.Config.AISlots.Countries[0] = -2;
	session.Config.AISlots.Colors[0] = -2;
	session.Config.AISlots.Countries[1] = 3;
	session.Config.AISlots.Colors[1] = -2;
	session.PlayerColor = 99;
	session.Process_Random_Assignments();

	// a's colour is drawn while b (not reached yet) holds 2 and c 1; the
	// computers' while a's, b's 8 and c's 1 are taken, slot 1's also slot 0's.
	int const aCountry = twin.RandomRanged(0, 9);
	int const aColor = Free_Draw(twin, {1, 2});
	int const country0 = twin.RandomRanged(0, 9);
	int const color0 = Free_Draw(twin, {aColor, 8, 1});
	int const color1 = Free_Draw(twin, {aColor, 8, 1, color0});
	Check("Process_Random_Assignments: a random player", a.Country == aCountry && a.InitialCountry == -1
		&& a.Color == aColor && a.InitialColor == -1);
	Check("Process_Random_Assignments: an observer", b.Country == -3 && b.InitialCountry == -1 && b.Color == 8
		&& b.InitialColor == -1);
	Check("Process_Random_Assignments: a chosen player", c.Country == 2 && c.InitialCountry == 2 && c.Color == 1
		&& c.InitialColor == 1);
	Check("Process_Random_Assignments: the first's colour", session.PlayerColor == aColor);
	Check("Process_Random_Assignments: the computers", session.Config.AISlots.Countries[0] == country0
		&& session.Config.AISlots.Colors[0] == color0 && session.Config.AISlots.Countries[1] == 3
		&& session.Config.AISlots.Colors[1] == color1 && session.Config.AISlots.Countries[2] == -1
		&& session.Config.AISlots.Colors[7] == -1);
	Check("Process_Random_Assignments: as many draws", scenario.Random.Random() == twin.Random());

	// With a game mode: its sides, no draws for chosen colours.
	static Mode mode;
	session.MPGameMode = &mode;
	a.InitialCountry = -2;
	a.Country = -1;
	a.InitialColor = 4;
	a.Color = 4;
	b.InitialCountry = -3;
	b.Country = 0;
	b.InitialColor = -2;
	b.Color = -1;
	c.InitialCountry = -2;
	c.Country = 0;
	session.Config.Clear_AI_Players();
	session.Config.AISlots.Countries[2] = -2;
	session.Config.AISlots.Colors[2] = 5;
	twin = scenario.Random;
	session.Process_Random_Assignments();
	Check("Process_Random_Assignments: the mode's sides", a.Country == 4 && a.InitialCountry == -1 && a.Color == 4
		&& c.Country == 4 && session.Config.AISlots.Countries[2] == 7 && session.Config.AISlots.Colors[2] == 5);
	Check("Process_Random_Assignments: an observer by its first side", b.Country == -3 && b.Color == 8);
	Check("Process_Random_Assignments: nothing drawn", scenario.Random.Random() == twin.Random()
		&& session.PlayerColor == 4);

	NodeNameType::Array.Clear();
	session.MPGameMode = nullptr;
	session.Config.Clear_AI_Players();
	session.PlayerColor = 0;
	ScenarioClass::Instance = nullptr;
}

} // namespace

int main()
{
	Platform::SleepHandler = Record_Sleep;
	// Game::CallBack (real since wave 19a) also services the global channel
	// in GameMode 3 and 4 (Game::Service_Global_Channel, 0x48D1E0, real
	// since wave 19a; with the IPX manager idle it only pumps).
	CallBackProbe::Probe callback{[]() {
		++Callbacks;
		if (OnCallback) {
			OnCallback();
		}
	}};
	TestProgress();
	TestOptions();
	TestSettings();
	TestColors();
	TestTournament();
	TestMission();
	TestRead();
	TestChat();
	TestRandomAssignments();
	Platform::SleepHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
