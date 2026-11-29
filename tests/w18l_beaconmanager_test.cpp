// BeaconManagerClass: drawing the beacons on the battlefield and the radar
// (wave 18, lower range). The beacons are drawn by the converted
// BeaconClass::Draw (0x430250) and BeaconClass::DrawRadar (0x430650),
// separately verified in w17a_beacon_test; here they are read back as that
// test does: a beacon with text drawn on the battlefield fills one black box
// on the page of tests/w15a_textspy.h (the shapes are null and draw
// nothing), and a beacon drawn on the radar at a shown frame queues the
// twelve pixels of its 4 x 3 box. Expected values by hand from the
// disassembly; the frame test is the game frame modulo the period (8)
// below the static instance's frame count plus one (3).
// VERIFIES 0x430AC0
// VERIFIES 0x431700
// VERIFIES 0x431800
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "w15a_textspy.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The radar of w17a_beacon_test: a 64 x 64 picture at (100, 50).
unsigned char Queued[64 * 64 / 8] = {};

void ResetRadar(Surface * picture)
{
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_121C = picture;
	radar.unknown_1274 = Queued;
	std::memset(Queued, 0, sizeof Queued);
	radar.unknown_points_125C.Clear();
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	radar.unknown_rect_149C = RectangleStruct{100, 50, 64, 64};
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
}

int Queue()
{
	return RadarClass::Instance.unknown_points_125C.Count;
}

// Houses 2 (the player), 3 (an ally both ways) and 4 (no ally).
HouseClass * houses[8] = {};

void MakeHouses()
{
	// One colour scheme for all (the box's outline reads the house's).
	ColorScheme * const scheme = new ColorScheme; // never deleted
	scheme->BaseColor = ColorStruct{40, 200, 220};
	int const schemeIndex = ColorScheme::Array.FindItemIndex(scheme);
	for (int i = 2; i <= 4; ++i) {
		houses[i] = new HouseClass; // kept: the executable's houses live on
		houses[i]->ArrayIndex = i;
		houses[i]->ColorSchemeIndex = schemeIndex;
	}
	houses[2]->Allies = 1u << 3;
	houses[3]->Allies = 1u << 2;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 8;
	HouseClass::CurrentPlayer = houses[2];
	SessionClass::Instance.GameMode = 0;
}

// Radar pixels (10, 30) and (20, 40): a pixel already queued is not
// queued again, so the two beacons seen stand apart.
CoordStruct const Spot{5120, 2560, 0};
CoordStruct const Elsewhere{7680, 2560, 0};

// Beacons (placed in a campaign: nobody told) for the player (2), the ally
// (3) and the other house (4).
void PlaceThree()
{
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.PlaceBeacon(2, Spot, -1);
	manager.PlaceBeacon(3, Elsewhere, 2);
	manager.PlaceBeacon(4, Spot, -1);
}

void TestDrawRadar()
{
	BSurface picture(64, 64);
	BSurface screen(8, 8);
	RectangleStruct const bounds{0, 0, 8, 8};
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.RadarBeaconSize = Point2D{4, 3};
	manager.RadarBeaconFrameCount = 2;
	manager.RadarBeaconAnimPeriod = 8;
	ResetRadar(&picture);

	// Nothing allocated: nothing, whatever the slots hold.
	PlaceThree();
	manager.AllocatedCount = 0;
	Unsorted::CurrentFrame = 9; // 1 mod 8: shown
	manager.DrawRadar(&screen, bounds);
	Check("radar: none counted, nothing", Queue() == 0);
	Check("radar shown: none counted, false", !manager.IsRadarBeaconShown());
	manager.AllocatedCount = 3;

	// Frame 1: the player's and the ally's (seen), not the other house's.
	manager.DrawRadar(&screen, bounds);
	Check("radar: frame 1, two beacons drawn", Queue() == 24);
	Check("radar shown: frame 1", manager.IsRadarBeaconShown());
	// Frame 2 (10 mod 8, below 2 + 1): still shown.
	ResetRadar(&picture);
	Unsorted::CurrentFrame = 10;
	manager.DrawRadar(&screen, bounds);
	Check("radar: frame 2, two beacons drawn", Queue() == 24);
	Check("radar shown: frame 2", manager.IsRadarBeaconShown());
	// Frame 3 (11 mod 8): not shown, nothing drawn (not even a clear).
	ResetRadar(&picture);
	Unsorted::CurrentFrame = 11;
	manager.DrawRadar(&screen, bounds);
	Check("radar: frame 3, nothing", Queue() == 0);
	Check("radar shown: frame 3, false", !manager.IsRadarBeaconShown());
	// The frame count is the static instance's (this test's manager is it).
	manager.RadarBeaconFrameCount = 3;
	Check("radar shown: frame 3 with four frames", manager.IsRadarBeaconShown());
	manager.RadarBeaconFrameCount = 2;

	// Only the other house's beacon left: not seen, nothing shown.
	ResetRadar(&picture);
	Unsorted::CurrentFrame = 9;
	manager.DeleteBeacon(2, 0);
	manager.DeleteBeacon(3, 2);
	ResetRadar(&picture);
	Check("radar shown: only an unseen beacon, false", manager.AllocatedCount == 1 && !manager.IsRadarBeaconShown());
	manager.DrawRadar(&screen, bounds);
	Check("radar: only an unseen beacon, nothing", Queue() == 0);
	// A defeated ally's beacon: not seen.
	manager.PlaceBeacon(3, Spot, -1);
	houses[3]->Defeated = true;
	Check("radar shown: a defeated ally's, false", !manager.IsRadarBeaconShown());
	houses[3]->Defeated = false;
	Check("radar shown: the ally's again", manager.IsRadarBeaconShown());

	// No period (the art not loaded): the executable divides by zero;
	// nothing only under FIX BeaconManagerNoRadarPeriod.
	if constexpr (Fixes::Enabled) {
		manager.RadarBeaconAnimPeriod = 0;
		ResetRadar(&picture);
		manager.DrawRadar(&screen, bounds);
		Check("radar: no period, nothing", Queue() == 0);
		Check("radar shown: no period, false", !manager.IsRadarBeaconShown());
		manager.RadarBeaconAnimPeriod = 8;
	}

	// Leave nothing behind.
	manager.DeleteAllBeacons(3);
	manager.DeleteAllBeacons(4);
	ResetRadar(nullptr);
	RadarClass::Instance.unknown_1274 = nullptr;
}

void TestDraw()
{
	W15aText::Font font;
	static TacticalClass view;
	view.view_bound = RectangleStruct{0, 0, 640, 400};
	view.TacticalPos = Point2D{0, 0};
	TacticalClass::Instance = &view;
	Point2D first;
	view.CoordsToClient(&Spot, &first);
	view.TacticalPos = Point2D{first.X - 100, first.Y - 50};
	MessageListClass::Instance.IsEdit = false;

	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.BeaconFrameCount = 4;
	ResetRadar(nullptr);
	PlaceThree();
	for (int house = 2; house <= 4; ++house) {
		for (BeaconClass * beacon : manager.Beacons[house]) {
			if (beacon != nullptr) {
				beacon->SetText(u"abc");
			}
		}
	}
	RectangleStruct const bounds{0, 0, 320, 200};

	W15aText::Page page(320, 200);
	manager.Draw(&page, bounds);
	Check("draw: the player's and the ally's", page.Fills.size() == 2);

	page.Fills.clear();
	manager.AllocatedCount = 0;
	manager.Draw(&page, bounds);
	Check("draw: none counted, nothing", page.Fills.empty());
	manager.AllocatedCount = 3;

	page.Fills.clear();
	houses[3]->Defeated = true;
	manager.Draw(&page, bounds);
	Check("draw: a defeated ally's not drawn", page.Fills.size() == 1);
	houses[3]->Defeated = false;

	for (int house = 2; house <= 4; ++house) {
		manager.DeleteAllBeacons(house);
	}
	TacticalClass::Instance = nullptr;
	// The map's destructor frees the radar's pictures at exit
	// (FreePictures 0x655A90): Queued is not the radar's to free.
	RadarClass::Instance.unknown_1274 = nullptr;
}

} // namespace

int main()
{
	MakeHouses();
	TestDrawRadar();
	TestDraw();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_beaconmanager: all passed\n");
	return 0;
}
