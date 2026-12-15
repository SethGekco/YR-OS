// Library Delta 4 (Phobos 0.4): game speed and the countdowns' seconds
// (docs/LIBRARIES.md "Delta 4", Phobos' "Real time timers", "Custom game
// speed" and the campaign default game speed); delta4.h.
//
// Game speed numbers as the page counts them (GS0 slowest to GS6
// fastest) are 6 less the options' GameSpeed; the main loop's frame
// timer runs GameSpeed ticks of 1/60 s (GS4: 2 ticks, 30 frames a
// second; GS6: none).
//
// RA2MD.INI [Phobos] CampaignDefaultGameSpeed= (4): the speed a campaign
// is held at without -SPEEDCONTROL (gamemd: GameSpeed 2, GS4; the main
// loop sets it each frame, as SessionClass::Resume does). Outside 0 to 6
// it is clamped.
//
// rules [General] CustomGS= (no) with CustomGSN.ChangeInterval= (-1, off),
// CustomGSN.ChangeDelay= and CustomGSN.DefaultDelay= (both N) for N 0 to
// 6: in a single-player game (a campaign or a skirmish) at speed GSN, a
// frame whose number is a multiple of ChangeInterval waits as ChangeDelay's
// speed does, the others as DefaultDelay's (delays clamped to 0 to 6).
//
// RA2MD.INI [Phobos] RealTimeTimers= (no), RealTimeTimers.Adaptive= (no):
// TacticalClass's countdowns (the mission timer, the superweapons' and the
// blackouts') show their frames over the frame rate the game is paced at
// (60 ticks a second over GameSpeed; a network game's requested rate)
// instead of 15; adaptive (and always at the unlimited speed and with a
// custom speed) over the frames counted in the last second, the paced
// rate until one is counted.

#include "library/delta4.h"

#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "session/sessionclass.h"

#include <cstdio>

namespace Library {
namespace Delta4 {

namespace {

struct CustomSpeed {
	int Interval; // CustomGSN.ChangeInterval=
	int Change;   // CustomGSN.ChangeDelay=
	int Normal;   // CustomGSN.DefaultDelay=
};

bool realTimeTimers = false;   // RealTimeTimers=
bool realTimeAdaptive = false; // RealTimeTimers.Adaptive=
int campaignSpeed = 4;         // CampaignDefaultGameSpeed=
bool customSpeeds = false;     // CustomGS=
CustomSpeed customs[7] = {{-1, 0, 0}, {-1, 1, 1}, {-1, 2, 2}, {-1, 3, 3}, {-1, 4, 4}, {-1, 5, 5}, {-1, 6, 6}};

int Clamp_Speed(int number)
{
	return number < 0 ? 0 : number > 6 ? 6 : number;
}

bool Single_Player()
{
	int const mode = SessionClass::Instance.GameMode;
	return mode == 0 || mode == 5;
}

// The custom speed in force at the options' GameSpeed `speed`, or null.
CustomSpeed const * Custom_At(int speed)
{
	if (!In_Series() || !customSpeeds || !Single_Player()) {
		return nullptr;
	}
	int const number = 6 - speed;
	if (number < 0 || number > 6 || customs[number].Interval < 1) {
		return nullptr;
	}
	return &customs[number];
}

} // namespace

void Read_Speed_Options()
{
	realTimeTimers = CCINIClass::INI_RA2MD.ReadBool("Phobos", "RealTimeTimers", false);
	realTimeAdaptive = CCINIClass::INI_RA2MD.ReadBool("Phobos", "RealTimeTimers.Adaptive", false);
	campaignSpeed = Clamp_Speed(CCINIClass::INI_RA2MD.ReadInteger("Phobos", "CampaignDefaultGameSpeed", 4));
}

void Read_Speed_Rules(CCINIClass * ini)
{
	if (!In_Series()) {
		return;
	}
	Read_Speed_Options();
	if (ini == nullptr) {
		return;
	}
	customSpeeds = ini->ReadBool("General", "CustomGS", customSpeeds);
	for (int number = 0; number < 7; ++number) {
		char key[40];
		CustomSpeed & custom = customs[number];
		std::snprintf(key, sizeof(key), "CustomGS%d.ChangeInterval", number);
		custom.Interval = ini->ReadInteger("General", key, custom.Interval);
		std::snprintf(key, sizeof(key), "CustomGS%d.ChangeDelay", number);
		custom.Change = Clamp_Speed(ini->ReadInteger("General", key, custom.Change));
		std::snprintf(key, sizeof(key), "CustomGS%d.DefaultDelay", number);
		custom.Normal = Clamp_Speed(ini->ReadInteger("General", key, custom.Normal));
	}
}

void Reset_Speed()
{
	realTimeTimers = false;
	realTimeAdaptive = false;
	campaignSpeed = 4;
	customSpeeds = false;
	for (int number = 0; number < 7; ++number) {
		customs[number] = CustomSpeed{-1, number, number};
	}
}

int Campaign_Speed()
{
	return In_Series() ? 6 - campaignSpeed : 2;
}

int Frame_Ticks(int speed)
{
	CustomSpeed const * const custom = Custom_At(speed);
	if (custom == nullptr) {
		return speed;
	}
	int const delay = Unsorted::CurrentFrame % custom->Interval == 0 ? custom->Change : custom->Normal;
	return 6 - delay;
}

int Timer_Seconds(int frames)
{
	if (!In_Series() || !realTimeTimers) {
		return frames / 15;
	}
	// The rate the main loop paces the game at: a network game's
	// requested rate (2 ticks, 30, without one), else 60 ticks a second
	// over GameSpeed, 0 unlimited.
	SessionClass const & session = SessionClass::Instance;
	int const speed = GameOptionsClass::Instance.GameSpeed;
	int wanted = 0;
	if (!Single_Player() && session.CommProtocol == 2) {
		wanted = Game::Network::RequestedFPS != 0 ? Game::Network::RequestedFPS : 30;
	} else {
		wanted = speed <= 0 ? 0 : 60 / speed;
	}
	int rate = wanted;
	if (realTimeAdaptive || wanted == 0 || Custom_At(speed) != nullptr) {
		int const counted = static_cast<int>(FPSCounter::CurrentFrameRate);
		rate = counted > 0 ? counted : wanted;
	}
	if (rate <= 0) {
		return frames / 15;
	}
	return frames / rate;
}

} // namespace Delta4
} // namespace Library
