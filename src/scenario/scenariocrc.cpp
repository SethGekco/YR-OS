#include "scenario/scenarioclass.h"

#include "runtime/crc.h"
#include "runtime/systemtimer.h"

// gamemd 0x68B940 ScenarioClass::Compute_CRC(CRCEngine &) const (?)
void ScenarioClass::Compute_CRC(CRCEngine & crc) const
{
	crc(static_cast<char const *>(UIName)); // +0x13BA; 0x4A1DB0
	crc(IntroMovie);                         // +0x1434; 0x4A1D50
	crc(BriefMovie);                         // +0x1438
	crc(WinMovie);                           // +0x143C
	crc(LoseMovie);                          // +0x1440
	crc(ActionMovie);                        // +0x1444
	crc(PostScoreMovie);                     // +0x1448
	crc(PreMapSelectMovie);                  // +0x144C
	crc(HumanPlayerHouseTypeIndex);          // +0x1C74
	crc(Percent);                            // +0x1C84
	crc(ThemeIndex);                         // +0x1C70
	crc(CarryOverMoney);                     // +0x1C78; 0x4A1D90
	crc(MultiplayerOnly);                    // +0x34BC; 0x4A1CA0
	crc(TimerInherit);                       // +0x34AD
	crc(CarryOverCap / 100);                 // +0x1C80
	crc(unknown_34A0);                       // +0x34A0
	crc(EndOfGame);                          // +0x34AC
	crc(CampaignIndex);                      // +0x34CC
	crc(SkipScore);                          // +0x34AE
	crc(OneTimeOnly);                        // +0x34AF
	crc(SkipMapSelect);                      // +0x34B0
	crc(FillSilos);                          // +0x34B2
	crc(IgnoreGlobalAITriggers);             // +0x34B4
	crc(TruckCrate);                         // +0x34B1
	crc(Percent);                            // +0x1C84 again
	crc(StartingDropships);                  // +0x34D0
	// The countdowns' time left on the frame clock (GetTimeLeft inlined).
	crc(MissionTimer.GetTimeLeft());         // +0x11E8
	crc(ShroudRegrowTimer.GetTimeLeft());    // +0x1218
	crc(FogTimer.GetTimeLeft());             // +0x1224
	crc(IceTimer.GetTimeLeft());             // +0x1230
	crc(unknown_timer_123c.GetTimeLeft());   // +0x123C
	// The elapsed ticks, counting up on the system clock.
	int elapsed = ElapsedTimer.TimeLeft;     // +0x61C
	if (ElapsedTimer.StartTime != -1) {      // +0x614
		elapsed += static_cast<int>(SystemTimer::GetTime()) - ElapsedTimer.StartTime; // 0x6C8C40
	}
	crc(elapsed);
	crc(Difficulty1);                        // +0x60C
	crc(Difficulty2);                        // +0x610
	crc(Theater);                            // +0x1258
	crc(NormalLighting.Ground);              // +0x3540
	crc(NormalLighting.Level);               // +0x3544
	crc(FreeRadar);                          // +0x34A4
	crc(IonAmbient);                         // +0x3548
	crc(IonLighting.Tint.Red);               // +0x354C
	crc(IonLighting.Tint.Green);             // +0x3550
	crc(IonLighting.Tint.Blue);              // +0x3554
	crc(IonLighting.Ground);                 // +0x3558
	crc(IonLighting.Level);                  // +0x355C
	crc(AmbientOriginal);                    // +0x3528
	crc(AmbientCurrent);                     // +0x352C
	crc(AmbientTarget);                      // +0x3530
}
