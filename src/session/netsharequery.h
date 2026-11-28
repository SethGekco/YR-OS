#pragma once

struct GlobalPacketType;
class IPXAddressClass;

// The network dialogs' answers to the global channel's queries (wave 20b,
// middle range); the executable keeps them with the lobby's code
// (netdlg2.cpp). Named by behavior.
namespace NetShare {

// (?) The game's serial number, 22 digits (0x5DC170 reads it from the
// registry's Serial value when the lobby opens; "0000000000000000000000"
// when there is none), sent with the answer to a join query. Named by
// behavior.
extern char Serial[23]; // 0xABFF7C

// (?) How far the lobby dialog has got (its procedure 0x5DC350 sets 0, 1
// and 2); join queries are answered from 2 on. Named by behavior.
extern int LobbyState; // 0xAC0264

// (?) A global channel packet answered when it is a query of the network
// dialogs (a __fastcall: the packet in ECX, its sender in EDX): true when
// it was one and the caller is to pass it over. Command 0 (a game query,
// while the session's +0x23D4 is clear) is answered, when this computer
// has a network text (the game's name, Game::NetworkText), with command 1
// carrying that name and the lobby flag (SessionClass::InLobby, bit 0 of
// the dword at +0x2F); in the lobby only when the player's handle is that
// name, outside it when the handle is that name or a scenario has started.
// Command 2 (a join query) naming that game, with a network text, the
// session's +0x23D4 clear and LobbyState 2 or more, is answered with
// command 3: the player's handle (+0x04), Serial (+0x18), chosen side
// (+0x2F) and colour (+0x33), the network text's CRC (+0x37), the
// player's row (+0x53) and whether that row is the observers' (+0x57,
// cleared when the first node is not an observer); sent only when there
// are nodes. When the query came from the first node's name the game
// options are sent (Send_Game_Options(true, true)) and the game mode's
// slot 24 run. Any other packet: false. Every answer is 0x1C7 bytes, zero
// but for these fields, sent to `address` asking for an acknowledgement.
// CampaignScoreClass::Show (0x46FC00) asks it for every packet of product
// 0xAA04; Game::Service_Global_Channel (0x48D1E0) for every packet of that
// product whose command it does not handle itself.
bool Answer_Query(GlobalPacketType * packet, IPXAddressClass * address);

// (?) The lobby's game options sent when they changed (a __fastcall:
// `force` in CL, `now` in DL). Within the second of the last send a
// `force` is kept for the next call and nothing more is done unless
// `now`. They are sent when forced (now or kept), when 2 seconds have
// passed (5 with a WOL chat), or when any of these differs from the copy
// the last send kept: the game speed, money, unit count, short game,
// superweapons, build off ally, MCV redeploy, crates, the map's
// description (its first 43 characters, without case), the scenario's file
// name (its first 13, without case), the session's +0x8AA string (its
// first 32), +0x8CC and +0x8D0. Sending: the time and the copies kept, the
// options written as text (WOL's builder with a WOL chat, the LAN's
// otherwise, LAN_Options_Text) into a zeroed 0x208-byte buffer and sent
// (Send_Public_Game_Options). Answer_Query and the lobby call it. Named by
// behavior.
void Send_Game_Options(bool force, bool now);

// (?) What Send_Game_Options keeps: the time of the last send (seconds of
// the C runtime's time()), the forced send waiting, and the copies it
// compares. SentNames holds the scenario's file name at 0 and the
// session's +0x8AA string at 0x10 (0xAC0CF0 and 0xAC0D00 in the
// executable, written with strcpy: a long file name runs on over the
// other). Named by behavior; the starting values are the executable's.
extern int OptionsSentTime;              // 0xAC11B8
extern bool OptionsForcePending;         // 0xAC11BC
extern int SentGameSpeed;                // 0x8316D8 (-1)
extern int SentMoney;                    // 0x8316DC (-1)
extern int SentUnitCount;                // 0x8316E0 (-1)
extern unsigned char SentShortGame;      // 0xAC11BD
extern unsigned char SentSWAllowed;      // 0xAC11BE
extern unsigned char SentBuildOffAlly;   // 0xAC11BF
extern unsigned char SentMCVRedeploy;    // 0xAC11C0
extern unsigned char SentCrates;         // 0xAC11C1
extern unsigned short SentDescription[45]; // 0xAC10F0
extern char SentNames[0x10 + 0x202];     // 0xAC0CF0
extern int Sent8CC;                      // 0x8316E8 (-1)
extern unsigned char Sent8D0;            // 0x8316E4 (1)

// (?) The LAN lobby's game options as text (0x5DBB60, 689 bytes, `buffer`
// in ECX; wave 21b, middle range), WOL::Options_Text's LAN twin: into
// `buffer` (sprintf over it) the seed (Unsorted::Seed), the game's speed
// (GameOptionsClass) and the session's, Money, UnitCount, ShortGame,
// SWAllowed, BuildOffAlly, MCVRedeploy, Crates, MPModeIndex, the
// campaign's difficulty, the map's description (narrowed through the
// packed Wstring, Seam::Wstring_From_Wide_Packed), ScenarioMaxPlayers,
// the low byte of +0x8D0, +0x8CC, ScenarioFilename and the +0x8AA name,
// ending in ':' (format 0x831360). Then LANOptionsPlayerText zeroed and
// filled: for each lobby node its narrowed name (WideToCharRing), country,
// colour, start and team, and three zeros (the address, firewall and the
// +0x2FF8 word WOL sends), each ending in ','; the last ',' made ':'
// (with no nodes the executable writes it into the byte before the text,
// padding after Serial; Modelling: here nothing is written); "@:"; the
// eight AI slots' difficulty, country (-3 sent as -1, a LAN quirk),
// colour, start and ally, each ending in ','. That text is added to
// `buffer` (strcat). The prints ("Size of options string is %d bytes",
// "Options: %s") are compiled out. Kept: the writes are unbounded (FIX
// LANOptionsTextBound: they stop at the caller's 0x208 bytes,
// Send_Game_Options's buffer, and the player text's 0x200). Named by
// behavior.
void LAN_Options_Text(char * buffer);

// (?) The players' part of the text LAN_Options_Text last built (0x200
// bytes, zeroed each time). Named by behavior.
extern char LANOptionsPlayerText[0x200]; // 0xABFF94

} // namespace NetShare
