// InfantryClass::ReadINI (wave 21a, foundation pass): the scenario's
// [Infantry] read into soldiers on the small world of w10a_world.h, a game
// running (Game::IsActive) while a scenario is set up (ScenarioInit 1), so
// the real InfantryClass::Unlimbo puts each one down. Expected values by
// hand from the disassembly of 0x51FB00: a sub-position is the cell's
// corner plus the table at 0x89E9F0 (0: +128 +128, 2: +192 +64, 3: +64
// +192; Unlimbo keeps those, while 1's +64 +64 would be taken to the
// centre by its sub-position search); the health is health / 256 * Strength, truncated (128 of 125 is
// 62.5, so 62; 255 of 125 is 124.5, 124, and above Strength - 3 that is
// Strength; 1 of 125 is 0.49, 0, raised to 1); the bridge field puts the
// soldier on the ground (Z 0 here) or a bridge's height (0xA8F234) above
// it; a cell off the map and a line without a known house or type make
// nobody.
// LIBRARY Delta4 (Phobos 0.4): <Player @ X> as the owner on a skirmish or
// multiplayer map.
// VERIFIES 0x51FB00
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

InfantryClass * Last()
{
	return InfantryClass::Array.Count > 0 ? InfantryClass::Array.Items[InfantryClass::Array.Count - 1] : nullptr;
}

void TestRead()
{
	static HouseTypeClass country;
	static HouseClass americans;
	std::strcpy(americans.PlainName, "Americans");
	americans.Type = &country;
	americans.ArrayIndex = 0;
	static HouseClass * houses[1] = {&americans};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	static InfantryTypeClass e1;
	std::strcpy(e1.ID, "E1");
	e1.ArrayIndex = 0;
	e1.Strength = 125;
	e1.Sight = 5;
	static InfantryTypeClass * types[1] = {&e1};
	LentArray<InfantryTypeClass *> lentTypes(InfantryTypeClass::Array, types, 1);
	// The soldiers' locomotors (made by class id in the constructor; the
	// executable raises a COM error putting one down without).
	Platform_RegisterComClass(e1.Locomotor, MakeStandInLocomotor);

	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	int const savedFormat = ScenarioClass::NewINIFormat;
	ScenarioClass::NewINIFormat = 4;
	int const before = InfantryClass::Array.Count;
	{
		CCINIClass ini;
		ini.WriteString("Infantry", "0", "Nobody,E1,256,5,5,0,Guard,64,None,0,-1,0,0,0");
		ini.WriteString("Infantry", "1", "Americans,NOPE,256,5,5,0,Guard,64,None,0,-1,0,0,0");
		InfantryClass::ReadINI(&ini);
		Check("no house, no type: nobody", InfantryClass::Array.Count == before);
	}
	{
		CCINIClass ini;
		ini.WriteString("Infantry", "0", "Americans,E1,128,5,6,2,Sleep,64,None,100,7,0,0,1");
		InfantryClass::ReadINI(&ini);
		InfantryClass * const soldier = Last();
		Check("a soldier made and put down", InfantryClass::Array.Count == before + 1 && soldier != nullptr
			&& !soldier->InLimbo && soldier->Type == &e1 && soldier->Owner == &americans);
		if (soldier != nullptr) {
			Check("at sub-position 2 of cell (5, 6)", soldier->Location.X == 5 * 256 + 192
				&& soldier->Location.Y == 6 * 256 + 64 && soldier->Location.Z == 0);
			CheckIs("health 128 of 256: 62", soldier->Health, 62);
			Check("the estimate the same", soldier->EstimatedHealth == 62);
			Check("group 7", soldier->Group == 7);
			Check("veteran 100%", soldier->Veterancy.Veterancy == 1.0f);
			Check("the bridge field off", !soldier->OnBridge);
			Check("recruitable A off, B on", !soldier->RecruitableA && soldier->RecruitableB);
			Check("its mission begun", soldier->CurrentMission == Mission::Sleep);
		}
	}
	{
		// Health 255: 124, above 122, so all of it; the quarter 3; the
		// bridge field on: a bridge's height above the ground; the last
		// two fields absent.
		CCINIClass ini;
		ini.WriteString("Infantry", "0", "Americans,E1,255,7,5,3,Guard,0,None,0,-1,1");
		InfantryClass::ReadINI(&ini);
		InfantryClass * const soldier = Last();
		Check("a second soldier", InfantryClass::Array.Count == before + 2 && soldier != nullptr);
		if (soldier != nullptr) {
			Check("at sub-position 3 of cell (7, 5), a bridge up", soldier->Location.X == 7 * 256 + 64
				&& soldier->Location.Y == 5 * 256 + 192 && soldier->Location.Z == InitialValues::g_a8f234
				&& soldier->OnBridge);
			CheckIs("health 255: all of it", soldier->Health, 125);
		}
	}
	{
		// Health 1: 0, raised to 1. The old format: one number, 5 + 7 *
		// 128 is cell (5, 7), sub-position 0 the centre. A sub-position
		// outside 0 to 4 reads the data around the table in the
		// executable; FIX InfantryIniSpotBound takes it as the centre.
		ScenarioClass::NewINIFormat = 0;
		CCINIClass ini;
		ini.WriteString("Infantry", "0", Fixes::Enabled ? "Americans,E1,1,901,9,Guard,0,None"
			: "Americans,E1,1,901,0,Guard,0,None");
		InfantryClass::ReadINI(&ini);
		ScenarioClass::NewINIFormat = 4;
		InfantryClass * const soldier = Last();
		Check("a third soldier", InfantryClass::Array.Count == before + 3 && soldier != nullptr);
		if (soldier != nullptr) {
			Check("old format: the centre of cell (5, 7)", soldier->Location.X == 5 * 256 + 128
				&& soldier->Location.Y == 7 * 256 + 128);
			CheckIs("health 1: raised to 1", soldier->Health, 1);
		}
	}
	{
		// Off the map (the cell (600, 5) has no cell object): made and
		// deleted again.
		CCINIClass ini;
		ini.WriteString("Infantry", "0", "Americans,E1,256,600,5,0,Guard,0,None");
		InfantryClass::ReadINI(&ini);
		Check("off the map: deleted again", InfantryClass::Array.Count == before + 3);
	}
	{
		// LIBRARY Delta4 (Phobos 0.4): <Player @ C> on a skirmish map is the
		// house playing starting slot 2 (here the Americans).
		SessionClass::Instance.GameMode = 1;
		ScenarioClass & scenario = *ScenarioClass::Instance;
		scenario.HouseIndices[1] = -1;
		scenario.HouseIndices[2] = 0;
		auto read = [&](Library::Id id, char const * line) {
			Library::Clear();
			Library::Select(id);
			CCINIClass ini;
			ini.WriteString("Infantry", "0", line);
			int const count = InfantryClass::Array.Count;
			InfantryClass::ReadINI(&ini);
			return InfantryClass::Array.Count - count;
		};
		Check("<Player @ C>, delta3: nobody", read(Library::Id::Delta3, "<Player @ C>,E1,256,5,5,0,Guard,0,None") == 0);
		Check("<Player @ C>, delta4: a soldier of slot 2's house",
			read(Library::Id::Delta4, "<Player @ C>,E1,256,5,5,0,Guard,0,None") == 1 && Last()->Owner == &americans);
		Check("<Player @ B>, nobody in slot 1: nobody", read(Library::Id::Delta4, "<Player @ B>,E1,256,5,5,0,Guard,0,None") == 0);
		Check("<Player @ I> is no slot: nobody", read(Library::Id::Delta4, "<Player @ I>,E1,256,5,5,0,Guard,0,None") == 0);
		Check("a house by name as before", read(Library::Id::Delta4, "Americans,E1,256,5,5,0,Guard,0,None") == 1);
		SessionClass::Instance.GameMode = 0;
		Check("a campaign: <Player @ C> is nobody", read(Library::Id::Delta4, "<Player @ C>,E1,256,5,5,0,Guard,0,None") == 0);
		scenario.HouseIndices[2] = 0;
		Library::Clear();
	}
	ScenarioClass::NewINIFormat = savedFormat;
	Unsorted::ScenarioInit = 0;
	Game::IsActive = false;
	Platform_ClearComClasses();
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	TestRead();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_infantryini: all passed\n");
	return 0;
}
