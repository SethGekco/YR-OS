// The scenario reader's small parts (wave 20b, upper range), on the wave
// 10a world.
//
// ScenarioFlags::Read (0x6B8CA0): the [SpecialFlags] keys into their bits
// (each key's default the bit's current state); the last seven keys only
// in a campaign or in Armageddon mode; the bits no key names kept.
// ScenarioFlags::Nothing (0x6B8B10) changes nothing. ScenarioFlags::Same
// (0x6B8AF0) compares bits 0 .. 18 only.
//
// ScenarioClass::Assign_Secret_Labs (0x68C050): nothing without labs, or
// with more labs than the rules' SecretSum; the scenario's randomizer
// switched off (Disabled: RandomRanged answers its minimum) gives every lab
// position 0, the first secret infantry type; lists that hold nothing at
// the drawn position leave a lab's SecretProduction as it was. With real
// draws (seed 77) the positions come from a copy of the scenario's
// randomizer drawing over the shrinking count (SecretSum, then one less
// per lab), and the position itself picks the type (0: infantry, 1 .. 2:
// vehicles, 3: building), never the value left at that position.
//
// TubeClass::Read_INI (0x7283C0): a tube per [Tubes] key, its cells, exit
// facing and faces from the value; FaceCount the faces before the -1
// (from -1, counting the -1 too); the entrance cell's TubeIndex the key's
// line (0, 1), not the tube's index in Array (one tube was there first).
// A value cut short reads its missing numbers as 0 (deliberate guard
// where the executable faults): 100 faces of 0, FaceCount 99.
// Expected values by hand from the disassembly.
// VERIFIES 0x6B8CA0
// VERIFIES 0x6B8B10
// VERIFIES 0x6B8AF0
// VERIFIES 0x68C050
// VERIFIES 0x7283C0
#include "w10a_world.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"
#include "fakes.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestFlags()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	bool const savedArmageddon = Unsorted::ArmageddonMode;

	CCINIClass ini;
	ini.WriteString("SpecialFlags", "TiberiumExplosive", "no");
	ini.WriteString("SpecialFlags", "InitialVeteran", "yes");
	ini.WriteString("SpecialFlags", "Meteorites", "yes");
	ini.WriteString("SpecialFlags", "FogOfWar", "yes");
	ini.WriteString("SpecialFlags", "TiberiumGrows", "yes");
	ini.WriteString("SpecialFlags", "Inert", "no");

	// Bit 19 (not a flag), CTFMode (0x10), TiberiumExplosive (0x4000),
	// MCVDeploy (0x100) and DestroyableBridges (0x8000) set.
	unsigned const start = 0x80000u | 0x10u | 0x4000u | 0x100u | 0x8000u; // 0x8C110

	// A LAN game: TiberiumExplosive off, InitialVeteran (0x200) and
	// Meteorites (0x10000) on, MCVDeploy kept by its default; FogOfWar and
	// TiberiumGrows not read.
	session.GameMode = 3;
	Unsorted::ArmageddonMode = false;
	unsigned flags = start;
	ScenarioFlags::Read(flags, ini);
	Check("network game: the first six keys only", flags == 0x98310u);

	// A campaign: TiberiumGrows (0x40) and FogOfWar (0x1000) too; Inert
	// stays off, DestroyableBridges keeps its default.
	session.GameMode = 0;
	flags = start;
	ScenarioFlags::Read(flags, ini);
	Check("campaign: all thirteen keys", flags == 0x99350u);

	// Armageddon mode reads them all in a network game as well.
	session.GameMode = 3;
	Unsorted::ArmageddonMode = true;
	flags = start;
	ScenarioFlags::Read(flags, ini);
	Check("armageddon: all thirteen keys", flags == 0x99350u);

	// Without the section every bit keeps its state.
	CCINIClass empty;
	flags = start;
	ScenarioFlags::Read(flags, empty);
	Check("no section: unchanged", flags == start);

	flags = 0x12345678u;
	ScenarioFlags::Nothing(flags);
	Check("nothing: unchanged", flags == 0x12345678u);

	unsigned const one = 0x7FFFFu;
	unsigned const high = 0xFFF80000u | 0x7FFFFu;
	unsigned const low = 0x7FFFEu;
	unsigned const mid = 0x7FFFFu & ~0x40000u;
	Check("same: bits 19 and up not compared", ScenarioFlags::Same(one, high));
	Check("same: bit 0 differs", !ScenarioFlags::Same(one, low));
	Check("same: bit 18 differs", !ScenarioFlags::Same(one, mid));

	session.GameMode = savedMode;
	Unsorted::ArmageddonMode = savedArmageddon;
}

// Stand-ins for type objects: the function only copies the pointers.
alignas(16) unsigned char Infantry0[16];
alignas(16) unsigned char Unit0[16];
alignas(16) unsigned char Unit1[16];
alignas(16) unsigned char Building0[16];
alignas(16) unsigned char Earlier[16];

TechnoTypeClass * AsTechno(InfantryTypeClass * type) { return type; }
TechnoTypeClass * AsTechno(UnitTypeClass * type) { return type; }
TechnoTypeClass * AsTechno(BuildingTypeClass * type) { return type; }

void TestSecretLabs(W10a::World & world)
{
	RulesClass & rules = world.Rules;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	InfantryTypeClass * const i0 = reinterpret_cast<InfantryTypeClass *>(Infantry0);
	UnitTypeClass * const u0 = reinterpret_cast<UnitTypeClass *>(Unit0);
	UnitTypeClass * const u1 = reinterpret_cast<UnitTypeClass *>(Unit1);
	BuildingTypeClass * const b0 = reinterpret_cast<BuildingTypeClass *>(Building0);
	TechnoTypeClass * const earlier = reinterpret_cast<TechnoTypeClass *>(Earlier);

	FakeBuilding labs[4];
	DynamicVectorClass<BuildingClass *> & list = BuildingClass::SecretLabs;
	list.Clear();
	auto reset = [&labs]() {
		for (FakeBuilding & lab : labs) {
			lab.SecretProduction = nullptr;
		}
	};

	rules.SecretInfantry.Clear();
	rules.SecretUnits.Clear();
	rules.SecretBuildings.Clear();
	rules.SecretInfantry.AddItem(i0);
	rules.SecretUnits.AddItem(u0);
	rules.SecretUnits.AddItem(u1);
	rules.SecretBuildings.AddItem(b0);
	rules.SecretSum = 4;

	// No labs: nothing drawn.
	scenario.Random = Randomizer(77u);
	Randomizer copy = scenario.Random;
	scenario.Assign_Secret_Labs();
	Check("no labs: no draw", scenario.Random.Random() == copy.Random());

	// More labs than SecretSum: nothing.
	reset();
	for (FakeBuilding & lab : labs) {
		list.AddItem(&lab);
	}
	rules.SecretSum = 3;
	scenario.Assign_Secret_Labs();
	Check("more labs than SecretSum: none given", labs[0].SecretProduction == nullptr && labs[3].SecretProduction == nullptr);
	rules.SecretSum = 4;

	// Draws off: position 0 for every lab, the first infantry type.
	reset();
	scenario.Random.Disabled = true;
	scenario.Assign_Secret_Labs();
	bool all = true;
	for (FakeBuilding & lab : labs) {
		all = all && lab.SecretProduction == AsTechno(i0);
	}
	Check("draws off: every lab the first infantry", all);

	// Empty lists (SecretSum left at 4): position 0 lies past all three, so
	// nothing is given and the labs keep what they had.
	rules.SecretInfantry.Clear();
	rules.SecretUnits.Clear();
	rules.SecretBuildings.Clear();
	for (FakeBuilding & lab : labs) {
		lab.SecretProduction = earlier;
	}
	scenario.Assign_Secret_Labs();
	Check("empty lists: the labs keep their boon", labs[0].SecretProduction == earlier && labs[3].SecretProduction == earlier);
	rules.SecretInfantry.AddItem(i0);
	rules.SecretUnits.AddItem(u0);
	rules.SecretUnits.AddItem(u1);
	rules.SecretBuildings.AddItem(b0);

	// Real draws: the positions from a copy of the randomizer over 4, 3,
	// 2 and 1 entries; position -> type by the lists' counts.
	reset();
	scenario.Random = Randomizer(77u);
	Randomizer model = scenario.Random;
	TechnoTypeClass * const byPosition[4] = {AsTechno(i0), AsTechno(u0), AsTechno(u1), AsTechno(b0)};
	TechnoTypeClass * expected[4];
	for (int i = 0, left = 4; i < 4; ++i, --left) {
		expected[i] = byPosition[model.RandomRanged(0, left - 1)];
	}
	scenario.Assign_Secret_Labs();
	bool drawn = true;
	for (int i = 0; i < 4; ++i) {
		drawn = drawn && labs[i].SecretProduction == expected[i];
	}
	Check("real draws: the drawn positions pick the types", drawn);
	Check("real draws: four draws made", scenario.Random.Random() == model.Random());

	list.Clear();
	rules.SecretInfantry.Clear();
	rules.SecretUnits.Clear();
	rules.SecretBuildings.Clear();
	rules.SecretSum = 0;
	for (FakeBuilding & lab : labs) {
		lab.SecretProduction = nullptr;
		Retire(lab);
	}
}

bool Cell(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestTubes(W10a::World & world)
{
	int const before = TubeClass::Array.Count;
	CellStruct const zero{0, 0};
	TubeClass * const first = new TubeClass(&zero, 0); // already there
	CCINIClass ini;
	ini.WriteString("Tubes", "0", "5,6,2,7,8,0,2,4,-1,6");
	ini.WriteString("Tubes", "1", "3,4,6,9,9,1,-1");
	if constexpr (Fixes::Enabled) {
		// The executable hands atoi strtok's null for the missing numbers
		// (a fault).
		ini.WriteString("Tubes", "2", "10,11,1");
	}
	int const made = Fixes::Enabled ? 3 : 2;
	TubeClass::Read_INI(ini);
	Check("tubes: each line made one", TubeClass::Array.Count == before + 1 + made);
	if (TubeClass::Array.Count == before + 1 + made) {
		TubeClass const & a = *TubeClass::Array.Items[before + 1];
		TubeClass const & b = *TubeClass::Array.Items[before + 2];
		Check("tube 0: cells and exit facing", Cell(a.EnterCell, 5, 6) && a.ExitFace == 2 && Cell(a.ExitCell, 7, 8));
		Check("tube 0: three faces, the -1 kept", a.FaceCount == 3 && a.Faces[0] == 0 && a.Faces[1] == 2
			&& a.Faces[2] == 4 && a.Faces[3] == -1);
		Check("tube 1: one face", Cell(b.EnterCell, 3, 4) && b.ExitFace == 6 && Cell(b.ExitCell, 9, 9)
			&& b.FaceCount == 1 && b.Faces[0] == 1 && b.Faces[1] == -1);
		if constexpr (Fixes::Enabled) {
			TubeClass const & c = *TubeClass::Array.Items[before + 3];
			Check("tube 2: missing numbers 0, 100 faces (fix)", Cell(c.EnterCell, 10, 11) && c.ExitFace == 1
				&& Cell(c.ExitCell, 0, 0) && c.FaceCount == 99 && c.Faces[0] == 0 && c.Faces[99] == 0);
		}
	}
	Check("tubes: the entrances take the lines", world.At(5, 6).TubeIndex == 0 && world.At(3, 4).TubeIndex == 1
		&& (!Fixes::Enabled || world.At(10, 11).TubeIndex == 2));
	while (TubeClass::Array.Count > before) {
		delete TubeClass::Array.Items[TubeClass::Array.Count - 1];
	}
	(void)first;
	world.At(5, 6).TubeIndex = -1;
	world.At(3, 4).TubeIndex = -1;
	world.At(10, 11).TubeIndex = -1;
}

} // namespace

int main()
{
	W10a::World world;
	TestFlags();
	TestSecretLabs(world);
	TestTubes(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
