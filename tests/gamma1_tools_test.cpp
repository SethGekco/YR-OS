// Library Gamma 1 (Ares 0.1), part p: the user interface changes and
// tools of the release manual (start-up switches, the debug log,
// except.txt's name, bitmap screenshots, the hotkeys, the resolutions,
// lone skirmish and ares.ini's [Graphics.Advanced]).
#include "w10a_world.h"
#include "aitrigger/aitriggertypeclass.h"
#include "command/commandclass.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "text/stringtable.h"
#include "platform/ddrawmode.h"
#include "runtime/debuglog.h"
#include "session/sessionclass.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::string Read(char const * name)
{
	std::ifstream in(name, std::ios::binary);
	std::stringstream text;
	text << in.rdbuf();
	return text.str();
}

void Write(char const * name, std::string const & text)
{
	std::ofstream out(name, std::ios::binary);
	out << text;
}

unsigned Word(std::string const & data, std::size_t at)
{
	return static_cast<unsigned char>(data[at]) | (static_cast<unsigned char>(data[at + 1]) << 8);
}

int Long(std::string const & data, std::size_t at)
{
	return static_cast<int>(Word(data, at) | (Word(data, at + 2) << 16));
}

void TestSwitches()
{
	char const * const argv[] = {"gamemd.exe", "-nologo", "-Debug", "-SPEEDCONTROL"};
	Library::Clear();
	Library::Gamma1::Set_Stamp("20261213-101500");
	Library::Gamma1::Start_Up(4, argv);
	Check("gamemd: the logo plays", !Library::Gamma1::Skip_Logo());
	Check("gamemd: no log", !Library::Gamma1::Logging() && Debug::LogSink == nullptr);
	Check("gamemd: no notice", Library::Gamma1::Start_Notice() == nullptr);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Set_Stamp("20261213-101500");
	Library::Gamma1::Start_Up(4, argv);
	Check("-NOLOGO in any case", Library::Gamma1::Skip_Logo());
	Check("the start-up notice", Library::Gamma1::Start_Notice() != nullptr);
	Check("-DEBUG opens the log", Library::Gamma1::Logging() && Debug::LogSink != nullptr);
	Check("in the Debug folder, stamped", Library::Gamma1::Log_Name() != nullptr
		&& std::string(Library::Gamma1::Log_Name()) == "Debug/debug.20261213-101500.log");
	Debug::Log("g1 line %d\n", 7);
	Library::Gamma1::Close_Log();
	Check("the game's prints written", Read("Debug/debug.20261213-101500.log") == "g1 line 7\n");
	Check("closed", Debug::LogSink == nullptr && !Library::Gamma1::Logging());

	char const * const plain[] = {"gamemd.exe"};
	Library::Gamma1::Start_Up(1, plain);
	Check("no switches: the logo plays", !Library::Gamma1::Skip_Logo() && !Library::Gamma1::Logging());
	Library::Clear();
}

void TestLogToggleAndDump()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Set_Stamp("20261213-101600");
	AITriggerTypeClass & trigger = *new AITriggerTypeClass("G1TRIG"); // kept: registered
	trigger.Weight_Current = 42.5;
	trigger.Weight_Minimum = 10.0;
	trigger.Weight_Maximum = 60.0;
	Library::Gamma1::Dump_Types();
	Check("no dump without the log", !Library::Gamma1::Logging());
	Library::Gamma1::Toggle_Log();
	Check("the hotkey opens the log", Library::Gamma1::Logging());
	Library::Gamma1::Dump_Types();
	Library::Gamma1::Toggle_Log();
	Check("and closes it", !Library::Gamma1::Logging());
	std::string const log = Read("Debug/debug.20261213-101600.log");
	Check("the trigger's weights dumped", log.find("G1TRIG") != std::string::npos
		&& log.find("42.50, 10.00, 60.00") != std::string::npos);
	Check("the type counts", log.find("AITriggerTypes: ") != std::string::npos);

	// A log another tool installed is left alone.
	auto const other = [](char const *) {};
	Debug::LogSink = other;
	Check("another log kept", !Library::Gamma1::Open_Log() && Debug::LogSink == other);
	Debug::LogSink = nullptr;
	Library::Clear();
}

void TestNames()
{
	Library::Clear();
	Library::Gamma1::Set_Stamp("20261213-101700");
	Check("gamemd: except.txt", std::string(Library::Gamma1::Except_Name("except.txt")) == "except.txt");
	char name[0x40] = "x";
	Check("gamemd: PCX screenshots", !Library::Gamma1::Screenshot_Name(name, sizeof name, 3));
	Check("gamemd: the modes as set", !Library::Gamma1::Hi_Res_Modes() && !Library::Gamma1::Lone_Skirmish());
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Set_Stamp("20261213-101700");
	Check("except.txt stamped", std::string(Library::Gamma1::Except_Name("except.txt")) == "except.20261213-101700.txt");
	Check("BMP screenshots", Library::Gamma1::Screenshot_Name(name, sizeof name, 3) && std::string(name) == "SCRN0003.bmp");
	Check("high resolutions, lone skirmish", Library::Gamma1::Hi_Res_Modes() && Library::Gamma1::Lone_Skirmish());
	Library::Gamma1::Snapshot_Name(name, sizeof name);
	Check("a YRM snapshot", std::string(name) == "snapshot.20261213-101700.yrm");
	Library::Clear();
}

void TestScreenshot()
{
	// 3 x 2 pixels of 16 bits: lines of 6 bytes padded to 8.
	std::vector<unsigned short> pixels = {0xF800, 0x07E0, 0x001F, 0x1234, 0xFFFF, 0x0000};
	BSurface surface(3, 2, 2, pixels.data());
	Library::Clear();
	{
		RawFileClass file("g1shot.bmp");
		Check("gamemd: no BMP", !Library::Gamma1::Write_Screenshot(&file, &surface));
	}
	Library::Select(Library::Id::Gamma1);
	{
		RawFileClass file("g1shot.bmp");
		Check("written", Library::Gamma1::Write_Screenshot(&file, &surface));
	}
	std::string const data = Read("g1shot.bmp");
	Check("a BMP", data.size() == 14 + 40 + 12 + 16 && data[0] == 'B' && data[1] == 'M');
	if (data.size() == 14 + 40 + 12 + 16) {
		CheckIs("its size", Long(data, 2), 14 + 40 + 12 + 16);
		CheckIs("the pixels' offset", Long(data, 10), 66);
		CheckIs("the width", Long(data, 18), 3);
		CheckIs("lines top first", Long(data, 22), -2);
		CheckIs("16 bits", static_cast<int>(Word(data, 28)), 16);
		CheckIs("bit fields", Long(data, 30), 3);
		CheckIs("the red mask", Long(data, 54), (0xFF >> Drawing::RedShiftRight) << Drawing::RedShiftLeft & 0xFFFF);
		CheckIs("the first pixel", static_cast<int>(Word(data, 66)), 0xF800);
		CheckIs("the second line", static_cast<int>(Word(data, 74)), 0x1234);
		CheckIs("padding", static_cast<int>(Word(data, 72)), 0);
	}
	Library::Clear();
}

void TestCommands()
{
	World world;
	Library::Clear();
	int const before = CommandClass::Array.Count;
	Library::Gamma1::Add_Commands();
	Check("gamemd: no commands", CommandClass::Array.Count == before);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Add_Commands();
	Check("four commands", CommandClass::Array.Count == before + 4);
	bool named = CommandClass::Array.Count == before + 4;
	char const * const names[] = {"AresMapSnapshot", "AresDebugLog", "AresDumpTypes", "AresAIControl"};
	for (int i = 0; named && i < 4; ++i) {
		named = std::strcmp(CommandClass::Array.Items[before + i]->GetName(), names[i]) == 0
			&& CommandClass::Array.Items[before + i]->GetUIName() != nullptr;
	}
	Check("their names", named);
	while (CommandClass::Array.Count > before) {
		CommandClass * const command = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete command;
	}

	// AI Assume Control: the player's house becomes the computer's, not in
	// a network game.
	HouseTypeClass & land = *new HouseTypeClass("G1TOLAND"); // kept
	// The handicap Become_Computer assigns reads the team delays.
	for (int difficulty = 0; difficulty < 3; ++difficulty) {
		world.Rules.TeamDelays.AddItem(0);
	}
	// Become_Computer copies TXT_COMPUTER into the 21-unit UIName, in the
	// executable unbounded (on into ColorSchemeIndex and what follows): a
	// table with a text that fits, not the longer MISSING text.
	CSFLabel * const savedLabels = StringTable::Labels;
	WideChar ** const savedValues = StringTable::Values;
	char ** const savedExtra = StringTable::ExtraValues;
	int const savedLabelCount = StringTable::LabelCount;
	int const savedValueCount = StringTable::ValueCount;
	bool const savedLoaded = StringTable::IsLoaded;
	CSFLabel label{};
	std::strcpy(label.Name, "TXT_COMPUTER");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	WideChar computer[] = u"Computer";
	WideChar * values[1] = {computer};
	char * extra[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::Values = values;
	StringTable::ExtraValues = extra;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;
	auto house = std::make_unique<HouseClass>();
	house->Type = &land;
	house->AIDifficulty = 0;
	house->IsHumanPlayer = true;
	house->IsInPlayerControl = true;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	int const oldMode = SessionClass::Instance.GameMode;
	HouseClass::CurrentPlayer = house.get();
	SessionClass::Instance.GameMode = 3;
	Library::Gamma1::Assume_Control();
	Check("not in a network game", house->IsHumanPlayer && house->IsInPlayerControl);
	SessionClass::Instance.GameMode = 5;
	Library::Gamma1::Assume_Control();
	Check("the computer takes over", !house->IsHumanPlayer && !house->IsInPlayerControl);
	SessionClass::Instance.GameMode = oldMode;
	HouseClass::CurrentPlayer = oldPlayer;
	StringTable::Labels = savedLabels;
	StringTable::Values = savedValues;
	StringTable::ExtraValues = savedExtra;
	StringTable::LabelCount = savedLabelCount;
	StringTable::ValueCount = savedValueCount;
	StringTable::IsLoaded = savedLoaded;
	Library::Clear();
}

void TestGraphics()
{
	Write("ares.ini", "[Graphics.Advanced]\nDirectX.Force=emulation\nSurface.Composite.Memory=System\n"
		"Surface.Sidebar.Force3D=true\n");
	char const * const argv[] = {"gamemd.exe"};
	Library::Clear();
	Library::Gamma1::Start_Up(1, argv);
	Check("gamemd: DirectDraw as it is", Platform::DirectDrawDriver == 0);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Start_Up(1, argv);
	Check("DirectX.Force=emulation", Platform::DirectDrawDriver == 2);
	Write("ares.ini", "[Graphics.Advanced]\nDirectX.Force=HARDWARE\n");
	Library::Gamma1::Start_Up(1, argv);
	Check("DirectX.Force=hardware", Platform::DirectDrawDriver == 1);
	if constexpr (Fixes::Enabled) {
		// Without a DirectDraw object a surface is made empty (FIX
		// DSurfaceNoDirectDraw): only the replacing is seen.
		Write("ares.ini", "[Graphics.Advanced]\nSurface.Hidden.Memory=System\n");
		Library::Gamma1::Start_Up(1, argv);
		Surface * const oldHidden = DSurface::Hidden;
		Surface * const oldComposite = DSurface::Composite;
		DSurface::Hidden = nullptr;
		DSurface::Composite = nullptr;
		RectangleStruct const hidden{0, 0, 64, 48};
		RectangleStruct const empty{0, 0, 0, 0};
		Library::Gamma1::Advanced_Surfaces(&hidden, &empty, &empty, &empty);
		Check("the named surface made again", DSurface::Hidden != nullptr && DSurface::Hidden->GetWidth() == 64
			&& DSurface::Hidden->GetHeight() == 48);
		Check("the others left", DSurface::Composite == nullptr);
		delete DSurface::Hidden;
		DSurface::Hidden = oldHidden;
		DSurface::Composite = oldComposite;
	}
	Library::Clear();
	Check("reset", Platform::DirectDrawDriver == 0);
	std::filesystem::remove("ares.ini");
}

} // namespace

int main()
{
	std::filesystem::path const before = std::filesystem::current_path();
	std::filesystem::path const dir = std::filesystem::temp_directory_path() / "openyr_gamma1_tools_test";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	std::filesystem::current_path(dir);
	TestSwitches();
	TestLogToggleAndDump();
	TestNames();
	TestScreenshot();
	TestCommands();
	TestGraphics();
	std::filesystem::current_path(before);
	std::filesystem::remove_all(dir);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
