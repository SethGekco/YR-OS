// Wave 23u: the World Domination Tour's campaign (wol/wdtcampaign.cpp,
// its destructor in wol/wdt.cpp) and three map functions (wol/wdtmap.cpp).
// The campaign's constructor makes a conflict of every territory the
// current turn's row gives owner 1 (value 0), from the last index down,
// skipping indexes past the state's territories and empty ones, growing
// its vector by 10 past the first 4; then reads its section of
// WDTHist.INI (CampaignID, negative as 0; when it is the properties'
// id the four LastDay<region> words, negative as 0, and PlayerFaction).
// Mark_Read and Set_Player_Faction write WDTHist.ini, keeping what is
// there. The test runs in its own directory (w23u_wdtcampaign.d) for the
// history files. The map's maker, its click map lookup and the palette
// entry's destructor follow. The program's operator new and delete are
// replaced to count the blocks alive (as w22u_wdtstate_test does), so the
// destructors are seen freeing what the campaign made. Expected values by
// hand from the sources, the pseudocode and the disassembly.

#include "convert/convertclass.h"
#include "file/cdfileclass.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"
#include "wol/wdt.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace
{

int failures = 0;
int blocksAlive = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace
{

using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::Conflict;
using WorldDominationTour::History;
using WorldDominationTour::MapAnimationPalette;
using WorldDominationTour::SelectionLayout;

std::string Narrow(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string();
}

void Write(char const * name, char const * text)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

bool Exists(char const * name)
{
	return ::access(name, F_OK) == 0;
}

// [section] key of the history file the writers save (WDTHist.ini).
int Saved(char const * section, char const * key, int otherwise)
{
	CDFileClass file("WDTHist.ini");
	INIClass ini;
	ini.Load(file, false);
	return ini.ReadInteger(section, key, otherwise);
}

int territoriesGone = 0;

struct TerritoryProbe : WDTTerritory
{
	~TerritoryProbe() override { ++territoriesGone; }
};

// A tour state with `cells` territories a turn and `turns` turns (its
// Campaign_ID +0x18 is `id`), the rows given, and the territories listed
// (null for an empty item).
WDTState * Make_State(int id, int cells, int turns, unsigned char const * rows, std::vector<WDTTerritory *> const & list)
{
	auto * const state = new WDTState;
	state->unknown_18 = id;
	state->unknown_20 = cells;
	state->unknown_24 = turns;
	state->Grid = static_cast<unsigned char **>(::operator new(turns * sizeof(unsigned char *)));
	for (int row = 0; row < turns; ++row) {
		state->Grid[row] = static_cast<unsigned char *>(::operator new(cells));
		std::memcpy(state->Grid[row], rows + row * cells, cells);
	}
	state->Territories.SetCapacity(static_cast<int>(list.size()), nullptr);
	for (std::size_t i = 0; i < list.size(); ++i) {
		state->Territories.Items[i].Assign(list[i]);
	}
	state->Territories.Count = static_cast<int>(list.size());
	return state;
}

WDTTerritory const * Target(Campaign const & campaign, int index)
{
	auto const * const conflict = static_cast<Conflict const *>(campaign.Conflicts.Items[index].Pointer);
	return conflict != nullptr ? static_cast<WDTTerritory const *>(conflict->unknown_08.Pointer) : nullptr;
}

void TestConstructor()
{
	// Five territories, three turns; the current turn (2) owns 0 0 0 2 0:
	// index 4 is past the four listed, 3 is owner 3, 2 is empty, 1 and 0
	// are conflicts (in that order). Turns 0 and 1 own nothing of 1.
	unsigned char const rows[15] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 2, 0};
	auto * const a = new TerritoryProbe;
	auto * const b = new TerritoryProbe;
	auto * const c = new TerritoryProbe;
	WDTState * const state = Make_State(77, 5, 3, rows, {a, b, nullptr, c});
	rc_ptr<WDTState> holder;
	holder.Assign(state);
	rc_ptr<CampaignProperties> properties;
	CampaignProperties::Make(&properties, holder);
	auto * const props = static_cast<CampaignProperties *>(properties.Pointer);
	Check("setup: turn 2, id 77", props->Current_Turn() == 2 && props->Campaign_ID() == 77 && state->RefCount == 2);
	Check("setup: no history file", !Exists("WDTHist.INI") && !Exists("WDTHist.ini"));

	Wstring const section("Sec");
	int const blocks = blocksAlive;
	// VERIFIES 0x764B90
	// VERIFIES 0x764F30
	{
		Campaign const campaign(section, properties);
		Check("campaign: properties held", campaign.Properties.Pointer == props && props->RefCount == 2);
		auto const * const history = static_cast<History const *>(campaign.Past.Pointer);
		Check("campaign: the history of the state", history != nullptr && history->RefCount == 1
			&& history->StateRef.Pointer == state && state->RefCount == 3);
		Check("campaign: the section copied", Narrow(campaign.Section) == "Sec"
			&& campaign.Section.PeekBuffer() != section.PeekBuffer());
		Check("campaign: no file, nothing read", campaign.CampaignID == 0 && campaign.unknown_44 == 0
			&& campaign.LastDay[0] == 0 && campaign.LastDay[1] == 0 && campaign.LastDay[2] == 0
			&& campaign.LastDay[3] == 0);
		Check("campaign: two conflicts, room for 4", campaign.Conflicts.Count == 2
			&& campaign.Conflicts.Capacity == 4 && campaign.Conflicts.CapacityIncrement == 10
			&& campaign.Conflicts.IsAllocated);
		Check("campaign: index 1 first, then 0", Target(campaign, 0) == b && Target(campaign, 1) == a);
		Check("campaign: each conflict held once", campaign.Conflicts.Items[0].Pointer->RefCount == 1
			&& campaign.Conflicts.Items[1].Pointer->RefCount == 1);
		Check("campaign: the targets held", a->RefCount == 2 && b->RefCount == 2 && c->RefCount == 1);
		Check("campaign: the turn's state released", state->RefCount == 3);
		// The campaign, its section, the conflicts' block, two conflicts and
		// the history (the campaign itself on the stack).
		Check("campaign: blocks made", blocksAlive == blocks + 5);
	}
	Check("campaign gone: all released", props->RefCount == 1 && state->RefCount == 2 && a->RefCount == 1
		&& b->RefCount == 1 && blocksAlive == blocks && territoriesGone == 0);

	// Six territories all of owner 1 on the one turn: the vector grows.
	unsigned char const all[6] = {0, 0, 0, 0, 0, 0};
	std::vector<WDTTerritory *> six;
	for (int i = 0; i < 6; ++i) {
		six.push_back(new TerritoryProbe);
	}
	WDTState * const wide = Make_State(5, 6, 1, all, six);
	rc_ptr<WDTState> wideHolder;
	wideHolder.Assign(wide);
	rc_ptr<CampaignProperties> wideProperties;
	CampaignProperties::Make(&wideProperties, wideHolder);
	{
		Campaign const campaign(section, wideProperties);
		bool order = campaign.Conflicts.Count == 6;
		for (int i = 0; order && i < 6; ++i) {
			order = Target(campaign, i) == six[5 - i];
		}
		Check("six: from the last down", order);
		Check("six: grown by the increment", campaign.Conflicts.Capacity == 14);
	}
	wideProperties.Assign(nullptr);
	wideHolder.Assign(nullptr);
	Check("six: the state and its territories freed", territoriesGone == 6);

	// Properties without a state: a history of nothing, no conflicts.
	rc_ptr<WDTState> nothing;
	rc_ptr<CampaignProperties> bare;
	CampaignProperties::Make(&bare, nothing);
	{
		Campaign const campaign(section, bare);
		auto const * const history = static_cast<History const *>(campaign.Past.Pointer);
		Check("no state: a history of nothing", history != nullptr && history->StateRef.Pointer == nullptr);
		Check("no state: no conflicts", campaign.Conflicts.Count == 0 && campaign.Conflicts.Capacity == 4);
	}

	// The history file: [Sec] of id 77 read whole; [Other] of id -5 (0):
	// not 77, nothing read; but 0 is the id of properties without a state.
	Write("WDTHist.INI",
		"[Sec]\r\nCampaignID=77\r\nLastDayXX=3\r\nLastDayNA=-2\r\nLastDayEU=5\r\nPlayerFaction=2\r\n"
		"[Other]\r\nCampaignID=-5\r\nLastDayXX=9\r\nLastDayAS=6\r\nPlayerFaction=4\r\n"
		"[NoFaction]\r\nCampaignID=77\r\nLastDayAS=1\r\n");
	{
		Campaign const campaign(section, properties);
		Check("file: [Sec] id 77", campaign.CampaignID == 77);
		Check("file: [Sec] last days, negative 0, missing 0", campaign.LastDay[0] == 3 && campaign.LastDay[1] == 0
			&& campaign.LastDay[2] == 5 && campaign.LastDay[3] == 0);
		Check("file: [Sec] faction", campaign.unknown_44 == 2);
		Check("file: the conflicts made as before", campaign.Conflicts.Count == 2);
	}
	{
		Campaign const campaign(Wstring("Other"), properties);
		Check("file: [Other] id -5 read as 0, not 77: nothing", campaign.CampaignID == 0
			&& campaign.LastDay[0] == 0 && campaign.LastDay[3] == 0 && campaign.unknown_44 == 0);
	}
	{
		Campaign const campaign(Wstring("Other"), bare);
		Check("file: [Other] id 0 for no state: read", campaign.CampaignID == 0 && campaign.LastDay[0] == 9
			&& campaign.LastDay[1] == 0 && campaign.LastDay[3] == 6 && campaign.unknown_44 == 4);
	}
	{
		Campaign const campaign(Wstring("NoFaction"), properties);
		Check("file: no PlayerFaction keeps 0", campaign.CampaignID == 77 && campaign.LastDay[3] == 1
			&& campaign.unknown_44 == 0);
	}
	{
		Campaign const campaign(Wstring("Missing"), properties);
		Check("file: a missing section, id -1 as 0", campaign.CampaignID == 0 && campaign.LastDay[0] == 0
			&& campaign.unknown_44 == 0);
	}
	std::remove("WDTHist.INI");

	// The maker: no properties, nothing made and the result kept; with
	// them a campaign held once. The deleting destructor frees it all.
	// VERIFIES 0x764B30
	// VERIFIES 0x765600
	{
		int const before = blocksAlive;
		rc_ptr<Campaign> result;
		Check("make: answers the result", Campaign::Make(&result, section, properties) == &result);
		auto * const made = static_cast<Campaign *>(result.Pointer);
		Check("make: made and held", made != nullptr && made->RefCount == 1 && made->Properties.Pointer == props
			&& Narrow(made->Section) == "Sec" && made->Conflicts.Count == 2 && a->RefCount == 2);
		Check("make: six blocks", blocksAlive == before + 6);
		rc_ptr<CampaignProperties> none;
		Check("make: no properties answers the result", Campaign::Make(&result, section, none) == &result);
		Check("make: no properties, the result kept", result.Pointer == made && made->RefCount == 1
			&& blocksAlive == before + 6);
		result.Assign(nullptr);
		Check("make: released, all freed", blocksAlive == before && a->RefCount == 1 && b->RefCount == 1
			&& props->RefCount == 1 && state->RefCount == 2);
		rc_ptr<Campaign> empty;
		Campaign::Make(&empty, section, none);
		Check("make: no properties, nothing made", empty.Pointer == nullptr && blocksAlive == before);
	}

	bare.Assign(nullptr);
	properties.Assign(nullptr);
	holder.Assign(nullptr);
	Check("constructor: the states and territories freed", territoriesGone == 9);
}

void TestWriters()
{
	unsigned char const rows[2] = {1, 1};
	WDTState * const state = Make_State(31, 1, 2, rows, {});
	rc_ptr<WDTState> holder;
	holder.Assign(state);
	rc_ptr<CampaignProperties> properties;
	CampaignProperties::Make(&properties, holder);
	Campaign campaign(Wstring("Sec"), properties);
	Check("writers: setup, turn 1, id 31", campaign.CampaignID == 0 && !Exists("WDTHist.ini"));

	// No file: made, then written.
	// VERIFIES 0x765000
	campaign.Mark_Read(1);
	Check("mark read: the id and the day", campaign.CampaignID == 31 && campaign.LastDay[1] == 1
		&& campaign.LastDay[0] == 0);
	Check("mark read: the file made", Exists("WDTHist.ini"));
	Check("mark read: written", Saved("Sec", "CampaignID", -1) == 31 && Saved("Sec", "LastDayNA", -1) == 1
		&& Saved("Sec", "LastDayXX", -1) == -1);

	// A file with more in it: kept, the two values replaced.
	Write("WDTHist.ini", "[Keep]\r\nFoo=7\r\n[Sec]\r\nCampaignID=3\r\nLastDayNA=9\r\nPlayerFaction=5\r\n");
	campaign.LastDay[3] = 44;
	state->unknown_24 = 6; // turn 5 now
	state->unknown_18 = 32;
	// (The grid has two rows; the writers read only the turn number.)
	campaign.Mark_Read(3);
	Check("mark read again: the id and the day", campaign.CampaignID == 32 && campaign.LastDay[3] == 5);
	Check("mark read again: AS written, the id replaced", Saved("Sec", "LastDayAS", -1) == 5
		&& Saved("Sec", "CampaignID", -1) == 32);
	Check("mark read again: the rest kept", Saved("Keep", "Foo", -1) == 7 && Saved("Sec", "LastDayNA", -1) == 9
		&& Saved("Sec", "PlayerFaction", -1) == 5);
	state->unknown_24 = 2;

	// The same faction: nothing written (the file removed first stays
	// away).
	// VERIFIES 0x765410
	std::remove("WDTHist.ini");
	campaign.Set_Player_Faction(0);
	Check("faction: the same, nothing written", campaign.unknown_44 == 0 && !Exists("WDTHist.ini"));
	campaign.Set_Player_Faction(3);
	Check("faction: set and written", campaign.unknown_44 == 3 && Saved("Sec", "PlayerFaction", -1) == 3);
	Write("WDTHist.ini", "[Sec]\r\nCampaignID=8\r\nPlayerFaction=1\r\n");
	campaign.Set_Player_Faction(3);
	Check("faction: the same again, the file untouched", Saved("Sec", "PlayerFaction", -1) == 1);
	campaign.Set_Player_Faction(-2);
	Check("faction: replaced, the rest kept", campaign.unknown_44 == -2 && Saved("Sec", "PlayerFaction", 0) == -2
		&& Saved("Sec", "CampaignID", -1) == 8);
	std::remove("WDTHist.ini");
}

// A click map: pixel (x, y) is x + 10 y.
struct ClickSurface : Surface
{
	ClickSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	unsigned GetPixel(Point2D const * point) override { return static_cast<unsigned>(point->X + 10 * point->Y); }
};

// A surface that records its fills (the map's destructor fills Hidden).
struct Recorder : Surface
{
	Recorder(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	std::vector<unsigned> Fills;
};

// An 8-bit surface for a palette.
struct ByteSurface : Surface
{
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 1; }
};

void TestMap(Recorder & hidden)
{
	// VERIFIES 0x767FB0
	{
		// (The recorder's own vector reserved first: its block is not the
		// map's.)
		hidden.Fills.clear();
		hidden.Fills.reserve(8);
		int const before = blocksAlive;
		rc_ptr<WorldDominationTour::Map> made;
		Check("map make: answers the result", SelectionLayout::Make(&made, 3, 9, 2) == &made);
		auto * const map = static_cast<SelectionLayout *>(made.Pointer);
		Check("map make: made and held", map != nullptr && map->RefCount == 1 && map->unknown_08 == 3
			&& map->unknown_0C == 9 && map->Side == 2 && map->ClickMap == nullptr && map->Territories.Count == 0
			&& map->Territories.CapacityIncrement == 10 && map->Palettes.IsInitialized
			&& Narrow(map->OverlayPrefix).empty());
		made.Assign(nullptr);
		Check("map make: released, destroyed (Hidden filled) and freed",
			hidden.Fills.size() == 1 && hidden.Fills[0] == 0 && blocksAlive == before);
	}

	// VERIFIES 0x769330
	{
		SelectionLayout map;
		Point2D const corner{5, 7};
		if constexpr (Fixes::Enabled) { // (the executable reads through the null map: FIX WDTClickMapNull)
			Check("territory at: no click map -1", map.Territory_At(&corner) == -1);
		}
		ClickSurface click(4, 3);
		map.ClickMap = &click;
		map.Origin = Point2D{5, 7};
		Point2D const last{8, 9};
		Point2D const middle{6, 8};
		Check("territory at: the pixel less the origin", map.Territory_At(&corner) == 0
			&& map.Territory_At(&last) == 23 && map.Territory_At(&middle) == 11);
		Point2D const right{9, 7};
		Point2D const left{4, 7};
		Point2D const below{5, 10};
		Point2D const above{5, 6};
		Check("territory at: outside -1", map.Territory_At(&right) == -1 && map.Territory_At(&left) == -1
			&& map.Territory_At(&below) == -1 && map.Territory_At(&above) == -1);
		map.Origin = Point2D{-2, 0};
		Point2D const origin{0, 0};
		Check("territory at: a negative origin", map.Territory_At(&origin) == 2);
		map.ClickMap = nullptr; // not the map's to delete
	}

	// The palette entry: its palette deleted (it leaves ConvertClass::
	// Array), its name freed.
	// VERIFIES 0x7692D0
	{
		BytePalette palette;
		for (int i = 0; i < 256; ++i) {
			palette.Entries[i] = ColorStruct{static_cast<unsigned char>(i), static_cast<unsigned char>(i), static_cast<unsigned char>(i)};
		}
		ByteSurface surface;
		// Once first: the palettes' vector grows on its first entry and
		// keeps the block.
		delete new ConvertClass(palette, palette, &surface, 1, true);
		int const listed = ConvertClass::Array.Count;
		int const before = blocksAlive;
		auto * const entry = new MapAnimationPalette;
		entry->Name = Wstring("anim.pal");
		entry->Palette = new ConvertClass(palette, palette, &surface, 1, true);
		Check("palette entry: the palette listed", ConvertClass::Array.Count == listed + 1);
		delete entry;
		Check("palette entry: the palette deleted", ConvertClass::Array.Count == listed);
		Check("palette entry: all freed", blocksAlive == before);
		int const bare = blocksAlive;
		auto * const empty = new MapAnimationPalette;
		empty->Name = Wstring("none.pal");
		delete empty;
		Check("palette entry: no palette, the name freed", blocksAlive == bare);
	}
}

} // namespace

int main()
{
	::mkdir("w23u_wdtcampaign.d", 0755);
	Check("the test's directory", ::chdir("w23u_wdtcampaign.d") == 0);
	std::remove("WDTHist.INI");
	std::remove("WDTHist.ini");
	// The region codes are function-local statics made on the first calls:
	// made here, before any block is counted.
	for (int i = 0; i < 4; ++i) {
		WOL::WDT_Region_Code(i);
	}
	Recorder hidden(800, 600);
	Surface * const savedHidden = DSurface::Hidden;
	int const savedWidth = Drawing::RenderWidth;
	DSurface::Hidden = &hidden;
	Drawing::RenderWidth = 800;
	// The map's destructor fills Alternate and copies Hidden onto Primary
	// without a test (FIX WDTMapSurfacesNull): stand-ins that keep nothing
	// (no block allocated while blocks are counted).
	ClickSurface alternate(1, 1);
	ClickSurface primary(1, 1);
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &alternate;
	DSurface::Primary = &primary;

	TestConstructor();
	TestWriters();
	TestMap(hidden);

	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
	DSurface::Primary = savedPrimary;
	Drawing::RenderWidth = savedWidth;
	Check("back out", ::chdir("..") == 0);
	::rmdir("w23u_wdtcampaign.d");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_wdtcampaign: ok\n");
	return 0;
}
