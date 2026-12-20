// Wave 18b, middle range: the nearest object of a list, the default light
// source, the overlay types' theater images, the startup archives, the
// multiplayer modes' constructors and starting units, the dropped flag of
// capture the flag, the base nodes' shift and a computer house's economy
// checks, on the wave 10a world.
//
// Expected values by hand from the disassembly. The nearest object's
// distances are integers or at least 0.02 from one (sqrt truncated). The
// overlay images come from the mix files' cache (entries made by hand, as
// in tests/w14m_overlay_test.cpp; ids from the CRC of the upper-cased
// name). The archives and INI files are written into the test's own
// directory (an archive of no files is its 6-byte old header). Random
// picks are replayed on a copy of the scenario's Randomizer; costs are the
// types' GetActualCost for the house (converted and tested elsewhere), the
// tests sitting on either side of each comparison. The dropped flag's
// search near an occupied cell is compared with MapClass::NearByLocation
// asked the same.
//
// The AI's thinking is run in a campaign: the AI modes by money and
// attack time, a defeated enemy forgiven, the delay drawn.
//
// Not covered: the thinking's multiplayer parts (the enemy pick, the fire
// sale and money urgencies). The raising of money (0x4FDD10) is pinned by
// tests/w19a_raisemoney_test.cpp.
// VERIFIES 0x5F6810
// VERIFIES 0x554830
// VERIFIES 0x5FE620
// VERIFIES 0x5301A0
// VERIFIES 0x5D5B60
// VERIFIES 0x5C0DD0
// VERIFIES 0x5C5CE0
// VERIFIES 0x5C6150
// VERIFIES 0x5C93E0
// VERIFIES 0x5CA630
// VERIFIES 0x5CB3A0
// VERIFIES 0x5D6430
// VERIFIES 0x5D70F0
// VERIFIES 0x4FBF60
// VERIFIES 0x50D250
// VERIFIES 0x4F6540
// VERIFIES 0x4FD9A0
// VERIFIES 0x4FD500
#include "w10a_world.h"
#include "w27_cdprobe.h"

#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "mix/mixfileclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/cd.h"
#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "runtime/fixes.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A country lent to HouseTypeClass's array and a computer house of it
// (index 0 everywhere: the owner bit 1).
struct Country
{
	Country()
	{
		std::strcpy(Type.ID, "Alpha");
		std::strcpy(Type.Name, "Alpha");
		std::strcpy(Type.ParentCountry, "Alpha");
		Type.ArrayIndex = 0;
		Type.TypeIndex = 0;
		Type.SideIndex = 0;
		Items[0] = &Type;
		SavedItems = HouseTypeClass::ArrayItems;
		SavedCount = HouseTypeClass::ArrayCount;
		HouseTypeClass::ArrayItems = Items;
		HouseTypeClass::ArrayCount = 1;
		House.Type = &Type;
		House.ArrayIndex = 0;
		House.AIDifficulty = 1;
		House.TechLevel = 1;
		House.EnemyHouseIndex = -1;
		House.Base.Owner = &House;
	}
	~Country()
	{
		HouseTypeClass::ArrayItems = SavedItems;
		HouseTypeClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Type;
	HouseTypeClass * Items[1];
	HouseTypeClass ** SavedItems;
	int SavedCount;
	HouseClass House;
};

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// ---- ObjectClass::NearestTo -------------------------------------------------------------

void TestNearestTo()
{
	DynamicVectorClass<ObjectClass *> list;
	CoordStruct const origin{0, 0, 0};
	Check("nearest: none in the list", ObjectClass::NearestTo(list, origin) == nullptr);

	FakeFoot a;
	FakeFoot b;
	FakeFoot c;
	a.Location = CoordStruct{0, 0, 0};
	b.Location = CoordStruct{300, 0, 0};
	c.Location = CoordStruct{100, 100, 0}; // 141.42
	list.AddItem(&a);
	list.AddItem(&b);
	list.AddItem(&c);
	Check("nearest: the nearest of three", ObjectClass::NearestTo(list, origin) == &a);
	Check("nearest: from another place", ObjectClass::NearestTo(list, CoordStruct{280, 10, 0}) == &b);

	// The walk is from the end and only a strictly nearer object replaces
	// the one kept: of equals the last listed wins.
	list.Clear();
	FakeFoot p;
	FakeFoot q;
	p.Location = CoordStruct{100, 0, 0};
	q.Location = CoordStruct{0, 100, 0};
	list.AddItem(&p);
	list.AddItem(&q);
	Check("nearest: equals, the last listed", ObjectClass::NearestTo(list, origin) == &q);
	// The distances truncated: 100.02 and 100.84 are both 100, so the last
	// listed (farther) one is kept.
	p.Location = CoordStruct{100, 2, 0};
	q.Location = CoordStruct{100, 13, 0};
	Check("nearest: truncated equals, the last listed", ObjectClass::NearestTo(list, origin) == &q);
	// Height counts.
	p.Location = CoordStruct{0, 0, 500};
	q.Location = CoordStruct{300, 0, 0};
	list.Clear();
	list.AddItem(&q);
	list.AddItem(&p);
	Check("nearest: height counts", ObjectClass::NearestTo(list, origin) == &q);
	// A single object far away is still the answer.
	list.Clear();
	b.Location = CoordStruct{1000000, 1000000, 1000000};
	list.AddItem(&b);
	Check("nearest: one far away", ObjectClass::NearestTo(list, origin) == &b);
}

// ---- LightSourceClass ------------------------------------------------------------------------

void TestLightSource()
{
	int const before = LightSourceClass::Array.Count;
	LightSourceClass * const light = new LightSourceClass;
	Check("light: appended", LightSourceClass::Array.Count == before + 1
		&& LightSourceClass::Array.Items[before] == light);
	Check("light: dark, untinted, at (0, 0, 0)", light->LightIntensity == 0 && light->LightTint[0] == 0
		&& light->LightTint[1] == 0 && light->LightTint[2] == 0 && light->Location.X == 0 && light->Location.Y == 0
		&& light->Location.Z == 0);
	Check("light: reaching 0, off, detail 2", light->LightVisibility == 0 && !light->Activated
		&& light->DetailLevel == 2);
	delete light;
	CheckIs("light: gone from the list", LightSourceClass::Array.Count, before);
}

// ---- OverlayTypeClass::Init ----------------------------------------------------------------

std::vector<MixFileClass::CacheNode *> remembered;

void Remember(char const * name, void * data)
{
	char upper[260];
	std::strncpy(upper, name, sizeof upper - 1);
	upper[sizeof upper - 1] = '\0';
	for (char * p = upper; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
	CRCEngine crc;
	auto * const node = static_cast<MixFileClass::CacheNode *>(::operator new(sizeof(MixFileClass::CacheNode)));
	node->Left = nullptr;
	node->Right = nullptr;
	node->ID = static_cast<int>(crc(upper, static_cast<int>(std::strlen(upper))));
	node->Data = data;
	MixFileClass::CacheInsert(node, &MixFileClass::CacheRoot);
}

void TestOverlayInit()
{
	static int temperateRock;
	static int bareRock;
	static int genericGem;
	static int theaterGem;
	static int kept;
	Remember("W18MROCK.TEM", &temperateRock);
	Remember("W18MBARE", &bareRock);
	Remember("GGW18M.SHP", &genericGem);
	Remember("GTW18N.SHP", &theaterGem);

	OverlayTypeClass theaterType;      // Theater: ImageFile + "." + the extension
	OverlayTypeClass genericType;      // NewTheater, only the generic letter's file
	OverlayTypeClass newTheaterType;   // NewTheater, the theater letter's file
	OverlayTypeClass plainType;        // neither flag: left alone
	OverlayTypeClass missingType;      // Theater, no file at all
	OverlayTypeClass loadedOwnType;    // ImageLoaded, Theater, an image of its own: freed
	OverlayTypeClass loadedSharedType; // ImageLoaded, NewTheater, an image not its own: kept
	OverlayTypeClass loadedPlainType;  // ImageLoaded, neither flag: kept
	std::strcpy(theaterType.ImageFile, "W18MROCK");
	theaterType.Theater = true;
	std::strcpy(genericType.ImageFile, "GAW18M");
	genericType.NewTheater = true;
	std::strcpy(newTheaterType.ImageFile, "GAW18N");
	newTheaterType.NewTheater = true;
	std::strcpy(plainType.ImageFile, "W18MROCK");
	plainType.Image = reinterpret_cast<SHPStruct *>(&kept);
	std::strcpy(missingType.ImageFile, "W18MNONE");
	missingType.Theater = true;
	loadedOwnType.ImageLoaded = true;
	loadedOwnType.Theater = true;
	loadedOwnType.Image = static_cast<SHPStruct *>(::operator new(16));
	loadedOwnType.ImageAllocated = true;
	loadedSharedType.ImageLoaded = true;
	loadedSharedType.NewTheater = true;
	loadedSharedType.Image = reinterpret_cast<SHPStruct *>(&kept);
	loadedPlainType.ImageLoaded = true;
	SHPStruct * const plainOwn = static_cast<SHPStruct *>(::operator new(16));
	loadedPlainType.Image = plainOwn;
	loadedPlainType.ImageAllocated = true;

	DynamicVectorClass<OverlayTypeClass *> & array = OverlayTypeClass::Array;
	int const before = array.Count;
	for (OverlayTypeClass * type : {&theaterType, &genericType, &newTheaterType, &plainType, &missingType,
			 &loadedOwnType, &loadedSharedType, &loadedPlainType}) {
		array.AddItem(type);
	}
	OverlayTypeClass::Init(0); // temperate: ".TEM", the letter T
	Check("overlay init: the theater's extension", theaterType.Image == reinterpret_cast<SHPStruct *>(&temperateRock));
	Check("overlay init: the generic letter after the theater's", genericType.Image
		== reinterpret_cast<SHPStruct *>(&genericGem));
	Check("overlay init: the theater's letter", newTheaterType.Image == reinterpret_cast<SHPStruct *>(&theaterGem));
	Check("overlay init: neither flag, left alone", plainType.Image == reinterpret_cast<SHPStruct *>(&kept));
	Check("overlay init: no file, none", missingType.Image == nullptr);
	Check("overlay init: a loaded image of its own freed", loadedOwnType.Image == nullptr
		&& !loadedOwnType.ImageAllocated);
	Check("overlay init: a loaded image not its own kept", loadedSharedType.Image
		== reinterpret_cast<SHPStruct *>(&kept));
	Check("overlay init: a loaded image of a plain type kept", loadedPlainType.Image == plainOwn
		&& loadedPlainType.ImageAllocated);
	Check("overlay init: the image files unchanged", std::strcmp(genericType.ImageFile, "GAW18M") == 0
		&& std::strcmp(theaterType.ImageFile, "W18MROCK") == 0);

	// A theater outside the six: the executable reads the extension past
	// the theater table; the bare name only with FIX
	// OverlayTheaterIndexBound.
	if constexpr (Fixes::Enabled) {
		theaterType.Image = nullptr;
		std::strcpy(theaterType.ImageFile, "W18MBARE");
		OverlayTypeClass::Init(9);
		Check("overlay init: no theater, the bare name (fix)", theaterType.Image == reinterpret_cast<SHPStruct *>(&bareRock));
	}

	array.Count = before;
	for (OverlayTypeClass * type : {&theaterType, &genericType, &newTheaterType, &plainType, &missingType,
			 &loadedOwnType, &loadedSharedType}) {
		type->Image = nullptr;
		type->ImageAllocated = false;
	}
	loadedPlainType.Image = nullptr;
	loadedPlainType.ImageAllocated = false;
	::operator delete(plainOwn);
	for (char const * name : {"W18MROCK.TEM", "W18MBARE", "GGW18M.SHP", "GTW18N.SHP"}) {
		MixFileClass::Forget_Cached(name);
	}
}

// ---- files in the test's directory ----------------------------------------------------------

void Write(char const * name, char const * text, std::size_t size)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(text, 1, size, file);
		std::fclose(file);
	}
}

void TestBootstrap()
{
	char const empty[6] = {}; // an old archive of no files: count 0, size 0
	Write("EXPANDMD97.MIX", empty, sizeof empty);
	Write("EXPANDMD03.MIX", empty, sizeof empty);
	DynamicVectorClass<MixFileClass *> & array = MixFileClass::Array;
	int const before = array.Count;
	Game::RequiredCD = -7;
	W27CDProbe cd;

	bool const ok = MixFileClass::Bootstrap();
	Check("bootstrap: true", ok);
	Check("bootstrap: the expansions, highest first", array.Count == before + 2
		&& std::strcmp(array.Items[before]->FileName, "EXPANDMD97.MIX") == 0
		&& std::strcmp(array.Items[before + 1]->FileName, "EXPANDMD03.MIX") == 0);
	Check("bootstrap: the expansions read", array.Items[before]->Headers != nullptr
		&& array.Items[before]->CountFiles == 0);
	auto named = [](MixFileClass const * mix, char const * name) {
		return mix != nullptr && std::strcmp(mix->FileName, name) == 0 && mix->Headers == nullptr;
	};
	Check("bootstrap: the six archives (absent here)", named(MixFileClass::RA2MD, "RA2MD.MIX")
		&& named(MixFileClass::RA2, "RA2.MIX") && named(MixFileClass::CACHEMD, "CACHEMD.MIX")
		&& named(MixFileClass::CACHE, "CACHE.MIX") && named(MixFileClass::LOCALMD, "LOCALMD.MIX")
		&& named(MixFileClass::LOCAL, "LOCAL.MIX"));
	// Each archive asks for the CD -2 (none needed): no drive is asked
	// (the -7 set before would be asked for).
	Check("bootstrap: the CD -2 asked for, no drive", W27CDProbe::Asks == 0);
	CheckIs("bootstrap: the required CD set back", Game::RequiredCD, -7);

	for (int i = array.Count - 1; i >= before; --i) {
		delete array.Items[i];
	}
	array.Count = before;
	for (MixFileClass ** mix : {&MixFileClass::RA2MD, &MixFileClass::RA2, &MixFileClass::CACHEMD,
			 &MixFileClass::CACHE, &MixFileClass::LOCALMD, &MixFileClass::LOCAL}) {
		delete *mix;
		*mix = nullptr;
	}
	Game::RequiredCD = -1;
	std::remove("EXPANDMD97.MIX");
	std::remove("EXPANDMD03.MIX");
}

// ---- the multiplayer modes ------------------------------------------------------------------

template<class Base>
struct Playable : Base
{
	using Base::Base;
	int FirstValidMapIndex() override { return 0; }
};

bool Wide(WideWstring const & text, char const * expected)
{
	WideChar const * buffer = text.PeekBuffer();
	if (buffer == nullptr) {
		return false;
	}
	for (std::size_t i = 0;; ++i) {
		if (buffer[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
		if (expected[i] == '\0') {
			return true;
		}
	}
}

template<class Mode>
void CheckMode(char const * what, int index)
{
	static WideChar const name[] = {'N', 'a', 'm', 'e', 0};
	static WideChar const tip[] = {'T', 'i', 'p', 0};
	Playable<Mode> mode(WideWstring(name), WideWstring(tip), Wstring("w18m_none.ini"), Wstring("w18m"), true, index);
	MPGameModeClass const & base = mode;
	std::string const prefix = what;
	Check((prefix + ": the names").c_str(), Wide(base.UIName, "Name") && Wide(base.CSFTooltip, "Tip")
		&& std::strcmp(base.INIFilename.PeekBuffer(), "w18m_none.ini") == 0
		&& std::strcmp(base.MapFilter.PeekBuffer(), "w18m") == 0);
	Check((prefix + ": the index and AI").c_str(), base.MPModeIndex == index && base.AIAllowed);
	Check((prefix + ": no file: the defaults").c_str(), base.INI != nullptr && !base.unknown_4 && base.wolTourney
		&& base.wolClanTourney && base.AlliesAllowed && !base.MustAlly && base.MPTeams.Count == 0);
}

void TestModes()
{
	CheckMode<MPBattleClass>("battle", 1);
	CheckMode<MPManBattleClass>("man battle", 2);
	CheckMode<MPFreeForAllClass>("free for all", 3);
	CheckMode<MPMegawealthClass>("megawealth", 4);
	CheckMode<MPUnholyAllianceClass>("unholy alliance", 5);
	CheckMode<MPSiegeClass>("siege", 6);

	static WideChar const none[] = {0};
	// The dialog settings read from the mode's file.
	char const first[] = "[MultiplayerDialogSettings]\r\nWonlineTournamentAllowed=no\r\nAlliesAllowed=no\r\n"
						 "MustAlly=yes\r\n";
	Write("w18m_mode1.ini", first, sizeof first - 1);
	{
		Playable<MPBattleClass> mode(WideWstring(none), WideWstring(none), Wstring("w18m_mode1.ini"), Wstring(""),
			false, 0);
		Check("mode file: tournaments off, clans on", !mode.wolTourney && mode.wolClanTourney);
		Check("mode file: no alliances, so no forced one", !mode.AlliesAllowed && !mode.MustAlly && !mode.AIAllowed);
	}
	char const second[] = "[MultiplayerDialogSettings]\r\nWonlineClanTournamentAllowed=no\r\nMustAlly=yes\r\n"
						  "[Other]\r\nKey=1\r\n";
	Write("w18m_mode2.ini", second, sizeof second - 1);
	{
		Playable<MPSiegeClass> mode(WideWstring(none), WideWstring(none), Wstring("w18m_mode2.ini"), Wstring(""),
			true, 0);
		Check("mode file: clans off", mode.wolTourney && !mode.wolClanTourney);
		Check("mode file: alliances forced", mode.AlliesAllowed && mode.MustAlly);
		Check("mode file: kept in INI", mode.INI != nullptr && mode.INI->GetSection("Other") != nullptr);
	}
	// A file without the section: the defaults, the file still read.
	char const third[] = "[Other]\r\nMustAlly=yes\r\nAlliesAllowed=no\r\n";
	Write("w18m_mode3.ini", third, sizeof third - 1);
	{
		Playable<MPFreeForAllClass> mode(WideWstring(none), WideWstring(none), Wstring("w18m_mode3.ini"),
			Wstring(""), true, 0);
		Check("mode file, no section: the defaults", mode.wolTourney && mode.wolClanTourney && mode.AlliesAllowed
			&& !mode.MustAlly && mode.INI->GetSection("Other") != nullptr);
	}
	std::remove("w18m_mode1.ini");
	std::remove("w18m_mode2.ini");
	std::remove("w18m_mode3.ini");

	// A human's random country: the scenario's generator, 0 to 9.
	{
		Playable<MPBattleClass> mode(WideWstring(none), WideWstring(none), Wstring("w18m_none.ini"), Wstring(""),
			true, 0);
		Randomizer copy = ScenarioClass::Instance->Random;
		bool same = true;
		for (int i = 0; i < 8; ++i) {
			same = same && mode.MPGameModeClass::RandomHumanCountryIndex() == copy.RandomRanged(0, 9);
		}
		Check("random human country: the scenario's 0 to 9", same);
	}
}

// ---- the starting units ---------------------------------------------------------------------

int deleted = 0;

// Placed anywhere (or nowhere); records the missions it is forced to.
template<class Base>
struct Mover : Base
{
	~Mover() override { ++deleted; }
	bool Unlimbo(CoordStruct const & coords, DirType) override
	{
		Places.push_back(coords);
		return Anywhere;
	}
	void ForceMission(Mission mission) override { Forced.push_back(mission); }
	bool Anywhere = true;
	std::vector<CoordStruct> Places;
	std::vector<Mission> Forced;
};

using Tank = Mover<FakeUnit>;
using Rifle = Mover<FakeInfantry>;

template<class Type, class Made>
struct Maker : Type
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Made * const made = new Made;
		made->Owner = owner;
		made->Anywhere = Placeable;
		Objects.push_back(made);
		return made;
	}
	void Allow(int cost, unsigned owners, int techLevel)
	{
		this->Cost = cost;
		this->OwnerFlags = owners;
		this->TechLevel = techLevel;
		this->AllowedToStartInMultiplayer = true;
	}
	void Free()
	{
		if (Placeable) {
			for (Made * made : Objects) {
				delete made;
			}
		}
		Objects.clear();
	}
	bool Placeable = true;
	std::vector<Made *> Objects;
};

using TankType = Maker<UnitTypeClass, Tank>;
using RifleType = Maker<InfantryTypeClass, Rifle>;

bool AllAt(std::vector<Tank *> const & tanks, Mission mission, bool elite)
{
	for (Tank * tank : tanks) {
		if (tank->Places.size() != 1 || tank->Places[0].X != 5 * 256 + 128 || tank->Places[0].Y != 5 * 256 + 128
			|| tank->Forced.size() != 1 || tank->Forced[0] != mission || tank->Veterancy.IsElite() != elite) {
			return false;
		}
	}
	return true;
}

void TestStartingUnits()
{
	Country country;
	HouseClass & house = country.House;
	house.BaseCenter = CellStruct{5, 5};
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 16, 16};
	SessionClass::Instance.GameMode = 0;
	world.Scenario.SpecialFlags = 0;
	Playable<MPBattleClass> mode;
	MPGameModeClass & base = mode;

	TankType tank;
	tank.Allow(400, 1u, 1);
	TankType highTech;
	highTech.Allow(400, 1u, 5);
	TankType foreign;
	foreign.Allow(400, 2u, 1);
	TankType mcv;
	mcv.Allow(400, 1u, 1);
	TankType notAllowed;
	notAllowed.Allow(400, 1u, 1);
	notAllowed.AllowedToStartInMultiplayer = false;
	RifleType rifle;
	rifle.Allow(150, 1u, 1);
	RifleType foreignRifle;
	foreignRifle.Allow(150, 2u, 1);
	UnitTypeClass * baseUnits[1] = {&mcv};
	LentArray<UnitTypeClass *> lentBase(world.Rules.BaseUnit, baseUnits, 1);

	// Nothing to spend: true at once.
	int amount = 0;
	{
		UnitTypeClass * units[1] = {&tank};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, units, 1);
		Check("start: nothing to spend, true", base.GenerateStartingUnits(&house, amount) && tank.Objects.empty());
	}
	// No type the house may start with: false.
	{
		UnitTypeClass * units[4] = {&highTech, &foreign, &mcv, &notAllowed};
		InfantryTypeClass * infantry[1] = {&foreignRifle};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, units, 4);
		LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 1);
		amount = 1000;
		Check("start: no type, false", !base.GenerateStartingUnits(&house, amount) && amount == 1000);
		Check("start: no type, nothing made", highTech.Objects.empty() && foreign.Objects.empty() && mcv.Objects.empty()
			&& notAllowed.Objects.empty() && foreignRifle.Objects.empty());
	}
	// 1000: vehicles while more than a third (333) is left, then soldiers:
	// 1000, 600 vehicles; 200, 50 soldiers; -100.
	{
		UnitTypeClass * units[5] = {&highTech, &tank, &foreign, &mcv, &notAllowed};
		InfantryTypeClass * infantry[2] = {&foreignRifle, &rifle};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, units, 5);
		LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 2);
		// Each pick: the type drawn, then the techno's constructor draws
		// its word (TechnoClass, +0x3C8).
		Randomizer copy = ScenarioClass::Instance->Random;
		for (int i = 0; i < 4; ++i) {
			copy.RandomRanged(0, 0);
			copy.Random();
		}
		amount = 1000;
		Check("start: true", base.GenerateStartingUnits(&house, amount));
		CheckIs("start: the amount left", amount, -100);
		Check("start: two vehicles, two soldiers", tank.Objects.size() == 2 && rifle.Objects.size() == 2
			&& highTech.Objects.empty() && foreign.Objects.empty() && mcv.Objects.empty() && notAllowed.Objects.empty()
			&& foreignRifle.Objects.empty());
		Check("start: at the base centre, area guard, not elite", AllAt(tank.Objects, Mission::Area_Guard, false));
		bool soldiers = true;
		for (Rifle * made : rifle.Objects) {
			soldiers = soldiers && made->Places.size() == 1 && made->Forced.size() == 1
				&& made->Forced[0] == Mission::Area_Guard && made->Owner == &house;
		}
		Check("start: the soldiers placed, area guard", soldiers);
		Check("start: four picks and four constructions drawn", copy.Random() == ScenarioClass::Instance->Random.Random());
		tank.Free();
		rifle.Free();
	}
	// Vehicles only: once a third is reached the spending stops (FIX
	// StartingUnitsNoInfantry; the executable draws from the empty soldier
	// list and reads its null storage, a fault).
	if constexpr (Fixes::Enabled) {
		UnitTypeClass * units[1] = {&tank};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, units, 1);
		LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, nullptr, 0);
		amount = 1000;
		Check("start, vehicles only: true", base.GenerateStartingUnits(&house, amount));
		Check("start, vehicles only: stops at 200", amount == 200 && tank.Objects.size() == 2);
		tank.Free();
	}
	// A human house with veterans: guard, elite.
	{
		UnitTypeClass * units[1] = {&tank};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, units, 1);
		LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, nullptr, 0);
		house.IsHumanPlayer = true;
		world.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::InitialVeteran);
		amount = 400;
		Check("start, veterans: true", base.GenerateStartingUnits(&house, amount) && amount == 0);
		Check("start, veterans: guard, elite", tank.Objects.size() == 1 && AllAt(tank.Objects, Mission::Guard, true));
		tank.Free();
		house.IsHumanPlayer = false;
		world.Scenario.SpecialFlags = 0;
	}
	// Nowhere to stand: each try deleted, twenty tries, nothing spent.
	{
		UnitTypeClass * units[1] = {&tank};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, units, 1);
		LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, nullptr, 0);
		tank.Placeable = false;
		deleted = 0;
		amount = 1000;
		Check("start, nowhere: true", base.GenerateStartingUnits(&house, amount) && amount == 1000);
		Check("start, nowhere: twenty made and deleted", tank.Objects.size() == 20 && deleted == 20);
		tank.Free();
		tank.Placeable = true;
	}
}

// ---- HouseClass::DroppedFlag ----------------------------------------------------------------

unsigned const flag = static_cast<unsigned>(CellFlag::FlagPresent);

bool HasFlag(CellClass const & cell)
{
	return (cell.Flags & flag) != 0;
}

void TestDroppedFlag()
{
	Country country;
	HouseClass & house = country.House;
	country.Type.ArrayIndex = 4; // the flag's owner index
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f; // the Track speed of PlaceFlag's test
	CellClass & home = world.At(7, 7);
	CellClass & held = world.At(6, 6);
	CellClass & drop = world.At(5, 5);

	// Off the map: nothing.
	held.Flags |= flag;
	house.OurFlagCarrier = &held;
	Check("flag: off the map, false", !house.DroppedFlag(CellStruct{0, 0}, true));
	Check("flag: off the map, nothing changed", house.OurFlagCarrier == &held && HasFlag(held));

	// The flag taken off the cell that held it, the home cleared, planted.
	home.OverlayTypeIndex = 9;
	house.OurFlagCoords = CellStruct{7, 7};
	Check("flag: planted", house.DroppedFlag(CellStruct{5, 5}, true));
	Check("flag: off the old holder", !HasFlag(held) && held.WallOwnerIndex == -1);
	Check("flag: the home cleared", home.OverlayTypeIndex == -1 && Is(house.OurFlagCoords, 0, 0));
	Check("flag: on the cell, the house's", HasFlag(drop) && drop.WallOwnerIndex == 4 && house.OurFlagCarrier == &drop);

	// Without clearing the home.
	CellClass & next = world.At(6, 5);
	home.OverlayTypeIndex = 9;
	house.OurFlagCoords = CellStruct{7, 7};
	house.OurFlagCarrier = nullptr;
	Check("flag: planted again", house.DroppedFlag(CellStruct{6, 5}, false));
	Check("flag: the home kept", home.OverlayTypeIndex == 9 && Is(house.OurFlagCoords, 7, 7));
	Check("flag: the second cell", HasFlag(next) && house.OurFlagCarrier == &next);

	// A cell that holds a flag already: a cell nearby, as NearByLocation
	// finds it; failing there too, false.
	house.OurFlagCarrier = nullptr;
	CellStruct model;
	MapClass::Instance.NearByLocation(model, CellStruct{5, 5}, 1, -1, MovementZone::Normal, false, 1, 1, false, false,
		false, true, CellStruct{0, 0}, false, false);
	bool const expected = !Is(model, 0, 0) && !HasFlag(world.At(model.X, model.Y));
	bool const placed = house.DroppedFlag(CellStruct{5, 5}, false);
	Check("flag: taken, the search's cell", placed == expected);
	if (placed) {
		Check("flag: taken, planted there", house.OurFlagCarrier == &world.At(model.X, model.Y)
			&& HasFlag(world.At(model.X, model.Y)));
	} else {
		Check("flag: taken, no holder", house.OurFlagCarrier == nullptr);
	}

	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags &= ~flag;
			world.At(x, y).WallOwnerIndex = -1;
		}
	}
	home.OverlayTypeIndex = -1;
	house.OurFlagCarrier = nullptr;
	house.OurFlagCoords = CellStruct{0, 0};
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
}

// ---- HouseClass::ShiftBaseNodes ----------------------------------------------------------

void TestShiftBaseNodes()
{
	Country country;
	HouseClass & house = country.House;
	DynamicVectorClass<BaseNodeClass> & nodes = house.Base.BaseNodes;
	nodes.AddItem(BaseNodeClass{1, CellStruct{1, 2}, false, 0});
	nodes.AddItem(BaseNodeClass{2, CellStruct{32767, 0}, true, 3});
	house.ShiftBaseNodes(CellStruct{2, -1});
	Check("shift: each node moved", Is(nodes.Items[0].MapCoords, 3, 1) && nodes.Items[1].MapCoords.X == -32767
		&& nodes.Items[1].MapCoords.Y == -1);
	Check("shift: the rest kept", nodes.Items[0].BuildingTypeIndex == 1 && nodes.Items[1].Placed
		&& nodes.Items[1].Attempts == 3);
	nodes.Clear();
	house.ShiftBaseNodes(CellStruct{5, 5});
	CheckIs("shift: no nodes", nodes.Count, 0);
}

// ---- the economy checks ---------------------------------------------------------------------

BuildingTypeClass * NewBuilding(int index, int cost)
{
	BuildingTypeClass * const type = new BuildingTypeClass; // kept: types outlive the arrays they are lent to
	type->OwnerFlags = 1u;
	type->RequiredHouses = 0xFFFFFFFFu;
	type->ForbiddenHouses = 0xFFFFFFFFu;
	type->AIBasePlanningSide = -1;
	type->TechLevel = 0;
	type->ArrayIndex = index;
	type->Cost = cost;
	return type;
}

struct Economy
{
	Economy()
	{
		harvester.OwnerFlags = 1u;
		harvester.ArrayIndex = 5;
		harvester.Cost = 1000;
		mcv.OwnerFlags = 1u;
		mcv.ArrayIndex = 3;
		harvesterCost = harvester.GetActualCost(&country.House);
		refineryCost = refinery->GetActualCost(&country.House);
		factoryCost = factory->GetActualCost(&country.House);
		country.House.ProducingBuildingTypeIndex = -1;
		country.House.ProducingUnitTypeIndex = -1;
	}
	~Economy() { country.House.ConYards.Clear(); }
	// The house's counts and money.
	void Counts(int refineries, int gatherers, int warFactories, int conYards, int money)
	{
		HouseClass & house = country.House;
		house.CountResourceDestinations = refineries;
		house.CountResourceGatherers = gatherers;
		house.CountWarfactories = warFactories;
		house.ConYards.Clear();
		for (int i = 0; i < conYards; ++i) {
			house.ConYards.AddItem(reinterpret_cast<BuildingClass *>(&yard)); // only counted
		}
		house.Balance = money;
	}
	// The rules' lists: the harvester, the refinery, the war factory, each
	// listed or not.
	bool Viable(bool withHarvester, bool withRefinery, bool withFactory)
	{
		UnitTypeClass * harvesters[1] = {&harvester};
		BuildingTypeClass * refineries[1] = {refinery};
		BuildingTypeClass * factories[1] = {factory};
		LentArray<UnitTypeClass *> a(world.Rules.HarvesterUnit, harvesters, withHarvester ? 1 : 0);
		LentArray<BuildingTypeClass *> b(world.Rules.BuildRefinery, refineries, withRefinery ? 1 : 0);
		LentArray<BuildingTypeClass *> c(world.Rules.BuildWeapons, factories, withFactory ? 1 : 0);
		return country.House.IsEconomyViable();
	}
	int RaiseMoney(bool withHarvester, bool withRefinery, bool withFactory)
	{
		UnitTypeClass * harvesters[1] = {&harvester};
		BuildingTypeClass * refineries[1] = {refinery};
		BuildingTypeClass * factories[1] = {factory};
		LentArray<UnitTypeClass *> a(world.Rules.HarvesterUnit, harvesters, withHarvester ? 1 : 0);
		LentArray<BuildingTypeClass *> b(world.Rules.BuildRefinery, refineries, withRefinery ? 1 : 0);
		LentArray<BuildingTypeClass *> c(world.Rules.BuildWeapons, factories, withFactory ? 1 : 0);
		return country.House.CheckRaiseMoney();
	}
	Country country;
	UnitTypeClass harvester;
	UnitTypeClass mcv;
	BuildingTypeClass * refinery = NewBuilding(7, 2000);
	BuildingTypeClass * factory = NewBuilding(8, 1500);
	int yard = 0;
	int harvesterCost = 0;
	int refineryCost = 0;
	int factoryCost = 0;
};

// The executable reads the house's BaseUnit and asks the first war
// factory's cost unchecked, faulting without them: by default the MCV
// (none on the map) and the war factory are listed for every case; under
// Fixes neither is unless the case lists it.
bool const always = !Fixes::Enabled;

void TestEconomyViable()
{
	Economy e;
	SessionClass::Instance.GameMode = 0;
	UnitTypeClass * baseUnits[1] = {&e.mcv};
	LentArray<UnitTypeClass *> base(world.Rules.BaseUnit, baseUnits, Fixes::Enabled ? 0 : 1);
	Check("economy: the costs are not 0", e.harvesterCost > 0 && e.refineryCost > 0 && e.factoryCost > 0);
	int const h = e.harvesterCost;
	int const r = e.refineryCost;
	int const f = e.factoryCost;

	e.Counts(1, 1, 0, 0, 0);
	Check("economy: refineries and gatherers", e.Viable(false, false, always));
	e.Counts(0, 0, 0, 0, 1000000);
	if constexpr (Fixes::Enabled) {
		// The executable asks the cost of the null refinery (a fault).
		Check("economy: nothing to buy, nothing owned (fixed)", !e.Viable(false, false, false));
	}

	// A harvester to buy, no refinery.
	e.Counts(0, 1, 0, 0, 0);
	Check("harvester only: gatherers", e.Viable(true, false, always));
	e.Counts(0, 0, 1, 0, h);
	Check("harvester only: a war factory and the harvester's cost", e.Viable(true, false, always));
	e.Counts(0, 0, 1, 0, h - 1);
	Check("harvester only: a war factory, one short", !e.Viable(true, false, always));
	e.Counts(0, 0, 0, 1, f + h);
	Check("harvester only: a yard, a factory and a harvester paid", e.Viable(true, false, true));
	e.Counts(0, 0, 0, 1, f + h - 1);
	Check("harvester only: a yard, one short", !e.Viable(true, false, true));
	if constexpr (Fixes::Enabled) {
		// The executable asks the cost of the null war factory (a fault).
		e.Counts(0, 0, 0, 1, 1000000);
		Check("harvester only: a yard, no factory to buy (fixed)", !e.Viable(true, false, false));
	}

	// A refinery to buy, no harvester.
	e.Counts(0, 1, 0, 0, 0);
	Check("refinery only: gatherers", e.Viable(false, true, always));
	e.Counts(0, 0, 0, 1, r);
	Check("refinery only: a yard and its cost", e.Viable(false, true, always));
	e.Counts(0, 0, 0, 1, r - 1);
	Check("refinery only: one short", !e.Viable(false, true, always));
	e.Counts(0, 0, 0, 0, 1000000);
	Check("refinery only: no yard", !e.Viable(false, true, always));

	// Both, with a refinery.
	e.Counts(1, 0, 1, 0, h);
	Check("both, a refinery: a war factory and the harvester's cost", e.Viable(true, true, always));
	e.Counts(1, 0, 0, 0, 1000000);
	Check("both, a refinery: no yard", !e.Viable(true, true, true));
	e.Counts(1, 0, 0, 1, f + h);
	Check("both, a refinery: a factory and a harvester paid", e.Viable(true, true, true));
	e.Counts(1, 0, 0, 1, r);
	Check("both, a refinery: the refinery's cost", e.Viable(true, true, always));
	e.Counts(1, 0, 0, 1, r - 1);
	Check("both, a refinery: one short", !e.Viable(true, true, always));

	// Both, no refinery: more than the refinery's cost (quirk kept).
	e.Counts(0, 0, 0, 1, r);
	Check("both, no refinery: the cost exactly is not enough", !e.Viable(true, true, always));
	e.Counts(0, 0, 0, 1, r + 1);
	Check("both, no refinery: one more", e.Viable(true, true, always));

	// The house's MCV on the map counts as a yard.
	LentArray<UnitTypeClass *> lent(world.Rules.BaseUnit, baseUnits, 1);
	e.Counts(0, 0, 0, 0, r);
	Check("mcv: none on the map, no yard", !e.Viable(false, true, always));
	e.country.House.ActiveUnitTypes.Increment(3);
	Check("mcv: one on the map, a yard", e.Viable(false, true, always));
}

void TestCheckRaiseMoney()
{
	Economy e;
	SessionClass::Instance.GameMode = 0;
	UnitTypeClass * baseUnits[1] = {&e.mcv};
	LentArray<UnitTypeClass *> base(world.Rules.BaseUnit, baseUnits, Fixes::Enabled ? 0 : 1);
	int const h = e.harvesterCost;
	int const r = e.refineryCost;

	// A human's house: 0, viable or not.
	e.Counts(0, 0, 0, 0, 0);
	e.country.House.IsHumanPlayer = true;
	CheckIs("raise money: a human's, 0", e.RaiseMoney(false, false, false), 0);
	e.country.House.IsHumanPlayer = false;
	// Viable: 0.
	e.Counts(1, 1, 0, 0, 0);
	CheckIs("raise money: viable, 0", e.RaiseMoney(false, false, always), 0);
	// Nothing owned, nothing to build: 1.
	if constexpr (Fixes::Enabled) {
		// The executable asks the cost of the null refinery (a fault).
		e.Counts(0, 0, 0, 0, 1000000);
		CheckIs("raise money: nothing to build, 1 (fixed)", e.RaiseMoney(false, false, false), 1);
	}
	// No refinery, no yard: whether the money buys one.
	e.Counts(0, 0, 0, 0, r);
	CheckIs("raise money: the refinery paid, 0", e.RaiseMoney(false, true, always), 0);
	e.Counts(0, 0, 0, 0, r - 1);
	CheckIs("raise money: the refinery one short, 1", e.RaiseMoney(false, true, always), 1);
	// A refinery but no harvester to buy: 1.
	e.Counts(1, 0, 0, 0, 1000000);
	CheckIs("raise money: a refinery, no harvester type, 1", e.RaiseMoney(false, true, always), 1);
	// A refinery: whether the money buys the harvester.
	e.Counts(1, 0, 0, 0, h);
	CheckIs("raise money: the harvester paid, 0", e.RaiseMoney(true, true, always), 0);
	e.Counts(1, 0, 0, 0, h - 1);
	CheckIs("raise money: the harvester one short, 1", e.RaiseMoney(true, true, always), 1);
}

void TestAIThink()
{
	Country country;
	HouseClass & house = country.House;
	SessionClass::Instance.GameMode = 0;
	world.Rules.IQSuperWeapons = 5; // IQ 0: no superweapon fired
	house.IQLevel2 = 0;
	Unsorted::CurrentFrame = 1000;
	// Runs the thinking with the AI mode, the money and the attack time;
	// whether the answer is the delay the replayed draw gives.
	auto think = [&house](int mode, int money, int attacked) {
		house.AIMode = mode;
		house.Balance = money;
		house.LATime = attacked;
		Randomizer copy = ScenarioClass::Instance->Random;
		int const answer = house.AI_Think();
		return answer == copy.RandomRanged(1, 7) + 105 && answer >= 106 && answer <= 112;
	};
	Check("think: the delay", think(0, 10, -1000));
	CheckIs("think: under 25 credits, mode 1", house.AIMode, 1);
	Check("think: the delay again", think(1, 25, -1000));
	CheckIs("think: 25 credits, mode 0", house.AIMode, 0);
	think(0, 25, -1000);
	CheckIs("think: mode 0 kept", house.AIMode, 0);
	think(1, 24, -1000);
	CheckIs("think: mode 1 kept", house.AIMode, 1);
	think(0, 100, 500); // attacked at 500: 1400 is after 1000
	CheckIs("think: attacked lately, mode 3", house.AIMode, 3);
	think(0, 10, 500);
	CheckIs("think: poor and attacked, mode 3", house.AIMode, 3);
	think(3, 100, 50); // 950 is before 1000
	CheckIs("think: the attack long past, mode 0", house.AIMode, 0);
	think(3, 100, 100); // 1000 is not before 1000
	CheckIs("think: the attack 900 frames ago, mode 3 kept", house.AIMode, 3);
	think(0, 10, 100); // 1000 is not after 1000
	CheckIs("think: attacked 900 frames ago, poor: mode 1", house.AIMode, 1);
	think(4, 0, 500);
	CheckIs("think: mode 4 kept", house.AIMode, 4);

	// A defeated enemy: its anger taken back, forgotten.
	HouseClass enemy;
	enemy.Type = &country.Type;
	enemy.ArrayIndex = 1;
	enemy.Defeated = true;
	HouseClass * houses[2] = {&house, &enemy};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	house.AngerNodes.AddItem(AngerStruct{&enemy, 5});
	house.EnemyHouseIndex = 1;
	think(0, 100, -1000);
	Check("think: a defeated enemy forgotten", house.EnemyHouseIndex == -1 && house.AngerNodes.Count == 1
		&& house.AngerNodes.Items[0].AngerLevel == 0);
	enemy.Defeated = false;
	house.EnemyHouseIndex = 1;
	think(0, 100, -1000);
	CheckIs("think: an enemy alive kept", house.EnemyHouseIndex, 1);
	house.EnemyHouseIndex = -1;
	house.AngerNodes.Clear();

	// In a multiplayer game, without an enemy: gamemd measures every
	// candidate from this house's own base (all 0 away), so the first one,
	// an ally here, is chosen; the anger goes to the ally and no enemy is
	// found. LIBRARY Delta6 (Phobos 0.5's fixes): from each one's own base,
	// allies left out: the nearest enemy.
	HouseClass ally;
	HouseClass far;
	HouseClass near;
	HouseClass * const all[4] = {&house, &ally, &far, &near};
	for (int i = 1; i < 4; ++i) {
		all[i]->Type = &country.Type;
		all[i]->ArrayIndex = i;
	}
	house.BaseCenter = CellStruct{5, 5};
	ally.BaseCenter = CellStruct{6, 5};
	far.BaseSpawnCell = CellStruct{18, 18}; // no BaseCenter: the spawn cell
	near.BaseCenter = CellStruct{9, 5};
	house.Allies = 1u << 1;
	HouseClass * mp[4] = {&house, &ally, &far, &near};
	HouseClass::ArrayItems = mp;
	HouseClass::ArrayCount = 4;
	SessionClass::Instance.GameMode = 3;
	// Human-controlled, in mode 3 (attacked 50 frames ago): the rest of a
	// multiplayer think (the fire sale, the superweapons, raising money)
	// stays out of it; the search does not ask who controls the house.
	house.IsHumanPlayer = true;
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		house.AngerNodes.Clear();
		for (int i = 1; i < 4; ++i) {
			house.AngerNodes.AddItem(AngerStruct{all[i], 0});
		}
		house.EnemyHouseIndex = -1;
		Library::Clear();
		Library::Select(id);
		think(3, 100, 950);
		Library::Clear();
		if (id == Library::Id::Delta5) {
			Check("think, delta5: the first house, the ally, angered", house.AngerNodes.Items[0].AngerLevel == 1
				&& house.AngerNodes.Items[1].AngerLevel == 0 && house.AngerNodes.Items[2].AngerLevel == 0);
			CheckIs("think, delta5: no enemy found", house.EnemyHouseIndex, -1);
		} else {
			Check("think, delta6: the nearest enemy angered", house.AngerNodes.Items[0].AngerLevel == 0
				&& house.AngerNodes.Items[1].AngerLevel == 0 && house.AngerNodes.Items[2].AngerLevel == 1);
			CheckIs("think, delta6: it is the enemy", house.EnemyHouseIndex, 3);
		}
	}
	// Delta 6, the near one defeated: the far one, from its spawn cell.
	near.Defeated = true;
	house.AngerNodes.Clear();
	for (int i = 1; i < 4; ++i) {
		house.AngerNodes.AddItem(AngerStruct{all[i], 0});
	}
	house.EnemyHouseIndex = -1;
	Library::Select(Library::Id::Delta6);
	think(3, 100, 950);
	Library::Clear();
	CheckIs("think, delta6: the far one next", house.EnemyHouseIndex, 2);
	house.IsHumanPlayer = false;
	house.AIMode = 0;
	house.LATime = -1000;
	SessionClass::Instance.GameMode = 0;
	house.Allies = 0;
	house.BaseCenter = CellStruct{0, 0};
	house.EnemyHouseIndex = -1;
	house.AngerNodes.Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	world.Rules.IQSuperWeapons = 4;
	Unsorted::CurrentFrame = 100;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;

	TestNearestTo();
	TestLightSource();
	TestOverlayInit();
	TestStartingUnits();
	TestDroppedFlag();
	TestShiftBaseNodes();
	TestEconomyViable();
	TestCheckRaiseMoney();
	TestAIThink();

	mkdir("w18m_middlemisc.d", 0755);
	if (chdir("w18m_middlemisc.d") != 0) {
		std::printf("FAIL cannot enter w18m_middlemisc.d\n");
		return 1;
	}
	TestBootstrap();
	TestModes();
	if (chdir("..") == 0) {
		rmdir("w18m_middlemisc.d");
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
