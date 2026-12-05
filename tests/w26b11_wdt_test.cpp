// Wave 26 batch w26b11: World Domination Tour pieces the executable also
// has out of line (none called): the campaign's saved id and its cleared
// history (wol/wdtcampaign.cpp), the selection screen's territory pick and
// hover, its label walk (two copies), its map and back-button sounds and
// hints, its prompt and its cleared screens (wol/wdtselection.cpp), and the
// announcer's list loading, its random picks (five of one shape), its
// number reading, its queue cut, its silence, a kind's constructor, its
// three-outcome load and its lists' element constructor, a Wstring
// assignment and the animation's destructor (wol/wdtvoices.cpp). The
// stage is w24w_wdtselection_test's. Single-number lists make the picks
// draw nothing. Expected values by hand from the disassembly.
// VERIFIES 0x764A20
// VERIFIES 0x7651D0
// VERIFIES 0x76D3A0
// VERIFIES 0x76D470
// VERIFIES 0x76DED0
// VERIFIES 0x76DF50
// VERIFIES 0x76DFD0
// VERIFIES 0x76E090
// VERIFIES 0x76E290
// VERIFIES 0x76EC80
// VERIFIES 0x76EF80
// VERIFIES 0x770850
// VERIFIES 0x770970
// VERIFIES 0x770A50
// VERIFIES 0x770B30
// VERIFIES 0x770D70
// VERIFIES 0x770E10
// VERIFIES 0x770E60
// VERIFIES 0x770E70
// VERIFIES 0x770F10
// VERIFIES 0x770FE0
// VERIFIES 0x771010
// VERIFIES 0x771710
// VERIFIES 0x7717A0
// VERIFIES 0x771890
// VERIFIES 0x7719E0
#include "bitfont/bitfont.h"
#include "file/cdfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "shell/mapselect.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "wol/wdt.h"
#include "wol/wdtvoices.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <new>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// A shape file of no frames (8 bytes: no size, 0 frames) for the stand-in
// overlay animations: the executable reads a missing file's frame count
// through null (FIX MSShapeAnimNoShape); the file is read whole and
// removed again.
static MSOverlayAnim * NoFramesOverlay()
{
	unsigned char const bytes[8] = {};
	if (std::FILE * const file = std::fopen("none.shp", "wb")) {
		std::fwrite(bytes, 1, sizeof bytes, file);
		std::fclose(file);
	}
	MSOverlayAnim * const anim = new MSOverlayAnim(Wstring("none.shp"), 0, 0, nullptr, 0, nullptr, true, 0, false);
	std::remove("none.shp");
	return anim;
}


using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::Selection;
using WorldDominationTour::SelectionLayout;
using WorldDominationTour::Territory;
using WorldDominationTour::Voices;

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface that records fills and whole copies (no pixels).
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
	bool CopyFromWhole(Surface * source, bool, bool) override
	{
		Wholes.push_back(source);
		return true;
	}
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
	{
		return true;
	}
	std::vector<unsigned> Fills;
	std::vector<Surface *> Wholes;
};

// A mouse that counts its hides and shows (a hide one down, a show one up).
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override
	{
		++Hides;
		--Count;
	}
	void ShowCursor() override
	{
		++Shows;
		++Count;
	}
	int GetRefCount() const override { return Count; }
	int Hides = 0;
	int Shows = 0;
	int Count = 0;
};

// A tour state of `cells` territories a turn, its rows given.
WDTState * Make_State(int cells, int turns, unsigned char const * rows)
{
	auto * const state = new WDTState;
	state->unknown_20 = cells;
	state->unknown_24 = turns;
	state->Grid = static_cast<unsigned char **>(::operator new(turns * sizeof(unsigned char *)));
	for (int row = 0; row < turns; ++row) {
		state->Grid[row] = static_cast<unsigned char *>(::operator new(cells));
		std::memcpy(state->Grid[row], rows + row * cells, cells);
	}
	return state;
}

std::string Narrow(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string("<null>");
}

struct Stage
{
	Recorder Hidden{640, 480};
	Recorder Alternate{640, 480};
	Recorder Primary{640, 480};
	// The surfaces emptied after the map is gone (members go last first):
	// its destructor draws on all three unchecked (FIX WDTMapSurfacesNull).
	struct Unset
	{
		~Unset()
		{
			DSurface::Hidden = nullptr;
			DSurface::Alternate = nullptr;
			DSurface::Primary = nullptr;
		}
	} Surfaces;
	Mouse Pointer;
	BitFont Font;
	InputManagerClass Input;
	SelectionLayout Layout;

	Stage()
	{
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
		WWMouseClass::Instance = &Pointer;
		BitFont::Instance = &Font;
		InputManagerClass::Instance = &Input;
		Layout.RefCount = 1; // the test's: the screens' references never delete it
		// A back button: the executable writes its frame through the
		// pointer (Set_Pressed, Set_Hover), so the screens never run
		// without one.
		Layout.BackButton = NoFramesOverlay();
		Layout.NormalFrame = 3;
		Layout.DepressedFrame = 4;
	}

	~Stage()
	{
		MSOverlayAnim * const button = Layout.BackButton;
		Layout.BackButton = nullptr;
		delete button;
		// The map dies after this body, the surfaces after it (Unset).
		WWMouseClass::Instance = nullptr;
		BitFont::Instance = nullptr;
		InputManagerClass::Instance = nullptr;
	}
};


// A click picture: the pixel at (x, y) is x + 10 * y.
struct ClickSurface : Surface
{
	ClickSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	unsigned GetPixel(Point2D const * point) override { return static_cast<unsigned>(point->X + 10 * point->Y); }
};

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

int Saved(char const * section, char const * key, int otherwise)
{
	CDFileClass file("WDTHist.ini");
	INIClass ini;
	ini.Load(file, false);
	return ini.ReadInteger(section, key, otherwise);
}

void TestCampaign()
{
	Wstring sec("Sec");
	Wstring other("Other");
	Wstring missing("Missing");
	Check("saved id: no file", Campaign::Saved_Campaign_ID(sec) == -1); // 0x764A20
	Write("WDTHist.INI", "[Sec]\r\nCampaignID=-5\r\n[Other]\r\nCampaignID=9\r\n");
	Check("saved id: a negative kept, another section, none", Campaign::Saved_Campaign_ID(sec) == -5
		&& Campaign::Saved_Campaign_ID(other) == 9 && Campaign::Saved_Campaign_ID(missing) == -1);
	std::remove("WDTHist.INI");

	Campaign campaign;
	campaign.Section = Wstring("Sec");
	campaign.CampaignID = 7;
	campaign.LastDay[1] = 3;
	Write("WDTHist.ini", "[Keep]\r\nFoo=7\r\n[Sec]\r\nCampaignID=3\r\nLastDayNA=9\r\nPlayerFaction=5\r\n");
	campaign.Clear_History(); // 0x7651D0
	Check("clear: the id and the four days 0", Saved("Sec", "CampaignID", -1) == 0 && Saved("Sec", "LastDayXX", -1) == 0
		&& Saved("Sec", "LastDayNA", -1) == 0 && Saved("Sec", "LastDayEU", -1) == 0 && Saved("Sec", "LastDayAS", -1) == 0);
	Check("clear: the rest kept", Saved("Sec", "PlayerFaction", -1) == 5 && Saved("Keep", "Foo", -1) == 7);
	Check("clear: the members untouched", campaign.CampaignID == 7 && campaign.LastDay[1] == 3);
	std::remove("WDTHist.ini");
	campaign.Clear_History();
	Check("clear: no file, made", Exists("WDTHist.ini") && Saved("Sec", "CampaignID", -1) == 0);
	std::remove("WDTHist.ini");
}

void TestSelection(Stage & stage)
{
	Selection screen;
	screen.MapPointer.Assign(&stage.Layout);
	ClickSurface click(8, 4);
	stage.Layout.ClickMap = &click;
	stage.Layout.Origin = Point2D{100, 50};

	Point2D const over{102, 51};
	screen.Hover_Territory(&over); // 0x76D470
	Check("hover: Hovered the pixel", screen.Hovered == 12 && screen.Shown.Pointer == nullptr);
	Point2D const outside{0, 0};
	screen.Hover_Territory(&outside);
	Check("hover outside: -1", screen.Hovered == -1);
	Point2D const third{103, 50};
	Check("click: nothing chosen", !screen.Click_Territory(&third) && screen.Hovered == 3); // 0x76D3A0
	Check("click again: the same", !screen.Click_Territory(&third) && screen.Hovered == 3);

	// The two copies of the label walk.
	struct Walk
	{
		unsigned Address;
		std::function<void(Selection &)> Run;
	};
	Walk const walks[] = {
		{0x76DED0, [](Selection & s) { s.Remove_Labels(); }},
		{0x76DF50, [](Selection & s) { s.Remove_Labels(); }},
	};
	auto * const labelled = new Territory;
	auto * const bare = new Territory;
	stage.Layout.Territories.SetCapacity(2, nullptr);
	stage.Layout.Territories.Items[0].Assign(labelled);
	stage.Layout.Territories.Items[1].Assign(bare);
	stage.Layout.Territories.Count = 2;
	for (Walk const & walk : walks) {
		MSOverlayAnim * const label = NoFramesOverlay();
		screen.Add(label);
		labelled->Label = label;
		int const before = screen.Anims.Count;
		walk.Run(screen);
		char what[64];
		std::snprintf(what, sizeof what, "labels 0x%X: taken and removed", walk.Address);
		Check(what, labelled->Label == nullptr && bare->Label == nullptr && screen.Anims.Count == before - 1);
	}
	stage.Layout.Territories.Clear();

	screen.Hovered = 5;
	screen.Enter_Map(); // 0x76DFD0: no sounds, nothing heard
	Check("enter: nothing else", screen.Hovered == 5);
	screen.Leave_Map(); // 0x76E090
	Check("leave: Hovered -1, nothing shown", screen.Hovered == -1 && screen.Shown.Pointer == nullptr);

	stage.Layout.Hover = false;
	screen.Leave_Back(); // 0x76E290
	Check("leave back: not hovered, nothing", screen.HintText == nullptr);
	stage.Layout.Hover = true;
	screen.Leave_Back();
	Check("leave back: the hover cleared, the hint shown", !stage.Layout.Hover && screen.HintText != nullptr);
	stage.Layout.ClickMap = nullptr;

	unsigned char const rows[2] = {1, 2};
	rc_ptr<WDTState> holder;
	holder.Assign(Make_State(2, 1, rows));
	rc_ptr<CampaignProperties> properties;
	CampaignProperties::Make(&properties, holder);
	auto * const campaign = new Campaign;
	campaign->Properties.Assign(properties.Pointer);
	screen.CampaignRef.Assign(campaign);
	WideChar const description[] = {'L', 'o', 'n', 'g', 0};
	static_cast<CampaignProperties *>(properties.Pointer)->LongDescription = WideWstring(description);
	int const before = screen.Anims.Count; // the hint
	screen.Show_Prompt(); // 0x76EC80
	Check("prompt: the name and the hint", screen.NameText != nullptr && screen.HintText != nullptr
		&& screen.Anims.Count == before + 1);

	stage.Pointer.Hides = 0;
	stage.Pointer.Shows = 0;
	stage.Pointer.Count = -2;
	stage.Hidden.Fills.clear();
	stage.Alternate.Fills.clear();
	Selection::Clear_Screens(); // 0x76EF80
	Check("clear screens: the mouse hidden, then shown to 0", stage.Pointer.Hides == 1 && stage.Pointer.Shows == 3
		&& stage.Pointer.Count == 0);
	Check("clear screens: both filled", stage.Alternate.Fills == std::vector<unsigned>{0}
		&& stage.Hidden.Fills == std::vector<unsigned>{0});
}

std::string Text(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string("<null>");
}

bool Holds(DynamicVectorClass<unsigned> const & list, std::vector<unsigned> const & numbers)
{
	if (list.Count != static_cast<int>(numbers.size())) {
		return false;
	}
	for (std::size_t i = 0; i < numbers.size(); ++i) {
		if (list.Items[i] != numbers[i]) {
			return false;
		}
	}
	return true;
}

void TestVoices()
{
	{
		Voices::Kind kind; // 0x770E10
		bool empty = true;
		for (auto const & list : kind.Lists) {
			empty = empty && list.Count == 0 && list.Items == nullptr && list.CapacityIncrement == 10;
		}
		Check("kind: an empty name, empty lists", kind.Name.PeekBuffer() != nullptr && Text(kind.Name).empty() && empty);
	}
	{
		alignas(DynamicVectorClass<unsigned>) unsigned char storage[sizeof(DynamicVectorClass<unsigned>)];
		std::memset(storage, 0xCC, sizeof storage);
		Voices::Kind::Make_List(storage); // 0x7719E0
		auto * const list = std::launder(reinterpret_cast<DynamicVectorClass<unsigned> *>(storage));
		Check("element constructor: an empty list", list->Items == nullptr && list->Capacity == 0 && list->IsInitialized
			&& !list->IsAllocated && list->Count == 0 && list->CapacityIncrement == 10);
		list->~DynamicVectorClass();
	}

	Voices voices(3);
	DynamicVectorClass<unsigned> numbers;
	Voices::Read_Numbers(Wstring("1,22,333"), numbers); // 0x770D70
	Check("numbers: three", Holds(numbers, {1, 22, 333}));
	Voices::Read_Numbers(Wstring("4"), numbers);
	Check("numbers: cleared first", Holds(numbers, {4}));

	INIClass ini;
	ini.WriteString("V", "SOVStartup", "4,5");
	ini.WriteString("V", "SOVTerritorySelect", "7");
	ini.WriteString("V", "SOVGameWin", "1");
	ini.WriteString("V", "SOVGameLoseEmphasis", "2,3");
	ini.WriteString("V", "SOVGameDraw", "9");
	Wstring section("V");
	voices.Load_List(ini, section, 0, Wstring("Startup")); // 0x770850
	voices.Load_List(ini, section, 1, Wstring("TerritorySelect"));
	Check("load list: both lists", Holds(voices.Startup, {4, 5}) && Holds(voices.TerritorySelect, {7}));
	voices.Load_List(ini, section, 1, Wstring("Nothing"));
	Check("load list: no key, cleared", voices.TerritorySelect.Count == 0 && Holds(voices.Startup, {4, 5}));

	Voices::Kind & game = voices.Kinds[4];
	game.Load(ini, section, 3); // 0x770E70
	Check("kind load: the three outcomes", Holds(game.Lists[0], {1}) && game.Lists[1].Count == 0
		&& game.Lists[2].Count == 0 && Holds(game.Lists[3], {2, 3}) && Holds(game.Lists[4], {9})
		&& game.Lists[5].Count == 0);

	// The five picks, one number in each list.
	Voices::Read_Numbers(Wstring("5"), voices.Kinds[1].Lists[2]);
	Voices::Read_Numbers(Wstring("6"), voices.Kinds[1].Lists[3]);
	Voices::Read_Numbers(Wstring("7"), voices.Startup);
	Voices::Read_Numbers(Wstring("8"), voices.TerritorySelect);
	struct Pick
	{
		unsigned Address;
		std::function<bool(Voices &, Wstring &)> Run;
		char const * Expected;
	};
	Pick const picks[] = {
		{0x770970, [](Voices & v, Wstring & n) { return v.Pick_Voice(1, 1, n); }, "WWD-Soviet05"},
		{0x770A50, [](Voices & v, Wstring & n) { return v.Pick_Emphasis(1, 1, n); }, "WWD-Soviet06"},
		{0x770B30, [](Voices & v, Wstring & n) { return v.Pick_List_Voice(0, n); }, "WWD-Soviet07"},
		{0x770B30, [](Voices & v, Wstring & n) { return v.Pick_List_Voice(1, n); }, "WWD-Soviet08"},
		{0x770F10, [](Voices & v, Wstring & n) { return v.Kinds[1].Pick_Voice(2, 1, n); }, "WWD_Allied05"},
		{0x770FE0, [](Voices & v, Wstring & n) { return v.Kinds[1].Pick_Emphasis(2, 1, n); }, "WWD_Allied06"},
		{0x770970, [](Voices & v, Wstring & n) { return v.Pick_Voice(0, 0, n); }, nullptr},
		{0x770A50, [](Voices & v, Wstring & n) { return v.Pick_Emphasis(2, 2, n); }, nullptr},
		{0x770F10, [](Voices & v, Wstring & n) { return v.Kinds[0].Pick_Voice(3, 0, n); }, nullptr},
		{0x770FE0, [](Voices & v, Wstring & n) { return v.Kinds[0].Pick_Emphasis(3, 1, n); }, nullptr},
	};
	for (Pick const & pick : picks) {
		Wstring name("old");
		bool const answer = pick.Run(voices, name);
		char what[64];
		std::snprintf(what, sizeof what, "pick 0x%X %s", pick.Address, pick.Expected != nullptr ? pick.Expected : "none");
		if (pick.Expected != nullptr) {
			Check(what, answer && Text(name) == pick.Expected);
		} else {
			Check(what, !answer && Text(name).empty()); // released first
		}
	}

	Wstring target("x");
	Wstring const source("yz");
	Check("assign", &Voices::Assign(target, source) == &target && Text(target) == "yz"); // 0x770E60

	voices.Queue.SetCapacity(4, nullptr);
	voices.Queue.Items[0] = Wstring("a");
	voices.Queue.Items[1] = Wstring("b");
	voices.Queue.Items[2] = Wstring("c");
	voices.Queue.Count = 3;
	voices.Pending = 1;
	voices.Idle = false;
	voices.Cut_Queue(); // 0x771710
	Check("cut: the first kept, not idle", voices.Queue.Count == 1 && Text(voices.Queue.Items[0]) == "a" && !voices.Idle);
	voices.Pending = 0;
	voices.Cut_Queue();
	Check("cut: none pending, idle", voices.Queue.Count == 0 && voices.Idle);

	voices.Queue.Items[0] = Wstring("a");
	voices.Queue.Count = 1;
	voices.Timer.TimeLeft = 40;
	voices.Silence(); // 0x7717A0
	Check("silence: the queue cleared, no time left", voices.Queue.Count == 0 && voices.Timer.TimeLeft == 0);
	voices.Timer.TimeLeft = 40;
	voices.Silence();
	Check("silence: an empty queue, the timer still restarted", voices.Timer.TimeLeft == 0);

	{
		Voices::Anim anim(&voices); // its destructor 0x771890 (not deleting)
		Check("anim: the owner", anim.Owner == &voices);
	}
}

} // namespace

int main()
{
	::mkdir("w26b11_wdt.d", 0755);
	if (::chdir("w26b11_wdt.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	std::remove("WDTHist.INI");
	std::remove("WDTHist.ini");
	TestCampaign();
	{
		Stage stage;
		TestSelection(stage);
		Check("map released", stage.Layout.RefCount == 1);
	}
	TestVoices();
	::chdir("..");
	::rmdir("w26b11_wdt.d");
	if (failures == 0) {
		std::printf("w26b11_wdt: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
