// The palette a techno is drawn with: TechnoClass::GetRemapColour (wave
// 12b, upper range).
// VERIFIES 0x705D70
//
// Expected values by hand from the disassembly. The light converts are
// stand-in addresses, only compared (each is cleared before its scheme is
// deleted). The disguised vehicle is not clearly visible to the player
// because its cell has no disguise sensor (CellClass::DisguiseSensors_
// InclHouse, verified elsewhere).
#include "w10a_world.h"

#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "runtime/fixes.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

LightConvertClass * Token(int index)
{
	static char tokens[8];
	return reinterpret_cast<LightConvertClass *>(&tokens[index]);
}

void TestRemap()
{
	int const first = ColorScheme::Array.Count;
	ColorScheme * schemes[3] = {};
	for (int i = 0; i < 3; ++i) {
		schemes[i] = new ColorScheme();
		schemes[i]->LightConvert = Token(i);
	}
	HouseTypeClass country;
	HouseClass owner;
	owner.Type = &country;
	owner.ColorSchemeIndex = first + 1;
	HouseClass disguise;
	disguise.Type = &country;
	disguise.ColorSchemeIndex = first + 2;
	HouseClass player;
	player.Type = &country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 1;

	UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
	// FIX RemapColourNoOwner: the executable reads a missing owner.
	if constexpr (Fixes::Enabled) {
		Check("no owner: none", unit.GetRemapColour() == nullptr);
	}
	unit.Owner = &owner;
	Check("the owner's scheme", unit.GetRemapColour() == Token(1));

	// Disguised as another house and not clearly visible: that house's.
	unit.Disguised = true;
	unit.DisguisedAsHouse = &disguise;
	Check("disguised, unseen: the disguise house's scheme", unit.GetRemapColour() == Token(2));
	unit.DisguisedAsHouse = nullptr;
	Check("disguised as no house: the owner's scheme", unit.GetRemapColour() == Token(1));
	unit.DisguisedAsHouse = &disguise;
	// Owned by the player: the blink cycle decides; 64 frames past the
	// disguise's making the vehicle is clearly visible (phase 128).
	HouseClass::CurrentPlayer = &owner;
	unit.DisguiseCreationFrame = Unsorted::CurrentFrame - 64;
	Check("disguised, the player's own, visible in the cycle: the owner's scheme", unit.GetRemapColour() == Token(1));
	HouseClass::CurrentPlayer = &player;
	unit.Disguised = false;
	Check("not disguised: the owner's scheme", unit.GetRemapColour() == Token(1));

	// A type with a palette of its own: its scheme at the owner's colour.
	DynamicVectorClass<ColorScheme *> palette;
	for (int i = 0; i <= first + 1; ++i) {
		palette.AddItem(schemes[0]);
	}
	type.Palette = &palette;
	unit.Disguised = true;
	Check("the type's palette, whatever the disguise", unit.GetRemapColour() == Token(0));
	type.Palette = nullptr;
	unit.Disguised = false;
	unit.DisguisedAsHouse = nullptr;

	unit.Owner = nullptr;
	unit.Type = nullptr;
	owner.Type = nullptr;
	disguise.Type = nullptr;
	player.Type = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	for (ColorScheme * scheme : schemes) {
		scheme->LightConvert = nullptr;
		delete scheme;
	}
}

} // namespace

int main()
{
	static World world;
	TestRemap();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
