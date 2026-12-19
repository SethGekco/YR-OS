// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch c: the types' keys read
// (a locomotor by name, TurretOffset=F,L,H, CameoPriority= of types and
// super weapons, NoManualMove=, the chrono keys, the warp animations),
// the weapons' (Bolt.Disable1= to 3=) and [AudioVisual] MissingCameo=;
// none without the series. The hooks (TechnoClass's FLH and turret, the
// turret drawings, BuildType::SortsBefore, the missing cameo,
// FootClass's mouse, CreateEBolt and EBolt's lines, AircraftClass's
// strafing, TeleportLocomotionClass, TemporalClass) are checked by the
// code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

int Index_Of(UnitTypeClass const * type)
{
	for (int i = 0; i < UnitTypeClass::Array.Count; ++i) {
		if (UnitTypeClass::Array.Items[i] == type) {
			return i;
		}
	}
	return -1;
}

int Super_Index(SuperWeaponTypeClass const * type)
{
	for (int i = 0; i < SuperWeaponTypeClass::Array.Count; ++i) {
		if (SuperWeaponTypeClass::Array.Items[i] == type) {
			return i;
		}
	}
	return -1;
}

void TestTypes()
{
	UnitTypeClass & tank = *new UnitTypeClass("D2TTANK");   // kept
	UnitTypeClass & first = *new UnitTypeClass("D2TFIRST"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D2TPLAIN"); // kept
	AnimTypeClass & out = *new AnimTypeClass("D2TOUT");     // kept
	AnimTypeClass & in = *new AnimTypeClass("D2TIN");       // kept
	AnimTypeClass & rulesWarp = *new AnimTypeClass("D2TRULES"); // kept
	ClassID const before = tank.Locomotor;
	CCINIClass ini;
	ini.WriteString("D2TTANK", "Locomotor", " hover ");
	ini.WriteString("D2TTANK", "TurretOffset", "-40,12,30");
	ini.WriteString("D2TTANK", "NoManualMove", "yes");
	ini.WriteString("D2TTANK", "WarpOut", "D2TOUT");
	ini.WriteString("D2TTANK", "ChronoDelay", "77");
	ini.WriteString("D2TTANK", "ChronoTrigger", "no");
	ini.WriteString("D2TFIRST", "CameoPriority", "5");
	ini.WriteString("D2TFIRST", "WarpIn", "D2TIN");
	ini.WriteString("D2TPLAIN", "TurretOffset", "25");

	Library::Clear();
	Library::Read_Techno_Type(&tank, &ini);
	Check("not chosen: the locomotor kept", std::memcmp(&tank.Locomotor, &before, sizeof(ClassID)) == 0);
	Check("not chosen: no lateral", Library::Delta2::Turret_Lateral(&tank) == 0.0f);

	Library::Select(Library::Id::Delta2);
	for (UnitTypeClass * type : {&tank, &first, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("Hover by name", tank.Locomotor.Data1 == 0x4A582742u && tank.Locomotor.Data2 == 0x9839
		&& tank.Locomotor.Data4[7] == 0xD1);
	Check("lateral and height", Library::Delta2::Turret_Lateral(&tank) == 12.0f && Library::Delta2::Turret_Height(&tank) == 30.0f
		&& Library::Delta2::Turret_Sideways(&tank));
	Check("F alone: none sideways", !Library::Delta2::Turret_Sideways(&plain) && Library::Delta2::Turret_Lateral(&plain) == 0.0f);
	Check("no manual move", Library::Delta2::Manual_Action(&tank, 1) == 2 && Library::Delta2::Manual_Action(&tank, 5) == 5
		&& Library::Delta2::Manual_Action(&plain, 1) == 1);

	int const tankIndex = Index_Of(&tank);
	int const firstIndex = Index_Of(&first);
	Check("the greater priority first", Library::Delta2::Cameo_Order(AbstractType::UnitType, firstIndex, AbstractType::UnitType, tankIndex) == 1
		&& Library::Delta2::Cameo_Order(AbstractType::UnitType, tankIndex, AbstractType::UnitType, firstIndex) == -1);
	Check("equal: gamemd's order", Library::Delta2::Cameo_Order(AbstractType::UnitType, tankIndex, AbstractType::UnitType,
		Index_Of(&plain)) == 0);

	int delay = 60;
	int factor = 48;
	bool trigger = true;
	int minimum = 16;
	int range = 0;
	Library::Delta2::Chrono_Keys(&tank, delay, factor, trigger, minimum, range);
	Check("the type's chrono keys, the rest the rules'", delay == 77 && !trigger && factor == 48 && minimum == 16);
	Check("warp out: the type's", Library::Delta2::Warp_Out(&tank, &rulesWarp) == &out
		&& Library::Delta2::Warp_Out(&first, &rulesWarp) == &rulesWarp);
	Check("warp in: the type's, else its warp out, else the rules'", Library::Delta2::Warp_In(&first, &rulesWarp) == &in
		&& Library::Delta2::Warp_In(&tank, &rulesWarp) == &out && Library::Delta2::Warp_In(&plain, &rulesWarp) == &rulesWarp);

	Library::Clear();
	Check("cleared: no keys", Library::Delta2::Manual_Action(&tank, 1) == 1
		&& Library::Delta2::Warp_Out(&tank, &rulesWarp) == &rulesWarp);

	// WarpAway= (Phobos 0.2 to 0.4.0.2): the chronosphere's warp animation
	// at the source, [General] WarpOut= at the destination; not the
	// erasing. Phobos 0.5 (Delta 6): the erasing; Chronoshift.WarpOut= and
	// .WarpIn= the chronosphere's, else WarpOut= and WarpIn=.
	UnitTypeClass & chrono = *new UnitTypeClass("D2TCHRONO"); // kept
	AnimTypeClass & away = *new AnimTypeClass("D2TAWAY");     // kept
	AnimTypeClass & shiftOut = *new AnimTypeClass("D2TSHOUT"); // kept
	AnimTypeClass & erase = *new AnimTypeClass("D2TERASE");   // kept
	ini.WriteString("D2TCHRONO", "WarpAway", "D2TAWAY");
	ini.WriteString("D2TCHRONO", "WarpOut", "D2TOUT");
	ini.WriteString("D2TCHRONO", "WarpIn", "D2TIN");
	ini.WriteString("D2TCHRONO", "Chronoshift.WarpOut", "D2TSHOUT");
	ini.WriteString("D2TFIRST", "Chronoshift.WarpIn", "D2TOUT");
	auto const readAll = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (UnitTypeClass * type : {&tank, &first, &plain, &chrono}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	using Library::Delta2::Warp_Anim;
	readAll(Library::Id::Delta2);
	Check("delta2: own warp: WarpOut=, WarpIn=", Warp_Anim(&chrono, false, false, &rulesWarp) == &out
		&& Warp_Anim(&chrono, true, false, &rulesWarp) == &in);
	Check("delta2: chronosphere source: WarpAway=", Warp_Anim(&chrono, false, true, &rulesWarp) == &away);
	Check("delta2: chronosphere destination: [General]'s", Warp_Anim(&chrono, true, true, &rulesWarp) == &rulesWarp);
	Check("delta2: no WarpAway=: [General]'s at the source", Warp_Anim(&tank, false, true, &rulesWarp) == &rulesWarp);
	Check("delta2: erased: the warhead's or [General]'s", Library::Delta2::Warp_Away(&chrono, &erase) == &erase);
	readAll(Library::Id::Delta5);
	Check("delta5: as Delta 2", Warp_Anim(&chrono, false, true, &rulesWarp) == &away
		&& Warp_Anim(&chrono, true, true, &rulesWarp) == &rulesWarp && Library::Delta2::Warp_Away(&chrono, &erase) == &erase);
	readAll(Library::Id::Delta6);
	Check("delta6: chronosphere source: Chronoshift.WarpOut=", Warp_Anim(&chrono, false, true, &rulesWarp) == &shiftOut);
	Check("delta6: chronosphere destination: WarpIn=", Warp_Anim(&chrono, true, true, &rulesWarp) == &in);
	Check("delta6: Chronoshift.WarpIn=", Warp_Anim(&first, true, true, &rulesWarp) == &out
		&& Warp_Anim(&first, true, false, &rulesWarp) == &in);
	Check("delta6: none: WarpOut=, else [General]'s", Warp_Anim(&tank, false, true, &rulesWarp) == &out
		&& Warp_Anim(&plain, false, true, &rulesWarp) == &rulesWarp);
	Check("delta6: erased: WarpAway= over the warhead's", Library::Delta2::Warp_Away(&chrono, &erase) == &away
		&& Library::Delta2::Warp_Away(&tank, &erase) == &erase);
	readAll(Library::Id::Delta5);
	Check("delta5: Chronoshift keys not read", Warp_Anim(&first, true, true, &rulesWarp) == &rulesWarp);
	Library::Clear();
}

void TestSupers()
{
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("D2TSTORM"); // kept
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass("D2TNUKE");   // kept
	CCINIClass ini;
	ini.WriteString("D2TNUKE", "CameoPriority", "-3");
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Library::Read_Super_Weapon_Type(&storm, &ini);
	Library::Read_Super_Weapon_Type(&nuke, &ini);
	Check("a lower super weapon after", Library::Delta2::Cameo_Order(AbstractType::Special, Super_Index(&nuke),
		AbstractType::Special, Super_Index(&storm)) == -1);
	Library::Clear();
}

void TestWeaponsAndCameo()
{
	WeaponTypeClass & zap = *new WeaponTypeClass("D2TZAP"); // kept
	CCINIClass ini;
	ini.WriteString("D2TZAP", "Bolt.Disable2", "yes");
	ini.WriteString("AudioVisual", "MissingCameo", "D2MISS.SHP");
	CCINIClass * const rules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &ini;

	Library::Clear();
	EBolt const * const bolt = reinterpret_cast<EBolt const *>(&zap); // only its address is kept
	Library::Read_Weapon_Type(&zap, &ini);
	Library::Delta2::Mark_Bolt(bolt, &zap);
	Check("not chosen: every line drawn", !Library::Delta2::Bolt_Line_Off(bolt, 1));
	Check("not chosen: XXICON", std::strcmp(Library::Delta2::Missing_Cameo("XXICON.SHP"), "XXICON.SHP") == 0);

	Library::Select(Library::Id::Delta2);
	CCINIClass::INI_Rules = nullptr; // the weapon read from another file
	Library::Read_Weapon_Type(&zap, &ini);
	CCINIClass::INI_Rules = &ini;
	Library::Delta2::Mark_Bolt(bolt, &zap);
	Check("the middle line off", Library::Delta2::Bolt_Line_Off(bolt, 1) && !Library::Delta2::Bolt_Line_Off(bolt, 0)
		&& !Library::Delta2::Bolt_Line_Off(bolt, 2));
	Library::Delta2::Forget_Bolt(bolt);
	Check("forgotten", !Library::Delta2::Bolt_Line_Off(bolt, 1));
	Check("the missing cameo", std::strcmp(Library::Delta2::Missing_Cameo("XXICON.SHP"), "D2MISS.SHP") == 0);
	ini.WriteString("AudioVisual", "MissingCameo", "d2miss.pcx");
	Check("a PCX falls back", std::strcmp(Library::Delta2::Missing_Cameo("XXICON.SHP"), "XXICON.SHP") == 0);

	CCINIClass::INI_Rules = rules;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestTypes();
	TestSupers();
	TestWeaponsAndCameo();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
