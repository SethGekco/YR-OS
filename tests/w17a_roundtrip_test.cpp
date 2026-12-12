// A saved game written by ScenarioClass::SaveGame and read back by
// ScenarioClass::LoadGame, now that the scenario's clear (Clear_Scenario)
// and the rebuild after the load (Post_Load_Game) are converted (wave 17a,
// foundation pass): the objects the clear deletes come back from the file
// as they were (compared image for image), the scenario's fields the clear
// resets are read back. Expected values: the objects' and the scenario's
// own images taken before the save (no hand-made bytes).
//
// VERIFIES 0x67CEF0
// VERIFIES 0x67E440
// VERIFIES 0x6851F0
// VERIFIES 0x685120
#include "abstracttype/abstracttypeclass.h"
#include "audio/volumestruct.h"
#include "audio/vocclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"
#include "planning/planningtokenclass.h"
#include "power/powerclass.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "runtime/classfactories.h"
#include "runtime/pending.h"
#include "saveload/classids.h"
#include "saveload/cstreamclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/veinholemonsterclass.h"
#include "text/stringtable.h"
#include "theater/theater.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerimage.h"
#include "ui/progressscreenclass.h"

#include "w12a_typerules.h"
#include "w15a_cellmap.h"
#include "w15a_videostage.h"
#include "w15u_memstorage.h"
#include "w17u_closedseams.h"
#include "w18a_clearprobe.h"
#include "w19g_mapready.h"
#include "w19l_callbackprobe.h"
#include "w25f_mapbuffers.h"
#include "w19l_tileloader.h"
#include "w24l_passcipher.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using W15uStorage::MemoryStorage;
using Bytes = std::vector<unsigned char>;

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

// The compound file: one made, opened again for the load.
MemoryStorage * Made = nullptr;

long MakeStorage(WideChar const *, unsigned long, Platform::Storage ** out)
{
	Made = new MemoryStorage;
	Made->References = 1;
	*out = Made;
	return 0;
}

long OpenStorage(WideChar const *, unsigned long, Platform::Storage ** out)
{
	++Made->References;
	*out = Made;
	return 0;
}

// The saved lights: their deaths counted (the image is the fields', the
// same as a plain light's).
struct CountedLight : LightSourceClass
{
	using LightSourceClass::LightSourceClass;
	~CountedLight() override { ++Deaths; }
	static inline int Deaths = 0;
};

// A light made for the reader (no class object of LightSourceClass is
// converted): the light's constructor lists it, the reader loads it.
long MakeLight(ClassID const &, void ** out)
{
	LightSourceClass * const light = new LightSourceClass(0, 0, 0, 0, 0, 0, 0, 0);
	*out = static_cast<AbstractClass *>(light);
	return 0;
}

class QuietMouse final : public WWMouseClass
{
public:
	void HideCursor() override { --RefCount; }
	void ShowCursor() override { ++RefCount; }
};

// The subzone tables Game::Load_All rebuilds over a map without cells (as
// in tests/w16u_loadgame_test.cpp).
struct ZoneTables
{
	ZoneTables()
	{
		MapClass & map = MapClass::Instance;
		map.ValidMapCellCount = 0;
		for (int level = 0; level < 3; ++level) {
			Saved[level] = map.unknown_80[level];
			map.unknown_80[level] = new HashTable<unsigned, SubzoneConnectionStruct>;
			map.unknown_80[level]->Buckets = new DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>[256];
			map.unknown_80[level]->BucketCount = 256;
		}
	}
	~ZoneTables()
	{
		MapClass & map = MapClass::Instance;
		for (int level = 0; level < 3; ++level) {
			delete[] map.unknown_80[level]->Buckets;
			map.unknown_80[level]->Buckets = nullptr;
			map.unknown_80[level]->BucketCount = 0;
			delete map.unknown_80[level];
			map.unknown_80[level] = Saved[level];
			map.SubzoneTracking[level].Clear();
		}
	}
	HashTable<unsigned, SubzoneConnectionStruct> * Saved[3] = {};
};

struct Seen
{
	int Clears = 0;
	bool TagTypesAlive = false; // the tag types still there for the deletion of everything
	bool LightsAlive = false;   // and the lights
	int InitAtClear = -1;       // Unsorted::ScenarioInit then
	bool MapCleared = false;
	bool MapBack = false;       // the map's reader ran over what its writer wrote
};
Seen seen;
HouseClass * Player = nullptr;
// What the map's writer (MouseClass::Save, real since wave 19g) puts out
// for the game saved (W19gMap::Saved).
Bytes MapBytes;

// What Game::CallBack sees (through tests/w19l_callbackprobe.h; see
// InstallSeams).
void IdleSeen()
{
	seen.MapCleared = PowerClass::Instance.PowerOutput == -1 && ScrollClass::Instance.ActiveTabIndex == 0;
}

void InstallSeams(W15aVideo::Stage &)
{
	// The map's reader (MouseClass::Load, 0x5BDF70) is real since wave 19g
	// and Game::Load_All calls it since wave 19a: it reads back what its
	// writer (real since wave 19g) wrote, seen through its cell maker
	// (MapClass::CreateEmptyMap, 0x565C10, real since wave 19b: the marks
	// MarkCellMaker sets, which it undoes) and through the tile loader
	// (IsometricTileTypeClass::LoadTiles, 0x545150, real since wave 19b:
	// the urban theater's INI, written for the trip, sets RampBase and
	// makes one tile loading on demand; tests/w19l_tileloader.h).
	// The side's mixfiles (0x534FA0) are real since wave 17b: the files
	// and the pending callees are W17uClosed::SideFiles's.
	// Theater::Init (0x5349C0) is real: the test marks the saved theater
	// as loaded already (Theater::LastTheater), so it sets the scenario's
	// theater and reports 8 % only (SessionClass::SetProgress; the
	// progress screen, started for no players, has the whole as its share,
	// so nothing is raised).
	// Game::CallBack, which SetProgress calls: the map's Init_Clear ran
	// before it (the theater's load comes before the map's reader).
	// (Seen through the sound service's clock since wave 19b, when the
	// service became real: IdleSeen, tests/w19l_callbackprobe.h.)
	// The object clear (Game::Clear_All_Objects, 0x534450) is real since
	// wave 17b: it is counted by the probe it deletes first (OnClear,
	// W18aClear), before anything else is deleted, with the "scenario is
	// being set up" counter raised. (Its first callee, the SHP references'
	// clear 0x69E210, where it was counted before, is real since wave 18a.)
	// (The planning mode's clear, 0x6370B0, is real since wave 17b; so are
	// the map's Init_Clear, 0x5BDF50, and the campaigns, 0x52CB90, counted
	// by their search, W17uClosed::CampaignSearch.) The map's Init_Clear
	// calls the sidebar's first (0x6A5030, real since wave 18g), which
	// clears the layers below it: seen by the map's load after it as the
	// power layer's output -1 and the tab showing 0 (7 and 3 set here).
	PowerClass::Instance.PowerOutput = 7;     // +0x153C
	ScrollClass::Instance.ActiveTabIndex = 3; // +0x539C
}

// Marks the map's cell maker (MapClass::CreateEmptyMap, 0x565C10) undoes:
// the generator's copy of the map's size (RMG::MapWidth, MapLimit) and the
// invalid cell's tile (its constructor puts 0xFFFF back).
void MarkCellMaker()
{
	RMG::MapWidth = -1;
	RMG::MapLimit = -1;
	MapClass::InvalidCell.IsoTileTypeIndex = 7;
}

// The cell maker's effects on the map's own rectangle: the size copied for
// the generator, the bounds 1, 1 and Height - 1 + Width, the invalid cell
// made anew.
bool CellMakerRan()
{
	MapClass const & map = MapClass::Instance;
	int const extent = map.MapRect.Height - 1 + map.MapRect.Width;
	return RMG::MapWidth == map.MapRect.Width && RMG::MapLimit == map.MapRect.Width + map.MapRect.Height * 2
		&& map.MapCoordBounds.Left == 1 && map.MapCoordBounds.Top == 1 && map.MapCoordBounds.Right == extent
		&& map.MapCoordBounds.Bottom == extent && MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF;
}

// The object clear seen begin.
void OnClear()
{
	++seen.Clears;
	seen.TagTypesAlive = TagTypeClass::Array.Count == 2;
	seen.LightsAlive = LightSourceClass::Array.Count == 2;
	seen.InitAtClear = Unsorted::ScenarioInit;
	// The player's house as its own load would announce it.
	SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(TriggerImage::IdOf(Player)), Player);
}

Bytes ScenarioImage(ScenarioClass const & scenario)
{
	Bytes image(ScenarioClass::ImageSize);
	scenario.Pack_Image(image.data());
	// The timers (+0x614 .. +0x62C) and the caption's pointer (+0x11F4)
	// are the loader's own.
	std::memset(image.data() + 0x614, 0, 0x18);
	std::memset(image.data() + 0x11F4, 0, 4);
	return image;
}

template<class T>
Bytes ImageOf(T const & object, int size)
{
	Bytes image(static_cast<std::size_t>(size), 0);
	object.Pack_Image(image.data());
	return image;
}

std::string FirstDifference(Bytes const & before, Bytes const & after)
{
	if (before.size() != after.size()) {
		return " (sizes differ)";
	}
	for (std::size_t i = 0; i < before.size(); ++i) {
		if (before[i] != after[i]) {
			char text[64];
			std::snprintf(text, sizeof text, " (first at +0x%zX: %02X, now %02X)", i, before[i], after[i]);
			return text;
		}
	}
	return "";
}

void TestRoundTrip(ScenarioClass & scenario, HouseClass & player)
{
	W15aMap::NoCells cells;
	// The map's reader (real since wave 19a here) makes the cell array
	// anew for MaxNumCells (saved in the image) and walks the map's cells
	// for the tiles: the whole array, as a loaded map has.
	MapClass::Instance.MaxNumCells = 0x40000; // +0x154
	ZoneTables zones;
	W19gMap::Ready map;
	W15aVideo::Stage stage(true);
	InstallSeams(stage);
	CallBackProbe::ClockProbe idle(IdleSeen);
	TileLoader::DeleteWatch tileDeletes;
	IsometricTileTypeClass::RampBase = -1;
	W18aClear::Watch clears(&OnClear);
	W17uClosed::SideFiles sides("w17a_roundtrip.d");
	// Written in the side files' directory, where the load runs.
	TileLoader::TheaterFile urbanIni("URBANMD.INI",
		"[General]\nClearTile=0\nRampBase=0\n[TileSet0000]\nTilesInSet=1\nFileName=W17ART\n");
	W17uClosed::CampaignSearch campaigns;
	GameOptionsClass::Instance.ScreenWidth = 800; // the window's size: no mode change
	GameOptionsClass::Instance.ScreenHeight = 600;
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	Platform::StgCreateDocfileHandler = &MakeStorage;
	Platform::StgOpenStorageHandler = &OpenStorage;
	Platform_RegisterComClass(ClassIds::CStream, TClassFactory<CStreamClass>::Create_Instance);
	// The side archives are read through the Blowfish straw: a cipher class
	// must be registered (the executable raises without one, 0x437F50).
	W24lPassCipher::Register();
	new TacticalClass;
	ClassID id{};
	TacticalClass::Instance->GetClassID(&id);
	Platform_RegisterComClass(id, TClassFactory<TacticalClass>::Create_Instance);

	// The objects: two tag types and two lights.
	TagTypeClass * const persistent = new TagTypeClass("W17AONE");
	persistent->Persistence = 2;
	TagTypeClass * const once = new TagTypeClass("W17ATWO");
	once->Persistence = 1;
	persistent->GetClassID(&id);
	Platform_RegisterComClass(id, TClassFactory<TagTypeClass>::Create_Instance);
	LightSourceClass * const lamp = new CountedLight(256, 512, 16, 1024, 300, 10, 20, 30);
	LightSourceClass * const torch = new CountedLight(768, 128, 0, 512, 150, -5, 0, 5);
	torch->DetailLevel = 1;
	lamp->GetClassID(&id);
	Platform_RegisterComClass(id, MakeLight);
	int const tagTypeSize = persistent->Size();
	int const lightSize = lamp->Size();
	Bytes const tagImages[2] = {ImageOf(*persistent, tagTypeSize), ImageOf(*once, tagTypeSize)};
	Bytes const lightImages[2] = {ImageOf(*lamp, lightSize), ImageOf(*torch, lightSize)};

	// The scenario: values the clear resets.
	Player = &player;
	HouseClass::CurrentPlayer = &player;
	SessionClass::Instance.GameMode = 0;
	scenario.GlobalVariables[4].Value = true;
	scenario.Waypoints[7] = CellStruct{40, 41};
	scenario.ParTimeEasy = 100;
	scenario.ParTimeMedium = 200;
	scenario.ParTimeDifficult = 300;
	std::strcpy(scenario.UnderParTitle, "W17A under");
	scenario.HomeCell = 12;
	scenario.Theater = 2;
	scenario.PlayerSideIndex = 1;
	Bytes const scenarioImage = ScenarioImage(scenario);

	WideChar const description[] = u"Round trip";
	MapBytes = W19gMap::Saved();
	Check("round trip: saved", ScenarioClass::SaveGame("SAVE0107.SAV", description, false));
	if (Made == nullptr) {
		return;
	}
	MemoryStorage * const saved = Made;

	DSurface::Hidden = new BSurface(8, 8); // the progress screen clears it
	Theater::LastTheater = 2; // loaded already: Theater::Init loads nothing
	Planning::HintCounts[3] = 1; // the planning mode's clear (0x6370B0) zeroes it
	ProgressScreenClass::Instance.PlayerProgresses[0] = 0.0;
	int const initBefore = Unsorted::ScenarioInit;
	clears.Arm();
	MarkCellMaker();
	bool const loaded = ScenarioClass::LoadGame("SAVE0107.SAV");
	seen.MapBack = CellMakerRan();
	Check("round trip: loaded", loaded);
	Check("round trip: the progress screen's share whole, the 8 % raises nothing",
		ProgressScreenClass::Instance.TotalPlayers == 0 && ProgressScreenClass::Instance.PlayerProgresses[0] == 0.0);
	Check("round trip: cleared once, the tag types and lights deleted by the object clear (after its seam)",
		seen.Clears == 1 && seen.TagTypesAlive && seen.LightsAlive && seen.MapCleared
		&& W17uClosed::CampaignSearches() == 1);
	Check("round trip: the object clear with the setup counter raised, lowered again",
		seen.InitAtClear == initBefore + 1 && Unsorted::ScenarioInit == initBefore);
	Check("round trip: the side's mixfiles opened for the saved side 1 (0x534FA0)", W17uClosed::ColorSide() == 1
		&& MixFileClass::SideC != nullptr && std::strcmp(MixFileClass::SideC->FileName, "SIDEC02.MIX") == 0);
	Check("round trip: the planning mode cleared by the clear", Planning::HintCounts[3] == 0
		&& Planning::PendingRefusal == -1);
	Check("round trip: the player swizzled back", HouseClass::CurrentPlayer == &player);
	DynamicVectorClass<IsometricTileTypeClass *> const & tiles = IsometricTileTypeClass::Array;
	bool const tilesRead = IsometricTileTypeClass::RampBase == 0 && tiles.Count == 1
		&& std::strcmp(tiles.Items[0]->ID, "W17ART01") == 0 && tiles.Items[0]->DemandLoad;
	Check("round trip: the map read back by its reader (the theater's tiles read anew)", seen.MapBack && tilesRead
		&& !MapBytes.empty());

	// The scenario: every field the image holds as it was, but the last id
	// given out (UniqueID, +0x214) one more: the map's reader runs after
	// the scenario's and its cell maker (0x565C10) makes the invalid cell
	// anew, whose constructor (0x47BBF0) takes the next id; the map has no
	// size (MapRect 0 x 0), so no cell of a diamond takes one.
	Bytes const scenarioAfter = ScenarioImage(scenario);
	Bytes scenarioExpected = scenarioImage;
	TriggerImage::Put32(scenarioExpected.data(), 0x214, TriggerImage::Get32(scenarioImage.data(), 0x214) + 1);
	Check("round trip: the scenario as saved, one id more" + FirstDifference(scenarioExpected, scenarioAfter),
		scenarioAfter == scenarioExpected);

	// The tag types: deleted by the clear, made again by their class and
	// read back, in their order.
	Check("round trip: two tag types again", TagTypeClass::Array.Count == 2);
	for (int i = 0; i < TagTypeClass::Array.Count && i < 2; ++i) {
		TagTypeClass const * const type = TagTypeClass::Array.Items[i];
		Bytes const image = ImageOf(*type, tagTypeSize);
		Check("round trip: tag type " + std::to_string(i) + " as saved" + FirstDifference(tagImages[i], image),
			image == tagImages[i]);
	}
	Check("round trip: the tag types' names", TagTypeClass::Array.Count == 2
		&& std::strcmp(TagTypeClass::Array.Items[0]->ID, "W17AONE") == 0
		&& std::strcmp(TagTypeClass::Array.Items[1]->ID, "W17ATWO") == 0);

	// The lights: the object clear deleted both (its list's front entry
	// until the list is empty), so LightSourceClass::DeleteAll, which
	// deletes the first and only unlists the second, found none; both read
	// back.
	Check("round trip: two lights again", LightSourceClass::Array.Count == 2);
	for (int i = 0; i < LightSourceClass::Array.Count && i < 2; ++i) {
		LightSourceClass const * const light = LightSourceClass::Array.Items[i];
		Bytes const image = ImageOf(*light, lightSize);
		Check("round trip: light " + std::to_string(i) + " as saved" + FirstDifference(lightImages[i], image),
			image == lightImages[i]);
	}
	Check("round trip: both saved lights deleted by the clear", CountedLight::Deaths == 2);
	Check("round trip: everything let go", saved->References == 0 && saved->LiveStreams == 0);

	// Tidy up.
	while (TagTypeClass::Array.Count != 0) {
		delete TagTypeClass::Array.Items[0];
	}
	while (LightSourceClass::Array.Count != 0) {
		delete LightSourceClass::Array.Items[0];
	}
	delete saved;
	Made = nullptr;
	delete TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	delete ZBuffer::Instance;
	ZBuffer::Instance = nullptr;
	delete ABuffer::Instance;
	ABuffer::Instance = nullptr;
	Platform::StgCreateDocfileHandler = nullptr;
	Platform::StgOpenStorageHandler = nullptr;
	Platform_ClearComClasses();
	SessionClass::PausedLevels = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	(void)persistent;
	(void)once;
	(void)lamp;
	(void)torch;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	RulesToTheEnd();
	VocClass::TrackedList.InitHead(); // the game's startup makes the list empty
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	static QuietMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	HouseClass & player = *new HouseClass(); // never destroyed

	HouseTypeClass * const country = new HouseTypeClass("Russians");
	country->UIName = u"Russia";
	// Not among the saved objects: the reader would need its class. Nor
	// among the types the scenario's object clear deletes (0x534450, real
	// since wave 17b): the player, not read back, keeps its type.
	int const countryIndex = HouseTypeClass::Array.FindItemIndex(country);
	if (countryIndex != -1) {
		HouseTypeClass::Array.RemoveItem(countryIndex);
	}
	int const countryType = AbstractTypeClass::Array.FindItemIndex(country);
	if (countryType != -1) {
		AbstractTypeClass::Array.RemoveItem(countryType);
	}
	player.Type = country;
	static unsigned char veinMap[16];
	unsigned char * const savedVeins = VeinholeMonsterClass::SharedVeinMap;
	VeinholeMonsterClass::SharedVeinMap = veinMap;

	TestRoundTrip(scenario, player);

	VeinholeMonsterClass::SharedVeinMap = savedVeins;
	player.Type = nullptr;
	delete country;
	StringTable::Unload();
	WWMouseClass::Instance = savedMouse;
	Theater::LastTheater = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_roundtrip: all passed\n");
	return 0;
}
