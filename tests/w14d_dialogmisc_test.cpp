// The load/save dialog base, the loading screen's shape and layout and
// the title picture (wave 14a, dialog pass).
// VERIFIES 0x558740 (LoadOptionsClass::LoadOptionsClass)
// VERIFIES 0x55A0D0 (LoadOptionsClass::~LoadOptionsClass)
// VERIFIES 0x559EB0 (LoadOptionsClass::DeleteMission)
// VERIFIES 0x55A050 (LoadOptionsClass::GetUIString_Load)
// VERIFIES 0x55A070 (LoadOptionsClass::GetUIString_Save)
// VERIFIES 0x55A090 (LoadOptionsClass::GetUIString_Delete)
// VERIFIES 0x55A0B0 (LoadOptionsClass::GetUIString_GameSaved)
// VERIFIES 0x642C20 (ProgressScreenClass::LoadShape)
// VERIFIES 0x642C80 (ProgressScreenClass::SetLayout)
// VERIFIES 0x52FF90 (Load_Title_Picture)
//
// Expected values by hand from the disassembly. The title picture is
// shown through the converted GScreenClass::UpdatePrimarySurface (0x4F4780,
// wave 14b): its copy onto DSurface::Primary at the window's corner is what
// the test sees. The width of the fifteen
// 'W' is asked of the verified BitFont::GetTextWidth with the test font;
// the rest of the layout sums are worked out below.
#include "bitfont/bitfont.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "shell/msfont.h"
#include "text/stringtable.h"
#include "ui/loadoptionsclass.h"
#include "ui/pcx.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"
#include "w15a_ownedfont.h"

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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool SameText(WideChar const * text, char const * expected)
{
	if (text == nullptr) {
		return false;
	}
	size_t i = 0;
	for (; expected[i] != '\0'; ++i) {
		if (text[i] != static_cast<WideChar>(static_cast<unsigned char>(expected[i]))) {
			return false;
		}
	}
	return text[i] == 0;
}

// --- LoadOptionsClass ----------------------------------------------------------

// A dialog that records its slots' calls as MapSeedClass would override
// them.
struct SeedDialog : LoadOptionsClass
{
	WideChar const * GetUIString_Load() override { return u"seed"; }
};

void TestLoadOptions()
{
	LoadOptionsClass dialog;
	Check("load options: mode and texts", dialog.Mode == 0 && dialog.Description == nullptr
		&& std::strcmp(dialog.Extension, "SAV") == 0 && dialog.SpaceRequirement == 0x800 && dialog.Callback == nullptr);
	Check("load options: no entries", dialog.FileEntries.Count == 0 && dialog.FileEntries.Items == nullptr
		&& dialog.FileEntries.Capacity == 0 && dialog.FileEntries.IsInitialized && !dialog.FileEntries.IsAllocated
		&& dialog.FileEntries.CapacityIncrement == 10);

	// The strings: with a table loaded that lacks them, each is the
	// "MISSING:'label'" text of its own label.
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Check("load string", SameText(dialog.GetUIString_Load(), "MISSING:'GUI:LoadMissionMenu'"));
	Check("save string", SameText(dialog.GetUIString_Save(), "MISSING:'GUI:SaveMissionMenu'"));
	Check("delete string", SameText(dialog.GetUIString_Delete(), "MISSING:'GUI:DeleteMissionMenu'"));
	Check("saved string", SameText(dialog.GetUIString_GameSaved(), "MISSING:'TXT_GAME_WAS_SAVED'"));
	SeedDialog seed;
	LoadOptionsClass & base = seed;
	Check("slot 5 is virtual", SameText(base.GetUIString_Load(), "seed")
		&& SameText(base.GetUIString_Save(), "MISSING:'GUI:SaveMissionMenu'"));
	StringTable::Unload();

	// Deleting a file.
	char const * const name = "w14d_dialogmisc.sav";
	std::FILE * file = std::fopen(name, "wb");
	Check("made a file", file != nullptr);
	if (file != nullptr) {
		std::fputs("save", file);
		std::fclose(file);
	}
	Check("delete: there", dialog.DeleteMission(name));
	Check("delete: gone", std::fopen(name, "rb") == nullptr);
	Check("delete: not there", !dialog.DeleteMission(name));

	// The destructor deletes the entries.
	auto * const doomed = new LoadOptionsClass;
	doomed->FileEntries.AddItem(new FileEntryClass);
	doomed->FileEntries.AddItem(new FileEntryClass);
	Check("two entries", doomed->FileEntries.Count == 2 && doomed->FileEntries.Items[1]->HouseIndex == -1);
	delete doomed;
}

// --- the title picture ---------------------------------------------------------

struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	// Slot 2: what was copied onto this surface, and from where.
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool,
		bool) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect});
		return true;
	}
	struct Copy
	{
		RectangleStruct To;
		Surface * From;
		RectangleStruct FromRect;
	};
	std::vector<unsigned> Fills;
	std::vector<Copy> Copies;
};

// The game window: its client area 100 x 80, its corner at (30, 20) on
// the screen.
int ClientRect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{0, 0, 100, 80};
	return 1;
}

int ClientToScreen(void *, Point2D * point)
{
	point->X += 30;
	point->Y += 20;
	return 1;
}

// The picture is drawn by the converted Draw_Picture_File (0x778210, wave
// 14b, upper; verified by w14u_ownerframe_test): the files named here do
// not exist, so it draws nothing.
void TestTitlePicture(Recorder & hidden)
{
	// The screen: the primary surface records the copy; the window is at
	// (30, 20); the sidebar on the right, no tactical view, no mouse.
	Recorder primary;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	Platform::ClientRectHandler = ClientRect;
	Platform::ClientToScreenHandler = ClientToScreen;
	GameOptionsClass::Instance.SidebarMode = true;
	hidden.Width = 64;
	hidden.Height = 48;
	Load_Title_Picture("w14d_title.pcx", false);
	Check("picture: cleared to 0", hidden.Fills.size() == 1 && hidden.Fills[0] == 0);
	Check("picture: no such file, nothing drawn on the hidden surface", hidden.Copies.empty());
	Check("picture: not shown", primary.Copies.empty());
	Load_Title_Picture("w14d_title2.pcx", true);
	Check("picture shown", hidden.Fills.size() == 2 && hidden.Copies.empty() && primary.Copies.size() == 1
		&& primary.Copies[0].From == &hidden);
	if (primary.Copies.size() == 1) {
		RectangleStruct const & to = primary.Copies[0].To;
		RectangleStruct const & from = primary.Copies[0].FromRect;
		Check("picture shown: all of it, at the window's corner", to.X == 30 && to.Y == 20 && to.Width == 64
			&& to.Height == 48 && from.X == 0 && from.Y == 0 && from.Width == 64 && from.Height == 48);
	}

	hidden.Width = 0;
	hidden.Height = 0;
	GameOptionsClass::Instance.SidebarMode = false;
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	DSurface::Primary = savedPrimary;
}

// --- the loading screen -----------------------------------------------------------

char const * const ShapeName = "w14d_dialogmisc.shp";

// A shape of 20 x 10 with one frame at (1, 2), 5 x 4.
bool WriteShape()
{
	unsigned char bytes[8 + 0x18] = {};
	auto put16 = [&](int at, int value) {
		bytes[at] = static_cast<unsigned char>(value & 0xFF);
		bytes[at + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
	};
	put16(2, 20);
	put16(4, 10);
	put16(6, 1);
	put16(8, 1);
	put16(10, 2);
	put16(12, 5);
	put16(14, 4);
	std::FILE * file = std::fopen(ShapeName, "wb");
	if (file == nullptr) {
		return false;
	}
	std::fwrite(bytes, 1, sizeof(bytes), file);
	std::fclose(file);
	return true;
}

// The font: 'W' 7 wide; line height 4.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4] = {7, 0xFE, 0x82, 0xFE};
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	symbols[u'W'] = 1;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
PictureDict::Node * PictureBucket[1];

unsigned HashNothing(Wstring const &)
{
	return 0;
}

void TestProgressScreen(Recorder & hidden)
{
	Check("wrote the shape", WriteShape());
	ProgressScreenClass screen;
	screen.field_74 = 9;
	screen.LoadShape(nullptr, "w14d_back.pcx", 3);
	Check("no name: nothing", screen.someSHP == nullptr && screen.field_74 == 9 && hidden.Fills.empty());
	screen.LoadShape("w14d_missing.shp", nullptr, 3);
	Check("missing shape: nothing more", screen.someSHP == nullptr && screen.field_74 == 9);
	// MixFileClass::Retrieve finds the file on disk and keeps it in its
	// cache (a shape reference, not the loader's own block).
	screen.LoadShape(ShapeName, nullptr, 5);
	Check("shape loaded", screen.someSHP != nullptr && !screen.field_58 && screen.field_74 == 5
		&& screen.field_5C == nullptr && hidden.Fills.empty());
	{
		// The background is drawn through Load_Title_Picture: cleared, the
		// missing picture not drawn.
		char const * const back = "w14d_back.pcx";
		screen.LoadShape(ShapeName, back, 6);
		Check("shape again with a background", screen.someSHP != nullptr && !screen.field_58 && screen.field_74 == 6
			&& screen.field_5C == back && hidden.Fills.size() == 1 && hidden.Copies.empty());
	}

	// The layout: given.
	int spot = 0;
	screen.SetLayout(10, 20, &spot, 1, 2);
	Check("given place", screen.field_68 == 10 && screen.field_6C == 20 && screen.PlayerStartSpot == &spot
		&& screen.field_70 == 1 && screen.field_71 == 2);
	screen.SetLayout(-1, 7, nullptr, 0, 0);
	Check("-1 alone is a place", screen.field_68 == -1 && screen.field_6C == 7 && screen.PlayerStartSpot == nullptr);

	// Centred in an 800 x 600 window: the view is 632 x 568.
	BitFont font;
	MakeFont(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	WideChar line[16];
	for (int i = 0; i < 15; ++i) {
		line[i] = u'W';
	}
	line[15] = 0;
	int const text = font.GetTextWidth(line, 0);
	Check("fifteen W measured", text >= 15 * 7);
	screen.TotalPlayers = 1;
	screen.SetLayout(-1, -1, &spot, 0, 1);
	// Width: text + frame 5 + 0x24; height: max(frame 4 + 6, line 4) + 4.
	CheckIs("centred: left", screen.field_68, (632 - (text + 5 + 0x24)) / 2);
	CheckIs("centred: top", screen.field_6C, (568 - 14) / 2);
	Check("centred: the rest", screen.PlayerStartSpot == &spot && screen.field_70 == 0 && screen.field_71 == 1);
	screen.TotalPlayers = 3;
	screen.SetLayout(-1, -1, nullptr, 0, 0);
	CheckIs("three players: three lines", screen.field_6C, (568 - 3 * 14) / 2);
	screen.TotalPlayers = static_cast<char>(-2);
	screen.SetLayout(-1, -1, nullptr, 0, 0);
	CheckIs("a negative count: one line", screen.field_6C, (568 - 14) / 2);
	font.LineHeight = 30;
	screen.TotalPlayers = 2;
	screen.SetLayout(-1, -1, nullptr, 0, 0);
	CheckIs("a tall font", screen.field_6C, (568 - 2 * 34) / 2);
	font.LineHeight = 4;

	// With the icons: side 0's (usai.pcx), 40 x 50.
	screen.TotalPlayers = 1;
	screen.SetLayout(-1, -1, nullptr, 1, 0);
	CheckIs("icons wanted, none loaded: as without", screen.field_68, (632 - (text + 5 + 0x24)) / 2);
	PictureDict & dict = PCX::Instance.Pictures;
	auto * const node = new PictureDict::Node;
	node->Key = "usai.pcx";
	node->Value.Surface = new BSurface(40, 50);
	PictureBucket[0] = node;
	dict.Table = PictureBucket;
	dict.TableSize = 1;
	dict.TableBits = 0;
	dict.HashFunction = &HashNothing;
	dict.Count = 1;
	screen.SetLayout(-1, -1, nullptr, 1, 0);
	CheckIs("icons: wider", screen.field_68, (632 - (text + 40 + 5 + 0x24)) / 2);
	CheckIs("icons: taller", screen.field_6C, (568 - 54) / 2);
	Check("icons: kept", screen.field_70 == 1);
	// A wide picture: the half of a negative difference rounds toward 0.
	DSurface::WindowBounds = RectangleStruct{0, 0, 200, 51};
	screen.SetLayout(-1, -1, nullptr, 1, 0);
	CheckIs("too wide: toward zero", screen.field_68, -((text + 40 + 5 + 0x24 - 32) / 2));
	CheckIs("too tall: toward zero", screen.field_6C, -((54 - 19) / 2));

	dict.Table = nullptr;
	dict.TableSize = 0;
	dict.Count = 0;
	dict.HashFunction = nullptr;
	delete node->Value.Surface;
	delete node;
	PCX::LastFound.Surface = nullptr;
	DSurface::WindowBounds = savedWindow;
	BitFont::Instance = savedFont;
	std::remove(ShapeName);
}

} // namespace

int main()
{
	Recorder hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;

	TestLoadOptions();
	TestTitlePicture(hidden);
	hidden.Fills.clear();
	TestProgressScreen(hidden);

	DSurface::Hidden = savedHidden;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w14d_dialogmisc_test: all passed\n");
	return 0;
}
