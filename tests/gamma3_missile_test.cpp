// Library Gamma 3 (Ares 0.3): custom missiles (src/library/
// gamma3missile.cpp): the [AircraftType] Missile.* keys, the rocket the
// locomotor takes for a custom missile, its warheads, and the take-off and
// trailer animations of any missile.
//
// Expected values from the page (new/custommissiles) and the modelled rules
// in docs/LIBRARIES.md.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "locomotion/rocketlocomotionclass.h"
#include "rules/rulesclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestKeys()
{
	AircraftTypeClass & missile = *new AircraftTypeClass("G3MISL"); // kept: types outlive the arrays
	AircraftTypeClass & plain = *new AircraftTypeClass("G3PLANE");
	AircraftTypeClass & smoky = *new AircraftTypeClass("G3SMOKY");
	CCINIClass ini;
	ini.WriteString("G3MISL", "Missile.Custom", "yes");
	ini.WriteString("G3MISL", "Missile.PauseFrames", "12");
	ini.WriteString("G3MISL", "Missile.TiltFrames", "30");
	ini.WriteString("G3MISL", "Missile.PitchInitial", "0.25");
	ini.WriteString("G3MISL", "Missile.PitchFinal", "0.75");
	ini.WriteString("G3MISL", "Missile.TurnRate", "0.5");
	ini.WriteString("G3MISL", "Missile.RaiseRate", "7.9");
	ini.WriteString("G3MISL", "Missile.Acceleration", "1.5");
	ini.WriteString("G3MISL", "Missile.Altitude", "900");
	ini.WriteString("G3MISL", "Missile.Damage", "250");
	ini.WriteString("G3MISL", "Missile.EliteDamage", "400");
	ini.WriteString("G3MISL", "Missile.BodyLength", "60");
	ini.WriteString("G3MISL", "Missile.LazyCurve", "yes");
	ini.WriteString("G3MISL", "Missile.Warhead", "G3BOOM");
	ini.WriteString("G3MISL", "Missile.EliteWarhead", "G3BIGBOOM");
	ini.WriteString("G3MISL", "Missile.TakeOffAnim", "none");
	ini.WriteString("G3MISL", "Missile.TrailerSeparation", "5");
	ini.WriteString("G3PLANE", "Missile.TrailerSeparation", "4"); // not a custom missile: animations only
	ini.WriteString("G3SMOKY", "Missile.Custom", "yes");
	auto const read = [&]() {
		for (AircraftTypeClass * type : {&missile, &plain, &smoky}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("gamma2: no custom missile", !Library::Gamma3::Is_Custom_Missile(&missile)
		&& Library::Gamma3::Custom_Rocket(&missile) == nullptr && Library::Gamma3::Trailer_Separation(&missile, 3) == 3);

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	read();
	RocketStruct const * const rocket = Library::Gamma3::Custom_Rocket(&missile);
	Check("gamma3: a custom missile", Library::Gamma3::Is_Custom_Missile(&missile) && rocket != nullptr
		&& !Library::Gamma3::Is_Custom_Missile(&plain) && Library::Gamma3::Custom_Rocket(&plain) == nullptr);
	if (rocket != nullptr) {
		Check("gamma3: its flight values", rocket->PauseFrames == 12 && rocket->TiltFrames == 30
			&& rocket->PitchInitial == 0.25f && rocket->PitchFinal == 0.75f && rocket->TurnRate == 0.5f
			&& rocket->Acceleration == 1.5f && rocket->Altitude == 900 && rocket->LazyCurve && rocket->Type == &missile);
		Check("gamma3: damage, body, the raise rate truncated", rocket->Damage == 250 && rocket->EliteDamage == 400
			&& rocket->BodyLength == 60 && rocket->RaiseRate == 7);
	}
	RocketStruct const * const bare = Library::Gamma3::Custom_Rocket(&smoky);
	Check("gamma3: keys not given are 0 and no", bare != nullptr && bare->PauseFrames == 0 && bare->Altitude == 0
		&& bare->Damage == 0 && !bare->LazyCurve && bare->PitchFinal == 0.0f);
	WarheadTypeClass * const boom = Library::Gamma3::Missile_Warhead(&missile, false);
	WarheadTypeClass * const big = Library::Gamma3::Missile_Warhead(&missile, true);
	Check("gamma3: its warheads", boom != nullptr && big != nullptr && boom != big
		&& std::strcmp(boom->ID, "G3BOOM") == 0 && std::strcmp(big->ID, "G3BIGBOOM") == 0);
	Check("gamma3: none given, gamemd's", Library::Gamma3::Missile_Warhead(&smoky, false) == nullptr
		&& Library::Gamma3::Missile_Warhead(&plain, true) == nullptr);
	Check("gamma3: the trailer separation", Library::Gamma3::Trailer_Separation(&missile, 3) == 5
		&& Library::Gamma3::Trailer_Separation(&plain, 3) == 4 && Library::Gamma3::Trailer_Separation(&smoky, 3) == 3);

	// The animations: none makes nothing (the key given), a key not given
	// leaves gamemd's.
	int const anims = AnimClass::Array.Count;
	CoordStruct const where = Centre(3, 3, 100);
	Check("gamma3: TakeOffAnim=none, nothing", Library::Gamma3::Missile_Anim(&missile, true, where, 2, -10)
		&& AnimClass::Array.Count == anims);
	Check("gamma3: TrailerAnim not given, gamemd's", !Library::Gamma3::Missile_Anim(&missile, false, where, 0, 0)
		&& !Library::Gamma3::Missile_Anim(&smoky, true, where, 2, -10));

	Library::Clear();
	Check("gamma3: forgotten by Clear", !Library::Gamma3::Is_Custom_Missile(&missile));
}

void TestTrailer(World & world)
{
	AircraftTypeClass & missile = *new AircraftTypeClass("G3TRAILED"); // kept
	AnimTypeClass & trail = *new AnimTypeClass("G3TRAIL"); // kept
	trail.End = 10;
	trail.Rate = 1;
	CCINIClass ini;
	ini.WriteString("G3TRAILED", "Missile.TrailerAnim", "G3TRAIL");
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Techno_Type(&missile, &ini);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	CoordStruct const where = Centre(4, 4, 200);
	Check("gamma3: its trailer made", Library::Gamma3::Missile_Anim(&missile, false, where, 0, 0)
		&& AnimClass::Array.Count == anims + 1 && AnimClass::Array.Items[anims]->Type == &trail);
	DropAnims(anims, destroyed);
	(void)world;
	Library::Clear();
}

void TestRocket(World & world)
{
	AircraftTypeClass & missile = *new AircraftTypeClass("G3ROCKET"); // kept
	AircraftTypeClass & other = *new AircraftTypeClass("G3OTHER");
	CCINIClass ini;
	ini.WriteString("G3ROCKET", "Missile.Custom", "yes");
	ini.WriteString("G3ROCKET", "Missile.Altitude", "777");
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Techno_Type(&missile, &ini);
	RulesClass & rules = world.Rules;
	rules.V3Rocket = RocketStruct{};
	rules.CMisl = RocketStruct{};
	rules.DMisl = RocketStruct{};
	FakeAircraft & flier = *new FakeAircraft; // kept
	flier.Type = &missile;
	RocketLocomotionClass & loco = *new RocketLocomotionClass; // kept
	loco.Link_To_Object(&flier);
	Check("gamma3: the locomotor flies its own values", &loco.Rocket() == Library::Gamma3::Custom_Rocket(&missile)
		&& loco.Rocket().Altitude == 777);
	flier.Type = &other;
	Check("gamma3: another type, the DMisl", &loco.Rocket() == &rules.DMisl);
	Library::Clear();
	flier.Type = &missile;
	Check("outside the series, the DMisl", &loco.Rocket() == &rules.DMisl);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft types die announcing themselves to the rules
	World & world = *new World; // kept
	TestKeys();
	TestTrailer(world);
	TestRocket(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
