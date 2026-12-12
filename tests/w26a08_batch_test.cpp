// Wave 26 batch A02 (w26a08): the tile file's helpers, Kamikaze's
// constructor and exit routine, the second LCW decoder, the load screen's
// constructor and copy, the load and delete dialogs' commands and the save
// name, the try-mode dialog, the old IsoMapPack writers and three map
// helpers. Expected values by hand from the disassembly.
// VERIFIES 0x549830
// VERIFIES 0x549A00
// VERIFIES 0x549A60
// VERIFIES 0x549B30
// VERIFIES 0x549E20
// VERIFIES 0x54E2D0
// VERIFIES 0x54E360
// VERIFIES 0x552640
// VERIFIES 0x552AD0
// VERIFIES 0x554350
// VERIFIES 0x554400
// VERIFIES 0x558860
// VERIFIES 0x5589F0
// VERIFIES 0x5595F0
// VERIFIES 0x55CC00
// VERIFIES 0x55CC10
// VERIFIES 0x55F980
// VERIFIES 0x55FA30
// VERIFIES 0x56AE40
// VERIFIES 0x56AE60
// VERIFIES 0x56AF40
// VERIFIES 0x56B0F0
// VERIFIES 0x56B250
// VERIFIES 0x56BC80
// VERIFIES 0x56D3A0
// VERIFIES 0x56E890
#include "w12a_typerules.h"
#include "w23d_stage.h"
#include "w24u_b_standins.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "game/videomode.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "kamikaze/kamikaze.h"
#include "map/mapclass.h"
#include "movie/lcw.h"
#include "runtime/crtrand.h"
#include "runtime/lcwpipe.h"
#include "runtime/lzopipe.h"
#include "runtime/pipe.h"
#include "runtime/straw.h"
#include "text/stringtable.h"
#include "ui/loadoptionsclass.h"
#include "ui/loadprogressmanager.h"
#include "ui/titlepicture.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <type_traits>
#include <unistd.h>
#include <vector>

static_assert(!std::is_trivially_destructible_v<Kamikaze>, "Kamikaze::Instance has an exit routine");

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Bytes = std::vector<unsigned char>;

// ---- the tile file ----

struct TileBlock
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[1];
	unsigned char Cell[sizeof(IsoTileCellImage) + 900 + 2];
};

void Test_Tiles()
{
	int inside = 0;
	for (int i = 0; i < 1800; ++i) {
		inside += IsometricTileTypeClass::CellMask[i] != ' ' ? 1 : 0;
	}
	char const * const mask = IsometricTileTypeClass::CellMask;
	Check("mask: 900 inside", inside == 900 && mask[1800] == '\0');
	Check("mask: rows", mask[27] == ' ' && mask[28] == '\xDB' && mask[31] == '\xDB' && mask[32] == ' '
		&& mask[14 * 60] == '\xDB' && mask[14 * 60 + 59] == '\xDB' && mask[29 * 60 + 30] == ' ');

	int px = 0;
	int py = 0;
	IsometricTileTypeClass::CellToPixel(3, -1, &px, &py);
	Check("pixel: 3, -1", px == 120 && py == 30);
	IsometricTileTypeClass::CellToPixel(-1, 0, &px, &py);
	Check("pixel: -1, 0 toward zero", px == -30 && py == -15);
	int both = 0;
	IsometricTileTypeClass::CellToPixel(1, 1, &both, &both); // 30, 15, 15 - 30, -15 + 15
	Check("pixel: one place for both", both == 0);

	SHPStruct * const any = reinterpret_cast<SHPStruct *>(&both);
	IsometricTileTypeClass::ShadowShape = any;
	for (SHPStruct *& shape : IsometricTileTypeClass::SlopeDepthShapes) {
		shape = any;
	}
	IsometricTileTypeClass::ForgetTheaterShapes();
	Check("shapes forgotten", IsometricTileTypeClass::ShadowShape == nullptr
		&& IsometricTileTypeClass::SlopeDepthShapes[0] == nullptr && IsometricTileTypeClass::SlopeDepthShapes[3] == nullptr);

	auto * const tile = new IsometricTileTypeClass; // left alive
	static TileBlock block;
	block.Header = IsoTileFile{1, 1, 60, 30};
	auto * const cell = reinterpret_cast<IsoTileCellImage *>(block.Cell);
	block.Cells[0] = cell;
	cell->X = 0;
	cell->Y = 10;
	cell->ExtraX = 5;
	cell->ExtraY = 8;
	cell->ExtraWidth = 2;
	cell->ExtraHeight = 1;
	cell->ExtraOffset = static_cast<int>(sizeof(IsoTileCellImage)) + 900;
	cell->Flags = 1;
	for (int n = 0; n < 900; ++n) {
		block.Cell[sizeof(IsoTileCellImage) + n] = static_cast<unsigned char>(n % 250 + 1);
	}
	block.Cell[sizeof(IsoTileCellImage) + 900] = 7;
	block.Cell[sizeof(IsoTileCellImage) + 901] = 0;
	tile->Image = reinterpret_cast<SHPStruct *>(&block);

	Check("rise", tile->GetExtraRise(0) == -2 && tile->GetExtraRise(1) == 0);

	std::vector<unsigned char> pixels(60 * 33, 0xEE);
	unsigned char * data = pixels.data();
	Check("draw: drawn", tile->DrawCellToBuffer(0, &data, 60, 33));
	Check("draw: diamond below the rise", pixels[120 + 27] == 0 && pixels[120 + 28] == 1 && pixels[120 + 31] == 4
		&& pixels[180 + 26] == 5 && pixels[120 + 28 * 60 + 31] == static_cast<unsigned char>(899 % 250 + 1));
	Check("draw: extra from row 0", pixels[5] == 7 && pixels[6] == 0 && pixels[4] == 0);
	Check("draw: index modulo the count", tile->DrawCellToBuffer(1, &data, 60, 33) && pixels[5] == 7);
	std::fill(pixels.begin(), pixels.end(), 0xEE);
	Check("draw: the exact height fails at the end", !tile->DrawCellToBuffer(0, &data, 60, 32) && pixels[120 + 28] == 1);
	std::fill(pixels.begin(), pixels.end(), 0xEE);
	Check("draw: too narrow", !tile->DrawCellToBuffer(0, &data, 59, 33) && pixels[0] == 0 && pixels[59 * 33 - 1] == 0
		&& pixels[59 * 33] == 0xEE);
	tile->Image = nullptr;
	std::fill(pixels.begin(), pixels.end(), 0xEE);
	Check("draw: no file", tile->DrawCellToBuffer(0, &data, 60, 33) && pixels[0] == 0 && pixels[60 * 33 - 1] == 0);

	static unsigned short colors[26];
	for (int i = 0; i < 26; ++i) {
		colors[i] = static_cast<unsigned short>(100 + i);
	}
	tile->CellColors.AddItem(colors);
	Check("colour", tile->GetCellColor(0, 3, true) == 107 && tile->GetCellColor(0, 0, false) == 100);
}

// ---- Kamikaze, LCW, the load screen ----

void Test_Kamikaze()
{
	Unsorted::CurrentFrame = 77;
	Kamikaze kamikaze;
	Check("kamikaze: timer", kamikaze.UpdateTimer.StartTime == 77 && kamikaze.UpdateTimer.TimeLeft == 100);
	Check("kamikaze: list", kamikaze.Nodes.Count == 0 && kamikaze.Nodes.Items == nullptr
		&& kamikaze.Nodes.CapacityIncrement == 10 && kamikaze.Nodes.IsInitialized && !kamikaze.Nodes.IsAllocated);
	Unsorted::CurrentFrame = 0;
}

void Test_Lcw()
{
	unsigned char const stream[] = {0x81, 'A', 0x10, 0x01, 0xFE, 0x03, 0x00, 'B', 0xC0, 0x00, 0x00, 0x80};
	alignas(4) unsigned char out[32] = {};
	alignas(4) unsigned char first[32] = {};
	int const got = LCW_Uncomp_Cdecl(stream, sizeof stream, out, sizeof out);
	int const other = LCW_Uncomp(stream, sizeof stream, first, sizeof first);
	Check("lcw: decoded", got == 11 && std::memcmp(out, "AAAAABBBAAA", 11) == 0);
	Check("lcw: as the first copy", other == got && std::memcmp(out, first, sizeof out) == 0);
}

void Test_Load_Screen()
{
	LoadProgressManager manager;
	Check("load screen: zeroed", manager.field_4 == nullptr && manager.LoadMessage == nullptr && manager.LoadBarSHP == nullptr
		&& !manager.TitleBarSHP_loaded && manager.field_5C == 0 && manager.ProgressSurface == nullptr);
	Check("load screen: other messages", !manager.Receive_Notice(0x11AF, 0));
	Check("load screen: 0x11AE without a surface", manager.Receive_Notice(0x11AE, 0));
	manager.CopyTo(nullptr); // no surface: the target is not touched
	Check("load screen: copy without a surface", manager.ProgressSurface == nullptr);
}

// ---- dialogs ----

void Test_Dialogs()
{
	W23dStage::Install();
	LoadOptionsClass options;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&options);
	void * const dialog = &W23dStage::Windows[0];
	void * const list = W23dStage::Item(0x525);

	options.Result = -1;
	LoadOptionsClass::LoadDialogCommand(dialog, 0x40F, nullptr, 1);
	Check("load: another notification", options.Result == -1);
	LoadOptionsClass::LoadDialogCommand(dialog, 0x40F, nullptr, 0);
	Check("load: load", options.Result == 0x40F);
	options.Result = -1;
	LoadOptionsClass::LoadDialogCommand(dialog, 0x525, list, 2);
	Check("load: double click on an empty list", options.Result == -1);
	W23dStage::Answer = [](void *, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		return message == 0x18B ? 3 : 0;
	};
	LoadOptionsClass::LoadDialogCommand(dialog, 0x525, list, 2);
	Check("load: double click", options.Result == 0x40F);
	W23dStage::Answer = nullptr;
	LoadOptionsClass::LoadDialogCommand(dialog, 0x686, nullptr, 5);
	Check("load: cancel, any notification", options.Result == 2);

	options.Result = -1;
	LoadOptionsClass::DeleteDialogCommand(dialog, 0x686, nullptr, 1);
	Check("delete: cancel needs a click", options.Result == -1);
	LoadOptionsClass::DeleteDialogCommand(dialog, 0x686, nullptr, 0);
	Check("delete: cancel", options.Result == 2);
	LoadOptionsClass::DeleteDialogCommand(dialog, 0x6C8, nullptr, 0);
	Check("delete: delete", options.Result == 1);

	// The try-mode dialog.
	int answer = -7;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	auto const command = [&](unsigned id) {
		answer = -7;
		Game::Try_Mode_Dialog_Proc(dialog, 0x111, id, 0);
		return answer;
	};
	Check("try: yes", command(0x5C1) == 1);
	Check("try: 0x6CA", command(0x6CA) == 2);
	Check("try: others", command(0x5C2) == -7);
	W23dStage::Log.clear();
	Check("try: start", Game::Try_Mode_Dialog_Proc(dialog, 0x497, 0, 0) == 0);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("try: the text in its static", !sent.empty() && sent.back().Window == W23dStage::Item(0x5DB)
		&& sent.back().Message == 0x4B2
		&& std::u16string(reinterpret_cast<char16_t const *>(sent.back().LParam)) == u"MISSING:'TXT_ABOUT_TO_TRY_MODE'");
	W23dStage::Remove();

	DialogFrameDirty = false;
	W23dStage::Install([](int round) {
		if (round == 2) {
			W23dStage::Press(0x5C1);
		}
	});
	Check("ask: yes", Game::Ask_Try_Mode());
	Check("ask: dialog 0xD9", !W23dStage::Opened.empty() && W23dStage::Opened.back().Template == 0xD9);
	W23dStage::Remove();
	W23dStage::Install([](int round) {
		if (round == 1) {
			W23dStage::Press(0x6CA);
		}
	});
	Check("ask: no", !Game::Ask_Try_Mode());
	W23dStage::Remove();

	Game::EnterMainLoop();
	Check("main loop: in", Game::IsInMainLoop());
	Game::LeaveMainLoop();
	Check("main loop: out", !Game::IsInMainLoop());
}

void Test_Save_Name()
{
	LoadOptionsClass options;
	options.Extension = "SAV";
	char name[0x40] = {};
	CRT_srand(1);
	options.MakeNewName(name); // the first draw is 41
	Check("save name: first", std::strcmp(name, "SAVE0029.SAV") == 0);
	std::FILE * const made = std::fopen("SAVE0029.SAV", "wb");
	if (made != nullptr) {
		std::fclose(made);
	}
	CRT_srand(1);
	options.MakeNewName(name); // 41 taken, then 18467
	Check("save name: next", std::strcmp(name, "SAVE4823.SAV") == 0);
	std::remove("SAVE0029.SAV");
}

// ---- the map ----

class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		auto const * bytes = static_cast<unsigned char const *>(source);
		Data.insert(Data.end(), bytes, bytes + length);
		return length;
	}

	Bytes Data;
};

class MemStraw : public Straw
{
public:
	explicit MemStraw(Bytes data) : Data(std::move(data)) {}

	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Data.size()) - At;
		int const count = length < left ? length : left;
		if (count > 0) {
			std::memcpy(buffer, Data.data() + At, static_cast<size_t>(count));
			At += count;
		}
		return count;
	}

	Bytes Data;
	int At = 0;
};

template <typename Unpacker>
Bytes Unpack(Bytes const & packed, int room)
{
	MemStraw source(packed);
	Unpacker unpack(1, 0x2000);
	unpack.Get_From(&source);
	Bytes out(static_cast<size_t>(room));
	int const got = unpack.Get(out.data(), room);
	out.resize(static_cast<size_t>(got > 0 ? got : 0));
	return out;
}

Bytes Entry(int x, int y, int tile, int sub, int level)
{
	Bytes out = {static_cast<unsigned char>(x), 0, static_cast<unsigned char>(y), 0};
	for (int i = 0; i < 4; ++i) {
		out.push_back(static_cast<unsigned char>((tile >> (8 * i)) & 0xFF));
	}
	out.push_back(static_cast<unsigned char>(sub));
	out.push_back(static_cast<unsigned char>(level));
	return out;
}

void Test_Map()
{
	MapClass & map = MapClass::Instance;
	std::vector<CellClass *> pointers(0x40000, nullptr);
	CellClass ** const savedItems = map.Cells.Items;
	int const savedCapacity = map.Cells.Capacity;
	RectangleStruct const savedRect = map.MapRect;
	map.Cells.Items = pointers.data();
	map.Cells.Capacity = static_cast<int>(pointers.size());
	map.MapRect = RectangleStruct{0, 0, 10, 10};

	CellClass a;
	a.MapCoords = CellStruct{6, 5};
	a.IsoTileTypeIndex = 0x123;
	a.SubTileIndex = 2;
	a.Level = 0;
	CellClass b; // no tile, level 0: left out
	b.MapCoords = CellStruct{7, 5};
	b.IsoTileTypeIndex = 0xFFFF;
	CellClass c; // no tile but a level
	c.MapCoords = CellStruct{8, 5};
	c.IsoTileTypeIndex = 0xFFFF;
	c.Level = 3;
	CellClass d; // outside the diamond
	d.MapCoords = CellStruct{1, 1};
	d.IsoTileTypeIndex = 4;
	pointers[5 * 512 + 6] = &a;
	pointers[5 * 512 + 7] = &b;
	pointers[5 * 512 + 8] = &c;
	pointers[1 * 512 + 1] = &d;

	Bytes expected = Entry(6, 5, 0x123, 2, 0);
	Bytes const second = Entry(8, 5, 0xFFFF, 0, 3);
	expected.insert(expected.end(), second.begin(), second.end());
	Bytes listed = expected;
	listed.insert(listed.end(), {0, 0, 0, 0});

	Sink direct;
	Check("pack3: answer", map.Write_IsoMapPack3(&direct) == 24 && direct.Data == listed);

	Sink lzo;
	int const lzoAnswer = map.Write_IsoMapPack4(&lzo);
	Check("pack4: entries", Unpack<LZOStraw>(lzo.Data, 4096) == listed);
	Check("pack4: the flush counted", lzoAnswer == static_cast<int>(lzo.Data.size()) && lzoAnswer > 0);

	Sink lcw;
	int const lcwAnswer = map.Write_IsoMapPack2(&lcw);
	Bytes withMarks = expected;
	for (int i = 0; i < 101; ++i) {
		withMarks.insert(withMarks.end(), {0, 0, 0, 0});
	}
	Check("pack2: 101 end marks", Unpack<LCWStraw>(lcw.Data, 4096) == withMarks);
	Check("pack2: the flush not counted", lcwAnswer == 0);

	// The first format: three planes over the vector, null cells as
	// InvalidCell. Four cells make no full block: nothing reaches the sink
	// (the pipe is never flushed).
	map.Cells.Capacity = 4;
	pointers[1] = &a;
	MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
	MapClass::InvalidCell.SubTileIndex = 0;
	MapClass::InvalidCell.Level = 0;
	Sink lost;
	Check("pack: a short tail is lost", map.Write_IsoMapPack(&lost) == 0 && lost.Data.empty());
	// 0x1000 cells: 0x2000 bytes of tile indices, then 0x1000 + 0x1000.
	map.Cells.Capacity = 0x1000;
	Sink planes;
	int const planesAnswer = map.Write_IsoMapPack(&planes);
	Bytes const flat = Unpack<LCWStraw>(planes.Data, 0x5000);
	Check("pack: two blocks", planesAnswer == static_cast<int>(planes.Data.size()) && flat.size() == 0x4000);
	Check("pack: planes", flat.size() == 0x4000 && flat[0] == 0xFF && flat[1] == 0xFF && flat[2] == 0x23 && flat[3] == 0x01
		&& flat[4] == 0xFF && flat[0x2000] == 0 && flat[0x2001] == 2 && flat[0x3001] == 0);
	pointers[1] = nullptr;
	map.Cells.Capacity = static_cast<int>(pointers.size());

	CellStruct where{};
	Check("threat cell", MapClass::ThreatPosedIndexToCell(&where, 0x83) == &where && where.X == 2 && where.Y == 2);
	MapClass::ThreatPosedIndexToCell(&where, 5 * 130 + 7);
	Check("threat cell: block 7, 5", where.X == 26 && where.Y == 18);

	CellLevelPassabilityStruct entries[4] = {{0, 0, 11}, {0, 0, 12}, {0, 0, 13}, {0, 0, 14}};
	CellLevelPassabilityStruct * const savedLevels = map.LevelAndPassability;
	int const savedValid = map.ValidMapCellCount;
	map.LevelAndPassability = entries;
	map.ValidMapCellCount = 4;
	map.MapRect = RectangleStruct{0, 0, 1, 1}; // a row of 3
	Check("zone: 1, 0", map.GetZoneArrayIndex(CellStruct{1, 0}) == 12);
	Check("zone: 0, 1", map.GetZoneArrayIndex(CellStruct{0, 1}) == 14);
	Check("zone: clamped high", map.GetZoneArrayIndex(CellStruct{2, 4}) == 14);
	Check("zone: negative", map.GetZoneArrayIndex(CellStruct{-5, 0}) == 11);
	map.LevelAndPassability = savedLevels;
	map.ValidMapCellCount = savedValid;

	map.MapRect = RectangleStruct{0, 0, 10, 10};
	int type = -5;
	int zone = -5;
	Check("house zone: the zero cell", !map.FindHouseZone(CellStruct{0, 0}, &type, &zone) && zone == -5);
	Check("house zone: outside", !map.FindHouseZone(CellStruct{1, 1}, &type, &zone) && zone == -5);
	Check("house zone: no houses", HouseClass::ArrayCount != 0 || (!map.FindHouseZone(CellStruct{6, 5}, &type, &zone) && zone == -5));

	map.Cells.Items = savedItems;
	map.Cells.Capacity = savedCapacity;
	map.MapRect = savedRect;
}

} // namespace

int main()
{
	mkdir("w26a08_batch.d", 0755);
	if (chdir("w26a08_batch.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	StringTable::Labels = new CSFLabel[1];
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;

	Test_Tiles();
	Test_Kamikaze();
	Test_Lcw();
	Test_Load_Screen();
	Test_Dialogs();
	Test_Save_Name();
	Test_Map();

	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w26a08_batch: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
