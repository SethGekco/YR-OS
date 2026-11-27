#include "ui/netshare.h"

#include "game/game.h"
#include "ipx/modemlobby.h"
#include "lobby/lobbypackets.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgdialog.h"
#include "scenario/previewclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "wol/sinkoptions.h"

#include <new>

// gamemd 0x5E8590 NetShare::Choose_Random_Map() (?)
int NetShare::Choose_Random_Map()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	bool (*service)();
	switch (session.GameMode) {
	case 3:
		service = &NetShare::Lobby_Packets_Service; // 0x5DAF20
		break;
	case 4:
		service = &WOL::Pump; // 0x77F900
		break;
	case 1:
	case 2:
		service = &ModemHost::Lobby_Service; // 0x5BB260
		break;
	default:
		service = &Game::CallBack_False; // 0x48D1D0
		break;
	}
	if (Random_Map_Dialog(service) != 1) { // 0x595BC0, a __fastcall
		return -1;
	}
	WOL::PreviewReady = true; // 0x8316D4
	MapSeedClass::Instance.Save("RandMap.Sed"); // 0x597730; 0x82BC30
	delete ModemLobby::Preview; // 0xAC1154; 0x6406F0, 0x7C8B3D
	ModemLobby::Preview = new PreviewClass(); // operator new(4), 0x6406E0
	ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // 0x641DB0; 0x829ABC
	DynamicVectorClass< ::MultiMission *> & missions = session.MultiMission; // +0x690, 0xA8B8C8
	int index = 0;
	for (; index < missions.Count; ++index) { // 0xA8B8D8
		if (missions.Items[index]->Is_Random_Map()) { // 0x69ADF0
			missions.Items[index]->Set_Description(MapSeedClass::Instance.DescriptionBuffer); // 0x69ACD0; 0xABE050
			// Quirk kept: the hash's block (Settings_Hash_Text) is not freed.
			missions.Items[index]->Set_Digest(Settings_Hash_Text()); // 0x69AD80; 0x5E84D0
			return index;
		}
	}
	char * const hash = Settings_Hash_Text();
	::MultiMission * const mission = new (std::nothrow) ::MultiMission("RandMap.Sed",
		MapSeedClass::Instance.DescriptionBuffer, hash, true, nullptr, 2, 4); // operator new(0x1BC), 0x69A980
	// AddItem in line (slot 2 SetCapacity when full); kept out (and not
	// freed: a leak kept) when the list may not grow.
	missions.AddItem(mission);
	::operator delete(hash); // 0x7C8B3D
	return index;
}
