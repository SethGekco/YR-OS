// Wave 26, batch B07: the small members of the upper range (slave and
// spawn managers, the hills' undo list, PCX, the stubs, the automation
// server's removal, the subtitle parser, themes, script actions, tubes and
// OwnerDraw's getters). Expected values by hand; the script action table
// from the executable's byte and jump tables (a small Python model read
// 0x723E00 and 0x723DB0 and decoded each case's `mov eax, imm32`).

#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "mapseed/rmgcells.h"
#include "movie/moviesubtitles.h"
#include "platform/registry.h"
#include "platform/serverregistration.h"
#include "runtime/straw.h"
#include "runtime/upperstubs.h"
#include "runtime/uppervectors.h"
#include "shell/mainwindow.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "team/scripttypeclass.h"
#include "theme/themeclass.h"
#include "tube/tubeclass.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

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

// VERIFIES 0x723D20
void TestArgumentKind()
{
	int const expected[0x3C] = {
		0x0F, 0x09, 0x00, 0x09, 0x13, 0x0A, 0x0A, 0x00, 0x25, 0x00, 0x00, 0x12, 0x16, 0x0A, 0x00, 0x09,
		0x09, 0x14, 0x0C, 0x00, 0x0D, 0x00, 0x00, 0x00, 0x04, 0x03, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00,
		0x0A, 0x00, 0x20, 0x00, 0x00, 0x00, 0x16, 0x1D, 0x1D, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x24, 0x24,
		0x00, 0x00, 0x0A, 0x29, 0x2A, 0x00, 0x00, 0x00, 0x24, 0x0F, 0x24, 0x09,
	};
	bool all = true;
	for (int action = 0; action < 0x3C; ++action) {
		all = all && ScriptActionNode::ArgumentKind(action) == expected[action];
	}
	Check("script: every action's argument kind", all);
	Check("script: above 0x3B", ScriptActionNode::ArgumentKind(0x3C) == 0);
	Check("script: negative (unsigned compare)", ScriptActionNode::ArgumentKind(-1) == 0);
}

// VERIFIES 0x6BA680
// VERIFIES 0x6E0030
// VERIFIES 0x6E0040
void TestStubs()
{
	Check("stubs: False3", !UpperStubs::False3(1, 2, 3));
	Check("stubs: True4", UpperStubs::True4(1, 2, 3, 4));
}

// VERIFIES 0x6B9370
void TestWarmColor()
{
	// A 5-6-5 display: red 11 left 3 right, green 5 left 2 right, blue 0
	// left 3 right.
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	// red 100 -> green 100; green 120 -> red 180; blue 200 -> 50.
	unsigned const expected = (180u >> 3 << 11) | (100u >> 2 << 5) | (50u >> 3);
	Check("pcx: warm colour", PCX::Warm_Color(100, 120, 200) == expected);
	// Green 200 * 15 / 10 = 300: held to 255.
	Check("pcx: warm red held", PCX::Warm_Color(0, 200, 0) == (255u >> 3 << 11));
	// Blue -5 / 4 toward zero is -1: its sign bits stay.
	Drawing::BlueShiftRight = 0;
	Check("pcx: negative blue", PCX::Warm_Color(0, 0, -5) == static_cast<unsigned>(-1));
	Drawing::RedShiftLeft = Drawing::RedShiftRight = Drawing::GreenShiftLeft = Drawing::GreenShiftRight = 0;
	Drawing::BlueShiftLeft = Drawing::BlueShiftRight = 0;
}

// VERIFIES 0x720440
void TestThemeConstruct()
{
	ThemeControl theme{};
	std::memset(&theme, 0x55, sizeof(theme));
	theme.Construct();
	Check("theme: fields", theme.Scenario == 0 && theme.Length == 0.0f && theme.Normal && !theme.Repeat && !theme.Exists
		&& theme.Side == -1);
	Check("theme: strings emptied, the rest left", theme.ID[0] == 0 && theme.ID[1] == 0x55 && theme.Sound[0] == 0
		&& theme.UIName[0] == 0 && theme.UIName[1] == 0x5555);
}

// VERIFIES 0x72A9D0
// VERIFIES 0x72AFE0
// VERIFIES 0x72B000
// VERIFIES 0x72B020
void TestOwnerDrawGetters()
{
	Point2D to{1, 2};
	Point2D const from{-7, 9};
	OwnerDraw::AssignPoint(&to, &from);
	Check("ownerdraw: point copied", to.X == -7 && to.Y == 9);
	BytePalette dialog;
	BytePalette yellow;
	BytePalette neutral;
	OwnerDraw::DialogPalette = &dialog;
	OwnerDraw::DialogYPalette = &yellow;
	OwnerDraw::DialogNPalette = &neutral;
	Check("ownerdraw: palettes", OwnerDraw::GetDialogPalette() == &dialog && OwnerDraw::GetDialogYPalette() == &yellow
		&& OwnerDraw::GetDialogNPalette() == &neutral);
	OwnerDraw::DialogPalette = nullptr;
	OwnerDraw::DialogYPalette = nullptr;
	OwnerDraw::DialogNPalette = nullptr;
}

// VERIFIES 0x6B0750
// VERIFIES 0x6B0A90
// VERIFIES 0x6B10D0
void TestSlaveManager()
{
	SlaveManagerClass manager;
	Unsorted::CurrentFrame = 345;
	manager.SetState(SlaveManagerClass::Ready);
	Check("slaves: Ready scans now", manager.State == 0 && manager.LastScanFrame == 345);
	manager.SetState(SlaveManagerClass::Working);
	Check("slaves: other states plan no scan", manager.State == 4 && manager.LastScanFrame == 0x7FFFFFFF);

	// A node without a slave (the slave is not needed for the rest).
	auto * const node = new SlaveControl;
	node->State = SlaveControl::Harvesting;
	node->RespawnTimer.StartTime = -1;
	node->RespawnTimer.Clock = 77;
	manager.SlaveNodes.AddItem(node);
	manager.RegenRate = 450;
	manager.KillNode(0);
	Check("slaves: node dead", node->Slave == nullptr && node->State == SlaveControl::Dead
		&& node->RespawnTimer.StartTime == 345 && node->RespawnTimer.TimeLeft == 450 && node->RespawnTimer.Clock == 77);

	// No owner: the zero cell.
	CellStruct result{5, 6};
	CellStruct * const answer = manager.HomeCellNorth(&result);
	Check("slaves: no owner, no cell", answer == &result && result.X == static_cast<short>(InitialValues::g_b0b5b8)
		&& result.Y == static_cast<short>(InitialValues::g_b0b5ba));
	Unsorted::CurrentFrame = 0;
	// The manager's destructor frees the node.
}

// VERIFIES 0x6B6FA0
void TestSpawnManagerLoading()
{
	SpawnManagerClass manager;
	manager.UpdateTimer = CDTimerClass{7, 8, 9};
	manager.SpawnTimer = CDTimerClass{1, 2, 3};
	manager.SpawnedNodes.CapacityIncrement = 3;
	Unsorted::CurrentFrame = 812;
	manager.ConstructLoading();
	Check("spawn: timers started now", manager.UpdateTimer.StartTime == 812 && manager.UpdateTimer.TimeLeft == 0
		&& manager.SpawnTimer.StartTime == 812 && manager.SpawnTimer.TimeLeft == 0);
	Check("spawn: empty vector", manager.SpawnedNodes.Count == 0 && manager.SpawnedNodes.Items == nullptr
		&& manager.SpawnedNodes.Capacity == 0 && manager.SpawnedNodes.CapacityIncrement == 10);
	Check("spawn: not listed", SpawnManagerClass::Array.FindItemIndex(&manager) == -1);
	Unsorted::CurrentFrame = 0;
}

// VERIFIES 0x6B2430
// VERIFIES 0x6B24A0
void TestCornerUndo()
{
	RMGCornerStruct grid[6] = {};
	RMG::Corners = grid;
	RMG::CornerColumns = 3;
	RMG::CornerRows = 2;
	grid[5].Height = 30;
	grid[1].Height = 15;
	RMG::RememberCorner(Point2D{2, 1}, 30);
	RMG::RememberCorner(Point2D{1, 0}, 15);
	Check("hills: listed", RMG::CornerUndo.Count == 2 && RMG::CornerUndo.Items[1].unknown_00 == 1
		&& RMG::CornerUndo.Items[1].unknown_04 == 0 && RMG::CornerUndo.Items[1].unknown_08 == 15);
	grid[5].Height = 45;
	grid[1].Height = 0;
	// The same corner twice: the earlier height wins (the last is undone
	// first).
	RMG::RememberCorner(Point2D{2, 1}, 99);
	grid[5].Height = 60;
	RMG::UndoCorners();
	Check("hills: undone", grid[5].Height == 30 && grid[1].Height == 15);
	Check("hills: list emptied", RMG::CornerUndo.Count == 0 && RMG::CornerUndo.Items == nullptr
		&& RMG::CornerUndo.Capacity == 0);
	RMG::Corners = nullptr;
	RMG::CornerColumns = 0;
	RMG::CornerRows = 0;
}

// VERIFIES 0x6BB760
void TestUnregisterServer()
{
	static std::vector<std::string> deleted;
	deleted.clear();
	Platform::RegistryDeleteKeyHandler = [](unsigned root, char const * path) -> long {
		deleted.push_back(root == Platform::RegistryClassesRoot ? path : "?");
		return 0;
	};
	Check("server: answers 0", MainWindow::Unregister_Server() == 0);
	Platform::RegistryDeleteKeyHandler = nullptr;
	std::string const id = "CLSID\\{B45A4A81-86DA-11D1-B706-00A024DDAFD1}";
	std::vector<std::string> const expected = {
		"WW.TiberianSun\\CurVer",
		"WW.TiberianSun\\CLSID",
		"WW.TiberianSun",
		"WW.TiberianSun.1\\CLSID",
		"WW.TiberianSun.1",
		id + "\\ProgID",
		id + "\\VersionIndependentProgID",
		id + "\\NotInsertable",
		id + "\\InprocServer32",
		id + "\\Typelib",
		id,
	};
	Check("server: the keys in order", deleted == expected);

#ifndef _WIN32
	// Not on Windows (wave 28d): without a handler the keys are the system's there, not the shim's table.
	// Without a handler a created key is forgotten.
	void * key = nullptr;
	Platform::Registry_Create_Key(Platform::RegistryClassesRoot, "W26B07\\Key", Platform::RegistryAllAccess, &key);
	Check("server: delete a made key",
		Platform::Registry_Delete_Key(Platform::RegistryClassesRoot, "w26b07\\key") == 0
			&& !Platform::Registry_Key_Created(Platform::RegistryClassesRoot, "W26B07\\Key"));
	Check("server: delete a missing key", Platform::Registry_Delete_Key(Platform::RegistryClassesRoot, "W26B07\\Key") == 2);
#endif
	Platform::Registry_Clear_Created();
}

struct ByteStraw : Straw
{
	explicit ByteStraw(std::string bytes) : Bytes(std::move(bytes)) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Bytes.size()) - At;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Bytes.data() + At, static_cast<std::size_t>(count > 0 ? count : 0));
		At += count > 0 ? count : 0;
		return count;
	}
	std::string Bytes;
	int At = 0;
};

// `text` as UTF-16LE bytes, after the mark.
std::string Utf16(char const * text)
{
	std::string bytes("\xFF\xFE", 2);
	for (char const * c = text; *c != 0; ++c) {
		bytes.push_back(*c);
		bytes.push_back('\0');
	}
	return bytes;
}

std::u16string Wide(char const * text)
{
	std::u16string wide;
	for (char const * c = text; *c != 0; ++c) {
		wide.push_back(static_cast<char16_t>(static_cast<unsigned char>(*c)));
	}
	return wide;
}

bool SameText(WideChar const * text, char const * expected)
{
	if (text == nullptr) {
		return false;
	}
	for (;; ++text, ++expected) {
		if (*text != static_cast<unsigned char>(*expected)) {
			return false;
		}
		if (*expected == 0) {
			return true;
		}
	}
}

// VERIFIES 0x6CA680
// VERIFIES 0x6CA730
// VERIFIES 0x6CA7B0
// VERIFIES 0x6CA4A0
void TestReaders()
{
	SubTitle line;
	std::u16string value = Wide("00:00:02:50");
	SubtitleParser::ReadDuration(&value[0], &line);
	Check("readers: duration", line.Duration == 150);
	value = Wide("00:00:00:00");
	SubtitleParser::ReadDuration(&value[0], &line);
	Check("readers: a zero duration is not kept", line.Duration == 150);
	value = Wide("255:128:64");
	SubtitleParser::ReadColor(&value[0], &line);
	Check("readers: colour", line.Color == 0xFF8040);
	value = Wide("Hi");
	SubtitleParser::ReadText(&value[0], &line);
	Check("readers: text", SameText(line.Text, "Hi"));

	ByteStraw straw(Utf16(""));
	SubtitleParser parser(&straw);
	value = Wide("00:00:01:00");
	parser.ReadPair(u"tIMe", &value[0], &line);
	Check("pair: a key ignoring case", line.Time == 60);
	value = Wide("9");
	parser.ReadPair(u"Unknown", &value[0], &line);
	parser.ReadPair(nullptr, &value[0], &line);
	Check("pair: unknown and null keys change nothing", line.Time == 60 && line.Duration == 150);
}

// VERIFIES 0x6CA1E0
// VERIFIES 0x6CA4F0
void TestFindEntry()
{
	char const text[] = "; comment\n"
						"BeginMovie other\n"
						"\n"
						"  beginmovie   W26B07  \r\n"
						"   \n"
						"; skipped\n"
						"  <Text=\"One\">  \n"
						"last";
	ByteStraw straw(Utf16(text));
	SubtitleParser parser(&straw);
	Check("entry: found", parser.FindEntry("w26b07") && parser.LineNumber() == 4);
	Check("entry: the next line that says something", SameText(parser.NextText(), "<Text=\"One\">") && parser.LineNumber() == 7);
	Check("entry: the last line, at the end", SameText(parser.NextText(), "last"));
	Check("entry: then nothing", parser.NextText() == nullptr);

	ByteStraw other(Utf16("BeginMovie a\nBeginMovie\nEndMovie\n"));
	SubtitleParser missing(&other);
	Check("entry: not there", !missing.FindEntry("b"));
}

// VERIFIES 0x728540
// VERIFIES 0x7285D0
void TestTubeSteps()
{
	// The steps' fields only: the object's storage, no constructor run
	// (the constructor lists the tube in Array).
	alignas(TubeClass) unsigned char storage[sizeof(TubeClass)] = {};
	auto * const tube = reinterpret_cast<TubeClass *>(storage);
	tube->EnterCell = CellStruct{10, 10};
	tube->ExitCell = CellStruct{10, 10};
	tube->FaceCount = 0;
	tube->Faces[0] = -1;
	CellStruct const enter{10, 10};
	CellStruct const away{11, 9};
	Check("tube: no steps avoid everything", tube->StepsAvoid(&away) && tube->StepsAvoid(&enter));
	tube->AddStep(2); // east: AdjacentCell[2] is (1, 0)
	tube->AddStep(8); // 8 & 7 = 0, north: (0, -1)
	Check("tube: steps listed", tube->FaceCount == 2 && tube->Faces[0] == 2 && tube->Faces[1] == 8
		&& tube->Faces[2] == -1);
	Check("tube: exit moved", tube->ExitCell.X == 11 && tube->ExitCell.Y == 9);
	CellStruct const first{11, 10};
	Check("tube: a step lands on it", !tube->StepsAvoid(&first) && !tube->StepsAvoid(&away));
	Check("tube: the entry cell is fine", tube->StepsAvoid(&enter));
	CellStruct const elsewhere{12, 10};
	Check("tube: elsewhere", tube->StepsAvoid(&elsewhere));
	// A full list keeps its faces; the exit still moves.
	tube->FaceCount = 99;
	tube->Faces[99] = -1;
	tube->AddStep(4); // south: (0, 1)
	Check("tube: full", tube->FaceCount == 99 && tube->Faces[99] == -1 && tube->ExitCell.Y == 10);
}

} // namespace

int main()
{
	TestArgumentKind();
	TestStubs();
	TestWarmColor();
	TestThemeConstruct();
	TestOwnerDrawGetters();
	TestSlaveManager();
	TestSpawnManagerLoading();
	TestCornerUndo();
	TestUnregisterServer();
	TestReaders();
	TestFindEntry();
	TestTubeSteps();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w26b07 batch: all passed\n");
	return 0;
}
