// Library Alpha 4's art keys (RockPatch 1.07): an animation's Palette=
// (tags_anims.htm: "Palette=test would load test.pal for the animation")
// and [General] DisableLoadScreenText= (tags_general.htm), as
// src/library/alpha4.cpp keeps them.
#include "library/alpha4.h"
#include "library/library.h"

#include "animtype/animtypeclass.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface of which only the pixel size matters (the drawer asks it).
class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

char const * const PaletteFile = "A4TEST.PAL";

AnimTypeClass * Anim(char const * id)
{
	AnimTypeClass * const type = new AnimTypeClass;
	std::strcpy(type->ID, id);
	return type;
}

void TestPalette()
{
	std::remove(PaletteFile);
	static AnimTypeClass * const flash = Anim("A4FLASH");
	static AnimTypeClass * const spark = Anim("A4SPARK");
	static AnimTypeClass * const plain = Anim("A4PLAIN");
	CCINIClass ini;
	ini.WriteString("A4FLASH", "Palette", "A4TEST");
	ini.WriteString("A4SPARK", "Palette", "a4test");

	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Library::Read_Anim_Type(flash, &ini);
	Check("alpha3: Palette= not read", Library::Alpha4::Anim_Palette(flash) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Anim_Type(flash, &ini);
	Library::Read_Anim_Type(spark, &ini);
	Library::Read_Anim_Type(plain, &ini);
	Check("alpha4, no file: gamemd's palette", Library::Alpha4::Anim_Palette(flash) == nullptr);
	Check("alpha4, no key: gamemd's palette", Library::Alpha4::Anim_Palette(plain) == nullptr);

	// The file (six-bit colours, 768 bytes), read once the library is
	// reset: one drawer for the name in any case.
	std::FILE * const file = std::fopen(PaletteFile, "wb");
	Check("palette file made", file != nullptr);
	if (file == nullptr) {
		return;
	}
	for (int i = 0; i < 0x300; ++i) {
		std::fputc(i % 64, file);
	}
	std::fclose(file);
	FakeSurface surface;
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &surface;
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Anim_Type(flash, &ini);
	Library::Read_Anim_Type(spark, &ini);
	ConvertClass * const made = Library::Alpha4::Anim_Palette(flash);
	Check("alpha4, the file: a drawer", made != nullptr);
	Check("alpha4: the same drawer again, and for the name in another case",
		Library::Alpha4::Anim_Palette(flash) == made && Library::Alpha4::Anim_Palette(spark) == made);

	// A later read without the key keeps it.
	CCINIClass later;
	later.WriteString("A4FLASH", "Rate", "5");
	Library::Read_Anim_Type(flash, &later);
	Check("alpha4: a later read without the key keeps it", Library::Alpha4::Anim_Palette(flash) == made);

	// Another series chosen: gamemd's palette.
	Library::Select(Library::Id::Alpha3);
	Check("alpha3 chosen after: gamemd's palette", Library::Alpha4::Anim_Palette(flash) == nullptr);
	Library::Clear();
	Check("cleared: gamemd's palette", Library::Alpha4::Anim_Palette(flash) == nullptr);
	ScreenSurface::Primary = savedPrimary;
	std::remove(PaletteFile);
}

void TestLoadScreenText()
{
	CCINIClass ini;
	ini.WriteString("General", "DisableLoadScreenText", "yes");
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Library::Read_General(&ini);
	Check("alpha3: texts drawn", !Library::Alpha4::Load_Screen_Text_Disabled());
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4, not given: texts drawn", !Library::Alpha4::Load_Screen_Text_Disabled());
	Library::Read_General(&ini);
	Check("alpha4: DisableLoadScreenText=yes", Library::Alpha4::Load_Screen_Text_Disabled());
	CCINIClass later;
	later.WriteString("General", "Name", "x");
	Library::Read_General(&later);
	Check("alpha4: a later read without the key keeps it", Library::Alpha4::Load_Screen_Text_Disabled());
	Library::Clear();
	Check("cleared: texts drawn", !Library::Alpha4::Load_Screen_Text_Disabled());
}

} // namespace

int main()
{
	TestPalette();
	TestLoadScreenText();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
