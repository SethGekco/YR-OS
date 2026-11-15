#include "session/wol.h"

#include "session/sessionclass.h"
#include "text/convert.h"

unsigned WOL::GameFlags = 0; // 0xB76B30
int WOL::GameTournament = 0; // 0xB76B24
int WOL::Tournament = 0;     // 0xB779C4
char WOL::LastPagerName[64] = {}; // 0xB77E30
Dictionary<Wstring, WOL::TLadder> WOL::Ladders;           // 0xB77D80
Dictionary<Wstring, WOL::TLadder> WOL::TournamentLadders; // 0xB768C0

// gamemd 0x77DA50 WOL::FindLadder(WideChar const *) (?)
WOL::TLadder * WOL::FindLadder(WideChar const * name)
{
	Wstring key(WideToCharRing(name)); // 0x7350C0; 0x7B4630
	key.ToLower(); // 0x7B5B30
	// operator new (0x7C8E17) of 0x6C bytes, zeroed (rep stosd, 0x1B
	// words). The executable answers null (after ~Wstring) when the
	// allocation fails; new throws here instead.
	TLadder * const copy = new TLadder();
	// The bucket walk is inline (count +0x04, hash function +0x18, the
	// mask from +0x0C, next node +0x70); keys compare with Wstring::
	// operator== (0x7B4780).
	Dictionary<Wstring, TLadder> & table = Tournament == 2 ? TournamentLadders : Ladders; // 0xB779C4
	TLadder const * const found = table.Find(key);
	if (found != nullptr) {
		*copy = *found; // rep movsd, 0x1B words
	}
	return copy; // ~Wstring, 0x7B46F0
}

// gamemd 0x77D970 WOL::IsTeamLockedGame() (?)
bool WOL::IsTeamLockedGame()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al (the rest of EAX is left as it was)
	}
	return ((GameFlags >> 8) & 1) != 0;
}

// gamemd 0x77D940 WOL::IsTournamentGame() (?)
bool WOL::IsTournamentGame()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al (the rest of EAX is left as it was)
	}
	return GameTournament != 0 || ((GameFlags >> 8) & 1) != 0; // 0xB76B24; 0xB76B30
}
