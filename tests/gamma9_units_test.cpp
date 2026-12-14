// Library Gamma 9 (Ares 0.D): TurretROT= (0 to 127, ROT when not given),
// the FallRate.*= keys (the type's step and most from the rate before the
// frame; gamemd's 1.4 unparachuted step kept without FallRate.NoParachute,
// a most of 0 or more not read) and DigIn=, DigOut=, DigInSound=,
// DigOutSound= (none: no animation, silent). The hooks (UnitClass's and
// AircraftClass's turret ROT, ObjectClass's falling update, the tunnel
// locomotor's dig effects) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestTurret()
{
	UnitTypeClass & tank = *new UnitTypeClass("G9UTANK"); // kept
	UnitTypeClass & fast = *new UnitTypeClass("G9UFAST"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("G9UPLAIN"); // kept
	tank.ROT = 5;
	fast.ROT = 5;
	plain.ROT = 7;
	CCINIClass rules;
	rules.WriteString("G9UTANK", "TurretROT", "12");
	rules.WriteString("G9UFAST", "TurretROT", "300");
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&tank, &rules);
	Check("gamma8: the ROT", Library::Gamma9::Turret_ROT(&tank, tank.ROT) == 5);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&tank, &rules);
	Library::Read_Techno_Type(&fast, &rules);
	Library::Read_Techno_Type(&plain, &rules);
	Check("gamma9: its own", Library::Gamma9::Turret_ROT(&tank, tank.ROT) == 12);
	Check("gamma9: at most 127", Library::Gamma9::Turret_ROT(&fast, fast.ROT) == 127);
	Check("gamma9: not given, the ROT", Library::Gamma9::Turret_ROT(&plain, plain.ROT) == 7);
	Library::Clear();
}

void TestFall()
{
	UnitTypeClass & para = *new UnitTypeClass("G9UPARA"); // kept
	UnitTypeClass & rock = *new UnitTypeClass("G9UROCK"); // kept
	CCINIClass rules;
	rules.WriteString("G9UPARA", "FallRate.Parachute", "3");
	rules.WriteString("G9UPARA", "FallRate.ParachuteMax", "-6");
	rules.WriteString("G9UPARA", "FallRate.NoParachuteMax", "4");
	rules.WriteString("G9UROCK", "FallRate.NoParachute", "5");
	FakeUnit unit;
	unit.Type = &para;
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&para, &rules);
	int rate = -3;
	int limit = -8;
	Library::Gamma9::Fall_Rate(&unit, true, -2, &rate, &limit);
	Check("gamma8: gamemd's", rate == -3 && limit == -8);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&para, &rules);
	Library::Read_Techno_Type(&rock, &rules);
	Library::Gamma9::Fall_Rate(&unit, true, -2, &rate, &limit);
	Check("gamma9: three a frame, at most 6", rate == -5 && limit == -6);
	rate = -3;
	limit = -8;
	Library::Gamma9::Fall_Rate(&unit, false, -2, &rate, &limit);
	Check("gamma9: unparachuted, gamemd's step; a most of 4 not read", rate == -3 && limit == -8);
	unit.Type = &rock;
	Library::Gamma9::Fall_Rate(&unit, false, -2, &rate, &limit);
	Check("gamma9: its own unparachuted step", rate == -7 && limit == -8);
	Library::Clear();
}

void TestDig()
{
	UnitTypeClass & mole = *new UnitTypeClass("G9UMOLE"); // kept
	AnimTypeClass * const down = AnimTypeClass::FindOrAllocate("G9UDIGIN");
	AnimTypeClass * const stock = AnimTypeClass::FindOrAllocate("G9USTOCK");
	// The sound system up while the names are asked, so the sound has one
	// (as w10y_vox_test).
	int const started = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("G9UDIGSND"); // kept
	int const sound = VocClass::FindIndex("G9UDIGSND");
	CCINIClass rules;
	rules.WriteString("G9UMOLE", "DigIn", "G9UDIGIN");
	rules.WriteString("G9UMOLE", "DigOut", "none");
	rules.WriteString("G9UMOLE", "DigOutSound", "G9UDIGSND");
	FakeUnit unit;
	unit.Type = &mole;
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&mole, &rules);
	Check("gamma8: Dig", Library::Gamma9::Dig_Anim(&unit, false, stock) == stock);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&mole, &rules);
	Check("gamma9: going down", Library::Gamma9::Dig_Anim(&unit, false, stock) == down);
	Check("gamma9: coming up, none", Library::Gamma9::Dig_Anim(&unit, true, stock) == nullptr);
	Check("gamma9: going down, DigSound", Library::Gamma9::Dig_Sound(&unit, false, 3) == 3);
	Check("gamma9: coming up, its own", sound >= 0 && Library::Gamma9::Dig_Sound(&unit, true, 3) == sound);
	AudioController::SystemStarted = started;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestTurret();
	TestFall();
	TestDig();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
