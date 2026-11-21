// The sound system's service (wave 19b).

#include "audio/audiocontroller.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "pending/seams_lower.h"
#include "theme/themeclass.h"

int Audio::ServiceBusy = 0;                // 0x87E75C
unsigned long long Audio::LastService = 0; // 0x87E760

// gamemd 0x406F70 Audio::Service() (?)
void Audio::Service()
{
	if (ServiceBusy != 0 || Device == nullptr) { // 0x87E75C, 0x87E728
		return;
	}
	ServiceBusy = 1;
	unsigned long long const now = Game::AudioGetTime(); // 0x4093B0
	unsigned long long const passed = now - LastService;
	if ((passed >> 32) != 0 || static_cast<unsigned>(passed) > 0x21) {
		AudioEventTag::ServiceAll();    // 0x4041D0
		VocClass::UpdateTracked();      // 0x750EC0
		VoxClass::PlayNext();           // 0x752760
		ThemeClass::Instance.AI();      // 0xA83D10; 0x7209D0
		Seam::WWMouseClass_UpdateActive(); // 0x7B84D0
		LastService = now;
	}
	ServiceBusy = 0;
}
