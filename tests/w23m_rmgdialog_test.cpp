// Wave 23b (middle range): the random map dialog (mapseed/rmgdialog.cpp:
// the settings read back from the controls, the type's ranges and the
// whole settings drawn, the tour's ladder settings, the dialog run, the
// tour match's cached map and the dialog procedure) and the lobby's
// random map (ui/netsharerandom.cpp), with the dialogs staged by
// W23dStage, a string table without labels, a DirectDraw of our own for
// the pictures, and the PCX writer (Write_PCX_File 0x7B05C0, converted in
// this wave by the upper range) run for real: the header of the picture
// file it writes (RandMap.img) is checked. Expected
// values by hand from the disassembly: the generator's draws with
// Randomizer::Disabled (each its minimum), or their bounds over many
// draws. Not pinned here: the generate command (0x620) and the cache's
// generating path, which run the whole generator.
// VERIFIES 0x596C70
// VERIFIES 0x597260
// VERIFIES 0x597380
// VERIFIES 0x597430
// VERIFIES 0x595BC0
// VERIFIES 0x595FB0
// VERIFIES 0x596300
// VERIFIES 0x5E8590
#include "w24u_b_standins.h"
#include "w23d_stage.h"
#include "w13s_ddraw.h"

#include "convert/bytepalette.h"
#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "ipx/modemlobby.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgdialog.h"
#include "platform/ddraw.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "runtime/refcountptr.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/wwmouseclass.h"
#include "wol/sinkoptions.h"
#include "wol/wdt.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

using W23dStage::Item;

MapSeedClass & Seed()
{
	return MapSeedClass::Instance;
}

// The lists' selections: CB_GETCURSEL answers 0x100 + the control, and
// CB_GETITEMDATA of that the control's value; the slider's TBM_GETPOS the
// players.
std::map<int, int> Selected;
int Players = 2;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	int const control = value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
	if (message == 0x147) {
		return 0x100 + control;
	}
	if (message == 0x150 && static_cast<int>(wParam) == 0x100 + control) {
		return Selected[control];
	}
	if (message == 0x400 && control == 0x3EB) {
		return Players;
	}
	return 0;
}

// The dialog's controls showing the settings as they are.
void Show(MapSeedClass const & seed)
{
	Selected[0x405] = seed.MapType;
	Selected[0x407] = seed.Theater;
	Selected[0x408] = seed.Resources;
	Selected[0x3EA] = seed.Time;
	Selected[0x406] = seed.Width;
	Players = seed.NumPlayers;
}

std::vector<std::pair<int, int>> Enables()
{
	std::vector<std::pair<int, int>> out;
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		out.emplace_back(static_cast<int>(reinterpret_cast<std::uintptr_t>(call.Window) - 0x10000),
			static_cast<int>(call.WParam));
	}
	return out;
}

void Vegetation(int const (&minimums)[5], int const (&maximums)[5])
{
	Seed().RMGVegetationMinimums.Clear();
	Seed().RMGVegetationMaximums.Clear();
	for (int i = 0; i < 5; ++i) {
		Seed().RMGVegetationMinimums.AddItem(minimums[i]);
		Seed().RMGVegetationMaximums.AddItem(maximums[i]);
	}
}

void Test_Randomize_For_Type()
{
	Vegetation({10, 150, -5, 40, 0}, {30, 60, 70, 20, 0});
	MapSeedClass & seed = Seed();
	Randomizer::Global.Disabled = true;
	struct Expect { int Water, Rugged, Urban, Access, Region, Vegetation; };
	Expect const expected[5] = {
		{75, 20, 0, 0, 50, 10},  // vegetation 10 .. 30
		{0, 20, 0, 0, 0, 60},    // 150 to 100, above 60: 60
		{50, 20, 0, 0, 35, 0},   // -5 to 0
		{0, 20, 0, 0, 0, 20},    // 40 above 20: 20
		{0, 20, 0, 0, 0, 0},
	};
	bool ok = true;
	for (int type = 0; type < 5; ++type) {
		seed.Resources = type % 4;
		seed.Seed = 77;
		seed.Randomize_For_Type(type);
		Expect const & e = expected[type];
		ok = ok && seed.WaterAmount == e.Water && seed.Ruggedness == e.Rugged && seed.UrbanPresence == e.Urban
			&& seed.Accessibility == e.Access && seed.RegionSize == e.Region && seed.Vegetation == e.Vegetation
			&& seed.Tiberium == (type % 4) * 20 && seed.TiberiumLayout == 0 && seed.Seed == 0;
	}
	Check("type: each table's minimum, vegetation clamped, tiberium 20 a step", ok);
	Randomizer::Global.Disabled = false;

	// The maximums, over many draws: type 1 (water up to 25) and type 4
	// (urban 0, accessibility up to 20, region up to 50).
	int lowWater = 1000, highWater = -1, highUrban = -1, highAccess = -1, highRegion = -1, highLayout = -1;
	int lowRugged = 1000, highRugged = -1, highSeed = -1;
	for (int i = 0; i < 4000; ++i) {
		seed.Randomize_For_Type(i % 2 == 0 ? 1 : 4);
		if (i % 2 == 0) {
			lowWater = std::min(lowWater, seed.WaterAmount);
			highWater = std::max(highWater, seed.WaterAmount);
		} else {
			highUrban = std::max(highUrban, seed.UrbanPresence);
			highAccess = std::max(highAccess, seed.Accessibility);
			highRegion = std::max(highRegion, seed.RegionSize);
		}
		lowRugged = std::min(lowRugged, seed.Ruggedness);
		highRugged = std::max(highRugged, seed.Ruggedness);
		highLayout = std::max(highLayout, seed.TiberiumLayout);
		highSeed = std::max(highSeed, seed.Seed);
	}
	Check("type: the bounds reached", lowWater == 0 && highWater == 25 && highUrban == 0 && highAccess == 20
		&& highRegion == 50 && lowRugged == 20 && highRugged == 100 && highLayout == 100 && highSeed <= 0xFFFF
		&& highSeed > 0xF000);
}

void Test_Randomize()
{
	Vegetation({10, 150, -5, 40, 0}, {30, 60, 70, 20, 0});
	MapSeedClass & seed = Seed();
	seed.Theater = 1;
	seed.MapType = 3;
	seed.Time = 2;
	seed.Resources = 3;
	seed.Width = 2;
	seed.Height = 3;
	seed.NumPlayers = 12; // clamped to 8
	seed.DescriptionBuffer[0] = u'x';
	seed.DescriptionBuffer[1] = 0;
	Randomizer::Global.Disabled = true;
	seed.Randomize();
	Randomizer::Global.Disabled = false;
	std::u16string const description(seed.DescriptionBuffer);
	Check("randomize: each the minimum (theater 0 below 50)", seed.Theater == 0 && seed.MapType == 1
		&& seed.Time == 0 && seed.Resources == 0 && seed.Width == 0 && seed.Height == 0);
	// Tiberium is 0 from the type's draw (resources 0), then 1 from the
	// clamp at the end (Clamp_Settings holds it to 1 .. 100).
	Check("randomize: the type's ranges (type 1)", seed.WaterAmount == 0 && seed.Ruggedness == 20
		&& seed.Vegetation == 60 && seed.Tiberium == 1 && seed.Seed == 0);
	Check("randomize: the description again", description == u"MISSING:'TXT_RANDOM_MAP_DESCRIPTION'");
	Check("randomize: clamped", seed.NumPlayers == 8);

	// Theater 1 from a draw of 50: over many draws both come up, and the
	// map type stays 1 .. 4.
	int theaters[2] = {};
	int lowType = 9, highType = -1;
	for (int i = 0; i < 400; ++i) {
		seed.Randomize();
		++theaters[seed.Theater == 1 ? 1 : 0];
		lowType = std::min(lowType, seed.MapType);
		highType = std::max(highType, seed.MapType);
	}
	Check("randomize: both theaters, about half each", theaters[0] > 150 && theaters[1] > 150);
	Check("randomize: types 1 .. 4", lowType == 1 && highType == 4);
}

void Test_Read_Dialog()
{
	Vegetation({10, 10, 10, 10, 10}, {10, 10, 10, 10, 10});
	MapSeedClass & seed = Seed();
	seed.MapType = 2;
	seed.Theater = 1;
	seed.Resources = 1;
	seed.Time = 3;
	seed.Width = 2;
	seed.Height = 0;
	seed.NumPlayers = 4;
	seed.WaterAmount = 33;
	seed.Seed = 0x12345; // clamped to 0xFFFF
	seed.Preview = new PreviewClass();
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	Show(seed);
	RMG::SettingsChanged = false;
	int dialog = 0;
	seed.Read_Dialog(&dialog);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	std::vector<int> order;
	for (W23dStage::Call const & call : sent) {
		order.push_back(static_cast<int>(reinterpret_cast<std::uintptr_t>(call.Window) - 0x10000));
	}
	Check("read: the controls in order (two messages a list)", order == std::vector<int>{0x405, 0x405, 0x407,
		0x407, 0x408, 0x408, 0x3EA, 0x3EA, 0x406, 0x406, 0x3EB});
	Check("read: the messages", sent.size() == 11 && sent[0].Message == 0x147 && sent[1].Message == 0x150
		&& sent[1].WParam == 0x100 + 0x405 && sent[10].Message == 0x400);
	Check("read: nothing changed, nothing drawn", seed.WaterAmount == 33 && seed.Preview != nullptr
		&& !RMG::SettingsChanged);
	Check("read: the height from the width, clamped", seed.Height == 2 && seed.Seed == 0xFFFF);

	// A changed list: the type's ranges drawn, the preview gone, the flag
	// cleared.
	Randomizer::Global.Disabled = true;
	Selected[0x407] = 0;
	seed.Read_Dialog(&dialog);
	Check("read: a changed theater", seed.Theater == 0 && seed.WaterAmount == 50 && seed.Preview == nullptr
		&& !RMG::SettingsChanged && seed.Vegetation == 10);

	// The flag from before is enough.
	seed.WaterAmount = 33;
	RMG::SettingsChanged = true;
	seed.Read_Dialog(&dialog);
	Check("read: the flag set before", seed.WaterAmount == 50 && !RMG::SettingsChanged);

	// The players and the size.
	seed.WaterAmount = 33;
	Players = 6;
	seed.Read_Dialog(&dialog);
	Check("read: the players", seed.NumPlayers == 6 && seed.WaterAmount == 50);
	seed.WaterAmount = 33;
	Selected[0x406] = 1;
	seed.Read_Dialog(&dialog);
	Check("read: the size", seed.Width == 1 && seed.Height == 1 && seed.WaterAmount == 50);
	Randomizer::Global.Disabled = false;
	W23dStage::Remove();
}

void Test_Apply_Ladder_Rules()
{
	MapSeedClass & seed = Seed();
	SessionClass & session = SessionClass::Instance;
	seed.NumPlayers = 2;
	seed.Seed = 5;
	// No tour game: nothing.
	session.GameMode = 3;
	seed.Apply_Ladder_Rules();
	Check("ladder: not a tour game, nothing", seed.NumPlayers == 2 && seed.Seed == 5);

	auto * const territory = new WDTTerritory;
	territory->Key = 7;
	territory->unknown_0C = 0x1234;
	territory->unknown_12 = 2;
	territory->unknown_13 = 9; // above 3: 1
	territory->unknown_1C = 3;
	territory->unknown_1D = 1;
	territory->unknown_1E = 2; // time 0
	unsigned char const values[8] = {11, 22, 33, 44, 55, 66, 77, 88};
	for (int i = 0; i < 8; ++i) {
		territory->unknown_1F[i * 3 + 2] = values[i];
	}
	territory->Resources = 3; // +0x18
	auto * const conflict = new WorldDominationTour::Conflict;
	conflict->unknown_08.Assign(territory);
	rc_ptr<WorldDominationTour::Conflict> items[1];
	items[0].Assign(conflict);
	auto * const campaign = new WorldDominationTour::Campaign;
	campaign->Conflicts.Items = items;
	campaign->Conflicts.Count = 1;
	WOL::CurrentCampaign.Assign(campaign);

	session.GameMode = 4;
	session.unknown_0C = 3;
	session.unknown_08 = 7;
	seed.Apply_Ladder_Rules();
	Check("ladder: the territory's settings", seed.Seed == 0x1234 && seed.Width == 2 && seed.Height == 1
		&& seed.NumPlayers == 4 && seed.Time == 0 && seed.MapType == 3 && seed.Theater == 1);
	Check("ladder: the triples' third bytes", seed.RegionSize == 11 && seed.Accessibility == 22
		&& seed.Ruggedness == 33 && seed.WaterAmount == 44 && seed.Tiberium == 55 && seed.TiberiumLayout == 66
		&& seed.Vegetation == 77 && seed.UrbanPresence == 88 && seed.Resources == 3);
	Check("ladder: the reference given back", territory->RefCount == 1);

	// The time's map and a seed of 0 drawn.
	int const times[5][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 3}, {7, 1}};
	bool timesOk = true;
	for (auto const & pair : times) {
		territory->unknown_1E = static_cast<unsigned char>(pair[0]);
		seed.Apply_Ladder_Rules();
		timesOk = timesOk && seed.Time == pair[1];
	}
	Check("ladder: the time 0 1, 1 2, 2 0, 3 3, other 1", timesOk);
	territory->unknown_0C = 0;
	territory->unknown_12 = 3;
	int const before = Randomizer::Global.Next1;
	seed.Apply_Ladder_Rules();
	Check("ladder: seed 0 drawn", Randomizer::Global.Next1 != before && seed.Seed >= 0 && seed.Seed <= 0xFFFF
		&& seed.Width == 3);

	// Another key: nothing.
	seed.NumPlayers = 2;
	session.unknown_08 = 9;
	seed.Apply_Ladder_Rules();
	Check("ladder: no territory, nothing", seed.NumPlayers == 2);

	session.GameMode = 3;
	session.unknown_0C = 0;
	session.unknown_08 = 0;
	WOL::CurrentCampaign.Assign(nullptr);
	items[0].Assign(nullptr);
}

// ---- the dialog run ----------------------------------------------------------

int ServiceCalls = 0;
bool ServiceSawSet = false;

bool Service()
{
	++ServiceCalls;
	ServiceSawSet = RMG::IdleCallBack == &Service
		&& Seed().Callback == reinterpret_cast<void (*)()>(&Service);
	return false;
}

// The header of the picture file written (RandMap.img), the file removed
// after; empty when there is none.
std::vector<unsigned char> Taken_Picture()
{
	std::vector<unsigned char> header;
	if (std::FILE * const file = std::fopen("RandMap.img", "rb")) {
		header.resize(0x80);
		header.resize(std::fread(header.data(), 1, 0x80, file));
		std::fclose(file);
		std::remove("RandMap.img");
	}
	return header;
}

// A PCX header (ZSoft 10, version 5, run-length, 8 bits) with `planes`
// planes (any for 0) and a window of `width` x `height` (any for 0).
bool Is_Pcx(std::vector<unsigned char> const & header, int planes = 0, int width = 0, int height = 0)
{
	if (header.size() != 0x80 || header[0] != 10 || header[1] != 5 || header[2] != 1 || header[3] != 8) {
		return false;
	}
	int const right = header[8] | (header[9] << 8);
	int const bottom = header[10] | (header[11] << 8);
	return (planes == 0 || header[0x41] == planes) && (width == 0 || right == width - 1)
		&& (height == 0 || bottom == height - 1);
}

void Test_Random_Map_Dialog()
{
	MapSeedClass & seed = Seed();
	// Answered on the wait's first pump, round 2: rounds 0 and 1 are the
	// pumps of the input manager lent by w24u_b_standins.h (the executable
	// always has one: FIX UIFocusNoInputManager).
	W23dStage::Install([](int round) {
		if (round == 2) {
			*W23dStage::Answer_Of() = 1;
		}
	});
	std::remove("RandMap.img");
	seed.Preview = new PreviewClass();
	seed.Preview->ImageSurface = new DSurface(4, 3, true, false); // freed with the preview
	int const planes = seed.Preview->ImageSurface->GetBytesPerPixel() == 2 ? 3 : 1;
	seed.LastSettings = new MapSeedClass();
	seed.MaxTrees = 7; // read again: RMGMD.INI is not there, the value is kept
	ServiceCalls = 0;
	int const answer = Random_Map_Dialog(&Service);
	Check("dialog: 0x105 with the procedure", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x105 && W23dStage::Opened[0].Proc == &Random_Map_Dialog_Proc);
	bool told = false;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		told = told || (call.Window == &W23dStage::Windows[0] && call.Message == 0x4A9 && call.WParam == 0
			&& call.LParam == 1);
	}
	Check("dialog: 0x4A9 to it", told);
	Check("dialog: the answer, the service once with its slots set", answer == 1 && ServiceCalls == 1
		&& ServiceSawSet);
	Check("dialog: the service given back", RMG::IdleCallBack == &Game::CallBack_False && seed.Callback == nullptr);
	Check("dialog: the picture written", Is_Pcx(Taken_Picture(), planes, 4, 3));
	Check("dialog: the preview and the copy gone", seed.Preview == nullptr && seed.LastSettings == nullptr);
	Check("dialog: the dialog ended", W23dStage::Destroyed.size() == 1);
	W23dStage::Remove();

	// No dialog: 0, the slots reset, a preview without a picture deleted
	// unwritten.
	W23dStage::Install();
	W23dStage::Missing.push_back(0x105);
	seed.Preview = new PreviewClass();
	RMG::IdleCallBack = &Service;
	seed.Callback = reinterpret_cast<void (*)()>(&Service);
	ServiceCalls = 0;
	Check("dialog: none, 0", Random_Map_Dialog(&Service) == 0 && ServiceCalls == 0 && Taken_Picture().empty()
		&& seed.Preview == nullptr && RMG::IdleCallBack == &Game::CallBack_False && seed.Callback == nullptr);
	W23dStage::Remove();
}

// ---- the tour match's cached map ------------------------------------------------

struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

MakingDirectDraw directDraw;

// A 24-bit PCX of 2 x 2 (three planes; each line's bytes literal, a byte of
// 0xC0 or more as a run of one), or with `good` false a file that is none.
std::vector<unsigned char> Pcx(bool good)
{
	std::vector<unsigned char> out(128, 0);
	out[0] = good ? 10 : 0;
	out[1] = good ? 5 : 0;
	out[2] = 1;
	out[3] = good ? 8 : 0;
	out[8] = 1;
	out[10] = 1;
	out[0x41] = 3;
	out[0x42] = 2;
	for (int i = 0; i < 12; ++i) {
		out.push_back(static_cast<unsigned char>(0x10 * i));
	}
	return out;
}

void Write_File(char const * name, std::vector<unsigned char> const & bytes)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

// The cache file's name for the settings as they are.
std::string Cache_Name()
{
	char * const hash = NetShare::Settings_Hash_Text();
	std::string name = std::string("rmcache\\") + hash + ".mmp";
	::operator delete(hash);
	return name;
}

void Test_Generate_Random_Map()
{
	MapSeedClass & seed = Seed();
	seed.NumPlayers = 2;
	seed.Preview = nullptr;
	seed.LastSettings = nullptr;
	RMG::IdleCallBack = &Game::CallBack_False;
	std::string const name = Cache_Name();
	Write_File(name.c_str(), Pcx(true));
	std::remove("RandMap.img");
	int dialog = 0;
	Generate_Random_Map(&dialog, &Service);
	Check("cache: the picture read and written out", Is_Pcx(Taken_Picture()));
	Check("cache: nothing generated, the preview gone", seed.Preview == nullptr && seed.LastSettings == nullptr
		&& RMG::IdleCallBack == &Game::CallBack_False && seed.Callback == nullptr);

	// A tour game: four players before the hash is taken.
	auto * const territory = new WDTTerritory;
	territory->Key = 7;
	auto * const conflict = new WorldDominationTour::Conflict;
	conflict->unknown_08.Assign(territory);
	rc_ptr<WorldDominationTour::Conflict> items[1];
	items[0].Assign(conflict);
	auto * const campaign = new WorldDominationTour::Campaign;
	campaign->Conflicts.Items = items;
	campaign->Conflicts.Count = 1;
	WOL::CurrentCampaign.Assign(campaign);
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.unknown_0C = 3;
	SessionClass::Instance.unknown_08 = 7;
	seed.NumPlayers = 4;
	std::string const tourName = Cache_Name();
	seed.NumPlayers = 2;
	Write_File(tourName.c_str(), Pcx(true));
	Generate_Random_Map(&dialog, &Service);
	Check("cache: a tour game's four players", seed.NumPlayers == 4 && Is_Pcx(Taken_Picture()));
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.unknown_0C = 0;
	SessionClass::Instance.unknown_08 = 0;
	WOL::CurrentCampaign.Assign(nullptr);
	items[0].Assign(nullptr);
	std::remove(name.c_str());
	std::remove(tourName.c_str());
}

// ---- the procedure ----------------------------------------------------------------

int Validates = 0;

std::intptr_t Proc(unsigned message, std::uintptr_t wParam, std::intptr_t lParam = 0)
{
	return Random_Map_Dialog_Proc(&W23dStage::Windows[0], message, wParam, lParam);
}

void Test_Procedure()
{
	MapSeedClass & seed = Seed();
	Vegetation({10, 10, 10, 10, 10}, {10, 10, 10, 10, 10});
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	int answer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	Platform::ValidateRectHandler = [](void *, void const *) {
		++Validates;
		return 1;
	};
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;

	// The start.
	scenario.Random.Disabled = true;
	seed.Seed = -1;
	RMG::unknown_82B02C = 5;
	RMG::ChangeOnGenerate = false;
	RMG::SettingsChanged = false;
	seed.MapType = 2;
	Check("start: 0", Proc(0x497, 0) == 0);
	Check("start: the word, the seed from the scenario's generator", RMG::unknown_82B02C == -1 && seed.Seed == 0
		&& RMG::SettingsChanged && RMG::ChangeOnGenerate);
	Check("start: generate on, no files: load and delete off, done and save off",
		Enables() == std::vector<std::pair<int, int>>{{0x620, 1}, {0x6C2, 0}, {0x6C4, 0}, {0x6C5, 0}, {0x6C3, 0}});
	bool filled = false;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		filled = filled || (call.Window == Item(0x3EB) && call.Message == 0x406);
	}
	Check("start: the controls filled", filled);
	scenario.Random.Disabled = false;
	Unsorted::ArmageddonMode = true;
	W23dStage::Log.clear();
	seed.Seed = 9;
	RMG::SettingsChanged = false;
	Proc(0x497, 0);
	Check("start: no generate in an Armageddon game, a seed kept", !Enables().empty()
		&& Enables()[0] == std::make_pair(0x620, 0) && seed.Seed == 9 && !RMG::SettingsChanged);
	Unsorted::ArmageddonMode = false;

	// The slider and the lists.
	Show(seed);
	W23dStage::Log.clear();
	Players = 5;
	Check("slider: 0", Proc(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x3EB))) == 0);
	Check("slider: done and save off, read back, invalidated", Enables()
		== std::vector<std::pair<int, int>>{{0x6C5, 0}, {0x6C3, 0}} && seed.NumPlayers == 5
		&& W23dStage::Calls('I').size() == 1 && W23dStage::Calls('I')[0].WParam == 0);
	W23dStage::Log.clear();
	Players = 6;
	Proc(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x3EA)));
	Proc(0x114, 0, 0);
	Check("slider: another control or none, nothing", W23dStage::Log.empty() && seed.NumPlayers == 5);
	Proc(0x111, 0x405); // not a selection change
	Check("list: another notification, nothing", W23dStage::Log.empty());
	Selected[0x408] = 2;
	Check("list: 0", Proc(0x111, 0x408 | (1u << 16), reinterpret_cast<std::intptr_t>(Item(0x408))) == 0);
	Check("list: read back", seed.Resources == 2 && seed.NumPlayers == 6 && W23dStage::Calls('I').size() == 1
		&& Enables() == std::vector<std::pair<int, int>>{{0x6C5, 0}, {0x6C3, 0}});

	// Cancel.
	Check("cancel: 1", Proc(0x111, 0x5C0) == 1 && answer == 2);

	// Randomize: the preview gone, the settings drawn (each its minimum).
	answer = 0;
	seed.Preview = new PreviewClass();
	W23dStage::Log.clear();
	Randomizer::Global.Disabled = true;
	Check("randomize: 0", Proc(0x111, 0x621) == 0);
	Randomizer::Global.Disabled = false;
	Check("randomize: drawn", seed.Theater == 0 && seed.MapType == 1 && seed.Time == 0 && seed.Resources == 0
		&& seed.Width == 0 && seed.WaterAmount == 0 && seed.Seed == 0);
	Check("randomize: the preview gone, done and save off, invalidated", seed.Preview == nullptr
		&& Enables() == std::vector<std::pair<int, int>>{{0x6C5, 0}, {0x6C3, 0}}
		&& W23dStage::Calls('I').size() == 1);

	// The paint: the start points (which validate first) with a preview.
	Validates = 0;
	Check("paint: 0", Proc(0xF, 0) == 0 && Validates == 1);
	seed.Preview = new PreviewClass();
	Validates = 0;
	Proc(0xF, 0);
	Check("paint: with a preview", Validates == 2);

	// Load: no load dialog, the mouse shown until its count is 0.
	WWMouseClass mouse;
	WWMouseClass::Instance = &mouse;
	mouse.RefCount = -3;
	W23dStage::Missing.push_back(0xB7);
	W23dStage::Log.clear();
	RMG::ChangeOnGenerate = true;
	Show(seed);
	Check("load: 0", Proc(0x111, 0x6C2) == 0);
	Check("load: not loaded, the flag kept, the mouse shown", RMG::ChangeOnGenerate && mouse.RefCount == 0);

	// Done with a picture: no generating, nothing written; answer 1.
	int picture = 0;
	seed.Preview->ImageSurface = reinterpret_cast<DSurface *>(&picture);
	answer = 0;
	Check("done: 1", Proc(0x111, 0x6C5) == 1 && answer == 1);
	seed.Preview->ImageSurface = nullptr;
	delete seed.Preview;
	seed.Preview = nullptr;

	// Other messages and commands: 0.
	answer = 0;
	Check("other: 0", Proc(0x111, 0x999) == 0 && Proc(0x200, 0) == 0 && answer == 0);

	WWMouseClass::Instance = nullptr;
	ScenarioClass::Instance = nullptr;
	Platform::ValidateRectHandler = nullptr;
	W23dStage::Remove();
}

// ---- the lobby's random map --------------------------------------------------------

bool (*SeenService)() = nullptr;

void Test_Choose_Random_Map()
{
	MapSeedClass & seed = Seed();
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 6; // no service of its own
	W23dStage::Install([](int round) {
		if (round == 0) {
			SeenService = RMG::IdleCallBack;
			*W23dStage::Answer_Of() = 2;
		}
	});
	WOL::PreviewReady = false;
	Check("lobby: cancelled, -1", NetShare::Choose_Random_Map() == -1 && !WOL::PreviewReady
		&& SeenService == &Game::CallBack_False);
	W23dStage::Remove();

	// Every pump answers 1 (the dialog is run twice on this stage).
	W23dStage::Install([](int) {
		if (int * const answer = W23dStage::Answer_Of()) {
			*answer = 1;
		}
	});
	std::u16string const text = u"A map";
	std::memcpy(seed.DescriptionBuffer, text.c_str(), (text.size() + 1) * sizeof(WideChar));
	auto * const old = new PreviewClass();
	ModemLobby::Preview = old;
	int const count = session.MultiMission.Count;
	char * const hash = NetShare::Settings_Hash_Text();
	std::string const digest = hash;
	::operator delete(hash);
	int const index = NetShare::Choose_Random_Map();
	Check("lobby: a new mission at the old count", index == count && session.MultiMission.Count == count + 1);
	if (session.MultiMission.Count == count + 1) {
		::MultiMission const & mission = *session.MultiMission.Items[count];
		Check("lobby: the mission", std::strcmp(mission.FileName, "RandMap.Sed") == 0
			&& std::u16string(mission.Description) == text && digest == mission.Digest
			&& mission.MinPlayers == 2 && mission.MaxPlayers == 4);
	}
	Check("lobby: preview ready, a new lobby preview", WOL::PreviewReady && ModemLobby::Preview != nullptr);
	RawFileClass saved("RandMap.Sed");
	Check("lobby: the settings saved", saved.Exists(false));

	// Again: the random map found takes the new description.
	std::u16string const other = u"Other";
	std::memcpy(seed.DescriptionBuffer, other.c_str(), (other.size() + 1) * sizeof(WideChar));
	Check("lobby: found again", NetShare::Choose_Random_Map() == count && session.MultiMission.Count == count + 1
		&& std::u16string(session.MultiMission.Items[count]->Description) == other);
	W23dStage::Remove();

	delete session.MultiMission.Items[count];
	session.MultiMission.Count = count;
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	std::remove("RandMap.Sed");
	session.GameMode = 3;
}

} // namespace

int main()
{
	mkdir("w23m_rmgdialog.d", 0755);
	if (chdir("w23m_rmgdialog.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
#ifdef _WIN32
	// "rmcache\" names a directory on Windows (on POSIX the backslash is
	// part of one file's name): the game's install has it.
	mkdir("rmcache", 0755);
#endif
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	// A network game's wait is only the message pump.
	SessionClass::Instance.GameMode = 3;
	Game::InMainLoop = true;

	Test_Randomize_For_Type();
	Test_Randomize();
	Test_Read_Dialog();
	Test_Apply_Ladder_Rules();
	Test_Random_Map_Dialog();
	Test_Generate_Random_Map();
	Test_Procedure();
	Test_Choose_Random_Map();

	Game::InMainLoop = false;
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w23m_rmgdialog: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
