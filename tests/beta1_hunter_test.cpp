// Library Beta 1 (NPatch 1.00): [General] HunterSeekerDetonateProximity,
// HunterSeekerDescendProximity and HunterSeekerAscentSpeed; a hunter's
// flight and detonation, and IsNormalPlane=yes planes' keys defaulting to
// the [General] ones.

#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/beta1.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

UnitTypeClass & Type(char const * id, bool hunter)
{
	UnitTypeClass & type = *new UnitTypeClass; // kept: types outlive the arrays
	std::strcpy(type.ID, id);
	type.FlightLevel = 600;
	type.HunterSeeker = hunter;
	return type;
}

void TestKeys()
{
	CCINIClass ini;
	ini.WriteString("General", "HunterSeekerDetonateProximity", "128");
	ini.WriteString("General", "HunterSeekerDescendProximity", "700");
	ini.WriteString("General", "HunterSeekerAscentSpeed", "5");

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_General(&ini);
	Check("alpha8: not read", Library::Beta1::Detonate_Proximity() == 0
		&& Library::Beta1::Descend_Proximity() == 0 && Library::Beta1::Ascent_Speed() == 0
		&& !Library::Beta1::Detonates(0));

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Check("beta1, not given: 0, no detonation", Library::Beta1::Detonate_Proximity() == 0
		&& !Library::Beta1::Detonates(0));
	Library::Read_General(&ini);
	Check("beta1: read", Library::Beta1::Detonate_Proximity() == 128
		&& Library::Beta1::Descend_Proximity() == 700 && Library::Beta1::Ascent_Speed() == 5);
	Check("within the proximity: detonates", Library::Beta1::Detonates(0) && Library::Beta1::Detonates(128)
		&& !Library::Beta1::Detonates(129));
	CCINIClass none;
	Library::Read_General(&none);
	Check("a read without them keeps them", Library::Beta1::Detonate_Proximity() == 128
		&& Library::Beta1::Ascent_Speed() == 5);
	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Check("cleared: 0", Library::Beta1::Detonate_Proximity() == 0 && Library::Beta1::Descend_Proximity() == 0);
	Library::Clear();
}

void TestFlight()
{
	UnitTypeClass & bare = Type("B1BARE", false);
	UnitTypeClass & own = Type("B1OWN", false);
	UnitTypeClass & hunter = Type("B1HUNT", true);
	UnitTypeClass & heli = Type("B1HELI", false);
	CCINIClass types;
	types.WriteString("B1BARE", "IsNormalPlane", "yes");
	types.WriteString("B1OWN", "IsNormalPlane", "yes");
	types.WriteString("B1OWN", "DescendProximity", "400");
	types.WriteString("B1OWN", "AscentSpeed", "8");
	CCINIClass general;
	general.WriteString("General", "HunterSeekerDescendProximity", "700");
	general.WriteString("General", "HunterSeekerAscentSpeed", "5");

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_General(&general);
	for (UnitTypeClass * type : {&bare, &own, &hunter, &heli}) {
		Library::Read_Techno_Type(type, &types);
	}
	Check("alpha8: a plane without the keys climbs as gamemd's, no glide",
		Library::Alpha8::Plane_Climb(&bare, 100, 20) == 20
		&& Library::Alpha8::Plane_Flight_Level(&bare, 600, 350, true) == 600);
	Check("alpha8: a hunter is no plane", !Library::Alpha8::Is_Normal_Plane(&hunter)
		&& Library::Alpha8::Plane_Flight_Level(&hunter, 600, 350, true) == 600);

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	for (UnitTypeClass * type : {&bare, &own, &hunter, &heli}) {
		Library::Read_Techno_Type(type, &types);
	}
	Check("beta1, no [General] keys: as Alpha 8", Library::Alpha8::Plane_Climb(&bare, 100, 20) == 20
		&& Library::Alpha8::Plane_Flight_Level(&bare, 600, 350, true) == 600);
	Check("beta1, no [General] keys: a hunter flies as gamemd's",
		!Library::Alpha8::Is_Normal_Plane(&hunter) && Library::Alpha8::Plane_Climb(&hunter, 100, 20) == 20
		&& Library::Alpha8::Plane_Flight_Level(&hunter, 300, 350, true) == 300);
	Library::Read_General(&general);
	Check("beta1: a plane's missing keys are [General]'s", Library::Alpha8::Plane_Climb(&bare, 100, 20) == 5
		&& Library::Alpha8::Plane_Flight_Level(&bare, 600, 350, true) == 300);
	Check("beta1: its own keys first", Library::Alpha8::Plane_Climb(&own, 100, 20) == 8
		&& Library::Alpha8::Plane_Flight_Level(&own, 600, 200, true) == 300);
	Check("beta1: a plane glides only where it may come down",
		Library::Alpha8::Plane_Flight_Level(&bare, 300, 350, false) == 600);
	Check("beta1: a hunter climbs and dives with [General]'s",
		Library::Alpha8::Is_Normal_Plane(&hunter) && Library::Alpha8::Plane_Climb(&hunter, 100, 20) == 5
		&& Library::Alpha8::Plane_Flight_Level(&hunter, 600, 350, false) == 300
		&& Library::Alpha8::Plane_Flight_Level(&hunter, 600, 0, false) == 1
		&& Library::Alpha8::Plane_Flight_Level(&hunter, 300, 1000, false) == 600);
	Check("beta1: a helicopter stays one", !Library::Alpha8::Is_Normal_Plane(&heli)
		&& Library::Alpha8::Plane_Climb(&heli, 100, 20) == 20);
	Library::Clear();
}

} // namespace

int main()
{
	TestKeys();
	TestFlight();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
