// Library Beta 4 to Beta 6 (NPatch Extended on SE and AE, NPSE 2.0): their
// choosing and series, and NPExt's first keys: the cloak sounds (14), the
// cyclic gattling (6), the prism delays by rank (7), TurretROT= (25) and
// the experience rules (2, 5, 22: passengers, mind control, spawned
// aircraft and their carrier). The hooks (TechnoClass::Cloak and Uncloak,
// GattlingRateUp, BuildingClass::FireLaser, UnitClass's constructor,
// RegisterDestruction) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/beta3.h"
#include "library/beta4.h"
#include "library/library.h"
#include "spawn/spawnmanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestChoosing()
{
	Library::Clear();
	Library::Select(Library::Id::Beta4);
	Check("beta4: series 4, SE's, not AE's", Library::Beta_Series() == 4 && Library::Alpha_Series() == 8
		&& Library::Beta2::In_Series() && !Library::Beta3::In_Series() && Library::Beta4::In_Series()
		&& Library::Beta4::Line() && !Library::Beta4::NPSE2());
	Library::Select(Library::Id::Beta5);
	Check("beta5: AE's and NPExt's", Library::Beta_Series() == 5 && Library::Beta2::In_Series()
		&& Library::Beta3::In_Series() && Library::Beta4::In_Series() && Library::Beta4::Line());
	Library::Select(Library::Id::Beta6);
	Check("beta6: SE's, NPExt's restated only", Library::Beta_Series() == 6 && Library::Beta2::In_Series()
		&& !Library::Beta3::In_Series() && !Library::Beta4::In_Series() && Library::Beta4::Line()
		&& Library::Beta4::NPSE2());
	Library::Select(Library::Id::Beta3);
	Check("beta3: not NPExt", Library::Beta3::In_Series() && !Library::Beta4::Line());
	Check("named", Library::Find("Beta4") == Library::Id::Beta4 && Library::Find("Beta5") == Library::Id::Beta5
		&& Library::Find("Beta6") == Library::Id::Beta6 && std::strcmp(Library::Name(Library::Id::Beta6), "Beta6") == 0);
	Library::Clear();
	Check("cleared: none", Library::Beta_Series() == 0 && !Library::Beta4::Line());
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	world.Rules.VeteranRatio = 3.0;
	world.Rules.VeteranCap = 2.0;
	TestChoosing();

	static HouseTypeClass redType;
	HouseClass & red = *new HouseClass; // kept
	red.Type = &redType;
	int const started = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("B4CLOAK");   // kept
	new VocClass("B4DECLOAK"); // kept
	new VocClass("B4GENERAL"); // kept
	int const cloak = VocClass::FindIndex("B4CLOAK");
	int const decloak = VocClass::FindIndex("B4DECLOAK");
	int const general = VocClass::FindIndex("B4GENERAL");
	Check("the sounds have names", cloak >= 0 && decloak >= 0 && general >= 0);

	UnitTypeClass & tankType = *new UnitTypeClass("B4TANK");     // kept
	UnitTypeClass & plainType = *new UnitTypeClass("B4PLAIN");   // kept
	UnitTypeClass & ifvType = *new UnitTypeClass("B4IFV");       // kept
	UnitTypeClass & carrierType = *new UnitTypeClass("B4CARRY"); // kept
	AircraftTypeClass & jetType = *new AircraftTypeClass("B4JET"); // kept
	UnitTypeClass & preyType = *new UnitTypeClass("B4PREY");     // kept
	BuildingTypeClass & prismType = *new BuildingTypeClass("B4PRISM"); // kept
	for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&tankType), static_cast<TechnoTypeClass *>(&ifvType),
			static_cast<TechnoTypeClass *>(&carrierType), static_cast<TechnoTypeClass *>(&jetType)}) {
		type->Trainable = true;
		type->Cost = 1000;
	}
	plainType.Cost = 1000;
	plainType.Trainable = false; // gamemd's default is yes
	preyType.Cost = 600;
	tankType.IsGattling = true;
	plainType.IsGattling = true;
	ifvType.OpenTopped = true;

	CCINIClass rules;
	rules.WriteString("AudioVisual", "DecloakSound", "B4GENERAL");
	rules.WriteString("General", "PrismSupportDelayVeteran", "30");
	rules.WriteString("General", "PrismSupportDelayElite", "15");
	rules.WriteString("General", "MindControllerGainExperienceRatio", "25%");
	rules.WriteString("B4TANK", "CloakSound", "B4CLOAK");
	rules.WriteString("B4TANK", "DecloakSound", "B4DECLOAK");
	rules.WriteString("B4TANK", "IsCyclicGattling", "yes");
	rules.WriteString("B4PLAIN", "IsCyclicGattling", "no");
	rules.WriteString("B4TANK", "TurretROT", "12");
	rules.WriteString("B4IFV", "TrainPassengers", "yes");
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		Library::Read_General(&rules);
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&tankType), static_cast<TechnoTypeClass *>(&plainType),
				static_cast<TechnoTypeClass *>(&ifvType), static_cast<TechnoTypeClass *>(&carrierType),
				static_cast<TechnoTypeClass *>(&jetType), static_cast<TechnoTypeClass *>(&prismType)}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};

	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &red;
	FakeUnit plain;
	plain.Type = &plainType;
	plain.Owner = &red;
	FakeBuilding prism;
	prism.Type = &prismType;
	prism.Owner = &red;

	// Not chosen: gamemd's.
	Library::Clear();
	read();
	Check("unchosen: the sounds given", Library::Beta4::Cloak_Sound(&tank, true, 7) == 7
		&& Library::Beta4::Cloak_Sound(&tank, false, 7) == 7);
	Check("unchosen: no cycle, no turret rate", !Library::Beta4::Cyclic_Gattling(&tankType)
		&& Library::Beta4::Turret_ROT(&tankType, 5) == 5);
	prism.Veterancy = VeterancyStruct(2.0f);
	Check("unchosen: the rules' delay", Library::Beta4::Prism_Support_Delay(&prism, 45) == 45);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		bool const npext = id != Library::Id::Beta6;
		Check("cloak: the type's", Library::Beta4::Cloak_Sound(&tank, true, 7) == cloak);
		Check("decloak: the type's", Library::Beta4::Cloak_Sound(&tank, false, 7) == decloak);
		Check("decloak: the general one", Library::Beta4::Cloak_Sound(&plain, false, 7) == general);
		Check("cloak: none given, the rules'", Library::Beta4::Cloak_Sound(&plain, true, 7) == 7);
		Check("gattling: cycles", Library::Beta4::Cyclic_Gattling(&tankType) && !Library::Beta4::Cyclic_Gattling(&plainType));
		Check("turret: NPExt's only", Library::Beta4::Turret_ROT(&tankType, 5) == (npext ? 12 : 5)
			&& Library::Beta4::Turret_ROT(&plainType, 5) == 5);
		prism.Veterancy = VeterancyStruct(0.0f);
		Check("prism: a rookie, the rules'", Library::Beta4::Prism_Support_Delay(&prism, 45) == 45);
		prism.Veterancy = VeterancyStruct(1.0f);
		Check("prism: veteran", Library::Beta4::Prism_Support_Delay(&prism, 45) == 30);
		prism.Veterancy = VeterancyStruct(2.0f);
		Check("prism: elite", Library::Beta4::Prism_Support_Delay(&prism, 45) == 15);
	}
	CCINIClass empty; // Beta 6 still chosen, its keys read
	Library::Read_General(&empty);
	Check("a later read without the key keeps it", Library::Beta4::Cloak_Sound(&plain, false, 7) == general);
	rules.WriteString("AudioVisual", "DecloakSound", "");
	CCINIClass fresh;
	CCINIClass::INI_Rules = &fresh;
	Library::Read_General(&fresh);
	Check("a new rules file starts again", Library::Beta4::Cloak_Sound(&plain, false, 7) == 7);
	CCINIClass::INI_Rules = &rules;
	rules.WriteString("AudioVisual", "DecloakSound", "B4GENERAL");

	// Experience.
	Library::Clear();
	Library::Select(Library::Id::Beta4);
	read();
	FakeUnit prey;
	prey.Type = &preyType;
	prey.Owner = &red;
	auto expect = [](float from, int share) {
		VeterancyStruct value(from);
		value.Add(1000, share);
		return value.Veterancy;
	};

	// 5: mind control, 25% to the controller.
	FakeUnit controller;
	controller.Type = &tankType;
	controller.Owner = &red;
	FakeUnit puppet;
	puppet.Type = &tankType;
	puppet.Owner = &red;
	puppet.MindControlledBy = &controller;
	Check("mind control: shared here", Library::Beta4::Share_Experience(&prey, &puppet, 600));
	Check("mind control: a quarter to the controller", controller.Veterancy.Veterancy == expect(0.0f, 150));
	Check("mind control: the rest to the unit", puppet.Veterancy.Veterancy == expect(0.0f, 450));
	FakeUnit dull;
	dull.Type = &plainType;
	dull.Owner = &red;
	dull.MindControlledBy = &controller;
	float const before = controller.Veterancy.Veterancy;
	Check("mind control: an untrainable unit, nobody", Library::Beta4::Share_Experience(&prey, &dull, 600)
		&& controller.Veterancy.Veterancy == before);
	puppet.MindControlledBy = nullptr;

	// 2: passengers.
	FakeUnit ifv;
	ifv.Type = &ifvType;
	ifv.Owner = &red;
	FakeUnit rider;
	rider.Type = &tankType;
	rider.Owner = &red;
	rider.Transporter = &ifv;
	rider.InOpenToppedTransport = true;
	Check("passenger: shared here", Library::Beta4::Share_Experience(&prey, &rider, 600));
	Check("passenger: his own", rider.Veterancy.Veterancy == expect(0.0f, 600) && ifv.Veterancy.Veterancy == 0.0f);
	rider.Veterancy = VeterancyStruct(2.0f);
	Library::Beta4::Share_Experience(&prey, &rider, 600);
	Check("passenger: elite, to the vehicle", ifv.Veterancy.Veterancy == expect(0.0f, 600)
		&& rider.Veterancy.Veterancy == 2.0f);
	rider.Transporter = &tank; // no TrainPassengers=
	Check("passenger: another vehicle, gamemd's", !Library::Beta4::Share_Experience(&prey, &rider, 600));
	rider.Transporter = nullptr;
	rider.InOpenToppedTransport = false;

	// 22: a carrier's aircraft.
	FakeUnit carrier;
	carrier.Type = &carrierType;
	carrier.Owner = &red;
	FakeAircraft jet;
	jet.Type = &jetType;
	jet.Owner = &red;
	jet.SpawnOwner = &carrier;
	Check("spawn: shared here", Library::Beta4::Share_Experience(&prey, &jet, 600));
	Check("spawn: both gain", jet.Veterancy.Veterancy == expect(0.0f, 600)
		&& carrier.Veterancy.Veterancy == expect(0.0f, 600));
	SpawnManagerClass * const manager = new SpawnManagerClass(&carrier, &jetType, 0, 0, 0);
	SpawnControl * const node = new SpawnControl;
	node->Unit = &jet;
	manager->SpawnedNodes.AddItem(node);
	carrier.SpawnManager = manager;
	jet.Veterancy = VeterancyStruct(0.5f);
	carrier.Veterancy = VeterancyStruct(1.0f);
	Library::Beta4::Promote_Spawns(&carrier);
	Check("promoted carrier: its aircraft veteran", jet.Veterancy.IsVeteran());
	carrier.Veterancy = VeterancyStruct(2.0f);
	Library::Beta4::Promote_Spawns(&carrier);
	Check("elite carrier: its aircraft elite", jet.Veterancy.IsElite());
	Library::Clear();
	Library::Select(Library::Id::Beta6);
	read();
	jet.Veterancy = VeterancyStruct(0.0f);
	Check("beta6: no carrier sharing", !Library::Beta4::Share_Experience(&prey, &jet, 600));
	Library::Beta4::Promote_Spawns(&carrier);
	Check("beta6: no promotion", jet.Veterancy.Veterancy == 0.0f);
	carrier.SpawnManager = nullptr;
	manager->SpawnedNodes.Clear();
	delete node;
	delete manager;

	Library::Clear();
	Check("unchosen: gamemd's sharing", !Library::Beta4::Share_Experience(&prey, &puppet, 600));
	CCINIClass::INI_Rules = savedRules;
	AudioController::SystemStarted = started;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
