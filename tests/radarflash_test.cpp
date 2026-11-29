// VERIFIES 0x6562D0 (RadarClass::RefreshCrd)
// VERIFIES 0x70CCF0 (TechnoClass::RadarTrackingFlash)
// VERIFIES 0x7091D0 (TechnoClass::CanPassiveAcquireTargets)
// Expected values by hand from the pseudocode and the disassembly: pixel
// (x, y) of a surface `w` wide is bit (w * y + x) & 7 of byte
// (w * y + x) >> 3.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "radar/radarclass.h"
#include "session/sessionclass.h"
#include "temporal/temporalclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface of a given size that counts how often its size is asked.
class SizedSurface : public Surface
{
public:
	SizedSurface(int width, int height) : Width(width), Height(height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetWidth() const override { ++WidthAsked; return Width; }
	int GetHeight() const override { ++HeightAsked; return Height; }

	int Width;
	int Height;
	mutable int WidthAsked = 0;
	mutable int HeightAsked = 0;
};

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the test.
class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// A techno whose slot 204 answer can be chosen.
class EngineerTechno : public FakeTechno
{
public:
	bool IsEngineer() const override { return Engineer; }
	bool Engineer = false;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	// RefreshCrd on a 10 x 4 radar.
	{
		RadarClass radar;
		Point2D point{3, 2};
		radar.RefreshCrd(&point);
		Check("no surface: nothing queued", radar.unknown_points_125C.Count == 0 && !radar.unknown_bool_14D9);

		SizedSurface surface(10, 4);
		unsigned char bits[5];
		std::memset(bits, 0, sizeof(bits));
		radar.unknown_121C = &surface;
		radar.RefreshCrd(&point);
		Check("no bit array: nothing queued", radar.unknown_points_125C.Count == 0 && !radar.unknown_bool_14D9);
		radar.unknown_1274 = bits;

		// (3, 2): index 10 * 2 + 3 = 23, byte 2, bit 7.
		surface.WidthAsked = 0;
		surface.HeightAsked = 0;
		radar.RefreshCrd(&point);
		Check("bit 23 set", bits[0] == 0 && bits[1] == 0 && bits[2] == 0x80 && bits[3] == 0 && bits[4] == 0);
		Check("point queued", radar.unknown_points_125C.Count == 1
		    && radar.unknown_points_125C.Items[0].X == 3 && radar.unknown_points_125C.Items[0].Y == 2);
		Check("radar flagged", radar.unknown_bool_14D9);
		Check("width asked twice, height once", surface.WidthAsked == 2 && surface.HeightAsked == 1);

		// The same pixel again: already queued, the flag is not raised.
		radar.unknown_bool_14D9 = false;
		radar.RefreshCrd(&point);
		Check("queued once per pixel", radar.unknown_points_125C.Count == 1 && !radar.unknown_bool_14D9);

		// (0, 0): index 0; (9, 3): index 39, byte 4, bit 7.
		point = Point2D{0, 0};
		radar.RefreshCrd(&point);
		point = Point2D{9, 3};
		radar.RefreshCrd(&point);
		Check("corners set", bits[0] == 0x01 && bits[4] == 0x80 && radar.unknown_points_125C.Count == 3);
		Check("corner queued last", radar.unknown_points_125C.Items[2].X == 9 && radar.unknown_points_125C.Items[2].Y == 3);

		// Outside the surface on each side.
		unsigned char before[5];
		std::memcpy(before, bits, sizeof(bits));
		radar.unknown_bool_14D9 = false;
		Point2D const outside[] = {{-1, 1}, {10, 1}, {1, -1}, {1, 4}};
		for (Point2D const & out : outside) {
			radar.RefreshCrd(&out);
		}
		Check("points off the radar are ignored", std::memcmp(before, bits, sizeof(bits)) == 0
		    && radar.unknown_points_125C.Count == 3 && !radar.unknown_bool_14D9);

		// A negative X answers before the surface is asked; a negative Y
		// after the width, before the height.
		surface.WidthAsked = 0;
		surface.HeightAsked = 0;
		radar.RefreshCrd(&outside[0]);
		Check("negative X asks nothing", surface.WidthAsked == 0 && surface.HeightAsked == 0);
		radar.RefreshCrd(&outside[2]);
		Check("negative Y asks the width only", surface.WidthAsked == 1 && surface.HeightAsked == 0);

		// A vector that cannot grow drops the point; the bit and the flag
		// are set all the same.
		radar.unknown_points_125C.CapacityIncrement = 0;
		int const capacity = radar.unknown_points_125C.Capacity;
		radar.unknown_points_125C.Count = capacity;
		point = Point2D{5, 1}; // index 15: byte 1, bit 7
		radar.RefreshCrd(&point);
		Check("full vector drops the point", radar.unknown_points_125C.Count == capacity && bits[1] == 0x80
		    && radar.unknown_bool_14D9);
		radar.unknown_points_125C.Count = 3;
		// The destructor frees the pictures (FreePictures 0x655A90): the
		// stack surface and bits are not the radar's to free.
		radar.unknown_121C = nullptr;
		radar.unknown_1274 = nullptr;
	}

	// RadarTrackingFlash: the Map object's radar gets the object's radar
	// pixel.
	{
		SizedSurface surface(8, 8);
		unsigned char bits[8];
		std::memset(bits, 0, sizeof(bits));
		RadarClass::Instance.unknown_121C = &surface;
		RadarClass::Instance.unknown_1274 = bits;
		int const queuedBefore = RadarClass::Instance.unknown_points_125C.Count;

		FakeTechno techno;
		techno.RadarPosition = Point2D{4, 6}; // index 52: byte 6, bit 4
		techno.TechnoClass::RadarTrackingFlash();
		Check("flash marks the object's pixel", bits[6] == 0x10);
		Check("flash queues the object's pixel", RadarClass::Instance.unknown_points_125C.Count == queuedBefore + 1
		    && RadarClass::Instance.unknown_points_125C.Items[queuedBefore].X == 4
		    && RadarClass::Instance.unknown_points_125C.Items[queuedBefore].Y == 6);
		Check("the fake's own slot was not involved", techno.RadarFlashes == 0);

		RadarClass::Instance.unknown_points_125C.Count = queuedBefore;
		RadarClass::Instance.unknown_121C = nullptr;
		RadarClass::Instance.unknown_1274 = nullptr;
		RadarClass::Instance.unknown_bool_14D9 = false;
	}

	// CanPassiveAcquireTargets.
	{
		int const savedMode = SessionClass::Instance.GameMode;
		static PlainTechnoType type;
		static WeaponTypeClass gun;
		static HouseClass house;
		EngineerTechno techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		type.Weapon[0].WeaponType = &gun;
		type.CanPassiveAquire = true;
		house.IsHumanPlayer = false;
		house.IsInPlayerControl = false;
		SessionClass::Instance.GameMode = 1;

		Check("armed type with CanPassiveAquire", techno.CanPassiveAcquireTargets());

		type.CanPassiveAquire = false;
		Check("type without CanPassiveAquire", !techno.CanPassiveAcquireTargets());
		type.CanPassiveAquire = true;

		type.Weapon[0].WeaponType = nullptr;
		Check("unarmed", !techno.CanPassiveAcquireTargets());
		type.Weapon[0].WeaponType = &gun;

		FakeTechno master;
		techno.SlaveOwner = &master;
		Check("a slave", !techno.CanPassiveAcquireTargets());
		techno.SlaveOwner = nullptr;

		{
			TemporalClass temporal;
			techno.TemporalImUsing = &temporal;
			temporal.Target = &master;
			Check("warping something out", !techno.CanPassiveAcquireTargets());
			temporal.Target = nullptr;
			Check("idle temporal weapon", techno.CanPassiveAcquireTargets());
			techno.TemporalImUsing = nullptr;
		}

		// An engineer only when a human controls the house.
		techno.Engineer = true;
		Check("computer's engineer", techno.CanPassiveAcquireTargets());
		house.IsHumanPlayer = true;
		Check("human's engineer", !techno.CanPassiveAcquireTargets());
		techno.Engineer = false;
		Check("human's soldier", techno.CanPassiveAcquireTargets());
		house.IsHumanPlayer = false;

		// A mind controller with every slot used.
		{
			CaptureManagerClass manager;
			manager.MaxControlNodes = 1;
			manager.InfiniteMindControl = false;
			techno.CaptureManager = &manager;
			Check("controller with a free slot", techno.CanPassiveAcquireTargets());
			manager.MaxControlNodes = 0;
			Check("controller with no free slot", !techno.CanPassiveAcquireTargets());
			manager.InfiniteMindControl = true;
			Check("unlimited controller", techno.CanPassiveAcquireTargets());
			techno.CaptureManager = nullptr;
		}

		// A building that can be garrisoned acquires only with someone
		// inside.
		{
			static BuildingTypeClass bunker;
			FakeBuilding building;
			building.Type = &bunker;
			bunker.CanPassiveAquire = true;
			bunker.Weapon[0].WeaponType = &gun;
			bunker.CanBeOccupied = false;
			Check("armed building", building.CanPassiveAcquireTargets());
			bunker.CanBeOccupied = true;
			Check("empty garrison", !building.CanPassiveAcquireTargets());
			building.Occupants.AddItem(reinterpret_cast<InfantryClass *>(&techno));
			Check("occupied garrison", building.CanPassiveAcquireTargets());
			building.Occupants.Count = 0;
			bunker.Weapon[0].WeaponType = nullptr;
		}

		SessionClass::Instance.GameMode = savedMode;
		type.Weapon[0].WeaponType = nullptr;
		type.CanPassiveAquire = false;
	}

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
