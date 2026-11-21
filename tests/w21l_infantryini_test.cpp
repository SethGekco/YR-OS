// InfantryClass::WriteINI (0x51FEF0; wave 21b lower range): the
// [Infantry] section written from a lent InfantryClass::Array of recording
// soldiers on the wave 10a world. Expected values by hand from the
// disassembly (health in 256ths, facing in 256 steps, the sub-position of
// CellClass::OccupationBitOfPosition).
// VERIFIES 0x51FEF0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

// A soldier whose current mission is the test's when told so; counts the
// asks.
class Soldier : public FakeInfantry
{
public:
	Mission GetCurrentMission() const override
	{
		++Asked;
		return UseAnswer ? Answer : FakeInfantry::GetCurrentMission();
	}
	mutable int Asked = 0;
	bool UseAnswer = false;
	Mission Answer = Mission::None;
};

HouseTypeClass country;
HouseClass house;
InfantryTypeClass type;

DirStruct Dir(unsigned short raw)
{
	DirStruct d;
	d.Raw = raw;
	d.Padding = 0;
	return d;
}

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[0x200] = {};
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void Dress(Soldier & soldier)
{
	soldier.Type = &type;
	soldier.Owner = &house;
	soldier.InLimbo = false;
	soldier.IsAlive = true;
}

void Test_WriteINI()
{
	std::strcpy(house.PlainName, "Americans");
	std::strcpy(type.ID, "E1");
	type.Strength = 100;

	// In limbo: not written.
	Soldier limbo;
	Dress(limbo);
	limbo.InLimbo = true;

	// Health 50 of 100: 128; (5, 6) at lepton (200, 40): 113 leptons from
	// the centre, the north-eastern quarter, position 2; Guard (asked
	// twice); facing 0x4000: 64; group 3, on a bridge, RecruitableA.
	Soldier first;
	Dress(first);
	first.Health = 50;
	first.Location = CoordStruct{5 * 256 + 200, 6 * 256 + 40, 0};
	first.CurrentMission = Mission::Guard;
	first.PrimaryFacing.SetCurrent(Dir(0x4000));
	first.Group = 3;
	first.OnBridge = true;
	first.RecruitableA = true;
	first.RecruitableB = false;

	// Dead but not in limbo: written all the same. The current mission
	// answers None: the queued one (Hunt) is written, asked once. Full
	// health: 256; the centre of (3, 3): position 0; veterancy 1.5: 150.
	Soldier second;
	Dress(second);
	second.IsAlive = false;
	second.Health = 100;
	second.Location = CoordStruct{3 * 256 + 128, 3 * 256 + 128, 0};
	second.UseAnswer = true;
	second.Answer = Mission::None;
	second.QueuedMission = Mission::Hunt;
	second.Veterancy.Veterancy = 1.5f;
	second.Group = -1;
	second.RecruitableA = false;
	second.RecruitableB = true;

	{
		InfantryClass * items[3] = {&limbo, &first, &second};
		LentArray<InfantryClass *> lent(InfantryClass::Array, items, 3);
		CCINIClass ini;
		ini.WriteString("Infantry", "9", "stale");
		InfantryClass::WriteINI(&ini);
		CheckIs("write: two lines", ini.GetKeyCount("Infantry"), 2);
		Check("write: the old section went", Read(ini, "Infantry", "9").empty());
		Check("write: limbo skipped", Read(ini, "Infantry", "0").empty());
		std::string const one = Read(ini, "Infantry", "1");
		Check("write: the first line", one == "Americans,E1,128,5,6,2,Guard,64,None,0,3,1,1,0");
		if (one != "Americans,E1,128,5,6,2,Guard,64,None,0,3,1,1,0") {
			std::printf("  got %s\n", one.c_str());
		}
		std::string const two = Read(ini, "Infantry", "2");
		Check("write: the dead one, its queued mission", two == "Americans,E1,256,3,3,0,Hunt,0,None,150,-1,0,0,1");
		if (two != "Americans,E1,256,3,3,0,Hunt,0,None,150,-1,0,0,1") {
			std::printf("  got %s\n", two.c_str());
		}
		CheckIs("write: the current mission asked twice", first.Asked, 2);
		CheckIs("write: None asked once", second.Asked, 1);
	}

	// Nothing to write: the section is gone.
	{
		LentArray<InfantryClass *> lent(InfantryClass::Array, nullptr, 0);
		CCINIClass ini;
		ini.WriteString("Infantry", "0", "stale");
		InfantryClass::WriteINI(&ini);
		CheckIs("empty: no lines", ini.GetKeyCount("Infantry"), 0);
	}
	limbo.Owner = first.Owner = second.Owner = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	country.ArrayIndex = 0;
	house.Type = &country;
	house.ArrayIndex = 0;
	type.ArrayIndex = 0;
	Test_WriteINI();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
