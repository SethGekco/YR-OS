// Wave 26 batch B01 (w26b10, upper range): the World Domination Tour's
// small members (the conflict's comparisons, the game options' list
// clearing, exit routine, getters and the two option shapes no vtable
// holds, the reference vectors' vector deleting destructors, the history's
// turn test, the map's palette entry, centroid and territory index, the
// rectangle cursor, the territory, state, properties and frame
// destructors and constructors), the drive and directory helpers after
// CD::VolumeCheck and VoxLib::CenterBounds. Expected values by hand from
// the disassembly.
// VERIFIES 0x766010
// VERIFIES 0x766050
// VERIFIES 0x7660B0
// VERIFIES 0x766590
// VERIFIES 0x7667E0
// VERIFIES 0x7667F0
// VERIFIES 0x767010
// VERIFIES 0x767320
// VERIFIES 0x767400
// VERIFIES 0x767440
// VERIFIES 0x767600
// VERIFIES 0x767610
// VERIFIES 0x767BD0
// VERIFIES 0x767EC0
// VERIFIES 0x7692B0
// VERIFIES 0x769480
// VERIFIES 0x769490
// VERIFIES 0x7694C0
// VERIFIES 0x769510
// VERIFIES 0x769540
// VERIFIES 0x769C20
// VERIFIES 0x769D70
// VERIFIES 0x76A610
// VERIFIES 0x76AB90
// VERIFIES 0x76ABE0
// VERIFIES 0x76BFF0
// VERIFIES 0x751DD0
// VERIFIES 0x751EA0
// VERIFIES 0x756BB0
#include "cddrive/volumeinfo.h"
#include "graphics/voxlib.h"
#include "platform/cd.h"
#include "platform/disk.h"
#include "platform/findfile.h"
#include "platform/windowops.h"
#include "runtime/uppervectors.h"
#include "text/stringtable.h"
#include "wol/wdt.h"
#include "wol/wdtframeanim.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

using WorldDominationTour::BandGameOption;
using WorldDominationTour::Centroid;
using WorldDominationTour::Conflict;
using WorldDominationTour::GameOption;
using WorldDominationTour::GameOptions;
using WorldDominationTour::PlayersGameOption;

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++Failures;
	}
}

bool SameText(WideChar const * left, char const * right)
{
	if (left == nullptr) {
		return false;
	}
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
}

// An empty table: every label comes out as "MISSING:'<label>'".
struct EmptyTable
{
	CSFLabel NoLabel{};
	CSFLabel * SavedLabels = StringTable::Labels;
	int SavedCount = StringTable::LabelCount;
	EmptyTable()
	{
		StringTable::Labels = &NoLabel;
		StringTable::LabelCount = 0;
	}
	~EmptyTable()
	{
		StringTable::Labels = SavedLabels;
		StringTable::LabelCount = SavedCount;
	}
};

// The band option with a level of the test's.
int BandsGone = 0;
struct TestBand : BandGameOption
{
	int Level(rc_ptr<WDTTerritory> const & territory) const override
	{
		(void)territory;
		return Answer;
	}
	~TestBand() override { ++BandsGone; }
	int Answer = 0;
};

void TestConflictsAndOptions()
{
	EmptyTable table;
	rc_ptr<WDTTerritory> first(new WDTTerritory);
	rc_ptr<WDTTerritory> second(new WDTTerritory);
	Conflict a;
	Conflict b;
	Conflict none;
	a.unknown_08.Assign(first.Pointer);
	b.unknown_08.Assign(first.Pointer);
	Check("Conflict ==: the same target", a == b && none == none);
	b.unknown_08.Assign(second.Pointer);
	Check("Conflict ==: another target", !(a == b) && !(a == none));
	Check("Has_Target", a.Has_Target() && !none.Has_Target());
	a.unknown_08.Assign(nullptr);
	b.unknown_08.Assign(nullptr);

	static_assert(!std::is_trivially_destructible<DynamicVectorClass<rc_ptr<GameOption>>>::value,
		"GameOptions has an exit routine");
	WorldDominationTour::Init_Game_Options();
	Check("options made", GameOptions.Count == 7 && GameOptions.Items != nullptr);
	using ValueOption = WorldDominationTour::ValueGameOption<unsigned char>;
	auto const * const tech = static_cast<ValueOption const *>(GameOptions.Items[0].Pointer);
	auto const * const units = static_cast<ValueOption const *>(GameOptions.Items[3].Pointer);
	WDTTerritory * const held = static_cast<WDTTerritory *>(first.Pointer);
	held->UnitCount = 0xE3;
	held->TechLevel = 4;
	Check("Unit_Count_Of: +0x0E", units->Mask == 0x8000 && units->Read(held) == 0xE3);
	Check("Tech_Level_Of: +0x0F", tech->Mask == 0x10000 && tech->Read(held) == 4);
	rc_ptr<GameOption> kept(GameOptions.Items[1].Pointer);
	WorldDominationTour::Clear_Game_Options();
	Check("Clear_Game_Options: empty, no block", GameOptions.Count == 0 && GameOptions.Items == nullptr
		&& GameOptions.Capacity == 0 && !GameOptions.IsAllocated);
	Check("Clear_Game_Options: the items released", kept.Pointer->RefCount == 1);
	kept.Assign(nullptr);
	WorldDominationTour::Clear_Game_Options();
	Check("Clear_Game_Options again: nothing", GameOptions.Count == 0 && GameOptions.Items == nullptr);

	// The band option.
	auto * const band = new TestBand;
	band->Bounds[0] = 10;
	band->Bounds[1] = 20;
	band->Bounds[2] = 30;
	band->Bounds[3] = 40;
	struct BandCase
	{
		unsigned Value;
		int Band;
	};
	BandCase const bands[] = {{0, 0}, {10, 0}, {11, 1}, {20, 1}, {21, 4}, {29, 4}, {30, 2}, {39, 2}, {40, 3},
		{0xFFFFFFFFu, 3}};
	for (BandCase const & item : bands) {
		Check("Band", band->Band(item.Value) == item.Band);
	}
	band->Bounds[3] = 25; // the top tested before the third
	Check("Band: the fourth bound first", band->Band(25) == 3 && band->Band(24) == 4);
	for (int level = 0; level < 6; ++level) {
		band->Answer = level;
		Check("BandGameOption::Value: 2 at level 4", band->Value(first) == (level == 4 ? 2 : 0));
	}
	band->Label = Wstring("WDT:Lvl");
	band->Answer = 37;
	WideWstring const nothing;
	WideWstring const prefix(u"Pre");
	Check("BandGameOption::Text: alone", SameText(band->Text(first, nothing).PeekBuffer(), "MISSING:'WDT:Lvl37'"));
	Check("BandGameOption::Text: after a prefix",
		SameText(band->Text(first, prefix).PeekBuffer(), "Pre, MISSING:'WDT:Lvl37'"));
	band->Answer = -2;
	Check("BandGameOption::Text: a negative level", SameText(band->Text(first, nothing).PeekBuffer(), "MISSING:'WDT:Lvl-2'"));

	// The vector deleting destructor releases each item.
	auto * const options = new rc_ptr<GameOption>[2];
	options[1].Assign(band);
	Check("rc_ptr<GameOption>[2]: held", band->RefCount == 1);
	int const gone = BandsGone;
	delete[] options;
	Check("rc_ptr<GameOption>[2]: the band released and gone", BandsGone == gone + 1);
	auto * const territories = new rc_ptr<WorldDominationTour::Territory>[3];
	Check("rc_ptr<Territory>[3]: empty", territories[0].Pointer == nullptr && territories[2].Pointer == nullptr);
	delete[] territories;

	// The players option.
	PlayersGameOption players;
	Check("PlayersGameOption::Value: 0", players.Value(first) == 0);
	held->unknown_14 = 4;
	Check("PlayersGameOption::Text: four", SameText(players.Text(first, nothing).PeekBuffer(), "MISSING:'WDT:FourPlayerOnly'"));
	held->unknown_14 = 2;
	Check("PlayersGameOption::Text: two, after a prefix",
		SameText(players.Text(first, prefix).PeekBuffer(), "Pre, MISSING:'WDT:TwoPlayerOnly'"));
	held->unknown_14 = 0;
	Check("PlayersGameOption::Text: any other count is two",
		SameText(players.Text(first, nothing).PeekBuffer(), "MISSING:'WDT:TwoPlayerOnly'"));
}

void TestStateParts()
{
	EmptyTable table;
	{
		WDTTerritory territory; // 0x76AB90 when it goes
		Check("WDTTerritory: made", territory.RefCount == 0 && territory.UnitCount == 10);
	}
	auto * const state = new WDTState; // 0x76ABE0
	Check("WDTState(): the words", state->Europe == 0 && state->unknown_18 == 0 && state->unknown_20 == 0
		&& state->unknown_24 == 0 && state->unknown_28 == 1000000 && state->Grid == nullptr);
	Check("WDTState(): the territory vector", state->Territories.Count == 0 && state->Territories.CapacityIncrement == 10
		&& state->Territories.Items == nullptr && state->Territories.Capacity == 0);
	rc_ptr<WDTState> held(state);
	{
		WorldDominationTour::History history(held);
		state->unknown_24 = 3;
		Check("Has_State: below the row count", history.Has_State(0) && history.Has_State(2));
		Check("Has_State: not at or past it", !history.Has_State(3) && !history.Has_State(0xFFFFFFFFu));
		state->unknown_24 = -1;
		Check("Has_State: the count unsigned", history.Has_State(0x7FFFFFFF));
		state->unknown_24 = 0;
		rc_ptr<WDTState> empty;
		WorldDominationTour::History nothing(empty);
		Check("Has_State: no state", !nothing.Has_State(0));
	}
	{
		static char url[] = "http://tour.example/";
		state->unknown_10 = reinterpret_cast<unsigned char *>(url);
		WorldDominationTour::CampaignProperties properties(held);
		Check("URL: the state's WURL", std::strcmp(properties.URL().PeekBuffer(), "http://tour.example/") == 0);
		rc_ptr<WDTState> empty;
		WorldDominationTour::CampaignProperties none(empty);
		Check("URL: \"\" without a state", std::strcmp(none.URL().PeekBuffer(), "") == 0);
		state->unknown_10 = nullptr;
	}
	held.Assign(nullptr);

	{
		MSFrameAnim frame; // 0x767EC0 when it goes
		Check("MSFrameAnim: made hidden", !frame.Visible);
	}

	WorldDominationTour::MapAnimationPalette const palette(Wstring("TOUR.PAL"), nullptr);
	Check("AnimationPalette: name and palette", std::strcmp(palette.Name.PeekBuffer(), "TOUR.PAL") == 0
		&& palette.Palette == nullptr);

	unsigned const indexes[] = {0, 1, 0x1D, 0x1E, 0xFF, 0x80000000u, 0xFFFFFFFFu};
	unsigned const answers[] = {0, 1, 0x1D, 0xFF, 0xFF, 0xFF, 0xFF};
	for (int i = 0; i < 7; ++i) {
		Check("Territory_Or_None", WorldDominationTour::Territory_Or_None(indexes[i]) == answers[i]);
	}

	Centroid centroid;
	Check("Centroid: zeroed", centroid.unknown_00 == 0 && centroid.unknown_04 == 0 && centroid.unknown_08 == 0);
	Point2D center = centroid.Center();
	Check("Center: (0, 0) without points", center.X == 0 && center.Y == 0);
	Check("Add: answers itself", &centroid.Add(Point2D(3, 4)) == &centroid);
	centroid.Add(Point2D(-8, 5));
	Check("Add: sums and count", centroid.unknown_00 == -5 && centroid.unknown_04 == 9 && centroid.unknown_08 == 2);
	center = centroid.Center();
	Check("Center: toward zero", center.X == -2 && center.Y == 4);
	centroid.unknown_08 = -3;
	center = centroid.Center();
	Check("Center: (0, 0) for a count below 1", center.X == 0 && center.Y == 0);
	Centroid other;
	other.unknown_00 = -5;
	other.unknown_04 = 9;
	other.unknown_08 = -3;
	Check("Centroid ==: all three words", centroid == other);
	other.unknown_08 = 3;
	Check("Centroid ==: the count differs", !(centroid == other));

	VectorClass<RectangleStruct> rectangles;
	RectCursor const start(&rectangles); // 0x769D70
	Check("RectCursor(vector): at 0", start.Vector == &rectangles && start.Index == 0);
	RectCursor cursor(nullptr, 7);
	Check("RectCursor =: answers itself", &(cursor = start) == &cursor);
	Check("RectCursor =: vector and index", cursor.Vector == &rectangles && cursor.Index == 0);
}

// The drives and the directory tree of the helpers after VolumeCheck.
unsigned DriveFree = 0;
bool DiskFails = false;
bool LabelFails = false;
std::vector<std::string> Patterns;

struct Entry
{
	char const * Name;
	bool Directory;
	unsigned Size;
};
struct Listing
{
	char const * Pattern;
	std::vector<Entry> Entries;
	std::size_t Next = 0;
};
std::vector<Listing> Tree;
int Closed = 0;

bool Fill(Listing & listing, Platform::FindData * data)
{
	if (listing.Next >= listing.Entries.size()) {
		return false;
	}
	Entry const & entry = listing.Entries[listing.Next++];
	*data = Platform::FindData{};
	data->Attributes = entry.Directory ? Platform::FILE_ATTRIBUTE_DIRECTORY : Platform::FILE_ATTRIBUTE_NORMAL;
	data->FileSizeLow = entry.Size;
	std::strcpy(data->FileName, entry.Name);
	return true;
}

void TestDrives()
{
	auto const savedType = Platform::DriveTypeHandler;
	auto const savedFree = Platform::DiskFreeSpaceHandler;
	auto const savedLabel = Platform::VolumeLabelHandler;
	Platform::DriveTypeHandler = [](char const *) -> unsigned { return 5; };
	Platform::DiskFreeSpaceHandler = [](char const *, unsigned * sectors, unsigned * bytes, unsigned * free,
										 unsigned * total) {
		*sectors = 4;
		*bytes = 2048;
		*free = DriveFree;
		*total = 1000;
		return !DiskFails;
	};
	Platform::VolumeLabelHandler = [](char const *, char * label, unsigned size, unsigned * lastError) {
		if (LabelFails) {
			*lastError = 21;
			return false;
		}
		std::snprintf(label, size, "%s", "YR1");
		return true;
	};
	VolumeInfo info;
	info.Serial = 77;
	DiskFails = true;
	Check("Read_Volume_Info: the disk fails", !Read_Volume_Info("D:\\", &info) && info.DriveType == 5
		&& info.Serial == 0 && info.FreeBytes == 0);
	DiskFails = false;
	DriveFree = 3;
	Check("Read_Volume_Info: room on the drive", !Read_Volume_Info("D:\\", &info) && info.FreeBytes == 4 * 2048 * 3
		&& info.TotalBytes == 0 && info.Label[0] == 0);
	DriveFree = 0;
	Check("Read_Volume_Info: a full disc", Read_Volume_Info("D:\\", &info) && info.FreeBytes == 0
		&& info.TotalBytes == 4 * 2048 * 1000 && std::strcmp(info.Label, "YR1") == 0 && info.FileSystem[0] == 0);
	LabelFails = true;
	Check("Read_Volume_Info: no volume information", !Read_Volume_Info("D:\\", &info)
		&& info.TotalBytes == 4 * 2048 * 1000);
	LabelFails = false;
	Platform::DriveTypeHandler = savedType;
	Platform::DiskFreeSpaceHandler = savedFree;
	Platform::VolumeLabelHandler = savedLabel;

	auto const savedFirst = Platform::FindFirstHandler;
	auto const savedNext = Platform::FindNextHandler;
	auto const savedClose = Platform::FindCloseHandler;
	Tree = {
		{"C:\\G\\*", {{".", true, 0}, {"..", true, 0}, {"RA2.MIX", false, 100}, {"Maps", true, 0}, {"A.INI", false, 7}}},
		{"C:\\G\\Maps\\*", {{".", true, 0}, {"..", true, 0}, {"X.MAP", false, 30}, {"Old", true, 0}}},
		{"C:\\G\\Maps\\Old\\*", {{".", true, 0}, {"..", true, 0}}},
	};
	Platform::FindFirstHandler = [](char const * pattern, Platform::FindData * data) -> void * {
		Patterns.push_back(pattern);
		for (Listing & listing : Tree) {
			if (std::strcmp(listing.Pattern, pattern) == 0 && Fill(listing, data)) {
				return &listing;
			}
		}
		return Platform::Find_Invalid();
	};
	Platform::FindNextHandler = [](void * handle, Platform::FindData * data) {
		return Fill(*static_cast<Listing *>(handle), data) ? 1 : 0;
	};
	Platform::FindCloseHandler = [](void *) {
		++Closed;
		return 1;
	};
	int directories = 1;
	int files = 2;
	int bytes = 3;
	Count_Directory_Tree("C:\\G\\*", &directories, &files, &bytes);
	Check("Count_Directory_Tree: the counts added", directories == 1 + 2 && files == 2 + 3 && bytes == 3 + 137);
	Check("Count_Directory_Tree: the patterns walked", Patterns.size() == 3 && Patterns[1] == "C:\\G\\Maps\\*"
		&& Patterns[2] == "C:\\G\\Maps\\Old\\*");
	Check("Count_Directory_Tree: each search closed", Closed == 3);
	Patterns.clear();
	Count_Directory_Tree("C:\\None\\*", &directories, &files, &bytes);
	Check("Count_Directory_Tree: no match, nothing", directories == 3 && files == 5 && Closed == 3);
	Platform::FindFirstHandler = savedFirst;
	Platform::FindNextHandler = savedNext;
	Platform::FindCloseHandler = savedClose;
}

void TestVoxelBounds()
{
	VoxLib lib;
	VoxelSectionTailer tailers[2] = {};
	tailers[0].size_X = 4;
	tailers[0].size_Y = 7;
	tailers[0].size_Z = static_cast<char>(0xFF); // unsigned: 255
	tailers[1].size_X = 0;
	tailers[1].size_Y = static_cast<char>(0x80);
	tailers[1].size_Z = 1;
	lib.CountTailers = 2;
	lib.TailerData = tailers;
	lib.CenterBounds();
	float const signs[8][3] = {{1, 1, -1}, {1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}, {1, 1, 1}, {1, -1, 1}, {-1, -1, 1},
		{-1, 1, 1}};
	float const halves[2][3] = {{2.0f, 3.5f, 127.5f}, {0.0f, 64.0f, 0.5f}};
	for (int t = 0; t < 2; ++t) {
		for (int c = 0; c < 8; ++c) {
			Vector3D<float> const & corner = tailers[t].Bounds[c];
			Check("CenterBounds: the corner", corner.X == signs[c][0] * halves[t][0] && corner.Y == signs[c][1] * halves[t][1]
				&& corner.Z == signs[c][2] * halves[t][2]);
		}
	}
	lib.CountTailers = 0;
	tailers[0].Bounds[0].X = 9.0f;
	lib.CenterBounds();
	Check("CenterBounds: no tailers, nothing", tailers[0].Bounds[0].X == 9.0f);
	lib.TailerData = nullptr;
}

} // namespace

int main()
{
	TestConflictsAndOptions();
	TestStateParts();
	TestDrives();
	TestVoxelBounds();
	if (Failures != 0) {
		std::printf("%d failure(s)\n", Failures);
		return 1;
	}
	std::printf("w26b10 batch: all passed\n");
	return 0;
}
