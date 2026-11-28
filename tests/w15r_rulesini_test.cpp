// The warheads' and tiberiums' own sections, the INI readers they and the
// rules use, and the rules' [CrateRules], [Sides] and [Movies] (wave 15a,
// rules agent). Expected values by hand from the pseudocode and the
// disassembly; the chopped products of a percentage and 0.01 from a small
// Python model with exact fractions (50, 25 and 100 give 0.5, 0.25 and 1.0;
// 10 gives 0.09999999999999999).
// VERIFIES 0x75D3A0
// VERIFIES 0x524EC0
// VERIFIES 0x527920
// VERIFIES 0x475D70
// VERIFIES 0x67AC70
// VERIFIES 0x75E6B0
// VERIFIES 0x721A50
// VERIFIES 0x4759F0
// VERIFIES 0x48DE70
// VERIFIES 0x48DF30
// VERIFIES 0x4757D0
// VERIFIES 0x475260
// VERIFIES 0x4767C0
// VERIFIES 0x66B900
// VERIFIES 0x672440
// VERIFIES 0x674550
#include "animtype/animtypeclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "movie/movie.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/movies.h"
#include "rules/powerups.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "side/sideclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<typename T>
bool Named(T const * type, char const * id)
{
	return type != nullptr && std::strcmp(type->ID, id) == 0;
}

void TestWarhead()
{
	WarheadTypeClass * const warhead = WarheadTypeClass::FindOrAllocate("W15RWH");
	CCINIClass empty;
	warhead->InfDeath = 9;
	Check("warhead: no section, false", !warhead->LoadFromINI(&empty) && warhead->InfDeath == 9);

	ClassID const drive{0x11u, 0x22, 0x33, {1, 2, 3, 4, 5, 6, 7, 8}};
	warhead->Locomotor = drive;
	warhead->ShakeYhi = 6;
	CCINIClass ini;
	ini.WriteString("W15RWH", "CellSpread", "1.5");
	ini.WriteString("W15RWH", "PercentAtMax", "0.25");
	ini.WriteString("W15RWH", "CausesDelayKill", "yes");
	ini.WriteString("W15RWH", "DelayKillFrames", "30");
	ini.WriteString("W15RWH", "Particle", "W15RPS");
	ini.WriteString("W15RWH", "Wall", "yes");
	ini.WriteString("W15RWH", "Fire", "true");
	ini.WriteString("W15RWH", "AnimList", "W15RA1,W15RA2");
	ini.WriteString("W15RWH", "InfDeath", "3");
	ini.WriteString("W15RWH", "Deform", "0.5");
	ini.WriteString("W15RWH", "DeformThreshhold", "4");
	ini.WriteString("W15RWH", "Locomotor", "{4A582741-9839-11d1-B709-00A024DDAFD1}");
	ini.WriteString("W15RWH", "ProneDamage", "0.75");
	ini.WriteString("W15RWH", "ShakeXlo", "1");
	ini.WriteString("W15RWH", "MaxDebris", "2");
	ini.WriteString("W15RWH", "MinDebris", "-3");
	ini.WriteString("W15RWH", "DebrisTypes", "W15RV1,W15RV2");
	ini.WriteString("W15RWH", "DebrisMaximums", "4,5,6");
	ini.WriteString("W15RWH", "Verses", "50%,1.5,0,100%,0%,25%,0,2,3,4,5");
	Check("warhead: true", warhead->LoadFromINI(&ini));
	Check("warhead: floats", warhead->CellSpread == 1.5f && warhead->PercentAtMax == 0.25f && warhead->CellInset == 0.0f);
	Check("warhead: delay kill", warhead->CausesDelayKill && warhead->DelayKillFrames == 30);
	// While ParticleSystemTypeClass is abstract its look-up makes nothing
	// (GameNew, the out-of-memory answer).
	Check("warhead: particle system made", GameNewWorks<ParticleSystemTypeClass>
		? Named(warhead->Particle, "W15RPS") : warhead->Particle == nullptr);
	Check("warhead: bools", warhead->Wall && warhead->Fire && !warhead->Sonic && !warhead->Bright);
	Check("warhead: AnimList", warhead->AnimList.Count == 2 && Named(warhead->AnimList.Items[0], "W15RA1")
		&& Named(warhead->AnimList.Items[1], "W15RA2"));
	Check("warhead: InfDeath, Deform, threshold", warhead->InfDeath == 3 && warhead->Deform == 0.5
		&& warhead->DeformTreshold == 4);
	Check("warhead: Locomotor", warhead->Locomotor.Data1 == 0x4A582741u && warhead->Locomotor.Data2 == 0x9839
		&& warhead->Locomotor.Data3 == 0x11D1 && warhead->Locomotor.Data4[0] == 0xB7
		&& warhead->Locomotor.Data4[7] == 0xD1);
	Check("warhead: ProneDamage, shakes", warhead->ProneDamage == 0.75 && warhead->ShakeXlo == 1
		&& warhead->ShakeYhi == 6);
	Check("warhead: MinDebris at least 0", warhead->MinDebris == 0 && warhead->MaxDebris == 2);
	Check("warhead: DebrisTypes", warhead->DebrisTypes.Count == 2 && Named(warhead->DebrisTypes.Items[0], "W15RV1")
		&& Named(warhead->DebrisTypes.Items[1], "W15RV2"));
	Check("warhead: DebrisMaximums", warhead->DebrisMaximums.Count == 3 && warhead->DebrisMaximums.Items[0] == 4
		&& warhead->DebrisMaximums.Items[2] == 6 && warhead->DebrisMaximums.CapacityIncrement == 10);
	Check("warhead: Verses", warhead->Verses[0] == 0.5 && warhead->Verses[1] == 1.5 && warhead->Verses[2] == 0.0
		&& warhead->Verses[3] == 1.0 && warhead->Verses[4] == 0.0 && warhead->Verses[5] == 0.25
		&& warhead->Verses[6] == 0.0 && warhead->Verses[10] == 5.0);
	Check("warhead: armors 4 and 6 immune", warhead->unknown_bool_149);

	// Without the list keys the lists keep their entries (copies of
	// themselves); MaxDebris is raised to MinDebris; a locomotor text that
	// is no class id keeps the field; too few Verses keep the rest.
	CCINIClass again;
	again.WriteString("W15RWH", "MinDebris", "5");
	again.WriteString("W15RWH", "Locomotor", "Drive");
	// Two pieces with the fixes (WarheadVersesMissingPiece; the executable
	// hands strchr the null token): the default build writes the other
	// nine as they are.
	again.WriteString("W15RWH", "Verses", Fixes::Enabled ? "10%,7" : "10%,7,0,100%,0%,25%,0,2,3,4,5");
	Check("warhead again: true", warhead->LoadFromINI(&again));
	Check("warhead again: debris raised", warhead->MinDebris == 5 && warhead->MaxDebris == 5);
	Check("warhead again: lists kept", warhead->AnimList.Count == 2 && warhead->DebrisTypes.Count == 2
		&& warhead->DebrisMaximums.Count == 3 && warhead->DebrisMaximums.Items[1] == 5);
	Check("warhead again: locomotor kept", warhead->Locomotor.Data1 == 0x4A582741u);
	// 10 x 0.01 is 0.10000000000000000208..., below the double nearest
	// 0.1: chopped it is the double below, 0.09999999999999999 (a small
	// Python model with exact fractions).
	Check("warhead again: two Verses", warhead->Verses[0] == 0.09999999999999999 && warhead->Verses[1] == 7.0
		&& warhead->Verses[2] == 0.0 && warhead->Verses[10] == 5.0);
	// Verses[4] and Verses[6] kept their 0: the flag is worked out again,
	// still set.
	Check("warhead again: armors 4 and 6 still immune", warhead->unknown_bool_149);
}

void TestTiberium()
{
	// 150 overlay types, so that the four images exist.
	while (OverlayTypeClass::Array.Count < 150) {
		char name[16];
		std::snprintf(name, sizeof(name), "W15RO%d", OverlayTypeClass::Array.Count);
		OverlayTypeClass::FindOrAllocate(name);
	}
	TiberiumClass * const ore = new TiberiumClass("W15RTIB");
	CCINIClass empty;
	Check("tiberium: no section, false", !ore->LoadFromINI(&empty));

	ore->NumSlopes = 3;
	CCINIClass ini;
	ini.WriteString("W15RTIB", "Spread", "3");
	ini.WriteString("W15RTIB", "SpreadPercentage", "0.5");
	ini.WriteString("W15RTIB", "Growth", "4");
	ini.WriteString("W15RTIB", "GrowthPercentage", "0.25");
	ini.WriteString("W15RTIB", "Value", "25");
	ini.WriteString("W15RTIB", "Power", "7");
	ini.WriteString("W15RTIB", "Debris", "W15RA1,W15RA3");
	Check("tiberium: true, Image missing", ore->LoadFromINI(&ini) && ore->Image == nullptr && ore->NumSlopes == 3);
	Check("tiberium: numbers", ore->Spread == 3 && ore->SpreadPercentage == 0.5 && ore->Growth == 4
		&& ore->GrowthPercentage == 0.25 && ore->Value == 25 && ore->Power == 7);
	Check("tiberium: debris", ore->Debris.Count == 2 && Named(ore->Debris.Items[1], "W15RA3"));

	ini.WriteString("W15RTIB", "Image", "2");
	Check("tiberium: image 2", ore->LoadFromINI(&ini) && ore->Image == OverlayTypeClass::Array.Items[27]
		&& ore->NumFrames == 12 && ore->NumImages == 12 && ore->NumSlopes == 3);
	ini.WriteString("W15RTIB", "Image", "3");
	Check("tiberium: image 3", ore->LoadFromINI(&ini) && ore->Image == OverlayTypeClass::Array.Items[127]
		&& ore->NumSlopes == 8);
	ini.WriteString("W15RTIB", "Image", "4");
	Check("tiberium: image 4", ore->LoadFromINI(&ini) && ore->Image == OverlayTypeClass::Array.Items[147]);
	ini.WriteString("W15RTIB", "Image", "9");
	Check("tiberium: any other image", ore->LoadFromINI(&ini) && ore->Image == OverlayTypeClass::Array.Items[102]);
	// The map's destructor (0x5652C0, run at exit) walks TiberiumClass::
	// Array, whose own destructor may have run by then: the tiberium (never
	// deleted) leaves the list.
	TiberiumClass::Array.RemoveItem(TiberiumClass::Array.FindItemIndex(ore));
}

void TestReaders()
{
	CCINIClass ini;
	ini.WriteString("W15R", "Silver", "armor");
	ini.WriteString("W15R", "Odd", "Bogus");
	Check("powerup: by name", ini.ReadPowerup("W15R", "Silver", 4) == 9);
	Check("powerup: unknown is Money", ini.ReadPowerup("W15R", "Odd", 4) == 0);
	Check("powerup: missing", ini.ReadPowerup("W15R", "Missing", 4) == 4);
	Check("powerup find: null", Powerups::FindIndex(nullptr) == 0 && Powerups::FindIndex("POD") == 18);

	int const movies = MovieInfo::Array.Count;
	MovieInfo::Array.AddItem("W15RMOV");
	Check("movie find", Movies::FindIndex("w15rmov") == movies && Movies::FindIndex("<None>") == -1
		&& Movies::FindIndex(nullptr) == -1 && Movies::FindIndex("W15RNO") == -1);
	ini.WriteString("W15R", "Movie", "W15RMOV");
	ini.WriteString("W15R", "NoMovie", "W15RNO");
	Check("movie read", ini.ReadMovie("W15R", "Movie", -1) == movies && ini.ReadMovie("W15R", "NoMovie", -1) == -1
		&& ini.ReadMovie("W15R", "Missing", 5) == 5);
	MovieInfo::Array.RemoveItem(movies);

	// No houses: every name is index -1, bit 31.
	ini.WriteString("W15R", "Houses", "A,B");
	Check("houses list", ini.ReadHousesList("W15R", "Houses", 3) == 0x80000000u
		&& ini.ReadHousesList("W15R", "Missing", 3) == 3);

	ini.WriteString("W15R", "Numbers", "7,-2,x9");
	DynamicVectorClass<int> defaults;
	defaults.AddItem(11);
	DynamicVectorClass<int> numbers;
	ini.ReadIntegerList(&numbers, "W15R", "Numbers", defaults);
	Check("integer list", numbers.Count == 3 && numbers.Items[0] == 7 && numbers.Items[1] == -2
		&& numbers.Items[2] == 0);
	DynamicVectorClass<int> kept;
	ini.ReadIntegerList(&kept, "W15R", "Missing", defaults);
	Check("integer list: the defaults", kept.Count == 1 && kept.Items[0] == 11);

	ClassID const fallback{1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}};
	ini.WriteString("W15R", "Id", "  {00000001-0002-0003-0405-060708090A0B}  ");
	ini.WriteString("W15R", "Short", "{00000001-0002-0003-0405-060708090A0}");
	ClassID const read = ini.ReadClassID("W15R", "Id", ClassID{});
	Check("class id: read (trimmed)", std::memcmp(&read, &fallback, sizeof(ClassID)) == 0);
	ClassID const shortOne = ini.ReadClassID("W15R", "Short", ClassID{});
	ClassID const missing = ini.ReadClassID("W15R", "Missing", fallback);
	Check("class id: bad text and missing", shortOne.Data1 == 0 && missing.Data1 == 1 && missing.Data4[7] == 11);
}

void TestCrateRules()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	rules.CrateMinimum = 1;
	Check("crates: no section", !rules.Read_CrateRules(&empty) && rules.CrateMinimum == 1);
	OverlayTypeClass * const kept = OverlayTypeClass::FindOrAllocate("W15RKEPT");
	rules.CrateImg = kept;
	rules.HealCrateSound = 12;
	rules.WaterCrate = 5;
	CCINIClass ini;
	ini.WriteString("CrateRules", "FreeMCV", "yes");
	ini.WriteString("CrateRules", "WoodCrateImg", "W15RWCRATE");
	ini.WriteString("CrateRules", "HealCrateSound", "W15RNoSound");
	ini.WriteString("CrateRules", "CrateMinimum", "2");
	ini.WriteString("CrateRules", "CrateMaximum", "40");
	ini.WriteString("CrateRules", "CrateRadius", "3");
	ini.WriteString("CrateRules", "CrateRegen", "2.5");
	ini.WriteString("CrateRules", "UnitCrateType", "W15RMTNK");
	ini.WriteString("CrateRules", "SoloCrateMoney", "999");
	ini.WriteString("CrateRules", "SilverCrate", "Armor");
	ini.WriteString("CrateRules", "WoodCrate", "W15RBogus");
	Check("crates: true", rules.Read_CrateRules(&ini));
	Check("crates: FreeMCV", rules.FreeMCV);
	Check("crates: images", Named(rules.WoodCrateImg, "W15RWCRATE") && rules.CrateImg == kept);
	Check("crates: unknown sound kept", rules.HealCrateSound == 12);
	Check("crates: numbers", rules.CrateMinimum == 2 && rules.CrateMaximum == 40 && rules.CrateRadius == 768
		&& rules.CrateRegen == 2.5 && rules.SoloCrateMoney == 999);
	Check("crates: unit", Named(rules.UnitCrateType, "W15RMTNK"));
	Check("crates: powerups", rules.SilverCrate == 9 && rules.WoodCrate == 0 && rules.WaterCrate == 5);
}

void TestSides()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	int const sides = SideClass::Array.Count;
	Check("sides: none, false", !rules.Read_Sides(&empty) && SideClass::Array.Count == sides);
	HouseTypeClass * const americans = HouseTypeClass::FindOrAllocate("W15RAmericans");
	HouseTypeClass * const russians = HouseTypeClass::FindOrAllocate("W15RRussians");
	CCINIClass ini;
	ini.WriteString("Sides", "W15RGDI", "W15RAmericans,W15RNobody");
	ini.WriteString("Sides", "W15RNod", "W15RRussians,W15RGDI");
	Check("sides: true", rules.Read_Sides(&ini) && SideClass::Array.Count == sides + 2);
	SideClass * const gdi = SideClass::Array.Items[sides];
	SideClass * const nod = SideClass::Array.Items[sides + 1];
	Check("sides: made in order", Named(gdi, "W15RGDI") && Named(nod, "W15RNod"));
	Check("sides: GDI's house types", gdi->HouseTypes.Count == 1 && gdi->HouseTypes.Items[0] == americans->ArrayIndex);
	// A side's name brings all its house types.
	Check("sides: Nod's house types", nod->HouseTypes.Count == 2 && nod->HouseTypes.Items[0] == russians->ArrayIndex
		&& nod->HouseTypes.Items[1] == americans->ArrayIndex);
	Check("sides: the last side named wins", americans->SideIndex == sides + 1 && russians->SideIndex == sides + 1);
	// Read again: the sides are found, not made.
	CCINIClass again;
	again.WriteString("Sides", "w15rgdi", "W15RAmericans");
	Check("sides again", rules.Read_Sides(&again) && SideClass::Array.Count == sides + 2
		&& americans->SideIndex == sides);
	// The house type list reader without a value: the defaults.
	DynamicVectorClass<int> defaults;
	defaults.AddItem(4);
	DynamicVectorClass<int> list;
	ini.ReadHouseTypeList(&list, "Sides", "Missing", defaults);
	Check("house type list: the defaults", list.Count == 1 && list.Items[0] == 4);
}

void TestMovies()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	int const movies = MovieInfo::Array.Count;
	Check("movies: no section", !rules.Read_Movies(&empty) && MovieInfo::Array.Count == movies);
	CCINIClass ini;
	ini.WriteString("Movies", "1", "W15RINTRO");
	ini.WriteString("Movies", "2", "w15rintro");
	ini.WriteString("Movies", "3", "W15RENDING");
	Check("movies: true", rules.Read_Movies(&ini));
	Check("movies: two copies appended", MovieInfo::Array.Count == movies + 2
		&& std::strcmp(MovieInfo::Array.Items[movies], "W15RINTRO") == 0
		&& std::strcmp(MovieInfo::Array.Items[movies + 1], "W15RENDING") == 0);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types made here die announcing themselves to the rules
	TestWarhead();
	TestTiberium();
	TestReaders();
	TestCrateRules();
	TestSides();
	TestMovies();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
