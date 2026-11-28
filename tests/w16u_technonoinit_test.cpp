// TechnoClass's loading (no-init) constructor (wave 16b, upper range), run
// by its qualified name over a vehicle whose words stand for a loaded
// image. Expected values by hand from the disassembly of 0x6F4300. Also
// the save image of RadioClass's and TechnoClass's fields (not game
// functions: Pack_Image / Unpack_Image), offsets from the header.
// VERIFIES 0x6F4300
#include "fakes.h"

#include "runtime/fixes.h"
#include "game/globals.h"
#include "techno/technoclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The words a loaded image may hold where the constructor writes.
void Scribble(TechnoClass & techno, int * held)
{
	techno.AirstrikeTimer = CDTimerClass{};
	techno.AirstrikeTimer.StartTime = 5;
	techno.AirstrikeTimer.Clock = 0x1234;
	techno.AirstrikeTimer.TimeLeft = 60;
	techno.AirstrikeTintTimer.StartTime = 6;
	techno.AirstrikeTintTimer.TimeLeft = 70;
	techno.CloakProgress.Value = 4;
	techno.CloakProgress.HasChanged = true;
	techno.CloakProgress.Timer.StartTime = 7;
	techno.CloakProgress.Timer.TimeLeft = 80;
	techno.CloakProgress.Rate = 9;
	techno.CloakProgress.Step = 3;
	for (RecoilData * recoil : {&techno.TurretRecoil, &techno.BarrelRecoil}) {
		recoil->Travel = 11;
		recoil->CompressFrames = 12;
		recoil->RecoverFrames = 13;
		recoil->HoldFrames = 14;
		recoil->TravelPerFrame = 1.5f;
		recoil->TravelSoFar = 2.5f;
		recoil->State = RecoilData::Holding;
		recoil->TravelFramesLeft = 15;
	}
	// A list's words from the image (an allocation the saving game had):
	// forgotten, not freed.
	techno.CurrentTargets.Items = reinterpret_cast<AbstractClass **>(held);
	techno.CurrentTargets.Capacity = 4;
	techno.CurrentTargets.Count = 2;
	techno.CurrentTargets.IsAllocated = true;
	techno.CurrentTargets.CapacityIncrement = 3;
	techno.AttackedTargets.Count = 1;
	techno.AttackedTargets.Items = reinterpret_cast<AbstractClass **>(held);
	techno.AttackedTargets.Capacity = 1;
	techno.CurrentTargetThreatValues.Items = held;
	techno.CurrentTargetThreatValues.Capacity = 2;
	techno.CurrentTargetThreatValues.Count = 2;
	techno.QueuedVoiceSoundController.Event = reinterpret_cast<AudioEventTag *>(held);
	techno.QueuedVoiceSoundController.Stamp = 99;
	techno.QueuedVoiceSoundController.Unused = 41;
	techno.TurretRotateSoundController.Stamp = 98;
	techno.QueuedVoiceIndex = 3;
	techno.unknown_4F4 = 4;
	techno.IsTurretRotateSoundPlaying = 1;
	techno.IsGattlingSoundPlaying = true;
	techno.CloakState = 2;
	techno.Group = 6;
}

int Listed(TechnoClass * techno)
{
	int n = 0;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		n += TechnoClass::Array.Items[i] == techno ? 1 : 0;
	}
	return n;
}

} // namespace

int main()
{
	int held[4] = {};
	Unsorted::CurrentFrame = 500;
	FakeUnit * const unit = new FakeUnit; // never freed: its lists point at `held`
	Check("the constructor lists it", Listed(unit) == 1);
	int const count = TechnoClass::Array.Count;
	Scribble(*unit, held);
	unit->TechnoClass::ConstructNoInit();
	Check("air strike timers started now, nothing left, the clock word kept",
		unit->AirstrikeTimer.StartTime == 500 && unit->AirstrikeTimer.TimeLeft == 0
		&& unit->AirstrikeTimer.Clock == 0x1234 && unit->AirstrikeTintTimer.StartTime == 500
		&& unit->AirstrikeTintTimer.TimeLeft == 0);
	Check("the cloak stage: 0, unchanged, started now, rate 0, step 1", unit->CloakProgress.Value == 0
		&& !unit->CloakProgress.HasChanged && unit->CloakProgress.Timer.StartTime == 500
		&& unit->CloakProgress.Timer.TimeLeft == 0 && unit->CloakProgress.Rate == 0 && unit->CloakProgress.Step == 1);
	bool recoils = true;
	for (RecoilData const * recoil : {&unit->TurretRecoil, &unit->BarrelRecoil}) {
		recoils = recoils && recoil->Travel == 2 && recoil->CompressFrames == 1 && recoil->RecoverFrames == 1
			&& recoil->HoldFrames == 1 && recoil->TravelSoFar == 0.0f && recoil->State == RecoilData::Inactive
			&& recoil->TravelPerFrame == 1.5f && recoil->TravelFramesLeft == 15;
	}
	Check("both recoils reset, per-frame travel and frames left kept", recoils);
	auto fresh = [](auto const & list) {
		return list.Items == nullptr && list.Capacity == 0 && list.IsInitialized && !list.IsAllocated
			&& list.CapacityIncrement == 10 && list.Count == 0;
	};
	Check("the three lists constructed anew", fresh(unit->CurrentTargetThreatValues) && fresh(unit->CurrentTargets)
		&& fresh(unit->AttackedTargets));
	Check("the sound handles made again, the last word kept", unit->QueuedVoiceSoundController.Event == nullptr
		&& unit->QueuedVoiceSoundController.Stamp == 0 && unit->QueuedVoiceSoundController.Unused == 41
		&& unit->TurretRotateSoundController.Stamp == 0);
	Check("the queued voice words -1", unit->QueuedVoiceIndex == 0xFFFFFFFFu && unit->unknown_4F4 == 0xFFFFFFFFu);
	Check("the handles' flags and the other fields untouched", unit->IsTurretRotateSoundPlaying == 1
		&& unit->IsGattlingSoundPlaying && unit->CloakState == 2 && unit->Group == 6);
	Check("listed already: not added again", Listed(unit) == 1 && TechnoClass::Array.Count == count);

	// Not listed (a loaded object): appended at the end.
	TechnoClass::Array.RemoveItem(TechnoClass::Array.FindItemIndex(unit));
	Unsorted::CurrentFrame = 640;
	unit->TechnoClass::ConstructNoInit();
	Check("not listed: appended once", Listed(unit) == 1 && TechnoClass::Array.Count == count
		&& TechnoClass::Array.Items[count - 1] == unit);
	Check("the frame read again", unit->AirstrikeTimer.StartTime == 640 && unit->CloakProgress.Timer.StartTime == 640);

	// A full vector that cannot grow (storage not its own) leaves it out.
	TechnoClass::Array.RemoveItem(TechnoClass::Array.FindItemIndex(unit));
	TechnoClass ** const savedItems = TechnoClass::Array.Items;
	int const savedCapacity = TechnoClass::Array.Capacity;
	int const savedCount = TechnoClass::Array.Count;
	bool const savedAllocated = TechnoClass::Array.IsAllocated;
	TechnoClass * one[1] = {nullptr};
	TechnoClass::Array.Items = one;
	TechnoClass::Array.Capacity = 1;
	TechnoClass::Array.Count = 1;
	TechnoClass::Array.IsAllocated = false;
	unit->TechnoClass::ConstructNoInit();
	Check("a full vector it cannot grow: left out", TechnoClass::Array.Count == 1 && one[0] == nullptr);
	TechnoClass::Array.Items = savedItems;
	TechnoClass::Array.Capacity = savedCapacity;
	TechnoClass::Array.Count = savedCount;
	TechnoClass::Array.IsAllocated = savedAllocated;
	unit->TechnoClass::ConstructNoInit();
	Check("listed again", Listed(unit) == 1);

	// The image: RadioClass's and TechnoClass's words at their offsets.
	FakeUnit * const source = new FakeUnit; // never freed
	source->LastCommands[1] = 7;                         // +0xD8
	source->Flashing.DurationRemaining = 12;             // +0xF0
	source->Flashing.FlashingNow = true;                 // +0xF4
	source->Transporter = reinterpret_cast<TechnoClass *>(0x1100); // +0x11C
	source->Veterancy.Veterancy = 1.5f;                  // +0x150
	source->ArmorMultiplier = 0.75;                      // +0x158
	source->IronCurtainTimer.StartTime = 9;              // +0x18C
	source->IronCurtainTimer.TimeLeft = 33;              // +0x194
	source->RadarPosition = Point2D{3, -4};              // +0x208
	source->CloakProgress.Step = 6;                      // +0x23C
	source->LastSightCoords = CoordStruct{1, 2, -3};     // +0x254
	source->Tiberium.Tiberiums[2] = 2.5f;                // +0x344
	source->UnloadTimer.Rate1 = 4.0;                     // +0x350
	source->UnloadTimer.State2 = true;                   // +0x369
	source->PrimaryFacing.ROT.Raw = 0x1234;              // +0x39C
	source->unknown_short_3C8 = -2;                      // +0x3C8
	source->SightIncrease = -3;                          // +0x420
	source->BarrelRecoil.TravelFramesLeft = 5;           // +0x414
	source->CurrentTargets.Count = 0;
	source->IsTurretRotateSoundPlaying = 1;              // +0x49C
	source->FiringRadBeam = reinterpret_cast<RadBeam *>(0x5100); // +0x510
	source->DisguisedAsHouse = reinterpret_cast<HouseClass *>(0x5C00); // +0x51C
	std::vector<unsigned char> image(static_cast<std::size_t>(source->Size()), 0);
	source->Pack_Image(image.data());
	auto word = [&image](int at) {
		unsigned value = 0;
		std::memcpy(&value, &image[static_cast<std::size_t>(at)], 4);
		return value;
	};
	float const half = 1.5f;
	unsigned halfBits = 0;
	std::memcpy(&halfBits, &half, 4);
	Check("image: the words at their offsets", word(0xD8) == 7 && word(0xF0) == 12 && image[0xF4] == 1
		&& word(0x11C) == 0x1100 && word(0x150) == halfBits && word(0x18C) == 9 && word(0x194) == 33
		&& word(0x208) == 3 && word(0x20C) == 0xFFFFFFFCu && word(0x23C) == 6 && word(0x25C) == 0xFFFFFFFDu
		&& image[0x369] == 1 && (word(0x39C) & 0xFFFF) == 0x1234 && (word(0x3C8) & 0xFFFF) == 0xFFFE
		&& image[0x420] == 0xFD && word(0x414) == 5 && word(0x49C) == 1 && word(0x510) == 0x5100
		&& word(0x51C) == 0x5C00);
	bool handles = true;
	for (int at = 0x488; at < 0x49C; ++at) {
		handles = handles && image[static_cast<std::size_t>(at)] == 0;
	}
	Check("image: the sound handle and the vtable words zero", handles && word(0x440) == 0 && word(0x458) == 0
		&& word(0x470) == 0 && word(0x0) == 0);
	FakeUnit * const loaded = new FakeUnit; // never freed
	loaded->FiringRadBeam = reinterpret_cast<RadBeam *>(0x77);
	loaded->CurrentTargets.CapacityIncrement = 4;
	loaded->Unpack_Image(image.data());
	Check("image: taken back", loaded->LastCommands[1] == 7 && loaded->Flashing.DurationRemaining == 12
		&& loaded->Flashing.FlashingNow && loaded->Transporter == source->Transporter
		&& loaded->Veterancy.Veterancy == 1.5f && loaded->ArmorMultiplier == 0.75
		&& loaded->IronCurtainTimer.TimeLeft == 33 && loaded->RadarPosition.Y == -4 && loaded->CloakProgress.Step == 6
		&& loaded->LastSightCoords.Z == -3 && loaded->Tiberium.Tiberiums[2] == 2.5f && loaded->UnloadTimer.Rate1 == 4.0
		&& loaded->UnloadTimer.State2 && loaded->PrimaryFacing.ROT.Raw == 0x1234 && loaded->unknown_short_3C8 == -2
		&& loaded->SightIncrease == -3 && loaded->BarrelRecoil.TravelFramesLeft == 5
		&& loaded->DisguisedAsHouse == source->DisguisedAsHouse);
	if constexpr (Fixes::Enabled) {
		Check("image: the lists not taken back, the beam null (FIX LoadStaleRadBeam)", loaded->CurrentTargets.CapacityIncrement == 4
			&& loaded->FiringRadBeam == nullptr);
	} else {
		Check("image: the lists not taken back, the beam's stale word taken back", loaded->CurrentTargets.CapacityIncrement == 4
			&& loaded->FiringRadBeam == source->FiringRadBeam);
	}
	source->Transporter = nullptr;
	source->FiringRadBeam = nullptr;
	source->DisguisedAsHouse = nullptr;
	loaded->Transporter = nullptr;
	loaded->DisguisedAsHouse = nullptr;

	if (failures == 0) {
		std::printf("w16u_technonoinit_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
