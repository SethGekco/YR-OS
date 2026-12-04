#pragma once

// When the current game started and how long it ran, from the system
// timer. Names from YRpp's Game namespace; the variables are globals at
// 0xB0BD28 (start), 0xB0BD2C (an uninitialized word stored beside it),
// 0xB0BD48 (duration) and 0xB0BDB4 (running flag). Converted from gamemd
// 0x6C87F0 / 0x6C8820.
namespace Game {

// Records the start: the timer's reading, and the running flag set.
void RegisterGameStartTime();

// Records the end: the duration since the start, and the flag cleared.
void RegisterGameEndTime();

// YRpp's name: the game's results sent to the online service (wave 19b;
// the executable's every caller passes false). A __fastcall: `flag` in CL
// (YRpp declares no argument). Nothing when an observer watches from this
// computer (HouseClass::Observer, when set, is CurrentPlayer). Otherwise
// "Sending game results.  SawCompletion=%d\n" goes to Debug::Log and a
// packet (packet/packetclass.h) is made of fields (each new one in front;
// the type as the field's constructor says: DWORD unsigned long, LONG
// long, BYTE unsigned char, string, or raw bytes):
//   IDNO WOL::WOLGameID; WDTT (LONG) the session's unknown_08, only for an
//   internet game (GameMode 4) with unknown_0C 3; GSKU WOL::ResultsSKU, or
//   WOL::GameStockKeepingUnit for that game with `flag` clear; TRNY
//   WOL::Tournament (then 0 for that game with `flag` set); OOSY and FINI
//   (BYTE) whether OutOfSync and SawCompletion are 1; DURA GameDuration
//   / 60; CRED, SHRT, SUPR, MODE, BASE (BYTE), CRAT, AIPL, UNIT the
//   session's options (Money, ShortGame, SWAllowed, MPModeIndex, Bases,
//   Crates, AIPlayers, UnitCount; the booleans as 0 or 1); BAMR
//   BuildOffAlly * 2 + MCVRedeploy (each compared with 1); SCEN the
//   scenario file's name; PNGS and PNGR WOL::PingsAsked / PingsAnswered.
// The players are the human houses but the observer, sorted by name
// (_stricmp, a bubble sort), then each one named WOL::HostName (from the
// second on) swapped with the first. PLRS their count; SPID the index of
// the first named WOL::PlayerName (_stricmp), else 0. In a ladder game
// (WOL::Tournament 1) with `flag` clear this player's PlayerProfile
// (kept under InitialValues::g_b73e40) counts a disconnect when the game
// was not seen to its end (SawCompletion) or CurrentPlayer lost its
// connection, a loss when it is defeated, gave up or resigned, a win
// otherwise, and is saved.
//   TIME (LONG) WOL::PlanetWestwoodStartTime; AFPS the frames per second
//   (CurrentFrame / (GameDuration / 60), LONG 0 for a game of under a
//   second); SPED the game speed (GameOptionsClass); VERS "V" and
//   VersionClass's Version_Name; DATE (8 bytes) the game's file's
//   last-write FILETIME, its words in network order (none when the file
//   cannot be opened or its time read); BROK 2, 4 or 1 for the session's
//   unknown_0C 1, 2 or 4 (none otherwise); ACCO the game mode's slot 46
//   (none without a game mode).
// Then for each player, `?` its index as a digit ('0' + index): NAM? the
// name; IPA?, CID? the house's IPAddress and TournamentTeamID; SID? its
// SideIndex; TID? its TournamentTeamID in a tournament of kind 2, else the
// index; CMP? how it ended (8 the game was not seen to its end, else 2 lost
// connection, 0x210 gave up or resigned, 0x200 defeated, 0x100 still in);
// LCN? (BYTE) lost connection without resigning; COL? its colour scheme;
// CTY? its country's ArrayIndex (+0xB8); CRD? (LONG) Available_Money; the
// counters (raw bytes, network order, up to the last one not 0) of what it
// built, INB? UNB? PLB? BLB? (infantry, vehicles, aircraft, buildings),
// then of what it has left (the Built counters are overwritten with
// those: infantry that is not Civilian, vehicles, aircraft, its
// buildings), INL? UNL? PLL? BLL?, of what it destroyed, INK? UNK? PLK?
// BLK?, BLC? the buildings it captured and CRA? the crates it collected
// (all those counters stay in network order: quirk kept); HRV? its
// HarvestedCredits. Only the sending player (SPID) has CPT? (DWORD) the
// processor family, CPS? (LONG) its speed (0x5CAFC0), MEM? (LONG) the
// computer's memory and VID? (LONG) the video memory (DirectDraw's
// GetCaps dwVidMemTotal rounded up to a megabyte; none when GetCaps
// fails); the others have LONG -1 in each.
// The packet's wire form (Create_Comms_Packet, its length in
// StatisticsPacketSize) goes to WOL::NetUtil's RequestGameresSend
// (GameresHost and GameresPort, or the Alt pair with `flag` set) when
// there is a NetUtil object; a form of 1 to 0x8000 bytes is kept at the
// end of KeptResultsQueue (Tries 0). The form is freed and StatisticsSent
// set.
void SendStatisticsPacket(bool flag);

// (?) A game's results kept to be sent again (0x8008 bytes): how often
// they were sent, the packet's length and its bytes. Named by behavior.
struct KeptResults
{
	int Tries = 0;                    // +0x00  sends so far
	int Size = 0;                     // +0x04  the packet's length, 1 to 0x8000 when kept
	unsigned char Data[0x8000] = {};  // +0x08

	// (?) `other`'s Tries and Size; a Size above 0x8000 becomes 0 and no
	// byte is copied, otherwise Size bytes of Data (the rest stays)
	// (0x6C6B00, thiscall; answers this). Named by behavior.
	KeptResults & Copy(KeptResults const & other);
};
static_assert(sizeof(KeptResults) == 0x8008);

// (?) The vector the results wait in (0xB0BD50, made empty by the
// start-up initializer 0x6C6B40): the elements are KeptResults in one
// block of operator new. Named by behavior.
struct KeptResultsList
{
	int Count = 0;                  // +0x00  0xB0BD50
	int Capacity = 0;               // +0x04  0xB0BD54
	KeptResults * Items = nullptr;  // +0x08  0xB0BD58

	// The body of KeptResultsQueue's exit routine (0x6C6B60): Count
	// zeroed and the block freed (operator delete 0x7C8B3D); Capacity and
	// Items keep their words.
	~KeptResultsList()
	{
		Count = 0;
		::operator delete(Items);
	}

	// (?) Nothing (false) unless the block holds at least three times
	// Count: then Capacity is halved (but at least 10) when that makes it
	// smaller, the elements moved to a new block of that size and the old
	// freed (true) (0x6C8870, thiscall). Named by behavior.
	bool Shrink();

	// (?) Nothing (false) while Count is below Capacity; otherwise a block
	// of twice Count (at least 10), zeroed, the elements copied into it
	// and the old one freed (true) (0x6C8900, thiscall). Only Keep_Results
	// calls it, on a path it never takes. Named by behavior.
	bool Grow();
};
extern KeptResultsList KeptResultsQueue; // 0xB0BD50

// (?) `size` bytes of `data` kept at the end of KeptResultsQueue, Tries 0
// (0x6C6B80, fastcall: data in ECX, size in EDX). Nothing for a size above
// 0x8000 or below 1, or without data. The entry is made on the stack (the
// bytes after `size` are whatever the stack holds: FIX
// KeptResultsStackBytes zeroes them), the block grown when full (twice
// Count, at least 10, zeroed, the elements copied, the old block freed;
// then Grow when that is still not enough, which never happens), and all
// 0x8008 bytes copied in. No caller in the executable:
// SendStatisticsPacket holds the same code in line (it calls this here).
// Named by behavior.
void Keep_Results(void const * data, int size);

// (?) One more than the index of the last of `count` words that is not 0,
// 0 when all are or `count` is below 1 (0x6C87D0, fastcall: the words in
// ECX, the count in EDX). No caller in the executable: SendStatisticsPacket
// holds the same loop in line for each counter field (it calls this
// here). Named by behavior.
int Used_Count(int const * words, int count);

// (?) The length of the last results packet's wire form (0xB0BD90;
// SendStatisticsPacket has Create_Comms_Packet write it). Named by
// behavior.
extern int StatisticsPacketSize; // 0xB0BD90

// (?) The first kept results dropped (0x6C6D00): nothing for an empty
// queue; the rest moved up, Count less one, and the block made smaller
// when it is at least three times Count (Shrink inlined). The internet
// code (0x7A30E8, not converted) calls it, then Send_First_Results.
// Named by behavior.
void Drop_First_Results();

// (?) The first kept results sent again (0x6C6DE0): kept results with no
// bytes or sent more than 10 times are dropped (Drop_First_Results
// inlined, Shrink called) until one is left to send; with a NetUtil object
// it goes to RequestGameresSend (GameresHost, GameresPort), its Tries one
// more, and it is written back over the first entry (all 0x8008 bytes).
// Nothing when the queue is or becomes empty. Named by behavior.
void Send_First_Results();

// (?) Set once the game's statistics have been sent (SendStatisticsPacket
// sets it); Execute_DoList sends them only while it is clear. Named by
// behavior.
extern bool StatisticsSent; // 0xA8F900

// (?) The three words, named by behavior.
extern unsigned GameStartTime;        // 0xB0BD28
extern unsigned GameStartTimeHigh;    // 0xB0BD2C what the original stores here is an uninitialized stack word
extern unsigned GameDuration;         // 0xB0BD48
extern bool GameRunning;              // 0xB0BDB4

} // namespace Game
