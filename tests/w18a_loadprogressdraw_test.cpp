// The loading screen's drawing (wave 18a). Expected values by hand from
// the disassembly. The shapes are one frame of 2 by 2 pixels of colour 5
// (written here), drawn through palettes whose entry 5 is white: a drawn
// shape is four lit pixels at its place. The fill is the black constant and
// the font has no data, so the backdrops and texts leave the pixels black;
// the texts are checked through the fields that keep them. Without a
// string table every text is the string table's fatal text. Files on disk
// come back as shape references named by the file, which tells which name
// was asked for; MixFileClass remembers them, so each name is first asked
// for when its file is as the check needs it.
// VERIFIES 0x552D60
#include "library/library.h"
#include "ui/loadprogressmanager.h"

#include "bitfont/bitfont.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

void WriteBytes(char const * name, void const * data, std::size_t size)
{
	std::FILE * const out = std::fopen(name, "wb");
	Check(std::string("written ") + name, out != nullptr && std::fwrite(data, 1, size, out) == size);
	if (out != nullptr) {
		std::fclose(out);
	}
}

void WriteText(char const * name, std::string const & text)
{
	WriteBytes(name, text.data(), text.size());
}

// One frame of 2 by 2 at (0, 0), its pixels (colour 5) at +0x20.
void WriteShape(char const * name)
{
	unsigned char bytes[0x24] = {};
	auto * const shape = reinterpret_cast<SHPStruct *>(bytes);
	shape->Type = 0;
	shape->Width = 2;
	shape->Height = 2;
	shape->Frames = 1;
	auto * const frame = reinterpret_cast<SHPFrame *>(bytes + 8);
	frame->Width = 2;
	frame->Height = 2;
	frame->Offset = 0x20;
	std::memset(bytes + 0x20, 5, 4);
	WriteBytes(name, bytes, sizeof bytes);
}

// A file that is not a shape: `tag` and three more bytes (never drawn:
// these tests give it no palette).
void WriteTagged(char const * name, unsigned char tag)
{
	unsigned char const bytes[4] = {tag, 1, 2, 3};
	WriteBytes(name, bytes, sizeof bytes);
}

// A file on disk comes back from MixFileClass::Retrieve as a reference
// (remembered by name, read when drawn), not a block of the manager's own:
// the name of the reference, or "" for anything else.
std::string Named(SHPStruct const * shape)
{
	if (shape == nullptr || shape->Type != -1) {
		return "";
	}
	return static_cast<SHPReference const *>(shape)->Filename;
}

// Entry 5 white (six bits a component in the file).
void WritePalette(char const * name)
{
	unsigned char data[768] = {};
	data[15] = 63;
	data[16] = 63;
	data[17] = 63;
	WriteBytes(name, data, sizeof data);
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

unsigned short Pixel(Surface * surface, int x, int y)
{
	auto * const pixels = static_cast<unsigned short *>(surface->Lock(0, 0));
	unsigned short const value = pixels[y * surface->GetWidth() + x];
	surface->Unlock();
	return value;
}

int Lit(Surface * surface)
{
	auto * const pixels = static_cast<unsigned short *>(surface->Lock(0, 0));
	int count = 0;
	for (int i = 0; i < surface->GetWidth() * surface->GetHeight(); ++i) {
		count += pixels[i] != 0 ? 1 : 0;
	}
	surface->Unlock();
	return count;
}

// Four lit pixels at (x, y) .. (x + 1, y + 1), dark around them.
bool ShapeAt(Surface * surface, int x, int y)
{
	return Pixel(surface, x, y) != 0 && Pixel(surface, x + 1, y + 1) != 0 && Pixel(surface, x + 1, y) != 0
		&& Pixel(surface, x - 1, y) == 0 && Pixel(surface, x + 2, y) == 0 && Pixel(surface, x, y - 1) == 0
		&& Pixel(surface, x, y + 2) == 0;
}

bool IsFatalText(WideChar const * text)
{
	if (text == nullptr) {
		return false;
	}
	WideChar const * const fatal = StringTable::FatalText;
	int i = 0;
	for (; fatal[i] != 0; ++i) {
		if (text[i] != fatal[i]) {
			return false;
		}
	}
	return text[i] == 0;
}

// The schemes the loading screen asks for (raw storage: the constructor
// registers the object).
alignas(ColorScheme) unsigned char schemeStorage[3][sizeof(ColorScheme)];
char allied[] = "AlliedLoad";
char soviet[] = "SovietLoad";
char grey[] = "LightGrey";
ColorScheme * schemeList[3];

void MakeSchemes()
{
	char * const ids[3] = {allied, soviet, grey};
	for (int i = 0; i < 3; ++i) {
		std::memset(schemeStorage[i], 0, sizeof(ColorScheme));
		schemeList[i] = reinterpret_cast<ColorScheme *>(schemeStorage[i]);
		schemeList[i]->ID = ids[i];
		schemeList[i]->ShadeCount = 1;
		schemeList[i]->BaseColor = ColorStruct{0, 0, 255};
	}
	ColorScheme::Array.Items = schemeList;
	ColorScheme::Array.Count = 3;
	ColorScheme::Array.Capacity = 3;
}

struct Mode : MPGameModeClass
{
	explicit Mode(bool coop) : Coop(coop) {}
	bool vt_entry_08() override { return Coop; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	bool Coop;
};

NodeNameType node{};

void SetScreen(int width, int height)
{
	Drawing::RenderWidth = width;
	Drawing::RenderHeight = height;
}

// A manager with the three rectangles apart from each other.
LoadProgressManager * Manager()
{
	auto * const manager = new LoadProgressManager;
	manager->TitleBarRect = RectangleStruct{10, 20, 600, 40};
	manager->LoadBarSHPRect = RectangleStruct{30, 70, 600, 400};
	manager->LoadScreenSHPRect = RectangleStruct{50, 500, 600, 40};
	return manager;
}

void Player(int mode, int country, bool observer)
{
	SessionClass::Instance.GameMode = mode;
	node.Country = country;
	node.InitialCountry = 0;
	node.SpectatorFlag = observer ? 0xFFFFFFFFu : 0;
}

void TestCampaign()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	SetScreen(800, 600);
	Player(0, 0, false);

	// No background: the surface filled, nothing more.
	LoadProgressManager * manager = Manager();
	WideChar const keep[] = u"keep";
	manager->LoadMessage = keep;
	scenario.LS640BkgdName[0] = 'x';
	manager->Draw();
	Surface * surface = manager->ProgressSurface;
	Check("campaign, no background: a surface of the screen's size", surface != nullptr
		&& surface->GetWidth() == 800 && surface->GetHeight() == 600 && surface->GetBytesPerPixel() == 2);
	Check("campaign, no background: black, the message kept", surface != nullptr && Lit(surface) == 0
		&& manager->LoadMessage == keep && manager->TitleBarSHP == nullptr);
	delete manager;

	// At 640 the 640 name: present, so the drawing goes on (no message,
	// no briefing labels).
	SetScreen(640, 480);
	std::strcpy(scenario.LS640BkgdName, "W18ABG.SHP");
	manager = Manager();
	manager->LoadMessage = keep;
	manager->Draw();
	Check("campaign 640: the 640 name read, the message cleared", manager->LoadMessage == nullptr
		&& manager->LoadBriefing == nullptr && manager->ProgressSurface->GetWidth() == 640);
	delete manager;

	// Without title and splash bars: their rectangles filled black, the
	// background drawn at TitleBarRect.X, LoadBarSHPRect.Y.
	SetScreen(800, 600);
	scenario.LS640BkgdName[0] = '\0';
	std::strcpy(scenario.LS800BkgdName, "W18ABG.SHP");
	std::strcpy(scenario.LS800BkgdPal, "W18ABG.PAL");
	std::strcpy(scenario.LSLoadMessage, "Msg:Load");
	std::strcpy(scenario.LSBrief, "Brief:Load");
	scenario.LS800BriefLocX = 5;
	scenario.LS800BriefLocY = 6;
	WriteShape("W18ABG.SHP");
	WritePalette("W18ABG.PAL");
	WritePalette("LDSCRN.PAL");
	WritePalette("LDSCRNA.PAL");
	WritePalette("SPLDBR.PAL");
	OwnerDraw::LoadLoadScreenPalettes(0);
	Check("campaign: the screen palettes", OwnerDraw::GetLoadScreenConvert() != nullptr
		&& OwnerDraw::GetSplashBarConvert() != nullptr);
	ConvertClass * const oldSide = OwnerDraw::GetLoadScreenSideConvert();
	// The old palette marked: a reload reads the file afresh even when the
	// heap hands the freed blocks back at the same addresses.
	if (BytePalette * const oldPalette = OwnerDraw::GetLoadScreenSidePalette()) {
		(*oldPalette)[0].R = 0x2A;
	}
	manager = Manager();
	manager->Draw();
	surface = manager->ProgressSurface;
	BytePalette * const sidePalette = OwnerDraw::GetLoadScreenSidePalette();
	Check("campaign: the side palette reloaded", OwnerDraw::GetLoadScreenSideConvert() != nullptr
		&& (OwnerDraw::GetLoadScreenSideConvert() != oldSide || (sidePalette != nullptr && (*sidePalette)[0].R != 0x2A)));
	Check("campaign: the texts", IsFatalText(manager->LoadMessage) && IsFatalText(manager->LoadBriefing));
	Check("campaign, no bars: only the background", manager->TitleBarSHP == nullptr && manager->LoadBarSHP == nullptr
		&& Named(manager->LoadScreenSHP) == "W18ABG.SHP" && !manager->LoadScreenSHP_loaded
		&& ShapeAt(surface, 10, 70) && Pixel(surface, 30, 70) == 0 && Lit(surface) == 4);
	delete manager;

	// The three shapes: title bar, background and splash bar, each through
	// its palette. (The manager's destructor released the palettes: loaded
	// again.)
	WriteShape("TTLBR800.SHP");
	WriteShape("SPLDBRL.SHP");
	OwnerDraw::LoadLoadScreenPalettes(0);
	manager = Manager();
	manager->Draw();
	surface = manager->ProgressSurface;
	Check("campaign: the three shapes found", Named(manager->TitleBarSHP) == "TTLBR800.SHP"
		&& Named(manager->LoadBarSHP) == "SPLDBRL.SHP" && Named(manager->LoadScreenSHP) == "W18ABG.SHP"
		&& !manager->TitleBarSHP_loaded && !manager->LoadBarSHP_loaded);
	// Title bar at TitleBarRect's corner; the background and the splash bar
	// at TitleBarRect.X, with LoadBarSHPRect.Y and LoadScreenSHPRect.Y.
	Check("campaign: the title bar", ShapeAt(surface, 10, 20));
	Check("campaign: the background at the title bar's X", ShapeAt(surface, 10, 70));
	Check("campaign: the splash bar at the title bar's X", ShapeAt(surface, 10, 500) && Pixel(surface, 50, 500) == 0);
	Check("campaign: nothing else lit", Lit(surface) == 12);
	delete manager;

	// Without the side palette the background is not drawn (FIX
	// LoadScreenConvertNull: the executable draws it through the null
	// palette and faults); the others are.
	if constexpr (Fixes::Enabled) {
		std::strcpy(scenario.LS800BkgdPal, "W18ANONE.PAL");
		OwnerDraw::LoadLoadScreenPalettes(0);
		manager = Manager();
		manager->Draw();
		surface = manager->ProgressSurface;
		Check("campaign, no side palette: the background left out (fix)",
			OwnerDraw::GetLoadScreenSideConvert() == nullptr && Pixel(surface, 10, 70) == 0
				&& ShapeAt(surface, 10, 20) && ShapeAt(surface, 10, 500) && Lit(surface) == 8);
		delete manager;
	}
	OwnerDraw::ReleaseLoadScreenPalettes();
}

char const * const Countries[10] = {
	"ustates", "korea", "france", "germany", "ukingdom", "libya", "iraq", "cuba", "russia", "yuri",
};

void TestPlayers()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	SetScreen(800, 600);
	OwnerDraw::ReleaseLoadScreenPlayerPalettes();
	// The countries' screens, tagged 10 .. 19; the observers' 20; 640's
	// first 30. Without the player palette they are loaded, not drawn.
	for (int i = 0; i < 10; ++i) {
		WriteTagged(("ls800" + std::string(Countries[i]) + ".shp").c_str(), static_cast<unsigned char>(10 + i));
	}
	WriteTagged("ls800obs.shp", 20);
	WriteTagged("ls640ustates.shp", 30);
	for (int i = 0; i < 10; ++i) {
		Player(5, i, false);
		LoadProgressManager * const manager = Manager();
		manager->Draw();
		Check("country " + std::to_string(i), Named(manager->LoadScreenSHP) == "ls800" + std::string(Countries[i]) + ".shp"
			&& !manager->LoadScreenSHP_loaded && Lit(manager->ProgressSurface) == 0);
		delete manager;
	}
	// An observer of a LAN or Internet game; the flag alone in a skirmish
	// is no observer.
	for (int mode : {3, 4, 5}) {
		Player(mode, 2, true);
		LoadProgressManager * const manager = Manager();
		manager->Draw();
		Check("observer in mode " + std::to_string(mode), Named(manager->LoadScreenSHP) == (mode == 5 ? "ls800france.shp" : "ls800obs.shp"));
		delete manager;
	}
	// Another country: nothing loaded (FIX LoadScreenTextNull: the
	// executable copies its unit name, which the table lacks, from null).
	if constexpr (Fixes::Enabled) {
		for (int country : {10, -1}) {
			Player(5, country, false);
			LoadProgressManager * const manager = Manager();
			manager->Draw();
			Check("country " + std::to_string(country) + ": none (fix)", manager->LoadScreenSHP == nullptr
				&& !manager->LoadScreenSHP_loaded);
			delete manager;
		}
	}
	// Library Alpha 1 (RockPatch 1.02): country 10 loads c10_ls.shp.
	WriteTagged("c10_ls.shp", 40);
	Library::Select(Library::Id::Alpha1);
	{
		Player(5, 10, false);
		LoadProgressManager * const manager = Manager();
		manager->Draw();
		Check("alpha1 country 10: c10_ls.shp", Named(manager->LoadScreenSHP) == "c10_ls.shp");
		delete manager;
	}
	Library::Clear();
	std::remove("c10_ls.shp");
	// 640.
	SetScreen(640, 480);
	Player(5, 0, false);
	{
		LoadProgressManager * const manager = Manager();
		manager->Draw();
		Check("640", Named(manager->LoadScreenSHP) == "ls640ustates.shp");
		delete manager;
	}

	// With the player palette the screen is drawn at LoadBarSHPRect's
	// corner.
	SetScreen(800, 600);
	WriteShape("ls800ustates.shp");
	WritePalette("MPLSU.PAL");
	OwnerDraw::LoadLoadScreenPlayerPalette(0);
	Check("players: the palette", OwnerDraw::GetLoadScreenPlayerConvert() != nullptr);
	{
		LoadProgressManager * const manager = Manager();
		manager->Draw();
		Check("players: drawn at the bar's corner", ShapeAt(manager->ProgressSurface, 30, 70)
			&& Lit(manager->ProgressSurface) == 4);
		delete manager;
	}
	// A random map reads RandMap.img for its preview (none here): the same.
	scenario.IsRandom = true;
	OwnerDraw::LoadLoadScreenPlayerPalette(0);
	{
		LoadProgressManager * const manager = Manager();
		manager->Draw();
		Check("players, random map", ShapeAt(manager->ProgressSurface, 30, 70) && Lit(manager->ProgressSurface) == 4);
		delete manager;
	}
	scenario.IsRandom = false;
	OwnerDraw::ReleaseLoadScreenPlayerPalettes();
}

void TestCoop()
{
	SetScreen(800, 600);
	Player(5, 0, false);
	OwnerDraw::ReleaseLoadScreenPlayerPalettes();
	WriteText("CoopCampMD.ini", "[Campaigns]\n1=CAMPA\n2=CAMPB\n\n"
		"[CAMPA]\nNumberOfCampaignMaps=1\nMap1=w18amap.map,w18amap2.map,w18amap3.map\n"
		"CampaignLoadScreen=w18acoop.shp\nCampaignLoadScreenPallet=w18acoop.pal\n\n"
		"[CAMPB]\nNumberOfCampaignMaps=1\nMap1=w18bmap.map,w18bmap2.map,w18bmap3.map\n"
		"CampaignLoadScreen=w18bcoop.shp\n");
	WriteShape("w18acoop.shp");
	WritePalette("w18acoop.pal");
	WriteTagged("w18bcoop.shp", 40);
	WriteTagged("ls800ustates.shp", 10);
	static Mode coop(true);
	static Mode plain(false);

	// The campaign's screen through its palette.
	SessionClass::Instance.MPGameMode = &coop;
	std::strcpy(SessionClass::Instance.ScenarioFilename, "W18AMAP2.MAP");
	LoadProgressManager * manager = Manager();
	manager->Draw();
	Check("coop: the custom palette", OwnerDraw::GetLoadScreenCustomConvert() != nullptr);
	Check("coop: the campaign's screen drawn", Named(manager->LoadScreenSHP) == "w18acoop.shp"
		&& ShapeAt(manager->ProgressSurface, 30, 70) && Lit(manager->ProgressSurface) == 4);
	delete manager;

	// A campaign without a palette: the country's screen.
	std::strcpy(SessionClass::Instance.ScenarioFilename, "w18bmap.map");
	manager = Manager();
	manager->Draw();
	Check("coop without a palette: the country's", Named(manager->LoadScreenSHP) == "ls800ustates.shp");
	delete manager;

	// No campaign for the scenario: the country's (FIX
	// LoadScreenCoopEntryNull: the executable reads through the null
	// entry).
	if constexpr (Fixes::Enabled) {
		std::strcpy(SessionClass::Instance.ScenarioFilename, "other.map");
		manager = Manager();
		manager->Draw();
		Check("coop, no campaign: the country's (fix)", Named(manager->LoadScreenSHP) == "ls800ustates.shp");
		delete manager;
	}

	// Not a co-op mode: the country's.
	SessionClass::Instance.MPGameMode = &plain;
	std::strcpy(SessionClass::Instance.ScenarioFilename, "w18amap.map");
	manager = Manager();
	manager->Draw();
	Check("not co-op: the country's", Named(manager->LoadScreenSHP) == "ls800ustates.shp");
	delete manager;
	SessionClass::Instance.MPGameMode = nullptr;
	SessionClass::Instance.ScenarioFilename[0] = '\0';
	std::remove("CoopCampMD.ini");
}

void RemoveFiles()
{
	for (char const * name : {"W18ABG.SHP", "TTLBR800.SHP", "SPLDBRL.SHP", "W18ABG.PAL", "LDSCRN.PAL", "LDSCRNA.PAL",
			 "SPLDBR.PAL", "MPLSU.PAL",
			 "ls800obs.shp", "ls640ustates.shp", "w18acoop.shp", "w18acoop.pal", "w18bcoop.shp"}) {
		std::remove(name);
	}
	for (char const * country : Countries) {
		std::remove(("ls800" + std::string(country) + ".shp").c_str());
	}
}

} // namespace

int main()
{
	Set565();
	BSurface alternate(64, 64, 2, nullptr);
	ScreenSurface::Alternate = &alternate;
	static BitFont font;
	BitFont::Instance = &font;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&node);
	MakeSchemes();
	// No files left by an earlier run (the 640 case wants no background).
	RemoveFiles();

	TestCampaign();
	TestPlayers();
	TestCoop();

	RemoveFiles();
	NodeNameType::Array.Clear();
	ColorScheme::Array.Items = nullptr;
	ColorScheme::Array.Count = 0;
	ColorScheme::Array.Capacity = 0;
	ScreenSurface::Alternate = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w18a_loadprogressdraw: all passed\n");
	return 0;
}
