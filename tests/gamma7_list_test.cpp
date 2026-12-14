// Library Gamma 7 (Ares 0.9): the campaign list's size and summary.
// CampaignListSize (7; 3 to 14 with the summary, 18 without) sets the
// list's rows (19 pixels each on a screen 800 wide), the slider, its
// labels and the summary moving with it; ShowSummary=no drops the summary.
// Before the series the list has 7 rows. Gamma 2's template (dialog units)
// is checked at 7 rows by gamma2_campaign_test.

#include "w12n_common.h"

#include "core/basicstructures.h"
#include "ini/cciniclass.h"
#include "library/gamma2campaign.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W12n;

namespace {

RectangleStruct Place(int id)
{
	RectangleStruct rect{-1, -1, -1, -1};
	if (!Library::Gamma2::Campaign_Control_Rect(0x94, id, 800, &rect)) {
		return RectangleStruct{-1, -1, -1, -1};
	}
	return rect;
}

void Use(Library::Id id, CCINIClass & ui)
{
	Library::Clear();
	Library::Select(id);
	Library::Gamma2::Read_Campaign_Buttons(&ui);
}

} // namespace

int main()
{
	CCINIClass ui;
	ui.WriteString("UISettings", "CampaignList", "yes");
	ui.WriteString("UISettings", "CampaignListSize", "10");
	Use(Library::Id::Gamma6, ui);
	Check("gamma6: 7 rows, the summary", Place(0x455).Height == 133 && Place(0x50F).Y == 0x109
		&& Place(0x7AB).Y == 355 && Library::Gamma7::List_Rows() == 7);

	Use(Library::Id::Gamma7, ui);
	CheckIs("gamma7: 10 rows", Library::Gamma7::List_Rows(), 10);
	Check("gamma7: the list taller", Place(0x455).Y == 92 && Place(0x455).Height == 190);
	Check("gamma7: the slider and its labels lower", Place(0x50F).Y == 0x109 + 57 && Place(0x71E).Y == 0x123 + 57
		&& Place(0x670).Y == 0x123 + 57);
	Check("gamma7: the summary lower, to the foot", Place(0x7AB).Y == 355 + 57
		&& Place(0x7AB).Y + Place(0x7AB).Height == 560);
	Check("gamma7: other controls left", Place(0x686).X == -1);

	ui.WriteString("UISettings", "CampaignListSize", "20");
	Use(Library::Id::Gamma7, ui);
	CheckIs("gamma7: at most 14 with the summary", Library::Gamma7::List_Rows(), 14);
	ui.WriteString("UISettings", "ShowSummary", "no");
	Use(Library::Id::Gamma7, ui);
	CheckIs("gamma7: 18 without", Library::Gamma7::List_Rows(), 18);
	Check("gamma7: no summary", !Library::Gamma7::List_Summary() && Place(0x7AB).X == -1
		&& Place(0x455).Height == 18 * 19);
	ui.WriteString("UISettings", "CampaignListSize", "1");
	Use(Library::Id::Gamma7, ui);
	CheckIs("gamma7: at least 3", Library::Gamma7::List_Rows(), 3);
	Check("gamma7: the slider higher", Place(0x50F).Y == 0x109 - 4 * 19);

	CCINIClass plain;
	plain.WriteString("UISettings", "CampaignList", "yes");
	Use(Library::Id::Gamma7, plain);
	Check("gamma7: the keys' defaults again", Library::Gamma7::List_Rows() == 7 && Library::Gamma7::List_Summary());
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
