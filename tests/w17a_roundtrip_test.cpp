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
#include "platform/com.h"
#include "platform/storage.h"
#include "runtime/classfactories.h"
#include "runtime/pending.h"
#include "saveload/cstreamclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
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
	int Campaigns = 0;
};
Seen seen;
HouseClass * Player = nullptr;

void InstallSeams(W15aVideo::Stage & stage)
{
	// The map's own reader and writer: four bytes.
	stage.On(0x5BE6D0, [](DisplayClass *, IStream * stream) -> long {
		unsigned char const bytes[4] = {'M', 'A', 'P', '!'};
		return stream->Write(bytes, 4, nullptr);
	});
	stage.On(0x5BDF70, [](DisplayClass *, IStream * stream) -> long {
		unsigned char bytes[4] = {};
		return stream->Read(bytes, 4, nullptr);
	});
	stage.On(0x534FA0, [](int) { return true; });
	// Theater::Init (0x5349C0) is real: the test marks the saved theater
	// as loaded already (Theater::LastTheater), so it sets the scenario's
	// theater and reports 8 % (the progress-screen seam) only.
	stage.On(0x643C50, [](ProgressScreenClass *, int, double, int, int) {});
	stage.On(0x48D080, [] {}); // Game::CallBack, which SetProgress calls
	stage.On(0x534450, [] {
		++seen.Clears;
		seen.TagTypesAlive = TagTypeClass::Array.Count == 2;
		// The player's house as its own load would announce it.
		SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(TriggerImage::IdOf(Player)), Player);
	});
	stage.On(0x6370B0, [] {});
	stage.On(0x5BDF50, [](DisplayClass *) {});
	stage.On(0x52CB90, [] { ++seen.Campaigns; });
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
	ZoneTables zones;
	W15aVideo::Stage stage(true);
	InstallSeams(stage);
	GameOptionsClass::Instance.ScreenWidth = 800; // the window's size: no mode change
	GameOptionsClass::Instance.ScreenHeight = 600;
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	Platform::StgCreateDocfileHandler = &MakeStorage;
	Platform::StgOpenStorageHandler = &OpenStorage;
	Platform_RegisterComClass(CStreamClass::CLSID, TClassFactory<CStreamClass>::Create_Instance);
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
	LightSourceClass * const lamp = new LightSourceClass(256, 512, 16, 1024, 300, 10, 20, 30);
	LightSourceClass * const torch = new LightSourceClass(768, 128, 0, 512, 150, -5, 0, 5);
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
	Check("round trip: saved", ScenarioClass::SaveGame("SAVE0107.SAV", description, false));
	if (Made == nullptr) {
		return;
	}
	MemoryStorage * const saved = Made;

	DSurface::Hidden = new BSurface(8, 8); // the progress screen clears it
	Theater::LastTheater = 2; // loaded already: Theater::Init loads nothing
	bool const loaded = ScenarioClass::LoadGame("SAVE0107.SAV");
	Check("round trip: loaded", loaded);
	Check("round trip: cleared once, the tag types deleted by the clear itself (after the seam)",
		seen.Clears == 1 && seen.TagTypesAlive && seen.Campaigns == 1);
	Check("round trip: the player swizzled back", HouseClass::CurrentPlayer == &player);

	// The scenario: every field the image holds as it was.
	Bytes const scenarioAfter = ScenarioImage(scenario);
	Check("round trip: the scenario as saved" + FirstDifference(scenarioImage, scenarioAfter),
		scenarioAfter == scenarioImage);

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

	// The lights: the clear deleted the first and only unlisted the second
	// (LightSourceClass::DeleteAll's quirk); both read back.
	Check("round trip: two lights again", LightSourceClass::Array.Count == 2);
	for (int i = 0; i < LightSourceClass::Array.Count && i < 2; ++i) {
		LightSourceClass const * const light = LightSourceClass::Array.Items[i];
		Bytes const image = ImageOf(*light, lightSize);
		Check("round trip: light " + std::to_string(i) + " as saved" + FirstDifference(lightImages[i], image),
			image == lightImages[i]);
	}
	Check("round trip: the second light was left alive by the clear", torch->LightIntensity == 150);
	Check("round trip: everything let go", saved->References == 0 && saved->LiveStreams == 0);

	// Tidy up.
	while (TagTypeClass::Array.Count != 0) {
		delete TagTypeClass::Array.Items[0];
	}
	while (LightSourceClass::Array.Count != 0) {
		delete LightSourceClass::Array.Items[0];
	}
	delete torch;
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
}

} // namespace

int main()
{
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
	// Not among the saved objects: the reader would need its class.
	int const countryIndex = HouseTypeClass::Array.FindItemIndex(country);
	if (countryIndex != -1) {
		HouseTypeClass::Array.RemoveItem(countryIndex);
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
