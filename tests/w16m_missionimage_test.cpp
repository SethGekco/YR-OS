// MissionClass's part of the save image (+0xAC .. +0xD3), wave 16b,
// middle range. Not a function of the executable (the image convention of
// AbstractClass::Pack_Image), so no VERIFIES. Expected bytes by hand from
// the field offsets.
#include "fakes.h"

#include "trigger/triggerimage.h"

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

struct Sized : FakeMission
{
	int Bytes = 0xD4;
	int Size() const override { return Bytes; }
};

void TestImage()
{
	Sized mission;
	mission.CurrentMission = Mission::Guard;
	mission.SuspendedMission = Mission::Attack;
	mission.QueuedMission = Mission::Move;
	mission.unknown_bool_B8 = true;
	mission.MissionStatus = 3;
	mission.CurrentMissionStartTime = 1234;
	mission.MissionAccumulateTime = -7;
	mission.UpdateTimer.StartTime = 50;
	mission.UpdateTimer.Clock = 0x11223344;
	mission.UpdateTimer.TimeLeft = 90;

	unsigned char image[0xD4] = {};
	mission.Pack_Image(image);
	using TriggerImage::Get32;
	Check("pack: the missions", Get32(image, 0xAC) == static_cast<unsigned>(Mission::Guard)
		&& Get32(image, 0xB0) == static_cast<unsigned>(Mission::Attack)
		&& Get32(image, 0xB4) == static_cast<unsigned>(Mission::Move));
	Check("pack: the bool as one byte", image[0xB8] == 1 && image[0xB9] == 0 && image[0xBA] == 0 && image[0xBB] == 0);
	Check("pack: status and times", Get32(image, 0xBC) == 3 && Get32(image, 0xC0) == 1234
		&& Get32(image, 0xC4) == 0xFFFFFFF9u);
	Check("pack: the timer's three words", Get32(image, 0xC8) == 50 && Get32(image, 0xCC) == 0x11223344u
		&& Get32(image, 0xD0) == 90);

	Sized back;
	back.Unpack_Image(image);
	Check("unpack: the fields", back.CurrentMission == Mission::Guard && back.SuspendedMission == Mission::Attack
		&& back.QueuedMission == Mission::Move && back.unknown_bool_B8 && back.MissionStatus == 3
		&& back.CurrentMissionStartTime == 1234 && back.MissionAccumulateTime == -7
		&& back.UpdateTimer.StartTime == 50 && back.UpdateTimer.Clock == 0x11223344
		&& back.UpdateTimer.TimeLeft == 90);

	// A class too small for the mission part: only ObjectClass's.
	Sized small;
	small.Bytes = 0xAC;
	small.CurrentMission = Mission::Hunt;
	unsigned char shortImage[0xD4] = {};
	small.Pack_Image(shortImage);
	Check("small: nothing past ObjectClass's part", Get32(shortImage, 0xAC) == 0);
	Sized smallBack;
	smallBack.Bytes = 0xAC;
	smallBack.CurrentMission = Mission::Sleep;
	smallBack.Unpack_Image(image);
	Check("small: nothing taken", smallBack.CurrentMission == Mission::Sleep);
}

} // namespace

int main()
{
	TestImage();
	if (failures == 0) {
		std::printf("all passed\n");
		return 0;
	}
	std::printf("%d failure(s)\n", failures);
	return 1;
}
