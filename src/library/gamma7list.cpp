// Library Gamma 7 (Ares 0.9): the campaign list's size and summary
// (ui-features/campaignlist): uimd.ini's [UISettings] CampaignListSize and
// ShowSummary, for Gamma 2's list (gamma2campaign.cpp places it); gamma7.h.

#include "library/gamma7.h"

#include "ini/iniclass.h"

#include <algorithm>

namespace Library {
namespace Gamma7 {

namespace {

int Rows = 7;        // [UISettings] CampaignListSize
bool Summary = true; // [UISettings] ShowSummary

} // namespace

void Read_List_Keys(INIClass * ui)
{
	Rows = 7;
	Summary = true;
	if (ui == nullptr) {
		return;
	}
	Rows = ui->ReadInteger("UISettings", "CampaignListSize", Rows);
	Summary = ui->ReadBool("UISettings", "ShowSummary", Summary);
}

int List_Rows()
{
	if (!In_Series()) {
		return 7;
	}
	return std::clamp(Rows, 3, Summary ? 14 : 18);
}

bool List_Summary()
{
	return !In_Series() || Summary;
}

void Reset_List()
{
	Rows = 7;
	Summary = true;
}

} // namespace Gamma7
} // namespace Library
