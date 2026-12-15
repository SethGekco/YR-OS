// Library Gamma 2 (Ares 0.2): art. [Animation] CustomPalette= (~~~ the
// theater's three letters; a projectile through the animation of its
// name), [TechnoType] PassengerTurret= and AlternateTheaterArt= (Gamma 1
// built it from the 0.1 manual's hidden 0.2 block; it is Gamma 2's).

#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

// A surface of which only the pixel size matters (the drawer asks it).
class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

void Write_Palette(char const * name)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		return;
	}
	for (int i = 0; i < 0x300; ++i) {
		std::fputc(i % 64, file);
	}
	std::fclose(file);
}

AnimTypeClass * Anim(char const * id)
{
	AnimTypeClass * const type = new AnimTypeClass; // kept
	std::strcpy(type->ID, id);
	return type;
}

void TestPalettes()
{
	World & world = *worldPointer;
	int const oldTheater = world.Scenario.Theater;
	Write_Palette("G2CUSTOM.PAL");
	Write_Palette("G2LIBSNO.PAL");
	FakeSurface surface;
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &surface;
	static AnimTypeClass * const flash = Anim("G2FLASH");
	static AnimTypeClass * const lib = Anim("G2LIB");
	static AnimTypeClass * const plain = Anim("G2PLAIN");
	CCINIClass art;
	art.WriteString("G2FLASH", "CustomPalette", " G2CUSTOM.PAL ");
	art.WriteString("G2LIB", "CustomPalette", "G2LIB~~~.PAL");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Anim_Type(flash, &art);
	Check("gamma1: not read", Library::Gamma2::Custom_Palette("G2FLASH") == nullptr);
	Library::Select(Library::Id::Gamma2);
	Library::Read_Anim_Type(flash, &art);
	Library::Read_Anim_Type(lib, &art);
	Library::Read_Anim_Type(plain, &art);
	ConvertClass * const custom = Library::Gamma2::Custom_Palette("G2FLASH");
	Check("the file: a drawer", custom != nullptr && Library::Gamma2::Custom_Palette("g2flash") == custom);
	Check("no key: gamemd's", Library::Gamma2::Custom_Palette("G2PLAIN") == nullptr);
	world.Scenario.Theater = 1; // snow
	ConvertClass * const snowy = Library::Gamma2::Custom_Palette("G2LIB");
	Check("~~~ on snow: G2LIBSNO.PAL", snowy != nullptr && snowy != custom);
	world.Scenario.Theater = 0; // temperate: no G2LIBTEM.PAL
	Check("~~~ on temperate, no file: gamemd's", Library::Gamma2::Custom_Palette("G2LIB") == nullptr);
	CCINIClass later;
	later.WriteString("G2FLASH", "Rate", "5");
	Library::Read_Anim_Type(flash, &later);
	Check("a later read without the key keeps it", Library::Gamma2::Custom_Palette("G2FLASH") == custom);
	// Library Delta 4 (Phobos 0.4): a Tiled=yes animation's column too.
	ConvertClass * const stock = reinterpret_cast<ConvertClass *>(&art); // only compared
	Check("without Delta 4: the tiled column's ANIM.PAL", Library::Delta4::Tiled_Palette(flash, stock) == stock);
	Library::Select(Library::Id::Delta4);
	Check("delta4: the tiled column in CustomPalette=", Library::Delta4::Tiled_Palette(flash, stock) == custom);
	Check("delta4: no key, ANIM.PAL", Library::Delta4::Tiled_Palette(plain, stock) == stock);
	Library::Clear();
	Check("cleared: gamemd's", Library::Gamma2::Custom_Palette("G2FLASH") == nullptr);

	ScreenSurface::Primary = savedPrimary;
	world.Scenario.Theater = oldTheater;
	std::remove("G2CUSTOM.PAL");
	std::remove("G2LIBSNO.PAL");
}

void TestPassengerTurret()
{
	UnitTypeClass & bus = *new UnitTypeClass("G2BUS"); // kept
	bus.TurretCount = 3;
	bus.Turret = true;
	UnitTypeClass & van = *new UnitTypeClass("G2VAN");
	van.TurretCount = 3;
	van.Turret = true;
	CCINIClass rules;
	rules.WriteString("G2BUS", "PassengerTurret", "yes");
	FakeUnit unit;
	unit.Type = &bus;
	unit.CurrentTurretNumber = -1;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Techno_Type(&bus, &rules);
	Library::Read_Techno_Type(&van, &rules);
	Check("a multi-turret type", bus.HasMultipleTurrets());
	unit.Passengers.NumPassengers = 0;
	Library::Gamma2::Passenger_Turret(&unit);
	Check("no passengers: turret 0", unit.CurrentTurretNumber == 0);
	unit.Passengers.NumPassengers = 2;
	Library::Gamma2::Passenger_Turret(&unit);
	Check("two: turret 2", unit.CurrentTurretNumber == 2);
	unit.Passengers.NumPassengers = 5;
	Library::Gamma2::Passenger_Turret(&unit);
	Check("five: the last turret", unit.CurrentTurretNumber == 2);
	unit.Type = &van;
	unit.CurrentTurretNumber = 1;
	Library::Gamma2::Passenger_Turret(&unit);
	Check("no key: untouched", unit.CurrentTurretNumber == 1);
	unit.Type = &bus;
	Library::Select(Library::Id::Gamma1);
	Library::Gamma2::Passenger_Turret(&unit);
	Check("gamma1: untouched", unit.CurrentTurretNumber == 1);
	Library::Clear();
	unit.Passengers.NumPassengers = 0;
	unit.Type = nullptr;
}

void TestTheaterArt()
{
	World & world = *worldPointer;
	int const oldTheater = world.Scenario.Theater;
	CCINIClass * const oldRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	CCINIClass::INI_Rules = &rules;
	rules.WriteString("G2JUNK", "AlternateTheaterArt", "yes");
	CCINIClass::INI_Art.WriteString("G2JUNKA", "Sequence", "G2JUNKSEQ");
	UnitTypeClass & junk = *new UnitTypeClass("G2JUNK"); // kept
	world.Scenario.Theater = 1; // snow
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Theater_Art(&junk);
	Check("gamma1: not yet", std::strcmp(junk.ImageFile, "G2JUNK") == 0);
	Library::Select(Library::Id::Gamma2);
	Library::Gamma1::Theater_Art(&junk);
	Check("gamma2: the A section", std::strcmp(junk.ImageFile, "G2JUNKA") == 0);
	Library::Clear();
	CCINIClass::INI_Rules = oldRules;
	world.Scenario.Theater = oldTheater;
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestPalettes();
	TestPassengerTurret();
	TestTheaterArt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
