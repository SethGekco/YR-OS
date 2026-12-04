// EvadeClass: the record one campaign mission leaves the next. Wave 15a.

#include "evade/evadeclass.h"

#include "game/globals.h"
#include "platform/com.h"
#include "trigger/triggerimage.h"
#include "house/houseclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"

#include <cstdint>
#include <cstring>

// gamemd 0x4C60F0 EvadeClass::Instance initializer (?)
// gamemd 0x4C6130 EvadeClass::Instance exit routine (?)
// The record made afresh in line, as Reset makes it: the globals, the
// money, the timer and the stage 0, the difficulty 1. Its exit routine
// (0x4C6130) is a lone ret.
EvadeClass EvadeClass::Instance{{}, 0, 0, 1, 0}; // 0x8A38E0

// gamemd 0x4C6210 EvadeClass::Do()
void EvadeClass::Do()
{
	for (int i = 0; i < 50; ++i) {
		// The byte goes as it is (the saved flags are 0 or 1).
		ScenarioClass::Instance->SetGlobalVariable(static_cast<unsigned>(i), CarryOverGlobals[i] != 0); // 0xA8B230; 0x689670
	}

	ScenarioClass * scenario = ScenarioClass::Instance;
	double money = FPU::Chop_Multiply(static_cast<double>(CarryOverMoney), scenario->CarryOverMoney); // +0x1C78
	int const cap = scenario->CarryOverCap; // +0x1C80
	// The x87 leftover: the stack slot that held the cap as a double keeps
	// its high half, which the mission timer's +0x04 word gets below. With
	// no cap the slot is never written (uninitialized in the executable;
	// the word is left alone here).
	bool const capped = cap != -1;
	std::uint32_t capHigh = 0;
	if (capped) {
		double const limit = static_cast<double>(cap);
		std::uint64_t bits;
		std::memcpy(&bits, &limit, sizeof bits);
		capHigh = static_cast<std::uint32_t>(bits >> 32);
		// fcom: kept only when below the cap (and when unordered, a NaN).
		if (!(money < limit) && !(money != money)) {
			money = limit;
		}
	}
	int const amount = FPU::Ftol(money); // 0x7C5F00
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	player->GiveMoney(amount); // 0x4F9950
	HouseClass::CurrentPlayer->StartingCredits += amount; // +0x1DC
	HouseClass::CurrentPlayer->AssignHandicap(CarryOverDifficulty); // 0x4F6EC0

	scenario = ScenarioClass::Instance;
	if (scenario->TimerInherit && CarryOverTimer >= 1) { // +0x34AD
		scenario->MissionTimer.StartTime = Unsorted::CurrentFrame; // +0x11E8; 0xA8ED84
		if (capped) {
			scenario->MissionTimer.Clock = static_cast<int>(capHigh); // +0x11EC
		}
		scenario->MissionTimer.TimeLeft = CarryOverTimer; // +0x11F0
		// Never true after the store above unless the frame is -1.
		if (ScenarioClass::Instance->MissionTimer.StartTime == -1) {
			ScenarioClass::Instance->MissionTimer.StartTime = Unsorted::CurrentFrame;
		}
	}
	ScenarioClass::Instance->Stage = CarryOverStage; // +0x35A0
}

// gamemd 0x4C6340 EvadeClass::Save(IStream *) (?)
long EvadeClass::Save(IStream * stream) const
{
	unsigned char image[ImageSize];
	Pack_Image(image);
	return stream->Write(image, ImageSize, nullptr); // slot +0x10
}

// gamemd 0x4C6320 EvadeClass::Load(IStream *) (?)
long EvadeClass::Load(IStream * stream)
{
	// The original reads straight into the record; the image starts as the
	// record, so bytes the stream does not give stay as they were.
	unsigned char image[ImageSize];
	Pack_Image(image);
	long const result = stream->Read(image, ImageSize, nullptr); // slot +0x0C
	Unpack_Image(image);
	return result;
}

void EvadeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	std::memcpy(CarryOverGlobals, image, sizeof CarryOverGlobals);              // +0x00
	CarryOverMoney = static_cast<int>(Get32(image, 0x34));                     // +0x34
	CarryOverTimer = static_cast<int>(Get32(image, 0x38));                     // +0x38
	CarryOverDifficulty = static_cast<int>(Get32(image, 0x3C));                // +0x3C
	CarryOverStage = static_cast<short>(static_cast<unsigned short>(Get16(image, 0x40))); // +0x40
}

void EvadeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	std::memset(image, 0, ImageSize);
	std::memcpy(image, CarryOverGlobals, sizeof CarryOverGlobals);       // +0x00
	Put32(image, 0x34, static_cast<unsigned>(CarryOverMoney));          // +0x34
	Put32(image, 0x38, static_cast<unsigned>(CarryOverTimer));          // +0x38
	Put32(image, 0x3C, static_cast<unsigned>(CarryOverDifficulty));     // +0x3C
	Put16(image, 0x40, static_cast<unsigned short>(CarryOverStage));    // +0x40
}
