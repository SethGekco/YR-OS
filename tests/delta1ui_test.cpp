// Library Delta 1's interface (Phobos 0.1 and 0.1.1): the score themes
// ([Side] IngameScore.WinTheme=, .LoseTheme=), Sidebar.GDIPositions=, and
// the extended tooltips' text (a super weapon's), its whole length kept
// past the manager's 256 units, MaxWidth= and the area of a sidebar tip.
// The hooks (the score screens, SidebarClass's layout, StripClass::GetTip,
// ToolTipManager::Process, CCToolTip::Update and DrawText, the tab
// hotkeys) and the drawing across the sidebar's edge are checked by the
// code review.

#include "w10a_world.h"

#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "super/superweapontypeclass.h"
#include "theme/themeclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Same(WideChar const * a, char16_t const * b)
{
	if (a == nullptr || b == nullptr) {
		return false;
	}
	for (; *a != 0 || *b != 0; ++a, ++b) {
		if (*a != *b) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	static World theWorld;
	static ThemeControl themes[3] = {};
	std::strcpy(themes[0].ID, "SCORE");
	std::strcpy(themes[1].ID, "D1WIN");
	std::strcpy(themes[2].ID, "D1LOSE");
	ThemeControl * items[3] = {&themes[0], &themes[1], &themes[2]};
	ThemeControl ** const savedItems = ThemeClass::Instance.Themes.Items;
	int const savedCount = ThemeClass::Instance.Themes.Count;
	ThemeClass::Instance.Themes.Items = items;
	ThemeClass::Instance.Themes.Count = 3;
	int const score = ThemeClass::Instance.FindIndex("SCORE");
	int const win = ThemeClass::Instance.FindIndex("D1WIN");
	int const lose = ThemeClass::Instance.FindIndex("D1LOSE");

	SideClass & first = *new SideClass("D1FIRST");   // kept
	SideClass & second = *new SideClass("D1SECOND"); // kept
	int const firstIndex = SideClass::Array.FindItemIndex(&first);
	int const secondIndex = SideClass::Array.FindItemIndex(&second);
	auto * const country = new HouseTypeClass; // kept
	HouseClass * const player = new HouseClass; // kept
	player->Type = country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	CCINIClass rules;
	rules.WriteString("D1SECOND", "IngameScore.WinTheme", "D1WIN");
	rules.WriteString("D1SECOND", "IngameScore.LoseTheme", "D1LOSE");
	rules.WriteString("D1SECOND", "Sidebar.GDIPositions", "yes");
	rules.WriteString("D1FIRST", "Sidebar.GDIPositions", "no");

	// Not chosen: gamemd's.
	Library::Clear();
	Library::Read_General(&rules);
	theWorld.Scenario.PlayerSideIndex = secondIndex;
	Check("not chosen: the score theme", Library::Delta1::Score_Theme(score) == score);
	Check("not chosen: the side's positions", !Library::Delta1::GDI_Positions(false));

	Library::Select(Library::Id::Delta1);
	Library::Read_General(&rules);
	player->IsWinner = true;
	Check("won: WinTheme", Library::Delta1::Score_Theme(score) == win);
	player->IsWinner = false;
	Check("lost: LoseTheme", Library::Delta1::Score_Theme(score) == lose);
	Check("GDIPositions=yes on a second side", Library::Delta1::GDI_Positions(false));
	theWorld.Scenario.PlayerSideIndex = firstIndex;
	Check("first side: no theme keys", Library::Delta1::Score_Theme(score) == score);
	Check("GDIPositions=no on the first side", !Library::Delta1::GDI_Positions(true));

	// Tooltips: off unless uimd.ini asks.
	Check("tips: off by default", !Library::Delta1::Extended_Tips());
	CCINIClass ui;
	ui.WriteString("ToolTips", "ExtendedToolTips", "yes");
	ui.WriteString("ToolTips", "MaxWidth", "300");
	Library::Delta1::Read_UI_Keys(&ui);
	Check("tips: on", Library::Delta1::Extended_Tips());
	Check("MaxWidth", Library::Delta1::Tip_Width(160) == 300);

	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("D1STORM"); // kept
	storm.UIName = u"Storm";
	storm.RechargeTime = 900 * 5 + 15 * 30; // 5:30
	int const stormIndex = SuperWeaponTypeClass::Array.FindItemIndex(&storm);
	WideChar const * const tip = Library::Delta1::Extended_Tip(AbstractType::Special, stormIndex);
	Check("a super weapon: name and recharge time", Same(tip, u"Storm\n⌚5:30"));

	// Delta 4 (Phobos 0.4): Ares' SW.Shots= in the tip; not before.
	CCINIClass shots;
	shots.WriteString("D1STORM", "SW.Shots", "3");
	Library::Select(Library::Id::Gamma12);
	Library::Gamma12::Read_Super_Keys(&storm, &shots);
	Check("delta1: no shots line", Same(Library::Delta1::Extended_Tip(AbstractType::Special, stormIndex),
		u"Storm\n⌚5:30"));
	Library::Select(Library::Id::Delta4);
	Check("delta4: the shots left", Same(Library::Delta1::Extended_Tip(AbstractType::Special, stormIndex),
		u"Storm\n⌚5:30\nShots: 3"));
	CCINIClass format;
	format.WriteString("ToolTips", "SWShotsFormat", "NOSTR:%d/%d left, 100%% %s");
	Library::Delta1::Read_UI_Keys(&format);
	Check("delta4: SWShotsFormat=, both numbers", Same(Library::Delta1::Extended_Tip(AbstractType::Special, stormIndex),
		u"Storm\n⌚5:30\n3/3 left, 100% %s"));
	Library::Clear();
	Library::Select(Library::Id::Delta1);
	Library::Delta1::Read_UI_Keys(&ui);

	// The whole of a long text, for the same tip only.
	static WideChar longText[600];
	static WideChar shown[0x100];
	for (int i = 0; i < 599; ++i) {
		longText[i] = static_cast<WideChar>(u'a' + i % 26);
	}
	longText[599] = 0;
	for (int i = 0; i < 0x100; ++i) {
		shown[i] = longText[i];
	}
	Library::Delta1::Keep_Tip(longText);
	WideChar const * const whole = Library::Delta1::Tip_Text(shown);
	Check("the long text", whole != shown && whole[598] == longText[598] && whole[599] == 0);
	shown[3] = u'#';
	Check("another tip: its own", Library::Delta1::Tip_Text(shown) == shown);

	// A sidebar tip's area: the view and the sidebar together.
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedSide = DSurface::SidebarBounds;
	DSurface::ViewBounds = RectangleStruct{0, 16, 632, 464};
	DSurface::SidebarBounds = RectangleStruct{632, 158, 168, 442};
	RectangleStruct const * const area = Library::Delta1::Tip_Area(&DSurface::SidebarBounds);
	Check("sidebar tip: both areas", area->X == 0 && area->Y == 16 && area->Width == 800 && area->Height == 584);
	Check("view tip: the view", Library::Delta1::Tip_Area(&DSurface::ViewBounds) == &DSurface::ViewBounds);

	// Delta 4 AnchoredToolTips=: a sidebar tip beside the sidebar.
	CCINIClass anchored;
	anchored.WriteString("ToolTips", "AnchoredToolTips", "yes");
	Library::Delta1::Read_UI_Keys(&anchored);
	bool const savedMode = GameOptionsClass::Instance.SidebarMode;
	GameOptionsClass::Instance.SidebarMode = true;
	ToolTipManagerData placed{};
	placed.Dimension = RectangleStruct{700, 200, 120, 40};
	Library::Delta1::Anchor_Tip(placed, Library::Delta1::Tip_Area(&DSurface::SidebarBounds));
	Check("delta1: not anchored", placed.Dimension.X == 700);
	Library::Select(Library::Id::Delta4);
	Library::Delta1::Anchor_Tip(placed, Library::Delta1::Tip_Area(&DSurface::SidebarBounds));
	Check("delta4: left of the sidebar", placed.Dimension.X == 632 - 120 && placed.Dimension.Y == 200);
	placed.Dimension.X = 300;
	Library::Delta1::Anchor_Tip(placed, Library::Delta1::Tip_Area(&DSurface::ViewBounds));
	Check("delta4: a view tip stays", placed.Dimension.X == 300);
	GameOptionsClass::Instance.SidebarMode = false;
	Library::Delta1::Anchor_Tip(placed, Library::Delta1::Tip_Area(&DSurface::SidebarBounds));
	Check("delta4: a left sidebar: to its right", placed.Dimension.X == 632 + 168);
	GameOptionsClass::Instance.SidebarMode = savedMode;
	DSurface::ViewBounds = savedView;
	DSurface::SidebarBounds = savedSide;

	Library::Clear();
	Check("cleared: tips off", !Library::Delta1::Extended_Tips() && Library::Delta1::Tip_Width(160) == 160);
	HouseClass::CurrentPlayer = savedPlayer;
	ThemeClass::Instance.Themes.Items = savedItems;
	ThemeClass::Instance.Themes.Count = savedCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
