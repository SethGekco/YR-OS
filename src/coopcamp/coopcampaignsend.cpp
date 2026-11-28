#include "coopcamp/coopcampaignclass.h"

#include "coopcamp/coopcampaignini.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "session/netsharelobby.h"
#include "text/stricmp.h"

#include <cstdio>
#include <cstring>

namespace {

// strcat (in line) into the 400-byte line: unbounded in the executable;
// cut at its end under FIX CoopSendLineBound (see Send_Options).
void Append(char (&line)[400], char const * text)
{
	if constexpr (Fixes::Enabled) {
		std::size_t at = std::strlen(line);
		while (*text != '\0' && at + 1 < sizeof(line)) {
			line[at++] = *text++;
		}
		line[at] = '\0';
		return;
	}
	std::strcat(line, text); // unbounded
}

} // namespace

// gamemd 0x49D680 CoopCampaignClass::Send_Options() (?)
bool CoopCampaignClass::Send_Options()
{
	if (!IsSet) { // +0x6C
		return false;
	}
	int const index = CampaignIndex; // +0x44
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance; // 0x89F518
	if (!campaigns.Loaded) { // 0x89F578
		campaigns.Load(); // 0x49DB00
	}
	if (index < 0 || index >= campaigns.Count) { // 0x89F574
		return false;
	}
	CoopCampaignINIClass::Entry const & entry = campaigns.Entries[index]; // 0x89F570, 0x4C bytes each

	char line[400]; // the executable's 400 bytes on the stack
	// FIX CoopSendLineBound: the executable strcats the map choices and the
	// two encoded names into its 400-byte stack line unbounded (past it for
	// long names, over its other locals); this cuts the line at its end.
	std::snprintf(line, sizeof(line), "C0,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", // 0x81F218
		CampaignIndex, MapIndex, Unknown68, // +0x44, +0x38, +0x68
		Scores[0], Scores[2], Scores[4], Scores[6], // +0x48, +0x50, +0x58, +0x60
		Scores[1], Scores[3], Scores[5], Scores[7]); // +0x4C, +0x54, +0x5C, +0x64
	for (int map = 0; map < MapCount; ++map) { // +0x40
		int choice = 0;
		for (int name = 0; name < 3; ++name) {
			if (Game_stricmp(entry.Maps[map][name], Maps[map]) == 0) { // +0x0C, 0x30C a map; +0x3C
				choice = name;
				break;
			}
		}
		char number[16];
		std::snprintf(number, sizeof(number), ",%d", choice); // 0x8190DC
		Append(line, number);
	}
	Append(line, ",-1,"); // 0x81F210
	Append(line, EncodeName(Player1Name)); // +0x00, 0x49B490's body in line
	Append(line, ",");                     // 0x817F70
	Append(line, EncodeName(Player2Name)); // +0x1C
	Debug::Log("@@@@ Sending campaign game option string: %s\n", line); // 0x4068E0, 0x81F1E0
	NetShare::Send_Public_Game_Options(line); // 0x5E3720
	Debug::Log("@@@@ Sent\n"); // 0x81F1D4
	return true;
}
