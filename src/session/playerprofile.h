#pragma once

#include "runtime/refcountptr.h"
#include "runtime/wstring.h"

// (?) The player's online profile as the game keeps it in wolinfoMD.ini
// (RTTI name PlayerProfile, vtable 0x7F74F4, 0x44 bytes): one section per
// player name, lowercased, with the keys Server, Locale, LocaleVerified,
// Country, Color, Rank, Points, Wins, Losses, Disconnects, MatchByRes,
// UpdateTime and UpdateDate. Named by its RTTI name; the members by
// behavior (wave 19b, for Game::SendStatisticsPacket; the file's load and
// save converted in wave 20a). The executable's source file is
// WOLPersonaInformation.cpp (the string table calls name it).
class PlayerProfile : public RefCounted
{
public:
	// The fields as given (thiscall, 14 arguments, ret 0x38): the base's
	// count and Changed cleared, the strings copied (the time before the
	// date). `state` is +0x18 (see there).
	PlayerProfile(Wstring const & server, int locale, bool localeVerified, int state, int country, int color,
		int rank, int points, int wins, int losses, int disconnects, bool matchByRes, WideWstring const & updateDate,
		WideWstring const & updateTime);

	// A profile of nothing, for the tests of the counters (no such
	// constructor in the executable).
	PlayerProfile() = default;

	// The destructor (0x77A050) and the vtable's deleting one (slot 0,
	// 0x77B030, the same body; the memory freed when bit 0 of its
	// argument is set): the vtable stored, UpdateDate, UpdateTime and
	// Server destroyed in that order, then the base (RefCounted). Named by
	// its RTTI name.
	~PlayerProfile() override;

	// (?) The profile kept under `name`, read from wolinfoMD.ini, into
	// `profile` (1,292 bytes; a __fastcall in the executable with the
	// result's slot in ECX and `name` in EDX, returning the slot). The file
	// is made (empty) when missing; when it still cannot be found, or has
	// no section for the lowercased name, the defaults (Default) are the
	// answer. Named by behavior. Modelling: `profile` is the caller's
	// empty pointer, assigned, where the executable constructs it in place
	// in the caller's slot; the same profile ends up there, so no mod sees
	// the difference.
	static void Load(RefCountPtr & profile, Wstring const & name);

	// (?) The default profile (0x778710, 781 bytes, the same calling
	// convention as Load): the keys Server, Locale, Country, Color,
	// UpdateTime and UpdateDate of the section "_Default_" (the global
	// Wstring at 0xB73590) when wolinfoMD.ini has it; LocaleVerified and
	// +0x18 0, Rank, Points, Wins, Losses and Disconnects -1 (none kept),
	// MatchByRes true. Named by behavior.
	static void Default(RefCountPtr & profile);

	// (?) The profile written back to wolinfoMD.ini under `name` (its
	// lowercased copy; "_Default_" for an empty name), when Changed
	// (1,048 bytes, thiscall): every key, then Changed cleared. A non-empty
	// name is written only when bit 1 (2) of the Westwood Online options
	// (WOLAPIOptions, the registry) is clear. Named by behavior.
	void Save(Wstring const & name);

	// (?) A date or time as the file keeps it turned to the one shown
	// (0x778F30, 764 bytes, a __fastcall, ECX = `text`, EDX = `out`): the wide copy,
	// and the first English month abbreviation in it (Jan .. Dec, in that
	// order) replaced with the month's name from the string table
	// (TXT_JANUARY .. TXT_DECEMBER). Named by behavior.
	static void Localize_Months(Wstring const & text, WideWstring & out);

	// (?) The reverse, for Save (0x779230, 1,054 bytes, a __fastcall,
	// ECX = `text`, EDX = `out`): every month's name from the string table
	// found in the wide copy replaced with its English abbreviation (all
	// twelve tried, in order), then narrowed into `out`. Named by
	// behavior.
	static void Unlocalize_Months(WideWstring const & text, Wstring & out);

	// (?) `text` widened into `out` (0x779650, a __fastcall: ECX = `text`,
	// EDX = `out`; CharToWideRing of its buffer, WideWstring::Set), and
	// the reverse (0x779670: WideToCharRing, Wstring::Set). Beside the
	// month helpers; no caller in the executable reaches them. Wave 26
	// (w26b13); named by behavior.
	static void Widen(Wstring const & text, WideWstring & out);
	static void Narrow(WideWstring const & text, Wstring & out);

	// (?) `count` games added to Wins, Losses or Disconnects and the
	// profile marked Changed, unless the count is -1 (none kept): nothing
	// then (0x77A870, 0x77A890, 0x77A8B0). Named by behavior.
	void Add_Wins(int count);
	void Add_Losses(int count);
	void Add_Disconnects(int count);

	bool Changed = false;        // +0x08 (?) something to write back
	Wstring Server;              // +0x0C (?) the "Server" key
	int Locale = 0;              // +0x10 (?) the "Locale" key
	bool LocaleVerified = false; // +0x14 (?) the "LocaleVerified" key
	int State = 0;               // +0x18 (?) not a key: Load gives 1 for a verified locale, 3 for one not; Default 0
	int Country = 0;             // +0x1C (?) the "Country" key
	int Color = 0;               // +0x20 (?) the "Color" key
	int Rank = 0;                // +0x24 (?) the "Rank" key
	int Points = 0;              // +0x28 (?) the "Points" key
	int Wins = 0;                // +0x2C (?) the "Wins" key
	int Losses = 0;              // +0x30 (?) the "Losses" key
	int Disconnects = 0;         // +0x34 (?) the "Disconnects" key
	bool MatchByRes = false;     // +0x38 (?) the "MatchByRes" key
	WideWstring UpdateTime;      // +0x3C (?) the "UpdateTime" key, months localized
	WideWstring UpdateDate;      // +0x40 (?) the "UpdateDate" key, widened as it is
};
