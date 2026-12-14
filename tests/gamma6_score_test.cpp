// Library Gamma 6 (Ares 0.7): a side's score screens. The campaign
// score's background, transition, animation and palette, its under and
// over par themes; the match score's background, palette, bars (~~ the
// bar's number) and won or lost themes; the graphical text's image and
// palette. Not given: gamemd's. The hooks (OwnerDraw's score art,
// LoadScreen::Bar_Picture, the two score dialogs' themes and the tactical
// view's banner) are checked by the code review.

#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "theme/themeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Same(char const * a, char const * b)
{
	return a != nullptr && b != nullptr && std::strcmp(a, b) == 0;
}

} // namespace

int main()
{
	static World theWorld;
	static ThemeControl themes[4] = {};
	std::strcpy(themes[0].ID, "SCORE");
	std::strcpy(themes[1].ID, "G6UNDER");
	std::strcpy(themes[2].ID, "G6OVER");
	std::strcpy(themes[3].ID, "G6WIN");
	ThemeControl * items[4] = {&themes[0], &themes[1], &themes[2], &themes[3]};
	ThemeControl ** const savedItems = ThemeClass::Instance.Themes.Items;
	int const savedCount = ThemeClass::Instance.Themes.Count;
	ThemeClass::Instance.Themes.Items = items;
	ThemeClass::Instance.Themes.Count = 4;
	int const score = ThemeClass::Instance.FindIndex("SCORE");

	SideClass & dressed = *new SideClass("G6SCORESIDE"); // kept
	SideClass & plain = *new SideClass("G6PLAINSIDE"); // kept
	int const side = SideClass::Array.FindItemIndex(&dressed);
	theWorld.Scenario.PlayerSideIndex = side;
	auto * const country = new HouseTypeClass; // kept
	HouseClass * const player = new HouseClass; // kept
	player->Type = country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	CCINIClass rules;
	rules.WriteString("G6SCORESIDE", "CampaignScore.Background", "G6BK.SHP");
	rules.WriteString("G6SCORESIDE", "CampaignScore.Animation", "G6ANIM.SHP");
	rules.WriteString("G6SCORESIDE", "CampaignScore.Palette", "G6SCORE.PAL");
	rules.WriteString("G6SCORESIDE", "CampaignScore.UnderParTheme", "G6UNDER");
	rules.WriteString("G6SCORESIDE", "CampaignScore.OverParTheme", "G6OVER");
	rules.WriteString("G6SCORESIDE", "MultiplayerScore.Background", "G6MP.SHP");
	rules.WriteString("G6SCORESIDE", "MultiplayerScore.Bars", "g6bar~~.pcx");
	rules.WriteString("G6SCORESIDE", "MultiplayerScore.WinTheme", "G6WIN");
	rules.WriteString("G6SCORESIDE", "MultiplayerScore.LoseTheme", "none");
	rules.WriteString("G6SCORESIDE", "GraphicalText.Image", "G6NOTHERE.SHP");
	char name[0x50] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(&theWorld);
	ConvertClass * const convert = reinterpret_cast<ConvertClass *>(&themes[0]);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Read_General(&rules);
	Check("gamma5: gamemd's background", Same(Library::Gamma6::Campaign_Score_File(side, 0, "OWN"), "OWN"));
	Check("gamma5: SCORE", Library::Gamma6::Campaign_Score_Theme(true, score) == score);
	Check("gamma5: no bars", !Library::Gamma6::Score_Bar_File(side, 0, name, sizeof(name)));

	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&rules);
	Check("gamma6: the background", Same(Library::Gamma6::Campaign_Score_File(side, 0, "OWN"), "G6BK.SHP"));
	Check("gamma6: no transition, gamemd's", Same(Library::Gamma6::Campaign_Score_File(side, 1, "OWN"), "OWN"));
	Check("gamma6: the animation", Same(Library::Gamma6::Campaign_Score_File(side, 2, "OWN"), "G6ANIM.SHP"));
	Check("gamma6: the palette", Same(Library::Gamma6::Campaign_Score_File(side, 3, "OWN"), "G6SCORE.PAL"));
	Check("gamma6: another side, gamemd's",
		Same(Library::Gamma6::Campaign_Score_File(SideClass::Array.FindItemIndex(&plain), 0, "OWN"), "OWN"));
	Check("gamma6: the match background", Same(Library::Gamma6::Multiplayer_Score_File(side, false, "OWN"), "G6MP.SHP"));
	Check("gamma6: no match palette, gamemd's", Same(Library::Gamma6::Multiplayer_Score_File(side, true, "OWN"), "OWN"));
	Check("gamma6: the first bar", Library::Gamma6::Score_Bar_File(side, 0, name, sizeof(name)) && Same(name, "g6bar01.pcx"));
	Check("gamma6: the tenth bar", Library::Gamma6::Score_Bar_File(side, 9, name, sizeof(name)) && Same(name, "g6bar10.pcx"));
	Check("gamma6: no eleventh", !Library::Gamma6::Score_Bar_File(side, 10, name, sizeof(name)));
	Check("gamma6: a bar not there, null", Library::Gamma6::Score_Bar(side, 0) == nullptr);
	Check("gamma6: under par", Library::Gamma6::Campaign_Score_Theme(true, score) == 1);
	Check("gamma6: over par", Library::Gamma6::Campaign_Score_Theme(false, score) == 2);
	player->IsWinner = true;
	Check("gamma6: won", Library::Gamma6::Multiplayer_Score_Theme(score) == 3);
	player->IsWinner = false;
	Check("gamma6: lost, none", Library::Gamma6::Multiplayer_Score_Theme(score) == -1);
	Check("gamma6: an image not there, gamemd's", Library::Gamma6::Text_Shape(shape) == shape);
	Check("gamma6: no palette, gamemd's", Library::Gamma6::Text_Convert(convert) == convert);
	theWorld.Scenario.PlayerSideIndex = SideClass::Array.FindItemIndex(&plain);
	Check("gamma6: another side, SCORE", Library::Gamma6::Campaign_Score_Theme(true, score) == score
		&& Library::Gamma6::Multiplayer_Score_Theme(score) == score);

	Library::Clear();
	Check("cleared", Same(Library::Gamma6::Campaign_Score_File(side, 0, "OWN"), "OWN"));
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
