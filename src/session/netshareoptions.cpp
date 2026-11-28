// The LAN lobby's game options as text (session/netsharequery.h), wave
// 21b (middle range).

#include "session/netsharequery.h"

#include "game/gameoptionsclass.h"
#include "pending/seams_wol.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "wol/options.h"

#include <cstdio>
#include <cstring>

char NetShare::LANOptionsPlayerText[0x200] = {}; // 0xABFF94

namespace {

// The caller's buffer (NetShare::Send_Game_Options: 0x208 bytes).
std::size_t const BufferSize = 0x208;

// sprintf (0x7C8EF4) at the end of LANOptionsPlayerText, unbounded there
// (FIX LANOptionsTextBound, named in LAN_Options_Text: it stops at the
// text's end).
template<class... Args>
void Append(char const * format, Args... args)
{
	char * const text = NetShare::LANOptionsPlayerText;
	std::size_t const length = std::strlen(text);
	if constexpr (Fixes::Enabled) {
		std::snprintf(text + length, sizeof(NetShare::LANOptionsPlayerText) - length, format, args...); // FIX LANOptionsTextBound
	} else {
		std::sprintf(text + length, format, args...);
	}
}

// The first part into the caller's buffer: sprintf, unbounded (FIX
// LANOptionsTextBound, named in LAN_Options_Text: BufferSize).
template<class... Args>
void Print(char * buffer, char const * format, Args... args)
{
	if constexpr (Fixes::Enabled) {
		std::snprintf(buffer, BufferSize, format, args...); // FIX LANOptionsTextBound
	} else {
		std::sprintf(buffer, format, args...);
	}
}

} // namespace

// gamemd 0x5DBB60 NetShare::LAN_Options_Text(char *) (?)
void NetShare::LAN_Options_Text(char * buffer)
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType const & config = session.Config;       // +0x18
	// The executable tests the description's address (never null) and
	// would make "" (0x889F64) otherwise.
	WideWstring const wide(reinterpret_cast<WideChar const *>(config.MapDescription)); // 0xA8B322; 0x7B66D0
	Wstring const description = Seam::Wstring_From_Wide_Packed(&wide); // 0x7B82E0; copied (0x7B4690)
	// FIX LANOptionsTextBound: the executable's sprintf and strcat write a
	// long text (long file names, many players) past the caller's 0x208
	// bytes (Send_Game_Options's buffer) and past the 0x200 of
	// LANOptionsPlayerText; this stops each write at its buffer's end (in
	// Print and Append too).
	Print(buffer, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%d,%d,%d,%s,%s:", // 0x831360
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
		static_cast<int>(static_cast<unsigned char>(session.unknown_8D0)), // 0xA8BB08, its low byte
		session.unknown_8CC,                   // 0xA8BB04
		session.ScenarioFilename,              // 0xA8B8E0
		session.unknown_8AA);                  // 0xA8BAE2

	std::memset(LANOptionsPlayerText, 0, sizeof(LANOptionsPlayerText)); // 0x80 dwords
	int const count = NodeNameType::Array.Count; // 0xA8DA84, read once
	for (int i = 0; i < count; ++i) {
		NodeNameType const * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		int const country = node->GetCountry();  // 0x696F10
		int const color = node->GetColor();      // 0x696F20
		int const start = node->GetStartPoint(); // 0x696F50
		int const team = node->GetTeam();        // 0x696F70
		Append("%s,%d,%d,%d,%d,%x,%x,%x,", WideToCharRing(node->Name), country, color, start, team, 0, 0, 0); // 0x7350C0; 0x831344
	}
	// The last character (the entry's ',') made ':'. Modelling: with no
	// nodes the executable writes the ':' into the byte before the text
	// (0xABFF93, padding after Serial that nothing reads); here nothing is
	// written.
	std::size_t const length = std::strlen(LANOptionsPlayerText);
	if (length > 0) {
		LANOptionsPlayerText[length - 1] = ':';
	}
	Append("%s", "@:"); // strcat 0x831340
	AISlotsStruct const & slots = config.AISlots; // 0xA8B27C
	for (int slot = 0; slot < 8; ++slot) {
		int country = slots.Countries[slot]; // 0xA8B29C
		if (country == -3) {
			country = -1; // quirk kept: only the LAN text maps -3 to -1
		}
		Append("%d,%d,%d,%d,%d,", slots.Difficulties[slot], country, slots.Colors[slot], slots.Starts[slot],
			slots.Allies[slot]); // 0x831330
	}
	// The prints (0x4068E0: "Size of options string is %d bytes",
	// "Options: %s") are compiled out.
	if constexpr (Fixes::Enabled) {
		std::size_t const used = std::strlen(buffer);
		if (used + 1 < BufferSize) {
			std::strncat(buffer, LANOptionsPlayerText, BufferSize - used - 1); // FIX LANOptionsTextBound
		}
	} else {
		std::strcat(buffer, LANOptionsPlayerText); // strcat, inline
	}
} // the description's destructor 0x7B46F0
