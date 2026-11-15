#pragma once

#include "core/basicstructures.h"

// A packet of the network's global channel (the engine's GlobalPacketType,
// 0x1C7 bytes, packed; YRpp only gives its size). Its layout after the
// command word depends on the command; the fields are named after the chat
// message (command 0xC, Game::Message_Input), the one use converted that
// keeps a packet in the session (SessionClass::GlobalReceivePacket). Other
// commands build theirs in a local buffer (the progress report 0xF puts an
// int at +0x2F, the beacons 0x20-0x22 their slot, house and text at +0x2F
// onwards). Field names by behavior (?).
#pragma pack(push, 1)
struct GlobalPacketType
{
	int Command = 0;               // +0x00
	char Name[43] = {};            // +0x04  the sender's name, narrow (strcpy of the first node's)
	unsigned char ChatMask = 0;    // +0x2F  a chat sent through the route server: its channels, or'ed
	WideChar Message[112] = {};    // +0x30  a chat's text (the chat line holds at most 111 characters)
	int Color = 0;                 // +0x110 the sender's colour (SessionClass::PlayerColor)
	unsigned NameCRC = 0;          // +0x114 Game::NetworkText's CRC (Game::Name_CRC)
	unsigned char Rest[0xAF] = {}; // +0x118
};
#pragma pack(pop)

static_assert(sizeof(GlobalPacketType) == 0x1C7, "GlobalPacketType is 0x1C7 bytes");

// (?) The co-operative campaign's options as the host sends them (command
// 0x32, CoopCampaignDialog::Send_Options 0x46D4A0 and Decode_Options
// 0x46D650): the campaign difficulty, the two players' start points,
// countries and colours and the computer players' settings (as
// AISlotsStruct, in another order), eight each. The packet's other bytes
// are whatever the sender's stack held. Field names by behavior.
#pragma pack(push, 1)
struct CampaignOptionsPacket
{
	int Command = 0;                 // +0x00  0x32
	char Name[43] = {};              // +0x04  the sender's handle (strcpy)
	signed char Difficulty = 0;      // +0x2F  GameOptionsClass::CampDifficulty
	int Starts[8] = {};              // +0x30  each row's node's start point (-1 for no player)
	int Countries[8] = {};           // +0x50
	int Colors[8] = {};              // +0x70
	int AICountries[8] = {};         // +0x90
	int AIColors[8] = {};            // +0xB0
	int AIDifficulties[8] = {};      // +0xD0
	int AIStarts[8] = {};            // +0xF0
	int AIAllies[8] = {};            // +0x110
	unsigned char Rest[0x97] = {};   // +0x130
};
#pragma pack(pop)

static_assert(sizeof(CampaignOptionsPacket) == 0x1C7, "CampaignOptionsPacket is 0x1C7 bytes");

// (?) A player's own choices in the co-operative campaign's setup (command
// 0x33, decoded by CoopCampaignDialog::Decode_Player_Options 0x46D8B0):
// its start point, country and colour, unaligned. Field names by behavior.
#pragma pack(push, 1)
struct PlayerOptionsPacket
{
	int Command = 0;                 // +0x00  0x33
	char Name[43] = {};              // +0x04  the sender's handle
	int Start = 0;                   // +0x2F
	int Country = 0;                 // +0x33
	int Color = 0;                   // +0x37
	unsigned char Rest[0x18C] = {};  // +0x3B
};
#pragma pack(pop)

static_assert(sizeof(PlayerOptionsPacket) == 0x1C7, "PlayerOptionsPacket is 0x1C7 bytes");
