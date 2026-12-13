// Library Gamma 2 (Ares 0.2): the weapons' LaserThickness= and the
// techno types' Chronoshift.Allow=.

#include "w10a_world.h"
#include "fakes.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestLaser()
{
	WeaponTypeClass & wide = *new WeaponTypeClass; // kept, as the other tests' types
	std::strcpy(wide.ID, "G2WIDE");
	wide.IsHouseColor = true;
	WeaponTypeClass & plain = *new WeaponTypeClass;
	std::strcpy(plain.ID, "G2PLAINLASER");
	plain.IsHouseColor = false;
	CCINIClass ini;
	ini.WriteString("G2WIDE", "LaserThickness", "7");
	ini.WriteString("G2PLAINLASER", "LaserThickness", "7");
	LaserDrawClass laser(CoordStruct{0, 0, 0}, CoordStruct{256, 0, 0}, 0, 0, ColorStruct{}, ColorStruct{},
		ColorStruct{}, 8, false, false, 1.0f, 1.0f);
	laser.Thickness = 2;

	Library::Clear();
	Library::Read_Weapon_Type(&wide, &ini);
	Library::Gamma2::Laser_Thickness(&laser, &wide);
	Check("gamemd: its width", laser.Thickness == 2);
	Library::Select(Library::Id::Gamma2);
	Library::Read_Weapon_Type(&wide, &ini);
	Library::Read_Weapon_Type(&plain, &ini);
	Library::Gamma2::Laser_Thickness(&laser, &wide);
	Check("LaserThickness=7", laser.Thickness == 7);
	laser.Thickness = 1;
	Library::Gamma2::Laser_Thickness(&laser, &plain);
	Check("IsHouseColor=no: as it is", laser.Thickness == 1);
	CCINIClass none;
	Library::Read_Weapon_Type(&wide, &none);
	laser.Thickness = 2;
	Library::Gamma2::Laser_Thickness(&laser, &wide);
	Check("a later read without the key keeps it", laser.Thickness == 7);
	CCINIClass zero;
	zero.WriteString("G2WIDE", "LaserThickness", "0");
	Library::Read_Weapon_Type(&wide, &zero);
	laser.Thickness = 2;
	Library::Gamma2::Laser_Thickness(&laser, &wide);
	Check("0: gamemd's", laser.Thickness == 2);
	Library::Gamma2::Laser_Thickness(nullptr, &wide);
	Library::Gamma2::Laser_Thickness(&laser, nullptr);
	Library::Clear();
}

void TestChronoshift()
{
	UnitTypeClass & stays = *new UnitTypeClass;
	std::strcpy(stays.ID, "G2STAYS");
	UnitTypeClass & goes = *new UnitTypeClass;
	std::strcpy(goes.ID, "G2GOES");
	CCINIClass ini;
	ini.WriteString("G2STAYS", "Chronoshift.Allow", "no");
	ini.WriteString("G2GOES", "Chronoshift.Allow", "yes");

	Library::Clear();
	Library::Read_Techno_Type(&stays, &ini);
	Check("gamemd: warped", Library::Gamma2::Chrono_Allowed(&stays));
	Library::Select(Library::Id::Gamma2);
	Library::Read_Techno_Type(&stays, &ini);
	Library::Read_Techno_Type(&goes, &ini);
	Check("Chronoshift.Allow=no", !Library::Gamma2::Chrono_Allowed(&stays));
	Check("yes, and by default", Library::Gamma2::Chrono_Allowed(&goes) && Library::Gamma2::Chrono_Allowed(nullptr));
	CCINIClass none;
	Library::Read_Techno_Type(&stays, &none);
	Check("a later read without the key keeps it", !Library::Gamma2::Chrono_Allowed(&stays));
	Library::Clear();
	Check("cleared: warped", Library::Gamma2::Chrono_Allowed(&stays));
}

void TestRepairVoice(World & world)
{
	// The sounds' names are kept and answered only with the audio system
	// started.
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	VocClass * const fix = new VocClass("G2FIXVOICE"); // never deleted
	int const fixIndex = VocClass::IndexOf(fix);
	UnitTypeClass & gunner = *new UnitTypeClass;
	std::strcpy(gunner.ID, "G2GUNNER");
	gunner.Gunner = true;
	UnitTypeClass & own = *new UnitTypeClass;
	std::strcpy(own.ID, "G2OWNVOICE");
	own.Gunner = true;
	UnitTypeClass & fv = *new UnitTypeClass;
	std::strcpy(fv.ID, "FV");
	UnitTypeClass & tank = *new UnitTypeClass;
	std::strcpy(tank.ID, "G2TANK");
	WeaponTypeClass & mend = *new WeaponTypeClass;
	mend.Damage = -50;
	WeaponTypeClass & gun = *new WeaponTypeClass;
	gun.Damage = 50;
	world.Rules.VoiceIFVRepair = 12;
	CCINIClass ini;
	ini.WriteString("G2OWNVOICE", "VoiceIFVRepair", "G2FIXVOICE");
	ini.WriteString("G2TANK", "VoiceIFVRepair", "G2FIXVOICE");
	FakeUnit unit;
	int voice = 99;

	Library::Clear();
	unit.Type = &gunner;
	Check("gamemd: not decided here", !Library::Gamma2::Repair_Voice(&unit, &mend, &voice) && voice == 99);
	Library::Select(Library::Id::Gamma2);
	Library::Read_Techno_Type(&own, &ini);
	Library::Read_Techno_Type(&tank, &ini);
	Check("a Gunner=yes IFV without the key: none", Library::Gamma2::Repair_Voice(&unit, &mend, &voice) && voice == -1);
	unit.Type = &own;
	Check("its own voice", Library::Gamma2::Repair_Voice(&unit, &mend, &voice) && voice == fixIndex);
	unit.Type = &fv;
	Check("[FV]: the rules' voice", Library::Gamma2::Repair_Voice(&unit, &mend, &voice) && voice == 12);
	voice = 99;
	Check("a weapon that harms: not decided here", !Library::Gamma2::Repair_Voice(&unit, &gun, &voice) && voice == 99);
	unit.Type = &tank;
	Check("not an IFV: not decided here", !Library::Gamma2::Repair_Voice(&unit, &mend, &voice) && voice == 99);
	Check("nothing: not decided", !Library::Gamma2::Repair_Voice(nullptr, &mend, &voice)
		&& !Library::Gamma2::Repair_Voice(&unit, nullptr, &voice));
	Library::Clear();
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	static World world;
	TestLaser();
	TestChronoshift();
	TestRepairVoice(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
