// The network's set-up for a lobby's game (session/netsharesetup.h), wave
// 21b (middle range).

#include "session/netsharesetup.h"

#include "event/eventclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <new>

// gamemd 0x52F3F0 NetShare::Init_Network() (?)
bool NetShare::Init_Network()
{
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
		WinsockInterfaceClass::Instance = nullptr;
	}
	// The count is read again each round (0xA83CA8), the rules each call.
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass::Array.Items[i]->LoadFromINI(CCINIClass::INI_Rules); // slot 25; 0x887048
	}
	if (WinsockInterfaceClass::Instance == nullptr) {
		// operator new (0x7C8E17) of 0x3F5CC bytes, then the constructor
		// (0x7B2DB0); null when the allocation fails.
		WinsockInterfaceClass::Instance = new (std::nothrow) UDPInterfaceClass();
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	session.CommProtocol = 2; // +0x14, 0xA8B24C
	// Slot 15 and slot 7 are called through the pointer as it is: a failed
	// allocation faults here in the executable.
	WinsockInterfaceClass::Instance->Open_Socket(0); // slot 15
	IPXManagerClass::Instance.SetTiming(0x1E, -1, 600, true); // 0xA8E9C0; 0x540C60
	// The print "About to initialise the network code" (0x4068E0) is compiled out.
	bool const result = Game::Network::Init(); // 0x5DA6C0
	WinsockInterfaceClass::Instance->StartListening(); // slot 7, its answer dropped

	for (unsigned short & port : session.Ports) { // +0x307A, 0xA8E2B2: four dword stores
		port = 0;
	}
	session.unknown_3078 = false; // +0x3078, 0xA8E2B0
	session.unknown_306C = false; // +0x306C, 0xA8E2A4
	RouteServer::OwnPort &= ~0xFFFF; // +0x2984 (0xA8DBBC, a global here): a word store of 0
	session.unknown_306E = 0;     // +0x306E, 0xA8E2A6
	session.unknown_308C = 0;     // +0x308C, 0xA8E2C4
	session.unknown_3094 = -1;    // +0x3094, 0xA8E2CC
	Game::Network::RouteResponse = 0x14; // +0x309C, 0xA8E2D4
	session.unknown_30A0 = 0;     // +0x30A0, 0xA8E2D8
	session.unknown_30A4 = 0;     // +0x30A4, 0xA8E2DC
	session.unknown_30A8 = -1;    // +0x30A8, 0xA8E2E0
	for (int & value : session.unknown_2A14) { // +0x2A14, 0xA8DC4C
		value = 0;
	}
	for (int & value : session.unknown_2C14) { // +0x2C14, 0xA8DE4C
		value = -1;
	}
	// The send ports: the executable clears four dwords (+0x2E18 ..
	// +0x2E24), the eight words.
	for (unsigned short & port : session.SendPorts) { // +0x2E18, 0xA8E050
		port = 0;
	}
	for (int & value : session.unknown_2FF8) { // +0x2FF8, 0xA8E230
		value = 0;
	}
	session.unknown_2E14 = 0;     // +0x2E14, 0xA8E04C

	if (session.unknown_2FF4 != 0) { // +0x2FF4, 0xA8E22C
		session.unknown_2FF0 = session.unknown_2FF4; // +0x2FF0, 0xA8E228
	} else if (session.unknown_3018) { // +0x3018, 0xA8E250
		session.unknown_2FF0 += 7;
		if (session.unknown_2FF0 >= 0x79E) {
			session.unknown_2FF0 = 0x4E2;
		}
		session.unknown_3018 = false;
	}

	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	ini.WriteInteger("MultiPlayer", "PortBase", session.unknown_2FF0, 0); // 0x5275C0; 0x82642C, 0x826438
	ini.WriteInteger("MultiPlayer", "PortPool", FirewallHelperClass::Instance.PortPool, 0); // 0xABFED8; 0x826420
	ini.WriteCCFile(&file, false); // 0x474430, its answer dropped
	OwnerTalkClass::Instance.Reset(); // 0xB052D0; 0x663910
	session.InLobby = true; // +0x23D6, 0xA8D60E
	return result;
} // ~RawFileClass 0x65CA00

// gamemd 0x5E7460 NetShare::Pregame_Setup() (?)
void NetShare::Pregame_Setup()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	ScenarioClass::Instance->TechLevel = session.Config.ScenarioIndex; // +0x1254; 0xA8B254
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	session.MPlayerCount = NodeNameType::Array.Count; // +0x314; 0xA8DA84
	// The print "Pregame setup for %d players." (0x4068E0) is compiled out.
	GameOptionsClass::Instance.GameSpeed = session.Config.GameSpeed; // 0xA8EB60; 0xA8B268
	session.CommProtocol = 2; // +0x14, 0xA8B24C
	// The two options' low bits (the bytes at 0xA8B260 and 0xA8B31D, each
	// and'ed with 1): BridgeDestruction to bit 15, HarvesterTruce to bit 11.
	unsigned const bridges = static_cast<unsigned char>(session.Config.BridgeDestruction) & 1u; // +0x28
	unsigned const truce = static_cast<unsigned char>(session.Config.HarvesterTruce) & 1u;     // +0xE5
	EventClass::SpecialFlags = (((bridges << 4) | truce) << 11)
		| (EventClass::SpecialFlags & 0xFFFF77FFu) | 0xC0u; // 0xA8E960
	ScenarioFlags::Nothing(EventClass::SpecialFlags); // 0x6B8B10, a tail call
}
