// Library Delta 3 (Phobos 0.3), batch d-8a: the power delta counter
// (Power_Delta), the extended tooltips' build time (Build_Frames against
// TechnoClass::TimeToBuild, Delta 1's Extended_Tip), the tooltips'
// background and blur (Tip_Background) and wrap (Tip_Wrap), Quicksave and
// the harvester counter's Chrono Miner (src/library/delta3sidebar.cpp,
// delta2ui.cpp). The drawing hooks (TabDataClass::Draw and its update,
// CCToolTip::Draw) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern bool (*Quick_Save)(char const *, WideChar const *);
}
} // namespace Library

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void TestPower(HouseClass & house)
{
	INIClass ui;
	ui.WriteString("Sidebar", "PowerDelta.Show", "yes");
	int delta = 0;
	int state = -1;
	Choose(Library::Id::Delta2);
	Library::Delta3::Read_UI_Keys(&ui);
	Check("Delta2: no counter", !Library::Delta3::Power_Delta(&delta, &state));

	Choose(Library::Id::Delta3);
	auto power = [&](int output, int drain) {
		house.PowerOutput = output;
		house.PowerDrain = drain;
		delta = 0;
		state = -1;
		return Library::Delta3::Power_Delta(&delta, &state);
	};
	Check("100 of 50: +50, green", power(100, 50) && delta == 50 && state == Library::Delta3::PowerGreen);
	Check("80 of 100 drained: yellow", power(100, 80) && delta == 20 && state == Library::Delta3::PowerYellow);
	Check("75 of 100: still green", power(100, 75) && state == Library::Delta3::PowerGreen);
	Check("all of it: yellow, not red", power(100, 100) && delta == 0 && state == Library::Delta3::PowerYellow);
	Check("120 of 100: -20, red", power(100, 120) && delta == -20 && state == Library::Delta3::PowerRed);
	Check("neither: yellow", power(0, 0) && delta == 0 && state == Library::Delta3::PowerYellow);
	Check("a drain, no output: red", power(0, 10) && delta == -10 && state == Library::Delta3::PowerRed);
	house.PowerBlackoutTimer.Start(100);
	Check("blacked out: grey", power(100, 50) && state == Library::Delta3::PowerGrey);
	house.PowerBlackoutTimer.Start(0);
	Check("changed since drawn", Library::Delta3::Power_Changed());

	INIClass shares;
	shares.WriteString("Sidebar", "PowerDelta.Show", "yes");
	shares.WriteString("Sidebar", "PowerDelta.ConditionYellow", "50%");
	shares.WriteString("Sidebar", "PowerDelta.ConditionRed", "0.9");
	Library::Delta3::Read_UI_Keys(&shares);
	Check("ConditionYellow=50%", power(100, 60) && state == Library::Delta3::PowerYellow);
	Check("ConditionRed=0.9", power(100, 95) && state == Library::Delta3::PowerRed);
	INIClass off;
	off.WriteString("Sidebar", "PowerDelta.Show", "no");
	off.WriteString("Sidebar", "PowerDelta.ConditionYellow", "75%");
	off.WriteString("Sidebar", "PowerDelta.ConditionRed", "100%");
	Library::Delta3::Read_UI_Keys(&off);
	Check("Show=no: no counter", !power(100, 50));
	// Delta 4: RA2MD.INI [Phobos] ShowPowerDelta=no hides it.
	Choose(Library::Id::Delta4);
	Library::Delta3::Read_UI_Keys(&ui);
	Check("delta4: the counter", power(100, 50));
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "ShowPowerDelta", false);
	Library::Delta4::Read_User_Toggles();
	Check("delta4 ShowPowerDelta=no: no counter", !power(100, 50));
	CCINIClass::INI_RA2MD.Clear("Phobos", "ShowPowerDelta");
	Library::Delta4::Read_User_Toggles();
	house.PowerOutput = 0;
	house.PowerDrain = 0;
	Library::Clear();
}

void TestBuildTime(HouseClass & house)
{
	UnitTypeClass & tank = *new UnitTypeClass("D3SBTANK"); // kept
	tank.Cost = 1000;
	tank.BuildTimeMultiplier = 1.0f;
	BuildingTypeClass & wall = *new BuildingTypeClass("D3SBWALL"); // kept
	wall.Cost = 100;
	wall.BuildTimeMultiplier = 1.0f;
	wall.Wall = true;
	house.NumWarFactories = 1;
	FakeUnit unit;
	unit.Type = &tank;
	unit.Owner = &house;
	FakeBuilding & piece = *new FakeBuilding; // kept
	piece.Type = &wall;
	piece.Owner = &house;

	Choose(Library::Id::Delta2);
	Check("Delta2: none", Library::Delta3::Build_Frames(&tank, &house) == -1);
	Choose(Library::Id::Delta3);
	Check("TimeToBuild's: full power", Library::Delta3::Build_Frames(&tank, &house) == unit.TimeToBuild()
		&& unit.TimeToBuild() > 0);
	house.PowerOutput = 50;
	house.PowerDrain = 100;
	Check("TimeToBuild's: low power", Library::Delta3::Build_Frames(&tank, &house) == unit.TimeToBuild());
	house.PowerOutput = 0;
	house.PowerDrain = 0;
	int const one = unit.TimeToBuild();
	house.NumWarFactories = 3;
	float const multiple = RulesClass::Instance->MultipleFactory;
	RulesClass::Instance->MultipleFactory = 0.8f;
	Check("TimeToBuild's: three factories", Library::Delta3::Build_Frames(&tank, &house) == unit.TimeToBuild()
		&& unit.TimeToBuild() < one);
	RulesClass::Instance->MultipleFactory = multiple;
	house.NumWarFactories = 1;
	Check("TimeToBuild's: a wall", Library::Delta3::Build_Frames(&wall, &house) == piece.TimeToBuild());

	// In the extended tip.
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	CCINIClass tips;
	tips.WriteString("ToolTips", "ExtendedToolTips", "yes");
	Library::Delta1::Read_UI_Keys(&tips);
	auto has_time = [&]() {
		WideChar const * const tip = Library::Delta1::Extended_Tip(AbstractType::UnitType, tank.ArrayIndex);
		std::u16string const text(tip != nullptr ? reinterpret_cast<char16_t const *>(tip) : u"");
		char buffer[0x20];
		int const seconds = unit.TimeToBuild() / 15;
		std::snprintf(buffer, sizeof(buffer), "%d:%02d", seconds / 60, seconds % 60);
		std::u16string time(u"⌚");
		for (char const * c = buffer; *c != '\0'; ++c) {
			time.push_back(static_cast<char16_t>(*c));
		}
		return tip == nullptr ? -1 : text.find(time) != std::u16string::npos ? 1 : 0;
	};
	Check("the tip: the build time", has_time() == 1);
	Choose(Library::Id::Delta2);
	Library::Delta1::Read_UI_Keys(&tips); // Library::Clear forgets them
	Check("Delta2's tip: none", has_time() == 0);
	CCINIClass plain;
	plain.WriteString("ToolTips", "ExtendedToolTips", "no");
	Library::Delta1::Read_UI_Keys(&plain);
	HouseClass::CurrentPlayer = savedPlayer;
	Library::Clear();
}

struct Recorder : BSurface
{
	Recorder(int width, int height, void * block) : BSurface(width, height, 2, block) {}
	bool FillRectTrans(RectangleStruct const *, ColorStruct const * color, int opacity) override
	{
		++Trans;
		Opacity = opacity;
		Color = *color;
		return true;
	}
	int Trans = 0;
	int Opacity = -1;
	ColorStruct Color{};
};

void TestBackground(HouseClass & house, SideClass & side)
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	std::vector<unsigned short> pixels(8 * 5, 0xFFFF);
	Recorder surface(8, 5, pixels.data());
	RectangleStruct const box{1, 1, 6, 3};
	auto inside = [&](unsigned short value) {
		for (int y = 1; y < 4; ++y) {
			for (int x = 1; x < 7; ++x) {
				if (pixels[y * 8 + x] != value) {
					return false;
				}
			}
		}
		return pixels[0] == 0xFFFF && pixels[7 * 1 + 4 * 8] == 0xFFFF;
	};

	Choose(Library::Id::Delta2);
	CCINIClass rules;
	rules.WriteString("AudioVisual", "ToolTip.Background.Color", "255,0,0");
	Library::Delta3::Read_UI_Rules(&rules);
	Library::Delta3::Tip_Background(&surface, box);
	Check("Delta2: black", inside(0));

	std::fill(pixels.begin(), pixels.end(), 0xFFFF);
	Choose(Library::Id::Delta3);
	Library::Delta3::Read_UI_Rules(&rules);
	Library::Delta3::Tip_Background(&surface, box);
	Check("[AudioVisual] colour: red", inside(0xF800));
	rules.WriteString("AudioVisual", "ToolTip.Background.Opacity", "40");
	Library::Delta3::Read_UI_Rules(&rules);
	Library::Delta3::Tip_Background(&surface, box);
	Check("Opacity=40: blended", surface.Trans == 1 && surface.Opacity == 40 && surface.Color.R == 255);
	rules.WriteString(side.ID, "ToolTip.Background.Color", "0,0,255");
	rules.WriteString(side.ID, "ToolTip.Background.Opacity", "100");
	Library::Delta3::Read_UI_Rules(&rules);
	std::fill(pixels.begin(), pixels.end(), 0xFFFF);
	Library::Delta3::Tip_Background(&surface, box);
	Check("the side's own: blue, whole", inside(0x001F) && surface.Trans == 1);
	CCINIClass none;
	none.WriteString(side.ID, "ToolTip.Background.Opacity", "0");
	Library::Delta3::Read_UI_Rules(&none);
	std::fill(pixels.begin(), pixels.end(), 0xFFFF);
	Library::Delta3::Tip_Background(&surface, box);
	Check("Opacity=0: nothing", inside(0xFFFF) && surface.Trans == 1);

	// The blur: one white pixel on black spread to its neighbours.
	none.WriteString(side.ID, "ToolTip.Background.BlurSize", "1.0");
	Library::Delta3::Read_UI_Rules(&none);
	auto blurred = [&]() {
		std::fill(pixels.begin(), pixels.end(), 0);
		pixels[2 * 8 + 3] = 0xFFFF;
		Library::Delta3::Tip_Background(&surface, box);
		return pixels[2 * 8 + 3] != 0xFFFF && pixels[2 * 8 + 4] != 0 && pixels[1 * 8 + 3] != 0 && pixels[0 * 8 + 3] == 0;
	};
	Check("ToolTipBlur not set: no blur", !blurred() && pixels[2 * 8 + 3] == 0xFFFF);
	CCINIClass::INI_RA2MD.WriteString("Phobos", "ToolTipBlur", "yes");
	INIClass ui;
	Library::Delta3::Read_UI_Keys(&ui);
	Check("ToolTipBlur=yes, BlurSize=1: blurred", blurred());
	CCINIClass::INI_RA2MD.WriteString("Phobos", "ToolTipBlur", "no");
	Library::Delta3::Read_UI_Keys(&ui);

	HouseClass::CurrentPlayer = savedPlayer;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
	Library::Clear();
}

void TestWrap()
{
	CCINIClass tips;
	tips.WriteString("ToolTips", "ExtendedToolTips", "yes");
	tips.WriteString("ToolTips", "MaxWidth", "120");
	Choose(Library::Id::Delta2);
	Library::Delta1::Read_UI_Keys(&tips); // Library::Clear forgets them
	Check("Delta2: the box's width", Library::Delta3::Tip_Wrap(128) == 128);
	Choose(Library::Id::Delta3);
	Library::Delta1::Read_UI_Keys(&tips);
	Check("MaxWidth=: wrapped as measured", Library::Delta3::Tip_Wrap(128) == 120);
	CCINIClass plain;
	plain.WriteString("ToolTips", "ExtendedToolTips", "no");
	plain.WriteString("ToolTips", "MaxWidth", "0");
	Library::Delta1::Read_UI_Keys(&plain);
	Check("not extended: the box's width", Library::Delta3::Tip_Wrap(128) == 128);
	Library::Clear();
}

std::string savedName;
std::u16string savedDescription;
int saves = 0;
bool saveAnswer = true;

bool Record(char const * name, WideChar const * description)
{
	++saves;
	savedName = name;
	savedDescription = reinterpret_cast<char16_t const *>(description);
	return saveAnswer;
}

bool Said(MessageListClass const & list, char16_t const * text)
{
	for (TextLabelClass const * line = list.MessageList; line != nullptr;
		 line = static_cast<TextLabelClass const *>(line->GetNext())) {
		if (line->Text != nullptr && std::u16string(reinterpret_cast<char16_t const *>(line->Text)) == text) {
			return true;
		}
	}
	return false;
}

void TestQuicksave()
{
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[32] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static CSFLabel noLabel{};
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedCount = StringTable::LabelCount;
	StringTable::Labels = &noLabel;
	StringTable::LabelCount = 0;
	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);
	auto const savedSeam = Library::Delta3::Quick_Save;
	Library::Delta3::Quick_Save = &Record;
	int const savedMode = SessionClass::Instance.GameMode;
	WideChar savedTitle[0x2D];
	std::memcpy(savedTitle, ScenarioClass::Instance->Name, sizeof(savedTitle));
	std::u16string const title(u"Allied Mission 25");
	std::memset(ScenarioClass::Instance->Name, 0, sizeof(savedTitle));
	std::memcpy(ScenarioClass::Instance->Name, title.c_str(), title.size() * 2);

	Choose(Library::Id::Delta2);
	SessionClass::Instance.GameMode = 0;
	Check("Delta2: no save", !Library::Delta3::Quicksave() && saves == 0);
	Choose(Library::Id::Delta3);
	SessionClass::Instance.GameMode = 3;
	Check("a LAN game: no save", !Library::Delta3::Quicksave() && saves == 0
		&& Said(list, u"Not available in multiplayer."));
	SessionClass::Instance.GameMode = 4;
	Check("an internet game: no save", !Library::Delta3::Quicksave() && saves == 0);
	SessionClass::Instance.GameMode = 0;
	Check("a campaign: saved", Library::Delta3::Quicksave() && saves == 1);
	Check("SAVEnnnn.SAV", savedName.size() == 12 && savedName.compare(0, 4, "SAVE") == 0
		&& savedName.compare(8, 4, ".SAV") == 0);
	Check("the description", savedDescription == u"Allied Mission 25 - QuickSaved");
	Check("said so", Said(list, u"Saving game...") && Said(list, u"Game was saved."));
	SessionClass::Instance.GameMode = 5;
	saveAnswer = false;
	Check("a skirmish, failing: tried", !Library::Delta3::Quicksave() && saves == 2
		&& Said(list, u"Error saving game!"));
	saveAnswer = true;

	std::memcpy(ScenarioClass::Instance->Name, savedTitle, sizeof(savedTitle));
	SessionClass::Instance.GameMode = savedMode;
	Library::Delta3::Quick_Save = savedSeam;
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedCount;
	BitFont::Instance = savedFont;
	Library::Clear();
}

void TestChronoMiner(HouseClass & house)
{
	// The miner goes at the end without the running game's bookkeeping (a
	// stock build's FootClass::Limbo needs its locomotor).
	struct Inactive
	{
		bool Was = Game::IsActive;
		~Inactive() { Game::IsActive = Was; }
	} const inactive;
	Game::IsActive = false;
	UnitTypeClass & chrono = *new UnitTypeClass("D3SBCHRONO"); // kept
	chrono.Harvester = true;
	chrono.Teleporter = true;
	chrono.Strength = 100;
	Vehicle miner;
	Motor loco;
	loco.RefCount = 1;
	miner.Type = &chrono;
	miner.Owner = &house;
	miner.IsAlive = true;
	miner.IsOnMap = true;
	miner.InLimbo = false;
	miner.Health = 100;
	miner.CurrentMission = Mission::Guard;
	miner.Locomotor = &loco;
	loco.Moving = true;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	INIClass ui;
	ui.WriteString("Sidebar", "HarvesterCounter.Show", "yes");
	int active = 0;
	int total = 0;

	Choose(Library::Id::Delta2);
	Library::Delta2::Read_UI_Keys(&ui);
	++Unsorted::CurrentFrame;
	Check("Delta2: between jumps, idle", Library::Delta2::Harvesters(&active, &total) && active == 0 && total == 1
		&& Library::Delta2::Next_Idle_Harvester(nullptr) == &miner);
	Choose(Library::Id::Delta3);
	++Unsorted::CurrentFrame;
	Check("Delta3: at work", Library::Delta2::Harvesters(&active, &total) && active == 1 && total == 1
		&& Library::Delta2::Next_Idle_Harvester(nullptr) == nullptr);
	loco.Moving = false;
	++Unsorted::CurrentFrame;
	Check("Delta3, standing: idle", Library::Delta2::Harvesters(&active, &total) && active == 0
		&& Library::Delta2::Next_Idle_Harvester(nullptr) == &miner);
	INIClass off;
	off.WriteString("Sidebar", "HarvesterCounter.Show", "no");
	Library::Delta2::Read_UI_Keys(&off);
	miner.Locomotor = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	Game::IsActive = true;
	SideClass & side = *new SideClass("D3SBSIDE"); // kept
	HouseTypeClass & country = *new HouseTypeClass("D3SBLAND"); // kept
	country.SideIndex = side.GetArrayIndex();
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = house.get();
	TestPower(*house);
	TestBuildTime(*house);
	TestBackground(*house, side);
	TestWrap();
	TestQuicksave();
	TestChronoMiner(*house);
	HouseClass::CurrentPlayer = savedPlayer;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
