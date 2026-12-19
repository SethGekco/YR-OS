// Library Delta 4 (Phobos 0.4): unlimited skirmish colours ([General]
// SkirmishUnlimitedColors=): a player colour is a [Colors] index, its
// scheme the entry's second (2 * index + 1); -2 and an index past the
// list keep gamemd's answer.

#include "w10a_world.h"

#include "color/colorscheme.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

// [AudioVisual] AnimRemapDefaultColorScheme= (Phobos 0.4, documented from
// 0.4.0.2): an owner-less AltPalette=yes animation in the named scheme.
void TestAnimDefault()
{
	ColorScheme * const first = new ColorScheme();
	ColorScheme * const green = new ColorScheme();
	first->ID = strdup("DarkRed");
	first->ShadeCount = 53;
	first->LightConvert = reinterpret_cast<LightConvertClass *>(0x10);
	green->ID = strdup("Green");
	green->ShadeCount = 53;
	green->LightConvert = reinterpret_cast<LightConvertClass *>(0x20);
	AnimTypeClass & glow = *new AnimTypeClass("D4CGLOW"); // kept
	glow.AltPalette = true;
	AnimClass * const anim = new AnimClass(&glow, CoordStruct{1280, 1280, 0}, 0, 1, 0x600u, 0, false); // kept
	anim->Owner = nullptr;
	CCINIClass rules;
	rules.WriteString("AudioVisual", "AnimRemapDefaultColorScheme", "Green");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
	};
	read(Library::Id::Delta3);
	Check("delta3: no owner, gamemd's", Library::Delta4::Alt_Palette(anim) == nullptr);
	read(Library::Id::Delta4);
	Check("delta4: no owner, the named scheme", Library::Delta4::Alt_Palette(anim) == green->LightConvert);
	read(Library::Id::Delta5);
	Check("delta5: the same", Library::Delta4::Alt_Palette(anim) == green->LightConvert);
	CCINIClass bare;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Read_General(&bare);
	Check("delta4: not given, gamemd's", Library::Delta4::Alt_Palette(anim) == nullptr);
	Library::Clear();
	first->LightConvert = nullptr;
	green->LightConvert = nullptr;
	delete first;
	delete green;
}

int main()
{
	static World world;
	TestAnimDefault();
	for (int index = 0; index < 60; ++index) {
		ColorScheme::Array.AddItem(nullptr);
	}
	CCINIClass rules;
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
	};

	read(Library::Id::Delta4);
	Check("not given: gamemd's eight", PlayerColorToColorScheme(4) == 13 && PlayerColorToColorScheme(0) == 3
		&& PlayerColorToColorScheme(-2) == 5);
	rules.WriteString("General", "SkirmishUnlimitedColors", "yes");
	read(Library::Id::Delta3);
	Check("delta3: gamemd's", PlayerColorToColorScheme(6) == 17 && PlayerColorToColorScheme(20) == 20);

	read(Library::Id::Delta4);
	// Index 6 is [Colors]'s seventh (Orange in the stock rules): scheme 13.
	Check("a [Colors] index: its second scheme", PlayerColorToColorScheme(6) == 13 && PlayerColorToColorScheme(0) == 1
		&& PlayerColorToColorScheme(20) == 41 && PlayerColorToColorScheme(29) == 59);
	Check("random and others below 0: gamemd's", PlayerColorToColorScheme(-2) == 5 && PlayerColorToColorScheme(-1) == -1);
	Check("past the list: gamemd's", PlayerColorToColorScheme(30) == 30);

	Library::Clear();
	Check("cleared", PlayerColorToColorScheme(6) == 17);
	ColorScheme::Array.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
