#include "rules/powerups.h"

#include "platform/stricmp.h"

char const * const Powerups::Effects[Powerups::Count] = { // 0x7E523C
	"Money", "Unit", "HealBase", "Cloak", "Explosion", "Napalm", "Squad", "Darkness", "Reveal", "Armor", "Speed",
	"Firepower", "ICBM", "Invulnerability", "Veteran", "IonStorm", "Gas", "Tiberium", "Pod",
};

int Powerups::Weights[Powerups::Count] = {50, 20, 1, 3, 5, 5, 20, 1, 1, 10, 10, 10, 1, 3, 1, 1, 1, 1, 1}; // 0x81DA8C

int Powerups::Anims[Powerups::Count] = { // 0x81DAD8
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
};

bool Powerups::Naval[Powerups::Count] = {}; // 0x89ECC0

double Powerups::Arguments[Powerups::Count] = {}; // 0x89EC28

// gamemd 0x48DE70 Powerups::FindIndex(char const *) (?)
int Powerups::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Count; ++i) { // the 19 pointers 0x7E523C .. 0x7E5288
			if (Platform_Stricmp(name, Effects[i]) == 0) { // 0x7C8D20
				return i;
			}
		}
	}
	return 0;
}
