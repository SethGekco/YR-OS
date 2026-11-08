#include "session/sessionclass.h"

SessionClass SessionClass::Instance;

// gamemd 0x69BBE0 SessionClass::IsInGameFrameActive() const
bool SessionClass::IsInGameFrameActive() const
{
	return InGameFrameActive;
}

#include "house/houseclass.h"
#include "platform/wcsicmp.h"

// gamemd 0x697E70 SessionClass::Am_I_Master(HouseClass*)
bool SessionClass::Am_I_Master(HouseClass * who) const
{
	if (who == nullptr) {
		who = HouseClass::CurrentPlayer;
	}
	// On the internet the master is the house recorded by id, or by name
	// when no id is set.
	if (GameMode == static_cast<int>(::GameMode::Internet) && who != nullptr) {
		if (MasterPlayerID != -1) {
			return who->ArrayIndex == MasterPlayerID;
		}
		if (Platform_Wcsicmp(who->UIName, MasterPlayerName) == 0) {
			return true;
		}
	}
	// Otherwise the first human house still in the game is the master.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass const * house = HouseClass::ArrayItems[i];
		if (house->IsHumanPlayer && !house->Defeated) {
			return who == house;
		}
	}
	return false;
}
