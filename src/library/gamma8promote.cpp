// Library Gamma 8 (Ares 0.C): promotion sounds, EVA and flashing
// (new/promotion): [AudioVisual] VeteranFlashTimer; [TechnoType]
// Promote.VeteranSound, Promote.EliteSound, Promote.VeteranFlash,
// Promote.EliteFlash, EVA.VeteranPromoted, EVA.ElitePromoted; gamma8.h.

#include "library/gamma8.h"

#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

#include <optional>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma8 {

namespace {

struct PromoteKeys
{
	std::optional<int> Sounds[2];       // Promote.VeteranSound=, .EliteSound= (VocClass indices, -1 none)
	std::optional<int> Flashes[2];      // Promote.VeteranFlash=, .EliteFlash= (frames)
	std::optional<std::string> Evas[2]; // EVA.VeteranPromoted=, EVA.ElitePromoted=
};

std::unordered_map<TechnoTypeClass const *, PromoteKeys> Promotes;
int Veteran_Flash_Timer = 0; // [AudioVisual] VeteranFlashTimer=

PromoteKeys const * Keys_Of(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return nullptr;
	}
	auto const found = Promotes.find(techno->GetTechnoType());
	return found != Promotes.end() ? &found->second : nullptr;
}

} // namespace

void Read_Promote_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const Sounds[2] = {"Promote.VeteranSound", "Promote.EliteSound"};
	static char const * const Flashes[2] = {"Promote.VeteranFlash", "Promote.EliteFlash"};
	static char const * const Evas[2] = {"EVA.VeteranPromoted", "EVA.ElitePromoted"};
	for (int rank = 0; rank < 2; ++rank) {
		char value[0x40];
		if (ini->Exists(section, Sounds[rank])) {
			ini->ReadString(section, Sounds[rank], "", value, sizeof(value));
			Promotes[type].Sounds[rank] = value[0] != '\0' && Game_stricmp(value, "none") != 0
				? VocClass::FindIndex(value) : -1;
		}
		if (ini->Exists(section, Flashes[rank])) {
			Promotes[type].Flashes[rank] = ini->ReadInteger(section, Flashes[rank], 0);
		}
		if (ini->Exists(section, Evas[rank])) {
			ini->ReadString(section, Evas[rank], "", value, sizeof(value));
			Promotes[type].Evas[rank] = Game_stricmp(value, "none") != 0 ? std::string(value) : std::string();
		}
	}
}

void Read_Promote_General(CCINIClass * ini)
{
	if (In_Series() && ini != nullptr) {
		Veteran_Flash_Timer = ini->ReadInteger("AudioVisual", "VeteranFlashTimer", Veteran_Flash_Timer);
	}
}

int Promote_Sound(TechnoClass const * techno, bool elite, int stock)
{
	PromoteKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->Sounds[elite] ? *keys->Sounds[elite] : stock;
}

int Promote_Flash(TechnoClass const * techno, bool elite, int stock)
{
	if (!In_Series()) {
		return stock;
	}
	PromoteKeys const * const keys = Keys_Of(techno);
	if (keys != nullptr && keys->Flashes[elite]) {
		return *keys->Flashes[elite];
	}
	return elite ? stock : Veteran_Flash_Timer;
}

char const * Promote_Eva(TechnoClass const * techno, bool elite, char const * stock)
{
	PromoteKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr || !keys->Evas[elite]) {
		return stock;
	}
	return keys->Evas[elite]->empty() ? nullptr : keys->Evas[elite]->c_str(); // none: VoxClass::Play's null
}

void Reset_Promote()
{
	Promotes.clear();
	Veteran_Flash_Timer = 0;
}

} // namespace Gamma8
} // namespace Library
