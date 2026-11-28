// HouseClass's scenario section (Read_INI), its colour from the scheme,
// the laser colour's scalings (Scale_Color, UpdateLaserColor), the base
// spacer test of the AI's placement, the computer player's money state,
// MakeEnemy by index and the three-byte colour set-up (wave 16b, middle
// range). The scenario's coin in the money state is predicted on a copy
// of its Randomizer (0x65C7E0, verified elsewhere).
//
// Expected values by hand from the disassembly, except the laser colours
// and TeamDelayTimer.Clock (the high word of the green part's double),
// which come from a Python model of the two scalings in double precision
// over the game's table square root (Math::sqrt 0x4CAC40, its table built
// as in src/runtime/math.cpp): the parts scaled to 240 over the length,
// held to 255, parts under 96 dropped, scaled again. The values checked
// are far from a whole number, and the doubles are compared to 1e-9, so
// the executable's chopped rounding gives the same. The base plan's
// reader (0x42EBE0) is real since wave 17a: the first section gives it
// two nodes. The palette objects of
// the schemes are raw storage with only the two fields the code reads.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"
#include "runtime/structures.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

using namespace W10a;

namespace {

// Check and failures are w10a_world.h's.
World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned Bit(int index) { return 1u << index; }

bool Same(WideChar const * a, char16_t const * b)
{
	for (int i = 0;; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
		if (a[i] == 0) {
			return true;
		}
	}
}

// Four houses of indices 0 .. 3 with their countries, lent to HouseClass's
// array, as in w11m_house_test.
struct Four
{
	Four()
	{
		char const * const names[4] = {"Americans", "Russians", "Africans", "Iraqis"};
		for (int i = 0; i < 4; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			std::strcpy(House[i].PlainName, names[i]);
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = &House[0];
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	~Four()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	HouseTypeClass Country[4];
	HouseClass House[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

// Six schemes (indices 0 .. 5) over 16-bit palettes of eight words each,
// with 5-6-5 shifts; scheme 5 is the white the code falls back to.
struct Schemes
{
	Schemes()
	{
		char const * const names[6] = {"Gold", "Black", "Teal", "Grey", "Red", "White"};
		for (int i = 0; i < 6; ++i) {
			LightConvertClass * const convert = reinterpret_cast<LightConvertClass *>(Raw[i]);
			convert->BytesPerPixel = 2;
			convert->PaletteData = Words[i];
			Scheme[i].LightConvert = convert;
			Scheme[i].ShadeCount = 53;
			Scheme[i].MainShadeIndex = i + 1;
			Scheme[i].ID = static_cast<char *>(std::malloc(8));
			std::strcpy(Scheme[i].ID, names[i]);
		}
		Words[0][1] = 0xFC00; // gold: 248, 128, 0
		Words[1][2] = 0x0000; // black
		Words[2][3] = 0x1234; // 16, 0x44, 0xA0
		Words[3][4] = 0xF81F; // 248, 0, 248
		Words[4][5] = 0xF800; // 248, 0, 0
		Words[5][6] = 0xFFFF; // 248, 252, 248
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;
	}
	~Schemes()
	{
		for (ColorScheme & scheme : Scheme) {
			scheme.LightConvert = nullptr; // not the schemes' to delete
		}
	}
	alignas(LightConvertClass) unsigned char Raw[6][sizeof(LightConvertClass)] = {};
	unsigned short Words[6][8] = {};
	unsigned char Bytes[8] = {};
	ColorScheme Scheme[6];
};

Schemes * schemesPointer = nullptr;

bool ColorIs(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

// VERIFIES 0x4F9F70
void TestMakeEnemyByIndex()
{
	world.Reset();
	Four four;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	a.Allies = Bit(1) | Bit(2);
	b.Allies = Bit(0);
	a.AngerNodes.AddItem(AngerStruct{&b, 5});
	a.MakeEnemy(1, false);
	// The house at index 1 of the array, as MakeEnemy(HouseClass *).
	Check("enemy by index: the alliance goes both ways", a.Allies == Bit(2) && b.Allies == 0);
	Check("enemy by index: angrier", a.AngerNodes.Count == 1 && a.AngerNodes.Items[0].AngerLevel == 6);
}

// VERIFIES 0x50E430
void TestSetColor()
{
	ColorStruct color{9, 9, 9};
	Set_Color(color, 1, 200, 255);
	Check("three bytes: red, green, blue", ColorIs(color, 1, 200, 255));
}

// VERIFIES 0x50B920
void TestScaleColor()
{
	// red, green, blue = 3, 0, 4: the length is 5; each part times 240
	// over 5.
	double red = 3.0, green = 0.0, blue = 4.0;
	HouseClass::Scale_Color(&red, &green, &blue);
	Check("scale: to a length of 240", red == 144.0 && green == 0.0 && blue == 192.0);

	red = 255.0, green = 255.0, blue = 255.0;
	HouseClass::Scale_Color(&red, &green, &blue);
	// The table's root of 195075 is 441.66955566 (the true one 441.67296):
	// 255 * 240 over it, 138.56513136 (Python model).
	double const grey = 138.56513136384075;
	Check("scale: white to 138.565", std::fabs(red - grey) < 1e-9 && std::fabs(green - grey) < 1e-9
		&& std::fabs(blue - grey) < 1e-9);

	red = 0.0, green = 0.0, blue = 0.0;
	HouseClass::Scale_Color(&red, &green, &blue);
	Check("scale: black becomes 255 each", red == 255.0 && green == 255.0 && blue == 255.0);

	// A NaN part: the sum of squares is NaN. Changed for Math::sqrt's NaN
	// answer (2e6d666): its fcom against 0.0f sets C3 for unordered, so the
	// root of NaN is 0 (it was the table's finite 2.2592553821e19, which
	// left the NaN part NaN and made the others 240 over it), and a length
	// of 0 makes all three parts 255, as black does.
	red = std::numeric_limits<double>::quiet_NaN(), green = 1.0, blue = 1.0;
	HouseClass::Scale_Color(&red, &green, &blue);
	Check("scale: a NaN part, 255 each", red == 255.0 && green == 255.0 && blue == 255.0);

	// A part of -3: -144.
	red = -3.0, green = 4.0, blue = 0.0;
	HouseClass::Scale_Color(&red, &green, &blue);
	Check("scale: negative parts stay negative", red == -144.0 && green == 192.0 && blue == 0.0);
}

// VERIFIES 0x50B840
void TestSetColorFromScheme()
{
	Schemes & schemes = *schemesPointer;
	HouseClass house;
	house.ColorSchemeIndex = 2;
	house.SetColorFromScheme();
	// 0x1234: red 0x1234 >> 11 = 2, << 3; green (0x1234 >> 5) & 0xFF =
	// 0x91, << 2 in a byte = 0x44; blue 0x34 << 3 in a byte = 0xA0.
	Check("scheme: the main shade's pixel unpacked", ColorIs(house.Color, 0x10, 0x44, 0xA0) && house.ColorSchemeIndex == 2);

	house.ColorSchemeIndex = -3;
	house.SetColorFromScheme();
	Check("scheme: a negative index becomes 5", house.ColorSchemeIndex == 5 && ColorIs(house.Color, 248, 252, 248));

	// A missing scheme (a null item): white, index 5.
	ColorScheme * const saved = ColorScheme::Array.Items[3];
	ColorScheme::Array.Items[3] = nullptr;
	house.ColorSchemeIndex = 3;
	house.Color = ColorStruct{1, 2, 3};
	house.SetColorFromScheme();
	ColorScheme::Array.Items[3] = saved;
	Check("scheme: a missing one forced to white", house.ColorSchemeIndex == 5 && ColorIs(house.Color, 248, 252, 248));

	// One byte a pixel: the palette's byte.
	LightConvertClass * const convert = schemes.Scheme[4].LightConvert;
	convert->BytesPerPixel = 1;
	convert->PaletteData = schemes.Bytes;
	schemes.Bytes[5] = 0xB7;
	Drawing::RedShiftLeft = 0;
	Drawing::RedShiftRight = 0;
	Drawing::GreenShiftLeft = 4;
	Drawing::GreenShiftRight = 1;
	// Shifts of 16 and more leave nothing of the 16-bit word; 8 and more
	// nothing of the byte.
	Drawing::BlueShiftLeft = 16;
	house.ColorSchemeIndex = 4;
	house.SetColorFromScheme();
	Check("scheme: a byte palette", ColorIs(house.Color, 0xB7, 0x16, 0));
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 8;
	house.SetColorFromScheme();
	Check("scheme: an 8-bit shift up empties the byte", ColorIs(house.Color, 0xB7, 0x16, 0));
	convert->BytesPerPixel = 2;
	convert->PaletteData = schemes.Words[4];
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

// VERIFIES 0x50BA00
void TestUpdateLaserColor()
{
	HouseClass house;
	auto Laser = [&](int r, int g, int b) {
		house.Color = ColorStruct{static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b)};
		house.LaserColor = ColorStruct{1, 2, 3};
		house.UpdateLaserColor();
		return house.LaserColor;
	};
	// Python model (the table root; second sum blue, green, red).
	Check("laser: gold", ColorIs(Laser(248, 128, 0), 213, 110, 0));
	Check("laser: black, 255 each scaled to 138.565", ColorIs(Laser(0, 0, 0), 138, 138, 138));
	// 22.0 and 93.5 under 96 dropped: blue alone, 240.005.
	Check("laser: teal, two parts dropped", ColorIs(Laser(0x10, 0x44, 0xA0), 0, 0, 240));
	Check("laser: near white", ColorIs(Laser(248, 252, 248), 137, 140, 137));
	Check("laser: a third part dropped", ColorIs(Laser(100, 200, 50), 107, 214, 0));
	Check("laser: grey, all three kept", ColorIs(Laser(1, 1, 1), 138, 138, 138));
	Check("laser: Color untouched", ColorIs(house.Color, 1, 1, 1));
}

// VERIFIES 0x50B760
void TestIsNearBaseSpacer()
{
	world.Reset();
	Four four;
	HouseClass & house = four.House[1];
	static BuildingTypeClass type;
	type.Shape = Foundation::_2x3; // 2 wide, 3 high
	RulesClass::Instance->AIBaseSpacing = 1;
	CellStruct const cell{5, 5};
	auto Near = [&](int x, int y, unsigned bits) {
		CellClass & marked = world.At(x, y);
		unsigned const saved = marked.BaseSpacerOfHouses;
		marked.BaseSpacerOfHouses = bits;
		bool const near = house.IsNearBaseSpacer(&type, cell);
		marked.BaseSpacerOfHouses = saved;
		return near;
	};
	SessionClass::Instance.GameMode = 0;
	Check("spacer: always in the campaign", house.IsNearBaseSpacer(&type, cell));
	SessionClass::Instance.GameMode = 3;
	Check("spacer: none", !house.IsNearBaseSpacer(&type, cell));
	// Spacing 1: x from 5 - 2 to below 5 + (2 + 2) + 1 (3 .. 9), y from 3
	// to below 5 + (3 + 2) + 1 (3 .. 10).
	Check("spacer: the near corner", Near(3, 3, Bit(1)));
	Check("spacer: the far corner", Near(9, 10, Bit(1)));
	Check("spacer: on the foundation", Near(5, 5, Bit(1) | Bit(4)));
	Check("spacer: one short before", !Near(2, 5, Bit(1)) && !Near(5, 2, Bit(1)));
	Check("spacer: one past the far edge", !Near(10, 5, Bit(1)) && !Near(5, 11, Bit(1)));
	Check("spacer: another house's bit", !Near(5, 5, Bit(0) | Bit(2)));
	// Spacing 0: 4 .. 7 by 4 .. 8.
	RulesClass::Instance->AIBaseSpacing = 0;
	Check("spacer 0: the corners", Near(4, 4, Bit(1)) && Near(7, 8, Bit(1)));
	Check("spacer 0: outside", !Near(3, 4, Bit(1)) && !Near(8, 8, Bit(1)) && !Near(7, 9, Bit(1)));
	RulesClass::Instance->AIBaseSpacing = 1;
	SessionClass::Instance.GameMode = 0;
}

// VERIFIES 0x509700
void TestUpdateAIState()
{
	world.Reset();
	Four four;
	HouseClass & house = four.House[1];
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	RulesClass & rules = *RulesClass::Instance;
	rules.AIAlternateProductionCreditCutoff = 1000;
	static BuildingTypeClass barracks, factory;
	barracks.ArrayIndex = 4;
	factory.ArrayIndex = 7;
	rules.BuildBarracks.Clear();
	rules.BuildWeapons.Clear();
	rules.BuildBarracks.AddItem(&barracks);
	rules.BuildWeapons.AddItem(&factory);
	SessionClass::Instance.GameMode = 3;

	auto Step = [&](int state, int money, AbstractType kind) {
		house.AIState_1E4 = state;
		house.Balance = money;
		house.UpdateAIState(kind);
		return house.AIState_1E4;
	};
	AbstractType const air = AbstractType::Aircraft;
	AbstractType const building = AbstractType::Building;

	Check("state 0: below the cutoff, 1 (2 for a building)", Step(0, 999, air) == 1 && Step(0, 999, building) == 2);
	Check("state 0: at the cutoff, stays", Step(0, 1000, air) == 0 && Step(0, 1000, building) == 0);
	Check("state 1: at the cutoff, back to 0", Step(1, 1000, air) == 0 && Step(1, 5000, building) == 0);
	Check("state 1: below, 2 for a building only", Step(1, 999, air) == 1 && Step(1, 999, building) == 2);
	Check("state 3: at the cutoff, stays; above, 0", Step(3, 1000, air) == 3 && Step(3, 1001, building) == 0);
	Check("state 4: no case", Step(4, 0, air) == 4 && Step(-1, 0, building) == -1);

	// State 2 without a barracks and a war factory: 1 unless for a
	// building; the random numbers untouched.
	Randomizer const before = scenario.Random;
	Check("state 2: at the cutoff, 0", Step(2, 1000, building) == 0);
	Check("state 2: nothing built, 1 unless for a building", Step(2, 0, air) == 1 && Step(2, 0, building) == 2);
	house.ActiveBuildingTypes.Increment(4); // a barracks only
	Check("state 2: a barracks only", Step(2, 0, air) == 1);
	house.ActiveBuildingTypes.Increment(7); // and a war factory
	house.PowerOutput = 100;
	house.PowerDrain = 101;
	Check("state 2: short of power", Step(2, 0, air) == 1);
	Check("state 2: no random number drawn so far", std::memcmp(&before, &scenario.Random, sizeof before) == 0);

	// Both, power enough: the scenario's coin (predicted on a copy).
	house.PowerDrain = 100;
	int kept = 0;
	int left = 0;
	bool agreed = true;
	for (int i = 0; i < 12; ++i) {
		Randomizer copy = scenario.Random;
		bool const keep = copy.RandomRanged(0, 1) != 0;
		int const after = Step(2, 0, air);
		agreed = agreed && after == (keep ? 2 : 1) && std::memcmp(&copy, &scenario.Random, sizeof copy) == 0;
		(keep ? kept : left) += 1;
	}
	Check("state 2: the coin keeps it or lets it go to 1", agreed && kept > 0 && left > 0);
	Randomizer copy = scenario.Random;
	copy.RandomRanged(0, 1);
	Step(2, 0, building);
	Check("state 2, a building: the coin drawn all the same", std::memcmp(&copy, &scenario.Random, sizeof copy) == 0
		&& house.AIState_1E4 == 2);

	// A house a human controls, or the campaign: nothing.
	house.IsHumanPlayer = true;
	Check("a human's house: nothing", Step(0, 0, air) == 0);
	house.IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 0;
	Check("the campaign: nothing", Step(0, 0, air) == 0);

	rules.BuildBarracks.Clear();
	rules.BuildWeapons.Clear();
	ScenarioClass::Instance = nullptr;
}

// VERIFIES 0x500B40
void TestReadIni()
{
	world.Reset();
	Four four;
	ScenarioClass scenario;
	scenario.TechLevel = 6;
	ScenarioClass::Instance = &scenario;
	RulesClass & rules = *RulesClass::Instance;
	rules.TeamDelays.Clear();
	rules.TeamDelays.AddItem(1000);
	rules.TeamDelays.AddItem(2000);
	rules.TeamDelays.AddItem(3000);
	Unsorted::CurrentFrame = 900;
	Unsorted::ScenarioInit = 1;
	Campaign::Difficulty = 0;

	HouseClass & house = four.House[1];
	four.Country[1].SideIndex = -1;
	four.Country[1].UIName = u"Russia";
	house.AIDifficulty = 2;
	house.RatioAITriggerTeam = 33;
	house.ColorSchemeIndex = 4;
	house.StartPoint = 7;
	house.Team = 8;
	house.AIGeneral = reinterpret_cast<IAIHouse *>(&house); // dropped, never called

	{
		CCINIClass ini;
		ini.WriteString("Russians", "TechLevel", "7");
		ini.WriteString("Russians", "Credits", "25");
		ini.WriteString("Russians", "PlayerControl", "yes");
		ini.WriteString("Russians", "IQ", "9");
		ini.WriteString("Russians", "Edge", "South");
		ini.WriteString("Russians", "Color", "Gold");
		ini.WriteString("Russians", "Allies", "Americans,Iraqis");
		ini.WriteString("Russians", "RatioTeamAircraft", "10");
		ini.WriteString("Russians", "RatioTeamUnits", "40");
		ini.WriteString("Russians", "PercentBuilt", "40");
		ini.WriteString("Russians", "NodeCount", "2");
		ini.WriteString("Russians", "000", "-3,7,8");
		ini.WriteString("Russians", "001", "NOSUCHTYPE,-2,300");
		house.Base.PercentBuilt = 5;
		house.Read_INI(ini);

		Check("ini: TechLevel, Credits times 100, PlayerControl", house.TechLevel == 7 && house.StartingCredits == 2500
			&& house.IsInPlayerControl);
		Check("ini: the player's campaign money on easy", house.Balance == 5000 + 2500);
		Check("ini: no UIName, the country's name copied", Same(house.UIName, u"Russia") && house.UINameString[0] == '\0');
		Check("ini: the short copy leaves the next words", house.StartPoint == 7 && house.Team == 8);
		Check("ini: the ratios (RatioAITriggerTeam's default the house's own)", house.RatioAITriggerTeam == 33
			&& house.RatioTeamAircraft == 10 && house.RatioTeamInfantry == 75 && house.RatioTeamBuildings == 40);
		Check("ini: no side becomes 0", house.SideIndex == 0);
		Check("ini: an IQ above MaxIQLevels becomes 1, both copies", house.IQLevel == 1 && house.IQLevel2 == 1);
		Check("ini: the edge", house.StartingEdge == 2);
		Check("ini: the colour scheme and its colour", house.ColorSchemeIndex == 0 && ColorIs(house.Color, 248, 128, 0));
		// Python model: 213.26897, 110.07431, 0 (the blue part under 96 is 0).
		Check("ini: the laser colour", ColorIs(house.LaserColor, 213, 110, 0));
		Check("ini: AIGeneral dropped", house.AIGeneral == nullptr);
		Check("ini: the allies", house.Allies == (Bit(0) | Bit(3)) && house.AltAllies == (Bit(0) | Bit(3)));
		Check("ini: the team delay", house.TeamDelayTimer.StartTime == 900 && house.TeamDelayTimer.TimeLeft == 3000 + 175);
		// The high word of 110.07431's double.
		Check("ini: the timer's middle word, the stack's leftover", static_cast<unsigned>(house.TeamDelayTimer.Clock) == 0x405B84C1u);
		// The base plan's reader (0x42EBE0, real since wave 17a) read the
		// house's own section: a '-' type is a number, an unknown ID -1.
		BaseNodeClass const * const nodes = house.Base.BaseNodes.Items;
		Check("ini: the base plan read, owned", house.Base.PercentBuilt == 40 && house.Base.BaseNodes.Count == 2
			&& nodes[0].BuildingTypeIndex == -3 && nodes[0].MapCoords.X == 7 && nodes[0].MapCoords.Y == 8
			&& nodes[1].BuildingTypeIndex == -1 && nodes[1].MapCoords.X == -2 && nodes[1].MapCoords.Y == 300
			&& house.Base.Owner == &house);
		house.Base.BaseNodes.Clear();
	}

	// UIName= (cut to 31 characters): the string table's text (no table
	// loaded: the fatal text) copied 32 units over UIName and the three
	// words after it, then cut at 20 units.
	{
		four.Country[1].SideIndex = 2;
		house.ColorSchemeIndex = 4;
		CCINIClass ini;
		ini.WriteString("Russians", "UIName", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
		ini.WriteString("Russians", "Color", "Black");
		ini.WriteString("Russians", "Credits", "3");
		house.Read_INI(ini);
		Check("ui name: the label cut to 31", std::strcmp(house.UINameString, "ABCDEFGHIJKLMNOPQRSTUVWXYZ01234") == 0);
		// "***FATAL*** String Manager faile": units 21 .. 26 are "nager ".
		Check("ui name: 20 units kept", Same(house.UIName, u"***FATAL*** String M"));
		Check("ui name: the copy runs on into StartPoint and Team", house.StartPoint == 0x00650067 && house.Team == 0x00200072);
		Check("ui name: TechLevel from the scenario, no player control", house.TechLevel == 6 && !house.IsInPlayerControl
			&& house.Balance == 300);
		Check("ui name: the side", house.SideIndex == 2);
		Check("ui name: an IQ of 0, no edge", house.IQLevel == 0 && house.IQLevel2 == 0 && house.StartingEdge == -1);
		// Black: all 255 before the second scaling, 138.565 each after.
		Check("ui name: black's laser colour", house.ColorSchemeIndex == 1 && ColorIs(house.Color, 0, 0, 0)
			&& ColorIs(house.LaserColor, 138, 138, 138));
		Check("ui name: the timer word", static_cast<unsigned>(house.TeamDelayTimer.Clock) == 0x40615215u);
		Check("ui name: no Allies= adds none", house.Allies == (Bit(0) | Bit(3)));
	}

	// The campaign's money by difficulty, held at 0; outside the campaign
	// the starting credits.
	auto Balance = [&](int difficulty, int gameMode, char const * credits) -> int {
		Campaign::Difficulty = difficulty;
		SessionClass::Instance.GameMode = gameMode;
		CCINIClass ini;
		ini.WriteString("Russians", "Credits", credits);
		ini.WriteString("Russians", "PlayerControl", "yes");
		ini.WriteString("Russians", "Color", "Teal");
		house.Read_INI(ini);
		SessionClass::Instance.GameMode = 0;
		Campaign::Difficulty = 0;
		return house.Balance;
	};
	Check("balance: normal", Balance(1, 0, "25") == 2500);
	Check("balance: hard, held at 0", Balance(2, 0, "25") == 0);
	Check("balance: hard", Balance(2, 0, "60") == 1000);
	Check("balance: easy", Balance(0, 0, "1") == 5100);
	Check("balance: multiplayer", Balance(0, 3, "25") == 2500);
	Check("balance case: the colour", ColorIs(house.Color, 0x10, 0x44, 0xA0));

	ScenarioClass::Instance = nullptr;
	Unsorted::ScenarioInit = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	static Schemes schemes;
	schemesPointer = &schemes;
	Check("six schemes, indices 0 .. 5", ColorScheme::Array.Count == 6 && ColorScheme::Array.Items[5] == &schemes.Scheme[5]);
	TestMakeEnemyByIndex();
	TestSetColor();
	TestScaleColor();
	TestSetColorFromScheme();
	TestUpdateLaserColor();
	TestIsNearBaseSpacer();
	TestUpdateAIState();
	TestReadIni();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
