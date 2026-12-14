#include "library/gamma2.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <string>

// Not game functions: library Gamma 2, Ares 0.2; gamma2.h.

namespace Library {
namespace Gamma2 {

namespace {

// [GlobalControls] AllowBypassBuildLimit=, by difficulty: easy, medium,
// hard.
bool Bypass[3] = {false, false, false};

// Only the word yes (any case) lets a difficulty through.
bool Is_Yes(char const * word, int length)
{
	char const yes[] = "yes";
	if (length != 3) {
		return false;
	}
	for (int i = 0; i < 3; ++i) {
		char c = word[i];
		if (c >= 'A' && c <= 'Z') {
			c = static_cast<char>(c - 'A' + 'a');
		}
		if (c != yes[i]) {
			return false;
		}
	}
	return true;
}

// A word INIClass::ReadBool reads (its first letter: y, t, 1, n, f, 0).
bool Is_Boolean(char const * word, int length)
{
	if (length <= 0) {
		return false;
	}
	char const first = word[0];
	return first == 'y' || first == 'Y' || first == 't' || first == 'T' || first == '1' || first == 'n'
		|| first == 'N' || first == 'f' || first == 'F' || first == '0';
}

} // namespace

void Read_Build_Limits(CCINIClass * ini)
{
	if (ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	char value[0x80];
	if (ini->ReadString("GlobalControls", "AllowBypassBuildLimit", "", value, sizeof(value)) == 0) {
		return;
	}
	for (bool & entry : Bypass) {
		entry = false;
	}
	char const * at = value;
	for (int index = 0; index < 3; ++index) {
		while (*at == ' ' || *at == '\t') {
			++at;
		}
		char const * const start = at;
		while (*at != '\0' && *at != ',') {
			++at;
		}
		char const * end = at;
		while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
			--end;
		}
		int const length = static_cast<int>(end - start);
		// Gamma 5 (0.5) drops the page's warning that only yes works: the
		// entries read as booleans (1, true, yes).
		Bypass[index] = Gamma_Series() >= 5 ? length > 0 && (start[0] == 'y' || start[0] == 'Y' || start[0] == 't'
			|| start[0] == 'T' || start[0] == '1') : Is_Yes(start, length);
		if (!Bypass[index] && !Is_Boolean(start, length)) {
			std::string const entry(start, static_cast<std::size_t>(length));
			Strict_Error("GlobalControls", "AllowBypassBuildLimit", entry.c_str());
		}
		if (*at == '\0') {
			break;
		}
		++at;
	}
}

bool Team_Over_Limit(HouseClass const * house, TeamTypeClass const * type)
{
	if (!In_Series() || house == nullptr || type == nullptr || type->TaskForce == nullptr) {
		return false;
	}
	// AIDifficulty: 0 hard, 1 normal, 2 easy.
	int const difficulty = house->AIDifficulty;
	if (difficulty >= 0 && difficulty <= 2 && Bypass[2 - difficulty]) {
		return false;
	}
	TaskForceClass const * const force = type->TaskForce;
	int const entries = force->CountEntries < 6 ? force->CountEntries : 6;
	for (int i = 0; i < entries; ++i) {
		TechnoTypeClass const * const wanted = force->Entries[i].Type;
		int const amount = force->Entries[i].Amount;
		if (wanted == nullptr || amount <= 0 || wanted->BuildLimit <= 0) {
			continue;
		}
		// The house's live ones of the type: free to join, or in a team.
		int free = 0;
		int busy = 0;
		for (int k = 0; k < TechnoClass::Array.Count; ++k) {
			TechnoClass const * const techno = TechnoClass::Array.Items[k];
			if (techno == nullptr || techno->Owner != house || !techno->IsAlive || techno->GetTechnoType() != wanted) {
				continue;
			}
			bool const teamed = (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
				&& static_cast<FootClass const *>(techno)->Team != nullptr;
			if (teamed) {
				++busy;
			} else {
				++free;
			}
		}
		// More than the free ones must be built: the busy ones and the
		// whole entry over the limit.
		if (amount > free && busy + amount > wanted->BuildLimit) {
			return true;
		}
	}
	return false;
}

void Reset_Build_Limits()
{
	for (bool & entry : Bypass) {
		entry = false;
	}
}

} // namespace Gamma2
} // namespace Library
