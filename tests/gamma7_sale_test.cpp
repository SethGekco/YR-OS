// Library Gamma 7 (Ares 0.A): fixes. A re-deployable building being sold
// takes no pack-up destination and puts its crew out once; the detail
// reduction's minimum frame rate in proportion to the game speed's own
// rate (Detail::GetMinFrameRate); AirportBound aircraft under BuildLimit=
// (HouseClass::IsAtBuildLimit). The Archive event's, the survivors' and
// the unplaced vehicle's hooks are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W12n;

namespace {

void TestSale()
{
	UnitTypeClass & mcv = *new UnitTypeClass("G7SMCV");         // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("G7SYARD"); // kept
	yard.UndeploysInto = &mcv;
	FakeBuilding conyard;
	conyard.Type = &yard;
	conyard.QueuedMission = Mission::Selling;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: a sale may be packed up", !Library::Gamma7::Sale_Kept(&conyard));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: a sale kept", Library::Gamma7::Sale_Kept(&conyard));
	FakeBuilding there;
	conyard.ArchiveTarget = &there;
	Check("gamma7: a pack-up may move on", !Library::Gamma7::Sale_Kept(&conyard));
	conyard.ArchiveTarget = nullptr;
	conyard.QueuedMission = Mission::None;
	conyard.CurrentMission = Mission::Guard;
	Check("gamma7: not being sold", !Library::Gamma7::Sale_Kept(&conyard));

	conyard.CurrentMission = Mission::Selling;
	conyard.MissionStatus = 1;
	Check("gamma7: the crew not out yet", !Library::Gamma7::Crew_Out(&conyard));
	conyard.MissionStatus = 2;
	Check("gamma7: the crew out", Library::Gamma7::Crew_Out(&conyard));
	conyard.ArchiveTarget = &there;
	Check("gamma7: a pack-up puts out none", !Library::Gamma7::Crew_Out(&conyard));
	conyard.ArchiveTarget = nullptr;
	Library::Clear();
	Check("gamma6: survivors again", !Library::Gamma7::Crew_Out(&conyard));
	conyard.CurrentMission = Mission::None;
	conyard.MissionStatus = 0;
	Retire(conyard);
	Retire(there);
}

void TestSpeed()
{
	unsigned const minimum = Detail::MinFrameRate;
	unsigned const buffer = Detail::BufferZoneWidth;
	int const speed = GameOptionsClass::Instance.GameSpeed;
	int const mode = SessionClass::Instance.GameMode;
	Detail::MinFrameRate = 15;
	Detail::BufferZoneWidth = 6;
	GameOptionsClass::Instance.GameSpeed = 6; // 10 frames a second
	SessionClass::Instance.GameMode = 5;
	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 9;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	CheckIs("gamma6: 9 under 15, reduced", Detail::GetMinFrameRate(), 21);
	Check("gamma6: reduced", FPSCounter::ReducedEffects);
	FPSCounter::ReducedEffects = false;

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	CheckIs("gamma7: a sixth of 15 at 10 frames", Detail::GetMinFrameRate(), 2);
	Check("gamma7: 9 enough", !FPSCounter::ReducedEffects);
	FPSCounter::CurrentFrameRate = 1;
	CheckIs("gamma7: 1 too few", Detail::GetMinFrameRate(), 3);
	Check("gamma7: reduced", FPSCounter::ReducedEffects);
	FPSCounter::CurrentFrameRate = 3;
	CheckIs("gamma7: back over the buffer zone", Detail::GetMinFrameRate(), 2);
	Check("gamma7: full again", !FPSCounter::ReducedEffects);
	GameOptionsClass::Instance.GameSpeed = 1; // 60 frames
	FPSCounter::CurrentFrameRate = 9;
	CheckIs("gamma7: the fastest speed, gamemd's", Detail::GetMinFrameRate(), 21);
	Library::Clear();

	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 0;
	Detail::MinFrameRate = minimum;
	Detail::BufferZoneWidth = buffer;
	GameOptionsClass::Instance.GameSpeed = speed;
	SessionClass::Instance.GameMode = mode;
}

void TestAirport()
{
	AircraftTypeClass & jet = *new AircraftTypeClass("G7SJET"); // kept
	jet.AirportBound = true;
	jet.BuildLimit = 1;
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->AirportDocks = 4;
	house->OwnedAircraftTypes.Increment(jet.GetArrayIndex());
	// The docked aircraft: this one alone (the world's rules may list a
	// type with no array index).
	AircraftTypeClass * pads[1] = {&jet};
	LentArray<AircraftTypeClass *> lent(RulesClass::Instance->PadAircraft, pads, 1);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: the docks only", !house->IsAtBuildLimit(&jet));
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: BuildLimit= too", house->IsAtBuildLimit(&jet));
	jet.BuildLimit = 2;
	Check("gamma7: under it", !house->IsAtBuildLimit(&jet));
	Library::Clear();
	house->OwnedAircraftTypes.Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestSale();
	TestSpeed();
	TestAirport();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
