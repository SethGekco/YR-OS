// The World Domination Tour's campaign properties (wave 23w, WDTProps.cpp
// in the executable): what a campaign reads of the tour state it was made
// with.

#include "wol/wdt.h"

#include <new>

#include "runtime/fixes.h"
#include "text/stringtable.h"

using WorldDominationTour::CampaignProperties;

// gamemd 0x76BF00 WorldDominationTour::CampaignProperties::CampaignProperties(rc_ptr<WDTState> const &) (?)
CampaignProperties::CampaignProperties(rc_ptr<WDTState> const & state)
	: ShortDescription(StringTable::LoadString("\"WDT:DefaultShortDescription\"", nullptr,
		"D:\\ra2mdpost\\WDTProps.cpp", 0x14)), // 0x848D60, 0x734E60, 0x7B66D0
	LongDescription(StringTable::LoadString("\"WDT:DefaultLongDescription\"", nullptr,
		"D:\\ra2mdpost\\WDTProps.cpp", 0x15)) // 0x848D40
{
	State.Assign(state.Pointer); // 0x65D430, 0x7F70EC, 0x65D480
}

// gamemd 0x76BED0 WorldDominationTour::CampaignProperties::~CampaignProperties() (?)
// gamemd 0x76C030 WorldDominationTour::CampaignProperties::~CampaignProperties() (deleting) (?)
CampaignProperties::~CampaignProperties() = default;

// gamemd 0x76BE90 WorldDominationTour::CampaignProperties::Make(rc_ptr<WorldDominationTour::CampaignProperties> *, rc_ptr<WDTState> const &) (?)
rc_ptr<CampaignProperties> * CampaignProperties::Make(rc_ptr<CampaignProperties> * result,
	rc_ptr<WDTState> const & state)
{
	CampaignProperties * const properties = new (std::nothrow) CampaignProperties(state); // 0x7C8E17, 0x18 bytes
	result->Assign(properties); // 0x65D430, 0x7F6F6C, 0x65D480
	return result;
}

// gamemd 0x76BFA0 WorldDominationTour::CampaignProperties::Campaign_ID() const (?)
int CampaignProperties::Campaign_ID() const
{
	WDTState const * const state = static_cast<WDTState const *>(State.Pointer); // +0x0C
	return state != nullptr ? state->unknown_18 : 0;
}

// gamemd 0x76BFB0 WorldDominationTour::CampaignProperties::Is_Available() const (?)
bool CampaignProperties::Is_Available() const
{
	return true;
}

// gamemd 0x76BFC0 WorldDominationTour::CampaignProperties::Is_Europe() const (?)
unsigned char CampaignProperties::Is_Europe() const
{
	WDTState const * const state = static_cast<WDTState const *>(State.Pointer);
	return state != nullptr ? state->Europe : 1; // +0x14
}

// gamemd 0x76BFE0 WorldDominationTour::CampaignProperties::Current_Turn() const (?)
int CampaignProperties::Current_Turn() const
{
	WDTState const * const state = static_cast<WDTState const *>(State.Pointer);
	return state != nullptr ? state->unknown_24 - 1 : 0; // +0x24
}

// ---------------------------------------------------------------------------
// The campaign's checks against its properties.

namespace {

// The properties' answers, asked of the properties as they are (see FIX
// WDTCampaignNoProperties in Is_Out_Of_Date 0x764FA0).
int Campaign_ID_Of(WorldDominationTour::Campaign const & campaign)
{
	auto const * const properties = static_cast<CampaignProperties const *>(campaign.Properties.Pointer); // +0x0C
	if constexpr (Fixes::Enabled) {
		if (properties == nullptr) {
			return 0;
		}
	}
	return properties->Campaign_ID(); // 0x76BFA0
}

int Current_Turn_Of(WorldDominationTour::Campaign const & campaign)
{
	auto const * const properties = static_cast<CampaignProperties const *>(campaign.Properties.Pointer);
	if constexpr (Fixes::Enabled) {
		if (properties == nullptr) {
			return 0;
		}
	}
	return properties->Current_Turn(); // 0x76BFE0
}

} // namespace

// gamemd 0x764FA0 WorldDominationTour::Campaign::Is_Out_Of_Date() const (?)
bool WorldDominationTour::Campaign::Is_Out_Of_Date() const
{
	// FIX WDTCampaignNoProperties: the executable asks the properties
	// (+0x0C) as they are, here and in 0x764FC0, reading through a null
	// pointer without them (0x76BFA0 reads +0x0C of it); this takes the id
	// and the turn as 0 then.
	return CampaignID != Campaign_ID_Of(*this); // +0x30
}

// gamemd 0x764FC0 WorldDominationTour::Campaign::Is_Out_Of_Date(int) const (?)
bool WorldDominationTour::Campaign::Is_Out_Of_Date(int index) const
{
	if (Campaign_ID_Of(*this) != CampaignID) {
		return true;
	}
	return LastDay[index] != Current_Turn_Of(*this); // +0x34
}

// gamemd 0x764FF0 WorldDominationTour::Campaign::Last_Day(int) const (?)
int WorldDominationTour::Campaign::Last_Day(int index) const
{
	return LastDay[index];
}

// gamemd 0x76BFF0 WorldDominationTour::CampaignProperties::URL() const (?)
Wstring CampaignProperties::URL() const
{
	WDTState const * const state = static_cast<WDTState const *>(State.Pointer); // +0x0C
	if (state != nullptr) {
		return Wstring(reinterpret_cast<char const *>(state->unknown_10)); // +0x10; 0x7B4630
	}
	return Wstring(""); // 0x889F64; 0x7B4630
}
