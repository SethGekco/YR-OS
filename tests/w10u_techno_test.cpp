// VERIFIES 0x70FC90 (TechnoClass::Deactivate)
// VERIFIES 0x70FBE0 (TechnoClass::Reactivate)
// VERIFIES 0x6F3270 (TechnoClass::GetTechnoType)
// VERIFIES 0x6F9DC0 (TechnoClass::GetOwningHouse)
// VERIFIES 0x703850 (TechnoClass::Reveal)
// VERIFIES 0x70C5B0 (TechnoClass::IsBeingWarpedOut)
// VERIFIES 0x70C620 (TechnoClass::vt_entry_2B0)
// VERIFIES 0x6F78D0 (TechnoClass::IsCloseEnoughAuto)
// VERIFIES 0x6F7930 (TechnoClass::IsCloseEnoughToAttackCoords)
// VERIFIES 0x70E1E0 (TechnoClass::IsValidWeaponIndex)
// VERIFIES 0x70F770 (TechnoClass::HurryTargetingTimer)
// VERIFIES 0x70FB50 (TechnoClass::CanEnterBunker)
// VERIFIES 0x70FE50 (TechnoClass::StopDraining)
// VERIFIES 0x710670 (TechnoClass::AddPassenger)
// VERIFIES 0x70BE50 (TechnoClass::GetWarpPhase)
// VERIFIES 0x70D150 (TechnoClass::StartTimer_B0EA80)
// VERIFIES 0x70D180 (TechnoClass::Set_843108)
// VERIFIES 0x70CC90 (TechnoClass::RadarTrackingStart)
// VERIFIES 0x70CCC0 (TechnoClass::RadarTrackingStop)
// VERIFIES 0x655560 (RadarClass::TrackObject)
// VERIFIES 0x655740 (RadarClass::UntrackObject)
// VERIFIES 0x656150 (RadarClass::sub_656150)
// Expected values by hand from the pseudocode and the disassembly; the
// random timer length against a second generator with the same seed. The
// sounds of Deactivate, Reactivate and AddPassenger are asked for with the
// voices switched off (VocClass::PlayAt then does nothing): not pinned.
#include "w10a_world.h"

#include "audio/vocclass.h"
#include "convert/colorscheme.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdlib>
#include <cstring>

using namespace W10a;

namespace
{

// A surface of a given size for the radar (Lock and Unlock are pure).
class PlainSurface : public Surface
{
public:
	PlainSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

// The radar's picture: records the pixels set (slot 9).
class Picture : public PlainSurface
{
public:
	Picture(int width, int height) : PlainSurface(width, height) {}
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		if (Count < 8) {
			Points[Count] = *point;
			Colors[Count] = color;
		}
		++Count;
		return true;
	}
	int Count = 0;
	Point2D Points[8]{};
	unsigned Colors[8]{};
};

// A techno in disguise.
struct Spy : FakeTechno
{
	bool IsDisguised() const override { return true; }
	HouseClass * GetDisguiseHouse(bool) const override { return Mask; }
	HouseClass * Mask = nullptr;
};

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

} // namespace

int main()
{
	World world;
	VocClass::VoicesEnabled = false;

	static PlainTechnoType type;
	static HouseClass house;
	static WeaponTypeClass weapon;
	static WeaponTypeClass neverUse;
	neverUse.NeverUse = true;
	type.DeactivateSound = 3;
	type.ActivateSound = 4;
	type.EnterTransportSound = 5;

	// The small slots.
	{
		FakeTechno techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		Check("GetOwningHouse: the owner field", techno.GetOwningHouse() == &house);
		Check("GetTechnoType: what the type slot answers", techno.GetTechnoType() == &type);
		techno.Reveal();
		Check("Reveal: Uncloak", techno.Uncloaks == 1);
		techno.BeingWarpedOut = true;
		Check("IsBeingWarpedOut: the flag", techno.IsBeingWarpedOut());
		techno.BeingWarpedOut = false;
		Check("IsBeingWarpedOut: clear", !techno.IsBeingWarpedOut());

		// GetWarpPhase: the id plus the truncated factor, modulo 400.
		techno.WarpFactor = 250.7f;
		CheckIs("warp phase", techno.GetWarpPhase(), (250 + techno.Fetch_ID()) % 400);
		techno.WarpFactor = 0.0f;
		CheckIs("warp phase at 0", techno.GetWarpPhase(), techno.Fetch_ID() % 400);

		// IsValidWeaponIndex.
		type.TurretCount = 0;
		type.WeaponCount = 5;
		Check("weapon index: -1, 0, 1 always", techno.IsValidWeaponIndex(-1) && techno.IsValidWeaponIndex(0)
			&& techno.IsValidWeaponIndex(1));
		Check("weapon index: not -2, not 2 without turrets", !techno.IsValidWeaponIndex(-2) && !techno.IsValidWeaponIndex(2));
		type.TurretCount = 2;
		Check("weapon index: below the count with turrets", techno.IsValidWeaponIndex(4) && !techno.IsValidWeaponIndex(5)
			&& !techno.IsValidWeaponIndex(-2));
		type.TurretCount = 0;

		// HurryTargetingTimer.
		Unsorted::CurrentFrame = 100;
		techno.TargetingTimer.StartTime = 95;
		techno.TargetingTimer.TimeLeft = 15; // 10 left: not more than 10
		techno.HurryTargetingTimer();
		Check("hurry: 10 frames left stay", techno.TargetingTimer.StartTime == 95 && techno.TargetingTimer.TimeLeft == 15);
		techno.TargetingTimer.TimeLeft = 16; // 11 left
		world.Scenario.Random = Randomizer(77u);
		Randomizer twin(77u);
		int const expected = twin.RandomRanged(4, 8);
		techno.HurryTargetingTimer();
		Check("hurry: more than 10 frames become 4 to 8 from now", techno.TargetingTimer.StartTime == 100
			&& techno.TargetingTimer.TimeLeft == expected && expected >= 4 && expected <= 8);
		techno.TargetingTimer.StartTime = -1;
		techno.TargetingTimer.TimeLeft = 50;
		Unsorted::ScenarioInit = 1;
		techno.HurryTargetingTimer();
		Check("hurry: not during scenario setup", techno.TargetingTimer.StartTime == -1 && techno.TargetingTimer.TimeLeft == 50);
		Unsorted::ScenarioInit = 0;
		techno.HurryTargetingTimer();
		Check("hurry: a stopped timer counts its whole time", techno.TargetingTimer.StartTime == 100
			&& techno.TargetingTimer.TimeLeft >= 4 && techno.TargetingTimer.TimeLeft <= 8);
		techno.TargetingTimer.StartTime = 10;
		techno.TargetingTimer.TimeLeft = 20; // run out
		techno.HurryTargetingTimer();
		Check("hurry: a timer that ran out stays", techno.TargetingTimer.StartTime == 10 && techno.TargetingTimer.TimeLeft == 20);

		// The two statics.
		TechnoClass::Timer_B0EA80 = CDTimerClass{};
		TechnoClass::StartTimer_B0EA80();
		Check("timer 0xB0EA80: 25 frames from now", TechnoClass::Timer_B0EA80.StartTime == 100
			&& TechnoClass::Timer_B0EA80.TimeLeft == 25);
		TechnoClass::Set_843108(true);
		Check("byte 0x843108 set", TechnoClass::Flag_843108);
		TechnoClass::Set_843108(false);
		Check("byte 0x843108 cleared", !TechnoClass::Flag_843108);

		// IsCloseEnoughAuto: the fake records which weapon was asked about.
		static FakeTechno target;
		type.Weapon[0].WeaponType = &weapon;
		type.Weapon[1].WeaponType = &weapon;
		techno.CloseEnough = true;
		Check("auto: the picked weapon decides", techno.IsCloseEnoughAuto(&target) && techno.LastCloseEnoughWeapon == 0
			&& techno.LastCloseEnoughTarget == &target);
		type.Weapon[1].WeaponType = &neverUse;
		techno.CloseEnough = false;
		Check("auto: a NeverUse secondary is the one asked about", !techno.IsCloseEnoughAuto(&target)
			&& techno.LastCloseEnoughWeapon == 1);
		type.Weapon[1].WeaponType = nullptr;
		techno.IsCloseEnoughAuto(&target);
		Check("auto: no secondary: the picked weapon", techno.LastCloseEnoughWeapon == 0);

		// IsCloseEnoughToAttackCoords: the cell under the position.
		CoordStruct const where{5 * 256 + 10, 6 * 256 + 20, 300};
		techno.CloseEnough = true;
		Check("coords: asked about the cell there", techno.IsCloseEnoughToAttackCoords(&where)
			&& techno.LastCloseEnoughTarget == &world.At(5, 6) && techno.LastCloseEnoughWeapon == 0);

		// CanEnterBunker.
		type.Bunkerable = true;
		type.Turret = true;
		type.SpeedType = 0;
		type.Weapon[0].WeaponType = &weapon;
		Check("bunker: a bunkerable armed turret", techno.CanEnterBunker());
		type.Bunkerable = false;
		Check("bunker: not Bunkerable", !techno.CanEnterBunker());
		type.Bunkerable = true;
		type.Turret = false;
		Check("bunker: no turret", !techno.CanEnterBunker());
		type.Turret = true;
		type.Weapon[0].WeaponType = nullptr;
		Check("bunker: unarmed", !techno.CanEnterBunker());
		type.Weapon[0].WeaponType = &weapon;
		type.SpeedType = 3;
		Check("bunker: speed type 3", !techno.CanEnterBunker());
		type.SpeedType = 0;
		// Library Alpha 2 (RockPatch 1.05): a PoweredUnit stays out.
		type.PoweredUnit = true;
		Check("bunker: a PoweredUnit", techno.CanEnterBunker());
		Library::Select(Library::Id::Alpha2);
		Check("alpha2 bunker: a PoweredUnit stays out", !techno.CanEnterBunker());
		Library::Select(Library::Id::Alpha1);
		Check("alpha1 bunker: a PoweredUnit", techno.CanEnterBunker());
		// Alpha 3 (RockPatch 1.06) let it in again.
		Library::Select(Library::Id::Alpha3);
		Check("alpha3 bunker: a PoweredUnit again", techno.CanEnterBunker());
		Library::Clear();
		type.PoweredUnit = false;

		// StopDraining.
		static HouseClass victimHouse;
		FakeTechno victim;
		victim.Owner = &victimHouse;
		victim.DrainingMe = &techno;
		victimHouse.RecheckPower = false;
		FakeAnim drain;
		techno.DrainAnim = &drain;
		techno.DrainTarget = &victim;
		techno.StopDraining();
		Check("drain: the animation told to go and forgotten", drain.UnInits == 1 && techno.DrainAnim == nullptr);
		Check("drain: the victim freed, its owner rechecks power", victim.DrainingMe == nullptr && techno.DrainTarget == nullptr
			&& victimHouse.RecheckPower);
		techno.StopDraining();
		Check("drain: nothing left to do", drain.UnInits == 1);
		victim.Owner = nullptr;
		victim.DrainingMe = &techno;
		techno.DrainTarget = &victim;
		techno.StopDraining();
		Check("drain: an ownerless victim", victim.DrainingMe == nullptr && techno.DrainTarget == nullptr);

		// vt_entry_2B0: flat ground covers nothing.
		techno.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		Check("covered: not on flat ground", !techno.TechnoClass::vt_entry_2B0());
		for (int y = 6; y < 9; ++y) {
			for (int x = 6; x < 9; ++x) {
				world.At(x, y).Level = 8;
			}
		}
		CellStruct covering;
		world.Tactical.GetCoveringCell(&covering, &techno.Location);
		Check("covered: the fixture's high ground covers the cell", !(covering.X == 5 && covering.Y == 5));
		Check("covered: by high ground toward the viewer", techno.TechnoClass::vt_entry_2B0());
		TacticalClass::Instance = nullptr;
		Check("covered: no view, no", !techno.TechnoClass::vt_entry_2B0());
		TacticalClass::Instance = &world.Tactical;
		world.Reset();
	}

	// AddPassenger and the bunker's parasite test need a foot.
	{
		FakeFoot carrier;
		carrier.TypePtr = &type;
		FakeFoot rider;
		carrier.AddPassenger(&rider);
		Check("passenger: joins", carrier.Passengers.NumPassengers == 1 && carrier.Passengers.FirstPassenger == &rider);
		carrier.Passengers.NumPassengers = 0;
		carrier.Passengers.FirstPassenger = nullptr;
		rider.NextObject = nullptr;

		type.Bunkerable = true;
		type.Turret = true;
		type.Weapon[0].WeaponType = &weapon;
		Check("bunker: a foot without a parasite", carrier.CanEnterBunker());
		carrier.ParasiteEatingMe = &rider;
		Check("bunker: not with a parasite inside", !carrier.CanEnterBunker());
		carrier.ParasiteEatingMe = nullptr;
	}

	// Deactivate / Reactivate.
	{
		FakeTechno techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		techno.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		techno.IsSelected = false;
		techno.Deactivate();
		Check("deactivate: switched off, sent to guard", techno.Deactivated && techno.CurrentMission == Mission::Guard);
		techno.Deactivate();
		Check("deactivate twice: stays off", techno.Deactivated);
		techno.Reactivate();
		Check("reactivate: on again", !techno.Deactivated);

		// A foot's locomotor loses and regains its power.
		FakeFoot foot;
		foot.TypePtr = &type;
		foot.Owner = &house;
		foot.Location = techno.Location;
		FakeLocomotion engine;
		engine.Powered = true;
		foot.Locomotor = &engine;
		foot.Deactivate();
		Check("deactivate a foot: the locomotor loses power", foot.Deactivated && !engine.Powered);
		foot.Reactivate();
		Check("reactivate a foot: and gets it back", !foot.Deactivated && engine.Powered);
		foot.Locomotor = nullptr;
		foot.Deactivate();
		Check("deactivate a foot without a locomotor", foot.Deactivated);
		foot.Reactivate();
		Check("reactivate a foot without a locomotor", !foot.Deactivated);

		// Tethered to the building under it: left alone.
		FakeBuilding dock;
		dock.InLimbo = false;
		Game::IsActive = true;
		world.At(5, 5).FirstObject = &dock;
		techno.IsTether = true;
		techno.RadioLinks.Items[0] = &dock;
		techno.CurrentMission = Mission::Move;
		techno.Deactivated = false;
		techno.Deactivate();
		Check("deactivate: a unit docked on its building stays as it is", !techno.Deactivated
			&& techno.CurrentMission == Mission::Move);
		world.At(5, 5).FirstObject = nullptr;
		techno.Deactivate();
		Check("deactivate: tethered, but the building is not under it", techno.Deactivated
			&& techno.RadioLinks.Items[0] == &dock);
		// LIBRARY Delta6 (Phobos 0.5's fix): the link to the building is
		// broken (gamemd keeps it).
		techno.Deactivated = false;
		Library::Select(Library::Id::Delta6);
		techno.Deactivate();
		Library::Clear();
		Check("deactivate, delta6: the building's link broken", techno.Deactivated && techno.RadioLinks.Items[0] == nullptr);
		techno.RadioLinks.Items[0] = &dock;
		world.At(5, 5).FirstObject = &dock;
		techno.Deactivated = false;
		Library::Select(Library::Id::Delta6);
		techno.Deactivate();
		Library::Clear();
		Check("deactivate, delta6: docked on it, kept", !techno.Deactivated && techno.RadioLinks.Items[0] == &dock);
		world.At(5, 5).FirstObject = nullptr;
		techno.Deactivated = false;
		techno.RadioLinks.Items[0] = nullptr;
		techno.Deactivate();
		Check("deactivate: tethered without a link", techno.Deactivated);
		techno.IsTether = false;
		Game::IsActive = false;
	}

	// The radar's tracked objects.
	{
		RadarClass & radar = RadarClass::Instance;
		PlainSurface picture(100, 80);
		static unsigned char bits[100 * 80 / 8 + 1];
		static DynamicVectorClass<RadarClass::TrackedObject> buckets[256];
		RadarClass::TrackTable table;
		table.Buckets = buckets;
		static HouseClass player;
		HouseClass::CurrentPlayer = &player;
		auto Bucket = [&](int x, int y) -> DynamicVectorClass<RadarClass::TrackedObject> & { return buckets[(x - y * 5) & 0xFF]; };

		FakeTechno a, b, c;
		a.Owner = &house;
		b.Owner = &player;
		c.Owner = &house;
		a.RadarPosition = Point2D{10, 20};
		b.RadarPosition = Point2D{10, 20};
		c.RadarPosition = Point2D{10, 20};

		// Without the surface or the table only the flag changes.
		radar.unknown_121C = nullptr;
		radar.unknown_1258 = nullptr;
		a.RadarTrackingStart();
		Check("track: flagged even before the radar is set up", a.IsRadarTracked && Bucket(10, 20).Count == 0);
		a.RadarTrackingStop();
		Check("untrack: flag cleared", !a.IsRadarTracked);

		radar.unknown_121C = &picture;
		radar.unknown_1274 = bits;
		radar.unknown_1258 = &table;
		radar.unknown_bool_14D9 = false;
		radar.unknown_points_125C.Count = 0;
		a.RadarTrackingStart();
		DynamicVectorClass<RadarClass::TrackedObject> & bucket = Bucket(10, 20);
		Check("track: listed under its pixel's bucket", a.IsRadarTracked && bucket.Count == 1 && bucket.Items[0].Object == &a
			&& bucket.Items[0].Position.X == 10 && bucket.Items[0].Position.Y == 20 && bucket.Items[0].Object2 == &a);
		Check("track: the pixel refreshed, the radar flagged", radar.unknown_bool_14D9
			&& (bits[(20 * 100 + 10) >> 3] & (1 << ((20 * 100 + 10) & 7))) != 0);
		a.RadarTrackingStart();
		Check("track: not twice", bucket.Count == 1);
		b.RadarTrackingStart();
		Check("track: the player's own object goes in front", bucket.Count == 2 && bucket.Items[0].Object == &b
			&& bucket.Items[1].Object == &a);
		c.RadarTrackingStart();
		Check("track: another house's at the end", bucket.Count == 3 && bucket.Items[2].Object == &c
			&& bucket.Items[1].Object == &a);

		// A pixel outside the picture is held inside it and written back.
		FakeTechno far;
		far.Owner = &house;
		far.RadarPosition = Point2D{150, -5};
		far.RadarTrackingStart();
		Check("track: held inside the picture", far.RadarPosition.X == 99 && far.RadarPosition.Y == 0
			&& Bucket(99, 0).Count == 1 && Bucket(99, 0).Items[0].Object == &far);
		FakeTechno building(AbstractType::Building);
		building.Owner = &house;
		building.RadarPosition = Point2D{-3, 500};
		building.RadarTrackingStart();
		Check("track: a building outside the picture is not shown, its position kept", building.IsRadarTracked
			&& building.RadarPosition.X == -3 && building.RadarPosition.Y == 500 && Bucket(0, 79).Count == 0);

		// RadarTrackingStop.
		radar.unknown_bool_14D9 = false;
		a.RadarTrackingStop();
		Check("untrack: the entry leaves, the others close up", !a.IsRadarTracked && bucket.Count == 2
			&& bucket.Items[0].Object == &b && bucket.Items[1].Object == &c && radar.unknown_bool_14D9);
		radar.unknown_bool_14D9 = false;
		a.RadarTrackingStop();
		Check("untrack: nothing listed, nothing flagged", bucket.Count == 2 && !radar.unknown_bool_14D9);
		b.RadarTrackingStop();
		c.RadarTrackingStop();
		far.RadarTrackingStop();
		Check("untrack: all gone", bucket.Count == 0 && Bucket(99, 0).Count == 0);

		// sub_656150: every tracked pixel is drawn afresh in a scheme's
		// main shade.
		{
			Picture drawn(100, 80);
			radar.unknown_121C = &drawn;
			// Three schemes; only the two fields the drawing reads of
			// their palette objects exist (raw storage).
			alignas(LightConvertClass) static unsigned char raw[3][sizeof(LightConvertClass)];
			static unsigned short words[3][8];
			static unsigned char bytes8[8];
			ColorScheme houseScheme, playerScheme, grey;
			ColorScheme * const schemes[3] = {&houseScheme, &playerScheme, &grey};
			for (int i = 0; i < 3; ++i) {
				LightConvertClass * const convert = reinterpret_cast<LightConvertClass *>(raw[i]);
				convert->BytesPerPixel = 2;
				convert->PaletteData = words[i];
				schemes[i]->LightConvert = convert;
			}
			houseScheme.MainShadeIndex = 3;
			words[0][3] = 0x1111;
			playerScheme.MainShadeIndex = 5;
			words[1][5] = 0x2222;
			grey.MainShadeIndex = 1;
			words[2][1] = 0x3333;
			grey.ID = static_cast<char *>(std::malloc(10));
			std::strcpy(grey.ID, "LightGrey");
			// Named, as every scheme of the game is (the executable hands
			// each listed name to _stricmp).
			houseScheme.ID = static_cast<char *>(std::malloc(6));
			std::strcpy(houseScheme.ID, "House");
			playerScheme.ID = static_cast<char *>(std::malloc(7));
			std::strcpy(playerScheme.ID, "Player");
			house.ColorSchemeIndex = houseScheme.ArrayIndex - 1;
			player.ColorSchemeIndex = playerScheme.ArrayIndex - 1;

			Spy masked, unmasked;
			masked.Owner = &house;
			masked.Mask = &player;
			unmasked.Owner = &house;
			a.RadarPosition = Point2D{10, 20};
			b.RadarPosition = Point2D{10, 20};
			c.RadarPosition = Point2D{30, 40};
			masked.RadarPosition = Point2D{50, 60};
			unmasked.RadarPosition = Point2D{70, 10};
			a.RadarTrackingStart();
			b.RadarTrackingStart(); // the player's: in front of a on the same pixel
			c.RadarTrackingStart();
			masked.RadarTrackingStart();
			unmasked.RadarTrackingStart();
			std::memset(bits, 0xFF, sizeof bits);
			radar.sub_656150();
			auto Drawn = [&](int x, int y) -> long long {
				for (int i = 0; i < drawn.Count && i < 8; ++i) {
					if (drawn.Points[i].X == x && drawn.Points[i].Y == y) {
						return drawn.Colors[i];
					}
				}
				return -1;
			};
			CheckIs("redraw: one pixel for each tracked position", drawn.Count, 4);
			CheckIs("redraw: the first listed object's scheme wins a shared pixel", Drawn(10, 20), 0x2222);
			CheckIs("redraw: the owner's scheme", Drawn(30, 40), 0x1111);
			CheckIs("redraw: a disguise shows the disguise house's scheme", Drawn(50, 60), 0x2222);
			CheckIs("redraw: a disguise without a house shows LightGrey", Drawn(70, 10), 0x3333);
			int marked = 0;
			for (unsigned char byte : bits) {
				for (int bit = 0; bit < 8; ++bit) {
					marked += (byte >> bit) & 1;
				}
			}
			CheckIs("redraw: the bits are cleared, then one set for each pixel drawn", marked, 4);

			// One byte a pixel.
			reinterpret_cast<LightConvertClass *>(raw[0])->BytesPerPixel = 1;
			reinterpret_cast<LightConvertClass *>(raw[0])->PaletteData = bytes8;
			bytes8[3] = 0x44;
			drawn.Count = 0;
			radar.sub_656150();
			CheckIs("redraw: a byte from an 8-bit palette", Drawn(30, 40), 0x44);

			a.RadarTrackingStop();
			b.RadarTrackingStop();
			c.RadarTrackingStop();
			masked.RadarTrackingStop();
			unmasked.RadarTrackingStop();
			for (ColorScheme * scheme : schemes) {
				scheme->LightConvert = nullptr; // not the schemes' to delete
			}
			house.ColorSchemeIndex = 0;
			player.ColorSchemeIndex = 0;
		}

		radar.unknown_121C = nullptr;
		radar.unknown_1274 = nullptr;
		radar.unknown_1258 = nullptr;
		radar.unknown_points_125C.Count = 0;
		radar.unknown_bool_14D9 = false;
		HouseClass::CurrentPlayer = nullptr;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
