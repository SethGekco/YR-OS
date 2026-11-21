// The game options as the online host sends them (wol/options.h), wave 21w.

#include "wol/options.h"

#include "game/gameoptionsclass.h"
#include "ipx/ipxaddressclass.h"
#include "pending/seams_wol.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"

#include <cstdio>
#include <cstring>

int Unsorted::Seed = 0;                  // 0xA8ED94
char WOL::OptionsPlayerText[0x200] = {}; // 0xB76C24

namespace {

// The caller's buffer (NetShare::Send_Game_Options: 0x208 bytes).
std::size_t const BufferSize = 0x208;

// The session's string at +0x8AA (0xA8BAE2). MERGE: that member is not
// declared in session/sessionclass.h yet (another agent's header; NEEDS);
// until it is, the text is empty.
template<class Session>
char const * Session_8AA(Session const & session)
{
	if constexpr (requires { session.unknown_8AA[0]; }) {
		return session.unknown_8AA;
	} else {
		(void)session;
		return "";
	}
}

// The session's word at +0x2FF8 for row `row` (0xA8E230, eight words in
// YRpp's unknown_2854 run). MERGE: not declared in session/sessionclass.h
// yet (NEEDS: unknown_2FF8[8]); until it is, 0.
template<class Session>
unsigned Session_2FF8(Session const & session, int row)
{
	if constexpr (requires { session.unknown_2FF8[0]; }) {
		return static_cast<unsigned>(session.unknown_2FF8[row]);
	} else {
		(void)session;
		(void)row;
		return 0;
	}
}

// sprintf (0x7C8EF4) at the end of OptionsPlayerText (unbounded there;
// here it stops at the buffer's end).
template<class... Args>
void Append(char const * format, Args... args)
{
	std::size_t const length = std::strlen(WOL::OptionsPlayerText);
	std::snprintf(WOL::OptionsPlayerText + length, sizeof(WOL::OptionsPlayerText) - length, format, args...);
}

} // namespace

// gamemd 0x77E430 WOL::Options_Text(char *) (?)
void WOL::Options_Text(char * buffer)
{
	SessionClass const & session = SessionClass::Instance;
	GameOptionsType const & config = session.Config;
	// The executable tests the description's address (never null) and
	// would make "" (0x889F64) otherwise.
	WideWstring const wide(reinterpret_cast<WideChar const *>(config.MapDescription)); // 0xA8B322; 0x7B66D0
	Wstring const description = Seam::Wstring_From_Wide_Packed(&wide); // 0x7B82E0; copied (0x7B4690)
	// Deliberate change: the writes stop at the caller's 0x208 bytes (the
	// executable's sprintf and strcat are unbounded).
	std::snprintf(buffer, BufferSize, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%d,%d,%d,%s,%s:", // 0x831360
		Unsorted::Seed,                        // 0xA8ED94
		GameOptionsClass::Instance.GameSpeed,  // 0xA8EB60
		config.GameSpeed,                      // 0xA8B268
		config.Money,                          // 0xA8B25C
		config.UnitCount,                      // 0xA8B270
		static_cast<int>(config.ShortGame),    // 0xA8B262
		static_cast<int>(config.SWAllowed),    // 0xA8B263
		static_cast<int>(config.BuildOffAlly), // 0xA8B264
		static_cast<int>(config.MCVRedeploy),  // 0xA8B320
		static_cast<int>(config.Crates),       // 0xA8B261
		config.MPModeIndex,                    // 0xA8B250
		GameOptionsClass::Instance.CampDifficulty, // 0xA8EB68
		description.PeekBuffer(),              // 0x7B5400
		session.ScenarioMaxPlayers,            // 0xA8BB0C
		static_cast<int>(static_cast<unsigned char>(session.unknown_8D0)), // 0xA8BB08
		session.unknown_8CC,                   // 0xA8BB04
		session.ScenarioFilename,              // 0xA8B8E0
		Session_8AA(session));                 // 0xA8BAE2

	std::memset(OptionsPlayerText, 0, sizeof(OptionsPlayerText)); // 0x80 words
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read once there
		NodeNameType const * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		int const country = node->GetCountry();  // 0x696F10
		int const color = node->GetColor();      // 0x696F20
		int const start = node->GetStartPoint(); // 0x696F50
		int const team = node->GetTeam();        // 0x696F70
		unsigned address = 0;
		unsigned firewall = 0;
		unsigned extra = 0;
		for (int row = 0; row < 8; ++row) {
			NodeNameType const * const rowNode = session.PlayerRowNodes[row]; // 0xA8DA90
			char const * const name = WideToCharRing(node->Name);   // 0x7350C0
			// Deliberate guard: an empty row (a null name) never matches
			// (the executable's _stricmp reads through null).
			if (rowNode == nullptr) {
				continue;
			}
			if (Game_stricmp(name, WideToCharRing(rowNode->Name)) == 0) { // 0x7C8D20
				unsigned char network[4] = {};
				unsigned char nodeAddress[6] = {};
				unsigned short port = 0;
				session.unknown_2994[row].Get(network, nodeAddress, &port); // 0x53ED60; 0xA8DBCC
				std::memcpy(&address, nodeAddress, sizeof(address)); // its first four bytes
				firewall = session.PlayerFirewall[row]; // 0xA8DC2C
				extra = Session_2FF8(session, row);     // 0xA8E230
				break;
			}
		}
		Wstring name;
		name.FromWide(WideWstring(node->Name)); // 0x7B66D0; 0x7B7F90
		Append("%s,%d,%d,%d,%d,%x,%x,%x,", name.PeekBuffer(), country, color, start, team, address, firewall,
			extra); // 0x831344
	}
	// The last character (the entry's ',') made ':'. Deliberate guard:
	// with no nodes the executable writes the ':' into the byte before the
	// text; here nothing is written.
	std::size_t const length = std::strlen(OptionsPlayerText);
	if (length > 0) {
		OptionsPlayerText[length - 1] = ':';
	}
	Append("%s", "@:"); // strcat 0x831340
	AISlotsStruct const & slots = config.AISlots; // 0xA8B27C
	for (int slot = 0; slot < 8; ++slot) {
		Append("%d,%d,%d,%d,%d,", slots.Difficulties[slot], slots.Countries[slot], slots.Colors[slot],
			slots.Starts[slot], slots.Allies[slot]); // 0x831330
	}
	std::size_t const used = std::strlen(buffer);
	if (used + 1 < BufferSize) {
		std::strncat(buffer, OptionsPlayerText, BufferSize - used - 1); // strcat, inline
	}
}
