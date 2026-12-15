// Library Delta 4 (Phobos 0.4): the digital display. Types from
// [DigitalDisplayTypes] and the kinds' defaults ([AudioVisual]
// *.DefaultDigitalDisplayTypes=), a type's own list (DigitalDisplayTypes=)
// or none (DigitalDisplay.Disable=), shown with RA2MD.INI [Phobos]
// DigitalDisplay.Enable=: "value/max" (an infantry's value alone),
// Percentage=, ValueScaleDivisor=, the condition's colour, the box's
// corner plus Offset=, the houses that see it (the observer by
// VisibleToHouses.Observer=), a shape's frames and spacing. Text and
// shapes are recorded where they would be drawn. The hook
// (TechnoClass::DrawHealthBar) is checked by the code review.

#include "w10a_world.h"

#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace Library {
namespace Delta4 {
extern void (*Digit_Text)(WideChar const *, Point2D const &, unsigned, unsigned, RectangleStruct const *);
extern void (*Digit_Shape)(SHPStruct *, ConvertClass *, int, Point2D const &, RectangleStruct const *);
extern SHPStruct * (*Digit_Shape_File)(char const *);
} // namespace Delta4
} // namespace Library

namespace {

struct Text
{
	std::string Line;
	Point2D Where;
	unsigned Color;
	unsigned Style;
};
std::vector<Text> texts;
struct Mark
{
	int Frame;
	Point2D Where;
};
std::vector<Mark> marks;
SHPStruct digits{};

void Record_Text(WideChar const * line, Point2D const & where, unsigned color, unsigned style, RectangleStruct const *)
{
	std::string plain;
	for (WideChar const * c = line; *c != 0; ++c) {
		plain.push_back(static_cast<char>(*c));
	}
	texts.push_back(Text{plain, where, color, style});
}

void Record_Shape(SHPStruct *, ConvertClass *, int frame, Point2D const & where, RectangleStruct const *)
{
	marks.push_back(Mark{frame, where});
}

SHPStruct * Digits_File(char const *)
{
	return &digits;
}

HouseClass & House(int index)
{
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = index;
	house.Allies = 0;
	return house;
}

} // namespace

int main()
{
	static World world;
	RulesClass::Instance->ConditionYellow = 0.5;
	RulesClass::Instance->ConditionRed = 0.25;
	Library::Delta4::Digit_Text = Record_Text;
	Library::Delta4::Digit_Shape = Record_Shape;
	Library::Delta4::Digit_Shape_File = Digits_File;
	digits.Frames = 36;

	UnitTypeClass & tankType = *new UnitTypeClass("D4DTANK"); // kept
	tankType.Strength = 300;
	UnitTypeClass & plainType = *new UnitTypeClass("D4DPLAIN"); // kept
	plainType.Strength = 300;
	UnitTypeClass & ownType = *new UnitTypeClass("D4DOWN"); // kept
	ownType.Strength = 300;
	InfantryTypeClass & manType = *new InfantryTypeClass("D4DMAN"); // kept
	manType.Strength = 100;
	HouseClass & home = House(0);
	HouseClass & enemy = House(1);
	HouseClass::CurrentPlayer = &home;

	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &home;
	tank.Health = 200;
	FakeInfantry man;
	man.Type = &manType;
	man.Owner = &home;
	man.Health = 50;
	FakeUnit plain;
	plain.Type = &plainType;
	plain.Owner = &home;
	plain.Health = 30;
	FakeUnit own;
	own.Type = &ownType;
	own.Owner = &home;
	own.Health = 150;

	CCINIClass rules;
	rules.WriteString("DigitalDisplayTypes", "0", "D4DHP");
	rules.WriteString("DigitalDisplayTypes", "1", "D4DPCT");
	rules.WriteString("D4DHP", "Offset", "2,-3");
	rules.WriteString("D4DPCT", "Percentage", "yes");
	rules.WriteString("D4DPCT", "Anchor.Horizontal", "left");
	rules.WriteString("D4DPCT", "Anchor.Vertical", "bottom");
	rules.WriteString("D4DPCT", "Align", "left");
	rules.WriteString("D4DPCT", "Text.Background", "yes");
	rules.WriteString("AudioVisual", "Vehicles.DefaultDigitalDisplayTypes", "D4DHP");
	rules.WriteString("AudioVisual", "Infantry.DefaultDigitalDisplayTypes", "D4DHP");
	// A type named only in a list, with a shape.
	rules.WriteString("D4DOWN", "DigitalDisplayTypes", "D4DPCT,D4DSHAPE");
	rules.WriteString("D4DSHAPE", "Shape", "digits.shp");
	rules.WriteString("D4DSHAPE", "ValueScaleDivisor", "50");
	rules.WriteString("D4DSHAPE", "VisibleToHouses", "all");
	rules.WriteString("D4DSHAPE", "VisibleToHouses.Observer", "no");
	rules.WriteString("D4DPLAIN", "DigitalDisplay.Disable", "yes");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tankType, &plainType, &ownType, &manType}) {
			Library::Delta4::Read_Digit_Keys(type, &rules);
		}
	};
	Point2D const location{100, 100};
	RectangleStruct const bounds{0, 0, 640, 400};
	auto const draw = [&](TechnoClass & techno) {
		texts.clear();
		marks.clear();
		Library::Delta4::Draw_Digits(&techno, &location, &bounds);
	};
	unsigned const green = Drawing::RGB_To_Int(0, 255, 0);
	unsigned const yellow = Drawing::RGB_To_Int(255, 255, 0);

	CCINIClass::INI_RA2MD.WriteString("Phobos", "DigitalDisplay.Enable", "yes");
	read(Library::Id::Delta3);
	draw(tank);
	Check("delta3: none", texts.empty());
	CCINIClass::INI_RA2MD.WriteString("Phobos", "DigitalDisplay.Enable", "no");
	read(Library::Id::Delta4);
	draw(tank);
	Check("delta4, not enabled: none", texts.empty());
	CCINIClass::INI_RA2MD.WriteString("Phobos", "DigitalDisplay.Enable", "yes");
	read(Library::Id::Delta4);

	draw(tank);
	// The bar's right end (100 - 15 + 34) and top (100 - 25), plus 2,-3.
	Check("vehicle: value/max, right-aligned at the box's top right", texts.size() == 1 && texts[0].Line == "200/300"
		&& texts[0].Where.X == 121 && texts[0].Where.Y == 72 && texts[0].Style == 0x200 && texts[0].Color == green);
	tank.Health = 120;
	draw(tank);
	Check("vehicle: the yellow condition's colour", texts.size() == 1 && texts[0].Line == "120/300"
		&& (green == yellow || texts[0].Color == yellow));
	draw(man);
	Check("infantry: the value alone", texts.size() == 1 && texts[0].Line == "50");
	draw(plain);
	Check("DigitalDisplay.Disable=: none", texts.empty());

	// Its own list: the percentage (bottom left: 85, 125) and the shape.
	draw(own);
	Check("own list: percentage at the box's bottom left, left-aligned, background", texts.size() == 1
		&& texts[0].Line == "50%" && texts[0].Where.X == 85 && texts[0].Where.Y == 125 && texts[0].Style == 0x400);
	// 150/300 by 50: "3/6", yellow (frames 13, 32, 16), spaced 4 back
	// from the box's top right (119, 75) by three.
	bool shape = marks.size() == 3 && marks[0].Frame == 13 && marks[1].Frame == 32 && marks[2].Frame == 16;
	for (std::size_t i = 0; shape && i < marks.size(); ++i) {
		shape = marks[i].Where.X == 107 + 4 * static_cast<int>(i) && marks[i].Where.Y == 75;
	}
	Check("shape: the condition's frames, spaced, ending at the anchor", shape);

	// An enemy's: only VisibleToHouses=all shows.
	own.Owner = &enemy;
	draw(own);
	Check("enemy: the owner's not shown, all's shown", texts.empty() && marks.size() == 3);
	HouseClass::Observer = &home;
	own.Owner = &home;
	draw(own);
	Check("observer: VisibleToHouses.Observer= decides", texts.size() == 1 && marks.empty());
	HouseClass::Observer = nullptr;

	Library::Clear();
	draw(tank);
	Check("cleared", texts.empty() && marks.empty());
	for (FakeUnit * unit : {&tank, &plain, &own}) {
		RetireVehicle(*unit);
	}
	man.InLimbo = true;
	man.Type = nullptr;
	man.Owner = nullptr;
	CCINIClass::INI_RA2MD.WriteString("Phobos", "DigitalDisplay.Enable", "no");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
