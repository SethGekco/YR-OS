#include "color/colorscheme.h"

#include "library/alpha7.h"
#include "library/delta4.h"
#include "library/library.h"

// The executable's bytes at 0x83ED14.
unsigned char const PlayerColorToColorSchemeLUT[9] = {3, 11, 21, 29, 13, 25, 17, 15, 5};

// gamemd 0x69A310 PlayerColorToColorScheme(int playerColor)
// (?) named by behavior, see the header
int PlayerColorToColorScheme(int playerColor)
{
	if constexpr (Library::Points) {
		int scheme = 0;
		// LIBRARY Delta4 SkirmishUnlimitedColors= (Phobos 0.4).
		if (Library::Delta4::Skirmish_Scheme(playerColor, &scheme)) {
			return scheme;
		}
		if (Library::Alpha7::Color_Scheme(playerColor, &scheme)) {
			return scheme;
		}
	}
	if (playerColor == -2) {
		return PlayerColorToColorSchemeLUT[8];
	}
	// Unsigned compare: negative slots other than -2 fall through unchanged.
	if (static_cast<unsigned>(playerColor) < 9) {
		playerColor = static_cast<signed char>(PlayerColorToColorSchemeLUT[playerColor]);
	}
	return playerColor;
}
