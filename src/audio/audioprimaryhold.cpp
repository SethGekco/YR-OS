// The primary buffer held and let go (wave 18, lower range).

#include "audio/audiocontroller.h"

int Audio::PrimaryHolds = 0; // 0x87E730

// gamemd 0x407020 Audio::HoldPrimary() (?)
void Audio::HoldPrimary()
{
	if (PrimaryHolds == 0) {
		StopPrimary(); // 0x40A940
	}
	++PrimaryHolds;
}

// gamemd 0x407040 Audio::ReleasePrimary() (?)
void Audio::ReleasePrimary()
{
	if (PrimaryHolds == 0) {
		return;
	}
	if (--PrimaryHolds == 0) {
		ServicePrimary(); // 0x40A950, a jump
	}
}
