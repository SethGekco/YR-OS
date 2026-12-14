// Library Gamma 4 (Ares 0.4): the series and its type 1 fixes (gamma4.cpp):
// chaos gas and the stop command, the chronosphere's ready line after its
// first click, the pip reader (the distortion bug and integers), robot
// tank sounds while a scenario is cleared, spies and allied buildings.
// Where a fix is a hook into gamemd's code (the Idle event, the speech, the
// entry), its helper is checked here and the hook by the code review.
#include "w12n_common.h"
#include "fakes.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "super/superclass.h"

#include <cstdio>
#include <string>

using namespace W10a;

namespace {

std::string Logged;

void Capture(char const * text)
{
	Logged += text;
}

void TestSeries()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Check("gamma3: not series 4", Library::Gamma_Series() == 3 && !Library::Gamma4::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: series 4", Library::Gamma_Series() == 4 && Library::Gamma4::In_Series());
	Check("gamma4: carries 3, 2 and 1", Library::Gamma3::In_Series() && Library::Gamma2::In_Series()
		&& Library::Gamma1::In_Series());
	Check("gamma4: found by name", Library::Find("Gamma4") == Library::Id::Gamma4);
	Library::Clear();
}

void TestPips()
{
	CCINIClass ini;
	ini.WriteString("G4INF", "Name", "Soldier");
	ini.WriteString("G4NUM", "OccupyPip", "12");
	ini.WriteString("G4NUM", "Pip", "personblue");
	ini.WriteString("G4BAD", "Pip", "orange");

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Check("gamma3: a missing OccupyPip reads the 7th name (personwhite, 9)", ini.ReadPip("G4INF", "OccupyPip", 7) == 9);
	Check("gamma3: an integer is not a name (green, 1)", ini.ReadPip("G4NUM", "OccupyPip", 7) == 1);
	Check("gamma3: a name", ini.ReadPip("G4NUM", "Pip", 1) == 11);

	void (*const sink)(char const *) = Debug::LogSink;
	Debug::LogSink = Capture;
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Logged.clear();
	Check("gamma4: a missing key keeps its default", ini.ReadPip("G4INF", "OccupyPip", 7) == 7
		&& ini.ReadPip("G4INF", "Pip", 1) == 1);
	Check("gamma4: an integer is the frame", ini.ReadPip("G4NUM", "OccupyPip", 7) == 12);
	Check("gamma4: a name", ini.ReadPip("G4NUM", "Pip", 1) == 11);
	Check("gamma4: nothing logged so far", Logged.empty());
	Check("gamma4: neither, the default kept", ini.ReadPip("G4BAD", "Pip", 4) == 4);
	Check("gamma4: neither, logged", Logged.find("[G4BAD]Pip=orange") != std::string::npos);
	Debug::LogSink = sink;
	Library::Clear();
}

void TestStop()
{
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Berzerk = true;
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Check("gamma3: a berserk unit stops", !Library::Gamma4::Stop_Refused(&unit));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: a berserk unit does not", Library::Gamma4::Stop_Refused(&unit));
	unit.Berzerk = false;
	Check("gamma4: a calm one does", !Library::Gamma4::Stop_Refused(&unit) && !Library::Gamma4::Stop_Refused(nullptr));
	Library::Clear();
}

void TestChrono()
{
	SuperClass & sphere = *new SuperClass; // kept
	SuperClass & other = *new SuperClass;
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Gamma4::Note_Chrono_Aimed(&sphere);
	Check("gamma3: the ready line said", !Library::Gamma4::Chrono_Ready_Quiet(&sphere));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Gamma4::Note_Chrono_Aimed(&sphere);
	Library::Gamma4::Note_Chrono_Aimed(&sphere);
	Check("gamma4: another weapon still says it", !Library::Gamma4::Chrono_Ready_Quiet(&other));
	Check("gamma4: ready again after the first click, quiet", Library::Gamma4::Chrono_Ready_Quiet(&sphere));
	Check("gamma4: once only", !Library::Gamma4::Chrono_Ready_Quiet(&sphere));
	Library::Gamma4::Note_Chrono_Aimed(&sphere);
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: forgotten by Clear", !Library::Gamma4::Chrono_Ready_Quiet(&sphere));
	Library::Clear();
}

void TestDeactivate()
{
	int const saved = Unsorted::ScenarioInit;
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Unsorted::ScenarioInit = 1;
	Check("gamma3: the sound while a scenario is cleared", !Library::Gamma4::Deactivate_Quiet());
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: no sound while a scenario is cleared", Library::Gamma4::Deactivate_Quiet());
	Unsorted::ScenarioInit = 0;
	Check("gamma4: the sound in play", !Library::Gamma4::Deactivate_Quiet());
	Unsorted::ScenarioInit = saved;
	Library::Clear();
}

void TestSpies()
{
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & ally = *new HouseClass;
	HouseClass & enemy = *new HouseClass;
	mine.ArrayIndex = 0;
	ally.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	mine.Allies = 1u << 1;
	ally.Allies = 1u << 0;
	InfantryTypeClass & spyType = *new InfantryTypeClass("G4SPY");
	spyType.Agent = true;
	FakeInfantry & spy = *new FakeInfantry;
	spy.Type = &spyType;
	spy.Owner = &mine;
	FakeBuilding & own = *new FakeBuilding;
	FakeBuilding & allied = *new FakeBuilding;
	FakeBuilding & hostile = *new FakeBuilding;
	own.Owner = &mine;
	allied.Owner = &ally;
	hostile.Owner = &enemy;

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Check("gamma3: a spy may be sent into an allied building", !Library::Gamma4::Spy_Refused(&spy, &allied)
		&& !Library::Gamma4::Infiltration_Refused(&allied, &mine));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: not into an allied or own building", Library::Gamma4::Spy_Refused(&spy, &allied)
		&& Library::Gamma4::Spy_Refused(&spy, &own));
	Check("gamma4: into an enemy's", !Library::Gamma4::Spy_Refused(&spy, &hostile));
	Check("gamma4: no infiltration of an ally", Library::Gamma4::Infiltration_Refused(&allied, &mine)
		&& !Library::Gamma4::Infiltration_Refused(&hostile, &mine));
	spyType.Agent = false;
	Check("gamma4: an engineer is not a spy", !Library::Gamma4::Spy_Refused(&spy, &allied));
	Library::Clear();
}

} // namespace

int main()
{
	TestSeries();
	TestPips();
	TestStop();
	TestChrono();
	TestDeactivate();
	TestSpies();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
