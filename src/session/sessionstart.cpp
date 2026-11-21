#include "session/sessionclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/wcsicmp.h"
#include "runtime/debuglog.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "winsock/udpinterfaceclass.h"

// gamemd 0x697B70 SessionClass::CreateConnections()
bool SessionClass::CreateConnections()
{
	Debug::Log("Entering Create_Connections\n"); // 0x4068E0; 0x83EF7C
	if (SessionClass::Instance.GameMode != 3 && SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // +0x284C
		NodeNameType * node = NodeNameType::Array.Items[i]; // +0x2840
		Debug::Log("Player %d, Name: %s, ID %d\n", i, node, node->HouseIndex); // 0x83EF60; +0x6F
		// The house the player was given must carry the player's name.
		if (Platform_Wcsicmp(node->Name, HouseClass::ArrayItems[node->HouseIndex]->UIName) != 0) { // 0x7DD0F8; 0xA8022C, +0x1602A
			return false;
		}
		node = NodeNameType::Array.Items[i];
		unsigned char network[4];
		unsigned char address[6]; // an 8-byte stack slot in the executable
		if (Platform_Wcsicmp(node->Name, MasterPlayerName) == 0) { // +0x3020
			MasterPlayerID = node->HouseIndex; // +0x3074; +0x6F
			IPXAddressClass const & from = *reinterpret_cast<IPXAddressClass const *>(node->Address); // +0x28; 0xA8DA78
			from.Get(network, address); // 0x53EDA0
			RouteServer::Address.Set(network, address, 0); // 0xA8DBA4; 0x53ED20
			IPXManagerClass::Instance.Set_Second_Address(&RouteServer::Address); // 0xA8E9C0; 0x543050
		}
		node = NodeNameType::Array.Items[i];
		HouseClass * house = HouseClass::ArrayItems[node->HouseIndex];
		house->TournamentTeamID = node->Clan; // +0x204; +0x7B
		reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address)->Get(network, address); // 0x53EDA0
		unsigned ip = 0;
		for (int b = 0; b < 4; ++b) {
			ip = ip << 8 | address[b];
		}
		node = NodeNameType::Array.Items[i];
		Debug::Log("House[%d] IP = %X  Clan=%d\n", node->HouseIndex, ip, node->Clan); // 0x83EF44
		house = HouseClass::ArrayItems[node->HouseIndex];
		house->IPAddress = static_cast<int>(ip); // +0x200
		house->LostConnection = false;          // +0x208
		if (i > 0) {
			node = NodeNameType::Array.Items[i];
			IPXManagerClass::Instance.Create_Connection(node->HouseIndex, node->Name,
				reinterpret_cast<IPXAddressClass const *>(node->Address)); // 0x540DC0; +0x6F, +0x28
			node->Time = -1; // +0x73
		}
	}
	for (int & time : PortProbeTimes) { // +0x304C .. +0x306C
		time = TickStopwatch::Instance.Value(); // 0x887338, read anew each time; 0x6C8C40
	}
	if (GameMode == 4 && UseRouter) { // +0x00, +0x3090
		unsigned char const noNetwork[4] = {};
		unsigned char const noNode[6] = {};
		UDPInterfaceClass::LoopbackAddress.Set(noNetwork, noNode, 0); // 0xA8DBB0; 0x53ED20
		Game::Network::UseRouteServer = true; // +0x2968, 0xA8DBA0
		unknown_308C = 0;                      // +0x308C
		Game::Network::RouteResponse = 20;     // +0x309C, 0xA8E2D4
		unknown_3094 = -1;                     // +0x3094
		IPXManagerClass::Instance.Create_Multicast_Connection(); // 0x540E70
		OwnerTalkClass::Instance.Build_Player_List(); // 0xB052D0; 0x663B40
		if (SessionClass::Instance.Am_I_Master(nullptr) // 0x697E70
			&& (!OwnerTalkClass::Instance.Start_Router(nullptr) // 0x663DB0
				|| OwnerTalkClass::Instance.Send_Player_List() == 0)) { // 0x6639D0
			Game::Network::UseRouteServer = false;
		}
	} else {
		Game::Network::UseRouteServer = false; // 0xA8DBA0
	}
	Debug::Log("Session.ViaPacketRouter = %s\n", Game::Network::UseRouteServer ? "true" : "false"); // 0x83EF24; 0x81C5F0, 0x81C5E8
	Debug::Log("Leaving Create_Connections\n"); // 0x83EF08
	return true;
}
