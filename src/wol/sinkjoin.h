#pragma once

// The chat sink's channel join (CChatEventSink::OnChannelJoin, slot 10,
// declared in wol/eventsinks.h) and what only it calls (wave 23w, WOL pass,
// fork A): the host's pings for the users, a tour match's players and
// random map from the match server's start text.

namespace WOL {

// (?) How the chat channel's user list is sorted (0xB77E48): 1 by name
// descending (Add_User_Sorted), 2 and 3 by ladder rung ascending and
// descending (Add_User_By_Rung), 4 and 5 by clan (Add_User_By_Clan), any
// other by name ascending. Written by the lobby's list header code
// (0x78C4BF..0x78C5B0, outside the ledger, not converted); zero in the
// image. MERGE: declared here until that code is converted. Named by
// behavior.
extern int UserSortMode; // 0xB77E48

// (?) How many clan (squad) records were asked of the chat object
// (0xB77DDC): one more for each RequestSquadInfo the join slot makes.
// Named by behavior.
extern int SquadRequests; // 0xB77DDC

// (?) The host's pings for the game channel's users sent to the others
// (only while GamePhase is 0): a text of "P", the user count as one
// character ('0' plus the count's low byte, a non-digit from ten users on,
// quirk kept) and for each user (Users' count read once; a row past the
// live count keeps the last copy) ",name,ping" with the average ping the
// utility object gives for the user's address (GetAvgPing; the value of
// the user before when it gives none), each row's ping also shown
// (Got_Ping); "Sending pings for users: %s" logged and the text sent as
// public game options (NetShare::Send_Public_Game_Options). Named after
// the executable's log text.
void Send_User_Pings();

// (?) The address, firewall behaviour and port the match server gave for
// the player `name` (four texts, a __fastcall with `name` in ECX and
// `address` in EDX, ret 8): nothing when any is null; each read as
// hexadecimal (sscanf "%X", 0 for no number); the first player row whose
// node's name (narrowed) is `name` without regard to case gets the address
// (its four bytes the node's first four, the rest and the network number
// zero, port 0), the behaviour (SessionClass::PlayerFirewall) and the port
// (SessionClass::unknown_2FF8); none matching: nothing. Named by behavior.
void Set_Player_Address(char const * name, char const * address, char const * firewall, char const * port);

// (?) A tour match's two players and its random map, from the match
// server's start text after its ':' (a __fastcall, `text` in ECX): the
// text cut into "name,country,color,address,firewall,port" twice (strtok,
// the first cut also at ':'); each player's address set
// (Set_Player_Address) and options given to his row
// (Apply_Player_Options with the country and colour, start and team
// random). Then the random map: four players (MapSeedClass +0x50), the
// scenario "RandMap.Sed", the session's scenario index -1, the map made
// with the match wait dialog (value 0x11F) up (0x595FB0, not converted)
// and saved to "RandMap.Sed"; the first random map of the session's
// missions given the settings' hash text and the map's description, or,
// with none, a new mission of the file (official, 2 to 4 players)
// appended; that mission chosen (NetShare::Choose_Scenario), its index
// kept as the scenario index when the choice succeeded. Named by
// behavior.
void Setup_Tour_Match(char const * text);

} // namespace WOL
