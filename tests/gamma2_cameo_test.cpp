// Library Gamma 2 (Ares 0.2): PCX cameos (CameoPCX=, AltCameoPCX=,
// SidebarPCX=).

#include "w10a_world.h"
#include "fakes.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

bool Is(char const * name, char const * expected)
{
	return name != nullptr && std::string(name) == expected;
}

unsigned short & Pixel(Surface & surface, int x, int y)
{
	unsigned short * const pixels = static_cast<unsigned short *>(surface.Lock(0, 0));
	surface.Unlock();
	return pixels[y * (surface.GetPitch() / 2) + x];
}

void TestCameos()
{
	InfantryTypeClass & soldier = *new InfantryTypeClass("G2KGI"); // kept: types outlive the arrays
	std::strcpy(soldier.ImageFile, "G2KGIART");
	soldier.Trainable = true;
	InfantryTypeClass & plain = *new InfantryTypeClass("G2KPLAIN");
	std::strcpy(plain.ImageFile, "G2KPLAIN");
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G2KSW");
	CCINIClass::INI_Art.WriteString("G2KGIART", "CameoPCX", "G2KGI.PCX");
	CCINIClass::INI_Art.WriteString("G2KGIART", "AltCameoPCX", "g2kgiv.pcx");
	CCINIClass ini;
	ini.WriteString("G2KSW", "SidebarPCX", "G2KSW.pcx");
	HouseClass & player = *new HouseClass; // kept
	player.Type = new HouseTypeClass("G2KHOME");
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	auto const read = [&]() {
		Library::Read_Techno_Type(&soldier, &ini);
		Library::Read_Techno_Type(&plain, &ini);
		Library::Read_Super_Weapon_Type(&storm, &ini);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: the SHP", Library::Gamma2::Cameo_PCX(&soldier, nullptr) == nullptr
		&& Library::Gamma2::Cameo_PCX(nullptr, &storm) == nullptr);

	Library::Select(Library::Id::Gamma2);
	read();
	Check("CameoPCX=, in lower case", Is(Library::Gamma2::Cameo_PCX(&soldier, nullptr), "g2kgi.pcx"));
	player.BarracksInfiltrated = true;
	Check("built veteran: AltCameoPCX=", Is(Library::Gamma2::Cameo_PCX(&soldier, nullptr), "g2kgiv.pcx"));
	player.BarracksInfiltrated = false;
	Check("no key: the SHP", Library::Gamma2::Cameo_PCX(&plain, nullptr) == nullptr);
	Check("SidebarPCX=", Is(Library::Gamma2::Cameo_PCX(nullptr, &storm), "g2ksw.pcx"));
	RectangleStruct const clip{0, 0, 6, 10};
	Check("a file no archive holds: the SHP",
		!Library::Gamma2::Draw_Cameo_PCX(&soldier, nullptr, Point2D{0, 0}, clip));

	// The copy: clipped, magenta left out.
	BSurface dest(10, 10);
	BSurface source(4, 3);
	unsigned short const magenta = static_cast<unsigned short>(
		((0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| ((0xFFu >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31)));
	for (int y = 0; y < 10; ++y) {
		for (int x = 0; x < 10; ++x) {
			Pixel(dest, x, y) = 1;
		}
	}
	for (int y = 0; y < 3; ++y) {
		for (int x = 0; x < 4; ++x) {
			Pixel(source, x, y) = static_cast<unsigned short>(100 + y * 4 + x);
		}
	}
	Pixel(source, 1, 1) = magenta;
	Check("blit", Library::Gamma2::Blit_Cameo(&dest, &source, Point2D{3, 2}, clip));
	Check("the picture's corner where asked", Pixel(dest, 3, 2) == 100 && Pixel(dest, 5, 4) == 110);
	Check("magenta leaves the sidebar", Pixel(dest, 4, 3) == 1);
	Check("past the clip: untouched", Pixel(dest, 6, 2) == 1 && Pixel(dest, 2, 2) == 1 && Pixel(dest, 3, 5) == 1);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: the SHP", Library::Gamma2::Cameo_PCX(&soldier, nullptr) == nullptr);
	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
}

} // namespace

int main()
{
	static World world;
	TestCameos();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
