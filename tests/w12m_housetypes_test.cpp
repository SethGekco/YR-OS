// HouseTypeClass's constructor and CRC, and the INIClass readers and the
// writer of countries, sides, colour schemes and lepton distances (wave
// 12b, middle range).
// VERIFIES 0x5113F0 (HouseTypeClass::HouseTypeClass(char const *))
// VERIFIES 0x512170 (HouseTypeClass::ComputeCRC)
// VERIFIES 0x475540 (INIClass::ReadHouseType)
// VERIFIES 0x475610 (INIClass::WriteHouseType)
// VERIFIES 0x4756F0 (INIClass::ReadSide)
// VERIFIES 0x474A90 (INIClass::ReadColorString)
// VERIFIES 0x474620 (INIClass::ReadLeptons (?))
//
// Expected values by hand from the pseudocode and the disassembly; the CRC
// is checked against a second engine fed the fields in the order the
// disassembly feeds them.
#include "convert/colorscheme.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[128];
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

// The countries a test made leave the list again (the destructor 0x512760
// is not converted: it would leave the list itself).
void Forget(HouseTypeClass * type)
{
	int const index = HouseTypeClass::Array.FindItemIndex(type);
	if (index != -1) {
		HouseTypeClass::Array.RemoveItem(index);
	}
	delete type;
}

// The SideClass destructor is real: it leaves the list and announces
// itself to the rules.
void ForgetSide(SideClass * side)
{
	delete side;
}

// --- 0x5113F0 ---------------------------------------------------------------

void TestConstructor()
{
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const before = HouseTypeClass::Array.Count;
	HouseTypeClass * const first = new HouseTypeClass("Ruritania");
	HouseTypeClass * const second = new HouseTypeClass("Freedonia");
	CheckIs("ctor: joins the list", HouseTypeClass::Array.Count, before + 2);
	Check("ctor: at the end", HouseTypeClass::Array.Items[before] == first && HouseTypeClass::Array.Items[before + 1] == second);
	CheckIs("ctor: ArrayIndex is its place", second->ArrayIndex, before + 1);
	CheckIs("ctor: TypeIndex the same", second->TypeIndex, before + 1);
	Check("ctor: the id", std::strcmp(first->ID, "Ruritania") == 0);
	CheckIs("ctor: no side", first->SideIndex, -1);
	CheckIs("ctor: colour scheme 0", first->ColorSchemeIndex, 0);
	Check("ctor: no parent, no suffix", first->ParentCountry[0] == '\0' && first->Suffix[0] == '\0');
	CheckIs("ctor: prefix A", first->Prefix, 'A');
	Check("ctor: flags", !first->Multiplay && !first->MultiplayPassive && first->WallOwner && !first->SmartAI);
	Check("ctor: multipliers 1", first->FirepowerMult == 1.0 && first->BuildtimeMult == 1.0 && first->CostMult == 1.0);
	Check("ctor: veteran lists empty", first->VeteranInfantry.Count == 0 && first->VeteranUnits.Count == 0
		&& first->VeteranAircraft.Count == 0);
	// The id comes from the scenario's counter.
	Check("ctor: unique ids", first->UniqueID != second->UniqueID);
	Forget(second);
	Forget(first);
	CheckIs("ctor: list back", HouseTypeClass::Array.Count, before);
	ScenarioClass::Instance = nullptr;
}

// --- 0x512170 ---------------------------------------------------------------

void TestCRC()
{
	HouseTypeClass type;
	std::strcpy(type.ID, "Narnia");
	type.ArrayIndex = 3;
	type.SideIndex = 1;
	type.ColorSchemeIndex = 7;
	type.FirepowerMult = 1.5;
	type.ArmorMult = 0.75;
	type.BuildtimeMult = 2.0;
	std::strcpy(type.Suffix, "NA");
	type.Prefix = 'N';
	type.Multiplay = true;
	CRCEngine got;
	type.ComputeCRC(got);

	CRCEngine expected;
	type.AbstractTypeClass::ComputeCRC(expected);
	expected(3);
	expected(1);
	expected(7);
	expected(1.5);
	expected(1.0);
	expected(1.0);
	expected(0.75);
	expected(1.0);
	expected(1.0);
	expected(2.0);
	expected("NA", 2);
	expected('N');
	expected(true);
	CheckIs("crc: the fields in order", got(), expected());

	// A different suffix changes it; the four characters are the most read.
	CRCEngine other;
	std::memcpy(type.Suffix, "ABCD", 4);
	type.ComputeCRC(other);
	CRCEngine four;
	type.AbstractTypeClass::ComputeCRC(four);
	four(3);
	four(1);
	four(7);
	four(1.5);
	four(1.0);
	four(1.0);
	four(0.75);
	four(1.0);
	four(1.0);
	four(2.0);
	four("ABCD", 4);
	four('N');
	four(true);
	CheckIs("crc: a full suffix stops at four", other(), four());
}

// --- 0x475540 / 0x475610 ----------------------------------------------------

void TestHouseType()
{
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const before = HouseTypeClass::Array.Count;
	HouseTypeClass * const known = new HouseTypeClass("Atlantis");
	int const knownIndex = before;

	INIClass ini;
	ini.WriteString("Houses", "Known", "Atlantis");
	ini.WriteString("Houses", "Slot", "<Player @ C>");
	ini.WriteString("Houses", "Random", "<random>");
	ini.WriteString("Houses", "New", "Lemuria");

	CheckIs("read house: missing key, the default", ini.ReadHouseType("Houses", "None", 42), 42);
	CheckIs("read house: a slot", ini.ReadHouseType("Houses", "Slot", 0), 4477);
	CheckIs("read house: a country", ini.ReadHouseType("Houses", "Known", 0), knownIndex);
	CheckIs("read house: <random> is -2", ini.ReadHouseType("Houses", "Random", 0), -2);
	// An unknown name makes the country.
	int const made = ini.ReadHouseType("Houses", "New", 0);
	CheckIs("read house: a new country at the end", made, before + 1);
	Check("read house: of that id", HouseTypeClass::Array.Count == before + 2
		&& std::strcmp(HouseTypeClass::Array.Items[before + 1]->ID, "Lemuria") == 0);

	ini.WriteHouseType("Out", "Slot", 4482);
	Check("write house: a slot's name", Read(ini, "Out", "Slot") == "<Player @ H>");
	ini.WriteHouseType("Out", "Random", -3);
	Check("write house: -3 is <random>", Read(ini, "Out", "Random") == "<random>");
	ini.WriteHouseType("Out", "RandomToo", -2);
	Check("write house: -2 is <random>", Read(ini, "Out", "RandomToo") == "<random>");
	ini.WriteHouseType("Out", "None", -1);
	Check("write house: -1 is <none>", Read(ini, "Out", "None") == "<none>");
	ini.WriteHouseType("Out", "Beyond", HouseTypeClass::Array.Count);
	Check("write house: past the list is <none>", Read(ini, "Out", "Beyond") == "<none>");
	ini.WriteHouseType("Out", "Known", knownIndex);
	Check("write house: the country's id", Read(ini, "Out", "Known") == "Atlantis");

	Forget(HouseTypeClass::Array.Items[before + 1]);
	Forget(known);
	ScenarioClass::Instance = nullptr;
}

// --- 0x4756F0 ---------------------------------------------------------------

void TestSide()
{
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const before = SideClass::Array.Count;
	SideClass * const known = new SideClass("Allies");

	INIClass ini;
	ini.WriteString("Sides", "Known", "Allies");
	ini.WriteString("Sides", "New", "Yuri");
	CheckIs("read side: missing key, the default", ini.ReadSide("Sides", "None", 9), 9);
	CheckIs("read side: a side", ini.ReadSide("Sides", "Known", 9), before);
	CheckIs("read side: a new side at the end", ini.ReadSide("Sides", "New", 9), before + 1);
	Check("read side: of that id", SideClass::Array.Count == before + 2
		&& std::strcmp(SideClass::Array.Items[before + 1]->ID, "Yuri") == 0);
	ForgetSide(SideClass::Array.Items[before + 1]);
	ForgetSide(known);
	ScenarioClass::Instance = nullptr;
}

// --- 0x474A90 ---------------------------------------------------------------

void TestColorString()
{
	// The default constructor joins the list itself.
	DynamicVectorClass<ColorScheme *> & schemes = ColorScheme::Array;
	int const before = schemes.Count;
	static ColorScheme red;
	static ColorScheme gold;
	static ColorScheme single;
	// The id is a malloc'ed copy the destructor frees.
	red.ID = strdup("DarkRed");
	red.ShadeCount = 53;
	gold.ID = strdup("Gold");
	gold.ShadeCount = 53;
	single.ID = strdup("Plain");
	single.ShadeCount = 1;
	Check("colour: the schemes listed", schemes.Count == before + 3 && schemes.Items[before + 1] == &gold);

	INIClass ini;
	ini.WriteString("Colors", "Gold", "gold");
	ini.WriteString("Colors", "Plain", "Plain");
	ini.WriteString("Colors", "Odd", "Purple");
	CheckIs("colour: case does not matter", ini.ReadColorString("Colors", "Gold", 0), before + 1);
	// A scheme of one shade is passed over.
	CheckIs("colour: a one-shade scheme is not taken", ini.ReadColorString("Colors", "Plain", 5), 5);
	CheckIs("colour: unknown, the default", ini.ReadColorString("Colors", "Odd", 7), 7);
	// A missing key reads the default's name: the default scheme itself.
	CheckIs("colour: missing key, the default", ini.ReadColorString("Colors", "None", before), before);
	// Missing with a default out of range: the empty name finds nothing.
	CheckIs("colour: missing key, a default past the list", ini.ReadColorString("Colors", "None", 99), 99);
	// (The static schemes leave the list when they are destroyed.)
}

// --- 0x474620 ---------------------------------------------------------------

void TestLeptons()
{
	INIClass ini;
	ini.WriteString("General", "Distance", "5.5");
	ini.WriteString("General", "Small", "0.01");
	ini.WriteString("General", "Negative", "-1.25");
	ini.WriteString("General", "MinusOne", "-1");
	CheckIs("leptons: cells times 256", ini.ReadLeptons("General", "Distance", 3), 1408);
	// 2.56 truncated.
	CheckIs("leptons: truncated", ini.ReadLeptons("General", "Small", 3), 2);
	// -320 exactly; truncation toward zero would matter only for fractions.
	CheckIs("leptons: negative", ini.ReadLeptons("General", "Negative", 3), -320);
	CheckIs("leptons: missing, the default", ini.ReadLeptons("General", "None", 3), 3);
	// -1 is the "missing" mark: the default.
	CheckIs("leptons: -1 is the default", ini.ReadLeptons("General", "MinusOne", 3), 3);
}

} // namespace

int main()
{
	// Rules that outlive every type, never deleted (the type destructors
	// announce the death to them).
	RulesClass::Instance = new RulesClass;
	TestConstructor();
	TestCRC();
	TestHouseType();
	TestSide();
	TestColorString();
	TestLeptons();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
