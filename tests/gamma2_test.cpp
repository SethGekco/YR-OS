// Library Gamma 2 (Ares 0.2 to 0.2p2): the choice of the library (it
// carries Gamma 1) and its Type 1 fixes of part a: the animated
// superweapon cursors, Hover jumpjets sinking when chronoshifted onto
// water, the elite attack voices, the freed building on guard, and no
// experience from the temporal weapon's own update.

#include "w10a_world.h"
#include "fakes.h"

#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma2cursor.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "saveload/classids.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

void TestChoice()
{
	Library::Clear();
	Check("none: no series", Library::Gamma_Series() == 0 && !Library::Gamma2::In_Series());
	Library::Select(Library::Find("GAMMA2"));
	Check("gamma2 by name (any case)", Library::Active(Library::Id::Gamma2) && Library::Gamma_Series() == 2
		&& Library::Gamma2::In_Series());
	Check("it carries gamma 1", Library::Gamma1::In_Series() && !Library::Active(Library::Id::Gamma1));
	Check("its name", std::strcmp(Library::Name(Library::Id::Gamma2), "Gamma2") == 0);
	Check("no RockPatch or NPatch with it", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Library::Select(Library::Id::Gamma1);
	Check("one series of the family: gamma1 replaces it", Library::Gamma_Series() == 1
		&& !Library::Active(Library::Id::Gamma2) && !Library::Gamma2::In_Series());
	Library::Select(Library::Id::Gamma2);
	Check("and back", Library::Gamma_Series() == 2 && !Library::Active(Library::Id::Gamma1));
	Library::Clear();
	Check("cleared", Library::Gamma_Series() == 0);
}

void TestCursors()
{
	Library::Clear();
	Check("gamemd: the table's", Library::Gamma2::Cursor_Data(47) == nullptr);
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: the table's", Library::Gamma2::Cursor_Data(57) == nullptr);
	Library::Select(Library::Id::Gamma2);
	int const animated[3] = {47, 57, 58};
	for (int cursor : animated) {
		DisplayClass::MouseCursor const * const data = Library::Gamma2::Cursor_Data(cursor);
		DisplayClass::MouseCursor const & table = DisplayClass::Cursors[cursor];
		Check("animated: the table's frames, an interval of 4", data != nullptr && data->Interval == 4
			&& data->Frame == table.Frame && data->Count == table.Count && data->MiniFrame == table.MiniFrame
			&& data->HotX == table.HotX && data->HotY == table.HotY);
	}
	Check("the gamemd table unchanged", DisplayClass::Cursors[47].Interval == 0 && DisplayClass::Cursors[58].Interval == 0);
	Check("other cursors the table's", Library::Gamma2::Cursor_Data(53) == nullptr
		&& Library::Gamma2::Cursor_Data(0) == nullptr);
	Library::Clear();
}

void TestJumpjets()
{
	UnitTypeClass hover;
	hover.SpeedType = 3;
	UnitTypeClass jumpjet;
	jumpjet.SpeedType = 3;
	jumpjet.Locomotor = ClassIds::JumpjetLocomotion;
	UnitTypeClass keyed;
	keyed.SpeedType = 3;
	keyed.JumpJet = true;
	UnitTypeClass flying;
	flying.SpeedType = 0;
	flying.Locomotor = ClassIds::JumpjetLocomotion;
	Library::Clear();
	Check("gamemd: floats", !Library::Gamma2::Jumpjet_Sinks(&jumpjet));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: floats", !Library::Gamma2::Jumpjet_Sinks(&jumpjet));
	Library::Select(Library::Id::Gamma2);
	Check("a Hover jumpjet sinks", Library::Gamma2::Jumpjet_Sinks(&jumpjet) && Library::Gamma2::Jumpjet_Sinks(&keyed));
	Check("a hover tank floats", !Library::Gamma2::Jumpjet_Sinks(&hover));
	Check("another SpeedType: gamemd's rule", !Library::Gamma2::Jumpjet_Sinks(&flying));
	Check("no type", !Library::Gamma2::Jumpjet_Sinks(nullptr));
	Library::Clear();
}

void TestVoices()
{
	Library::Clear();
	Check("gamemd: no elite voice", Library::Gamma2::Elite_Attack_Voice(-1, 7) == -1);
	Library::Select(Library::Id::Gamma2);
	Check("the rookie's for the slot", Library::Gamma2::Elite_Attack_Voice(-1, 7) == 7);
	Check("none either: VoiceAttack after", Library::Gamma2::Elite_Attack_Voice(-1, -1) == -1);
	Check("an elite voice stands", Library::Gamma2::Elite_Attack_Voice(3, 7) == 3);
	Library::Clear();
}

void TestFreed()
{
	FakeBuilding building;
	FakeUnit unit;
	Library::Clear();
	Library::Gamma2::Free_Building(&building);
	Check("gamemd: no mission", building.QueuedMission == Mission::None);
	Library::Select(Library::Id::Gamma2);
	Library::Gamma2::Free_Building(&building);
	Check("a freed building guards", building.QueuedMission == Mission::Guard);
	Library::Gamma2::Free_Building(&unit);
	Check("a unit keeps gamemd's", unit.QueuedMission == Mission::None);
	Library::Gamma2::Free_Building(nullptr);
	Library::Clear();
}

void TestTemporal()
{
	HouseTypeClass country;
	auto mine = std::make_unique<HouseClass>();
	mine->Type = &country;
	mine->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	UnitTypeClass tank;
	FakeUnit chrono;
	chrono.Type = &tank;
	chrono.Owner = mine.get();
	FakeUnit enemy;
	enemy.Type = &tank;
	enemy.Owner = theirs.get();
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: an enemy's erasure pays", Library::Gamma1::Temporal_Gains(&chrono, &enemy));
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: the erasure itself never pays", !Library::Gamma1::Temporal_Gains(&chrono, &enemy));
	Library::Clear();
	Check("gamemd: it pays", Library::Gamma1::Temporal_Gains(&chrono, &enemy));
}

} // namespace

int main()
{
	static World world;
	TestChoice();
	TestCursors();
	TestJumpjets();
	TestVoices();
	TestFreed();
	TestTemporal();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
