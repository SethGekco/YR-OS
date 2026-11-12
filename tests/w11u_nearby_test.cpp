// VERIFIES 0x703590 (TechnoClass::NearbyLocation)
// Expected values worked out by hand from the disassembly: the search
// starts at the cell under the object's coordinates (or under `near`'s),
// each lepton coordinate divided by 256; a Winged type (speed type 4) is
// searched as Track (1); the zone is the one MapClass::GetMovementZoneType
// gives the start cell for the type's movement zone, none (-1) when the
// type has no movement zone. The places come from MapClass::NearByLocation
// (pinned by w10m_base_test, which worked out the ring order and the frame
// pick the second check relies on).
#include "w10a_world.h"

#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void FreeAll()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
}

void TestNearby()
{
	world.Reset();
	FreeAll();
	Unsorted::CurrentFrame = 100;

	// Speed type 2 walks the world's clear ground (w10a_world.h).
	static UnitTypeClass type;
	type.SpeedType = 2;
	type.MovementZone = -1;
	FakeTechno techno;
	techno.TypePtr = &type;
	techno.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 255, 0};

	// A free start is the answer; the buffer is answered.
	CellStruct result{-1, -1};
	CellStruct * const answered = techno.NearbyLocation(&result, nullptr);
	Check("nearby: answers its buffer", answered == &result);
	Check("nearby: the free cell under the techno", Same(result, 7, 7));

	// A blocked start: frame 100 picks the fifth cell of ring 1.
	world.At(7, 7).OccupationFlags = 1;
	techno.NearbyLocation(&result, nullptr);
	Check("nearby: around the techno's blocked cell", Same(result, 8, 6));
	world.At(7, 7).OccupationFlags = 0;

	// Near another object: the cell under its coordinates.
	FakeObject other;
	other.Location = CoordStruct{10 * 256 + 5, 3 * 256 + 255, 0};
	techno.NearbyLocation(&result, &other);
	Check("nearby: the free cell under the other object", Same(result, 10, 3));

	// Winged (4) is searched as Track (1): clear ground open to Track only
	// finds the start, open to Winged only finds nothing (the zero cell).
	GroundType::Data & clear = GroundType::Array[static_cast<int>(LandType::Clear)];
	float const savedTrack = clear.Cost[1];
	float const savedWinged = clear.Cost[4];
	type.SpeedType = 4;
	clear.Cost[1] = 1.0f;
	clear.Cost[4] = 0.0f;
	techno.NearbyLocation(&result, nullptr);
	Check("nearby: Winged searches as Track", Same(result, 7, 7));
	clear.Cost[1] = 0.0f;
	clear.Cost[4] = 1.0f;
	techno.NearbyLocation(&result, nullptr);
	Check("nearby: Winged ground alone finds nothing", Same(result, 0, 0));
	clear.Cost[1] = savedTrack;
	clear.Cost[4] = savedWinged;
	type.SpeedType = 2;

	// A movement zone: the zone of the start cell for it, with OnBridge
	// as the bridge flag and as the search's `alt`.
	type.MovementZone = static_cast<int>(MovementZone::Normal);
	world.At(7, 7).OccupationFlags = 1;
	for (bool onBridge : {false, true}) {
		techno.OnBridge = onBridge;
		CellStruct const start{7, 7};
		int const zone = MapClass::Instance.GetMovementZoneType(start, MovementZone::Normal, onBridge);
		CellStruct expected{-1, -1};
		MapClass::Instance.NearByLocation(expected, start, 2, zone, MovementZone::Normal, onBridge, 1, 1, false, false,
			false, true, CellStruct{0, 0}, false, false);
		techno.NearbyLocation(&result, nullptr);
		Check(onBridge ? "nearby: the start cell's zone, on a bridge" : "nearby: the start cell's zone",
			result.X == expected.X && result.Y == expected.Y);
	}
	techno.OnBridge = false;
	world.At(7, 7).OccupationFlags = 0;
	type.MovementZone = -1;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;

	TestNearby();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
