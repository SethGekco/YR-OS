// HouseTypeClass::LoadFromINI (wave 21a, foundation pass): a country's
// section read. Expected values by hand from the disassembly of 0x511850:
// Suffix through a 4-byte buffer (3 characters), ParentCountry through 25
// (24) and defaulting to the country's own ID, Prefix its first character;
// the doubles as INIClass::ReadDouble gives them (scanned as floats, a
// percentage times 0.01); the 19 float multipliers stored toward zero
// (10% is the double 0.1, the float 0x3DCCCCCC, not the nearest
// 0x3DCCCCCD); a veteran list replaced by the types named ("none" passed
// over) or kept without the key; a changed Side takes the country out of
// the old side's list by position (its ArrayIndex) and appends it to the
// new one's.
// VERIFIES 0x511850
#include "aircrafttype/aircrafttypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "runtime/fixes.h"
#include "side/sideclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

unsigned Bits(float value)
{
	unsigned bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

bool Same(DynamicVectorClass<int> const & list, std::initializer_list<int> expected)
{
	if (list.Count != static_cast<int>(expected.size())) {
		return false;
	}
	int i = 0;
	for (int value : expected) {
		if (list.Items[i++] != value) {
			return false;
		}
	}
	return true;
}

char const * const FloatKeys[20] = {"ArmorInfantryMult", "ArmorUnitsMult", "ArmorAircraftMult",
	"ArmorBuildingsMult", "ArmorDefensesMult", "CostInfantryMult", "CostUnitsMult", "CostAircraftMult",
	"CostBuildingsMult", "CostDefensesMult", "SpeedInfantryMult", "SpeedUnitsMult", "SpeedAircraftMult",
	"BuildTimeInfantryMult", "BuildTimeUnitsMult", "BuildTimeAircraftMult", "BuildTimeBuildingsMult",
	"BuildTimeDefensesMult", "IncomeMult", nullptr};

float const * FloatFields(HouseTypeClass const & type, int i)
{
	float const * const fields[19] = {&type.ArmorInfantryMult, &type.ArmorUnitsMult, &type.ArmorAircraftMult,
		&type.ArmorBuildingsMult, &type.ArmorDefensesMult, &type.CostInfantryMult, &type.CostUnitsMult,
		&type.CostAircraftMult, &type.CostBuildingsMult, &type.CostDefensesMult, &type.SpeedInfantryMult,
		&type.SpeedUnitsMult, &type.SpeedAircraftMult, &type.BuildtimeInfantryMult, &type.BuildtimeUnitsMult,
		&type.BuildtimeAircraftMult, &type.BuildtimeBuildingsMult, &type.BuildtimeDefensesMult, &type.IncomeMult};
	return fields[i];
}

void TestRead()
{
	SideClass * const allied = new SideClass("Allied");
	SideClass * const soviet = new SideClass("Soviet");
	int const alliedIndex = SideClass::FindIndex("Allied");
	int const sovietIndex = SideClass::FindIndex("Soviet");
	soviet->HouseTypes.AddItem(5);
	soviet->HouseTypes.AddItem(6);
	InfantryTypeClass * const e1 = InfantryTypeClass::FindOrAllocate("E1");
	InfantryTypeClass * const gi = InfantryTypeClass::FindOrAllocate("GI");
	UnitTypeClass * const tank = UnitTypeClass::FindOrAllocate("HTNK");
	AircraftTypeClass * const orca = AircraftTypeClass::FindOrAllocate("ORCA");

	HouseTypeClass * const country = new HouseTypeClass("Russians");
	country->ArrayIndex = 1;
	std::strcpy(country->Suffix, "Old");

	{
		CCINIClass ini;
		ini.WriteString("Americans", "Suffix", "Ame");
		Check("no section: false", !country->LoadFromINI(&ini));
		Check("no section: nothing read", std::strcmp(country->Suffix, "Old") == 0 && country->Prefix == 'A');
	}
	{
		CCINIClass ini;
		ini.WriteString("Russians", "Suffix", "Sovx");
		ini.WriteString("Russians", "ParentCountry", "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
		ini.WriteString("Russians", "Color", "NoSuchColor");
		ini.WriteString("Russians", "Prefix", "Bxyz");
		ini.WriteString("Russians", "Firepower", "1.5");
		ini.WriteString("Russians", "Groundspeed", "0.5");
		ini.WriteString("Russians", "Airspeed", "0.25");
		ini.WriteString("Russians", "Armor", "2");
		ini.WriteString("Russians", "ROF", "3");
		ini.WriteString("Russians", "Cost", "0.1");
		ini.WriteString("Russians", "BuildTime", "4");
		ini.WriteString("Russians", "Multiplay", "yes");
		ini.WriteString("Russians", "MultiplayPassive", "yes");
		ini.WriteString("Russians", "WallOwner", "no");
		ini.WriteString("Russians", "SmartAI", "yes");
		for (int i = 0; FloatKeys[i] != nullptr; ++i) {
			char value[16];
			std::snprintf(value, sizeof(value), "%g", (i + 1) * 0.25);
			ini.WriteString("Russians", FloatKeys[i], value);
		}
		ini.WriteString("Russians", "VeteranInfantry", "E1,none,GI");
		ini.WriteString("Russians", "VeteranUnits", "HTNK");
		ini.WriteString("Russians", "VeteranAircraft", "ORCA,ORCA");
		ini.WriteString("Russians", "Side", "Soviet");
		Check("read: true", country->LoadFromINI(&ini));
		Check("Suffix: three characters", std::strcmp(country->Suffix, "Sov") == 0);
		Check("ParentCountry: 24 characters", std::strcmp(country->ParentCountry, "ABCDEFGHIJKLMNOPQRSTUVWX") == 0);
		Check("an unknown colour keeps the index", country->ColorSchemeIndex == 0);
		Check("Prefix: the first character", country->Prefix == 'B');
		Check("the double multipliers", country->FirepowerMult == 1.5 && country->GroundspeedMult == 0.5
			&& country->AirspeedMult == 0.25 && country->ArmorMult == 2.0 && country->ROFMult == 3.0
			&& country->CostMult == static_cast<double>(0.1f) && country->BuildtimeMult == 4.0);
		Check("the four flags", country->Multiplay && country->MultiplayPassive && !country->WallOwner
			&& country->SmartAI);
		bool floats = true;
		for (int i = 0; FloatKeys[i] != nullptr; ++i) {
			floats = floats && *FloatFields(*country, i) == static_cast<float>((i + 1) * 0.25);
		}
		Check("the 19 float multipliers, each by its key", floats);
		Check("the veteran infantry: E1 and GI, none passed over", country->VeteranInfantry.Count == 2
			&& country->VeteranInfantry.Items[0] == e1 && country->VeteranInfantry.Items[1] == gi);
		Check("the veteran units", country->VeteranUnits.Count == 1 && country->VeteranUnits.Items[0] == tank);
		Check("the veteran aircraft: twice", country->VeteranAircraft.Count == 2
			&& country->VeteranAircraft.Items[0] == orca && country->VeteranAircraft.Items[1] == orca);
		Check("Side: the index", country->SideIndex == sovietIndex);
		Check("Side: appended to the new side's list", Same(soviet->HouseTypes, {5, 6, 1}));
	}
	{
		// A float stored toward zero: ReadDouble scans a float, so only a
		// percentage gives a double past a float's precision: 10% is 10 *
		// 0.01, the double 0.1, stored as 0x3DCCCCCC.
		CCINIClass ini;
		ini.WriteString("Russians", "IncomeMult", "10%");
		country->LoadFromINI(&ini);
		Check("a float toward zero", Bits(country->IncomeMult) == 0x3DCCCCCCu);
	}
	{
		// The section with nothing in it: ParentCountry back to the ID,
		// the rest kept.
		CCINIClass ini;
		ini.WriteString("Russians", "Name", "Russians");
		Check("empty: true", country->LoadFromINI(&ini));
		Check("empty: ParentCountry the own ID", std::strcmp(country->ParentCountry, "Russians") == 0);
		Check("empty: Suffix and Prefix kept", std::strcmp(country->Suffix, "Sov") == 0 && country->Prefix == 'B');
		Check("empty: the lists kept", country->VeteranInfantry.Count == 2 && country->VeteranInfantry.Items[1] == gi
			&& country->VeteranAircraft.Count == 2);
		Check("empty: the flags kept", country->MultiplayPassive && !country->WallOwner);
		Check("empty: the side kept", country->SideIndex == sovietIndex && Same(soviet->HouseTypes, {5, 6, 1}));
	}
	{
		// To another side: the old list loses the entry at position 1 (the
		// country's ArrayIndex), the 6, not the 1 (quirk kept).
		CCINIClass ini;
		ini.WriteString("Russians", "Side", "Allied");
		country->LoadFromINI(&ini);
		Check("moved: the index", country->SideIndex == alliedIndex);
		Check("moved: the old list loses position 1", Same(soviet->HouseTypes, {5, 1}));
		Check("moved: appended to the new list", Same(allied->HouseTypes, {1}));
	}
	if constexpr (Fixes::Enabled) {
		// Without an ArrayIndex: the executable shortens the old list,
		// writing before it; with the fix nothing taken out of the old
		// list; the -1 appended to the new one.
		country->ArrayIndex = -1;
		CCINIClass ini;
		ini.WriteString("Russians", "Side", "Soviet");
		country->LoadFromINI(&ini);
		Check("no index: the old list untouched (fix)", Same(allied->HouseTypes, {1}));
		Check("no index: -1 appended (fix)", Same(soviet->HouseTypes, {5, 1, -1}));
	}
	// Left made: their destructors announce the pointers to the rules,
	// which this test has none of.
}

} // namespace

int main()
{
	TestRead();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_housetypeini: all passed\n");
	return 0;
}
