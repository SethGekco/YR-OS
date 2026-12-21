// Library Delta 6 (Phobos 0.5): the beacon hotkey and the chat box in a
// campaign or a skirmish; delta6.h.
//
// [General] AllowBeaconHotKeyInSinglePlayer= (no): yes, the PlaceBeacon
// hotkey (BeaconPlacementCommandClass::Execute) toggles the beacon mode in
// a campaign and a skirmish too (gamemd: only in other games).
// [General] AllowChatBoxInSinglePlayer= (no): yes, Enter, '\' and
// Backspace open the typed line there too (Game::Message_Input), and a
// line sent shows as the player's message (or, with a beacon selected,
// becomes its text), as a network game shows the sender's own line.
//
// Modelled: in a campaign or a skirmish the line is shown under the
// player's house name (the name the prompt "From" gives), in the player's
// colour, for the rules' MessageDelay; nobody else is told.
//
// Before Delta 6 the keys are not read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "library/library.h"

namespace Library {
namespace Delta6 {

namespace {

bool beaconHotkey = false; // [General] AllowBeaconHotKeyInSinglePlayer=
bool chatBox = false;      // [General] AllowChatBoxInSinglePlayer=

} // namespace

void Read_Single_Player_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	beaconHotkey = ini->ReadBool("General", "AllowBeaconHotKeyInSinglePlayer", beaconHotkey);
	chatBox = ini->ReadBool("General", "AllowChatBoxInSinglePlayer", chatBox);
}

bool Single_Player_Beacon_Hotkey()
{
	return beaconHotkey && In_Series();
}

bool Single_Player_Chat()
{
	return chatBox && In_Series();
}

void Reset_Single_Player()
{
	beaconHotkey = false;
	chatBox = false;
}

} // namespace Delta6
} // namespace Library
