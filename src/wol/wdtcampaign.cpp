// The World Domination Tour's campaign (wave 23u; WDTCamp.cpp in the
// executable): made from the tour state's properties, its conflicts and
// the turns read kept in WDTHist.ini.

#include "wol/wdt.h"

#include <new>

#include "file/cdfileclass.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"

using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::Conflict;
using WorldDominationTour::History;
using WorldDominationTour::State;

namespace {

char const HistoryFileUpper[] = "WDTHist.INI"; // 0x847FDC, the constructor's
char const HistoryFile[] = "WDTHist.ini";      // 0x8481F0, the writers'

// The properties' object; null when there is none.
CampaignProperties const * Properties_Of(Campaign const & campaign)
{
	return static_cast<CampaignProperties const *>(campaign.Properties.Pointer); // +0x0C
}

// The executable calls these on the properties pointer as it is (Make
// makes no campaign without properties; see FIX WDTCampaignNoProperties).
int Campaign_ID_Of(Campaign const & campaign)
{
	CampaignProperties const * const properties = Properties_Of(campaign);
	if constexpr (Fixes::Enabled) {
		if (properties == nullptr) { // (see FIX WDTCampaignNoProperties)
			return 0;
		}
	}
	return properties->Campaign_ID(); // 0x76BFA0
}

int Current_Turn_Of(Campaign const & campaign)
{
	CampaignProperties const * const properties = Properties_Of(campaign);
	if constexpr (Fixes::Enabled) {
		if (properties == nullptr) { // (see FIX WDTCampaignNoProperties)
			return 0;
		}
	}
	return properties->Current_Turn(); // 0x76BFE0
}

// "LastDay" + the region code of `index` (0x7AF3D0 with the index in ECX,
// then Wstring::operator+ 0x7B4ED0).
Wstring Last_Day_Key(int index)
{
	Wstring const lastDay("LastDay"); // 0x8481AC
	return lastDay + WOL::WDT_Region_Code(index);
}

// The writers' load of the history file into `ini` (0x765000, 0x765410):
// a CDFileClass opened for reading; when the file is not there it is made
// (RawFileClass::CreateFile), closed and opened again; loaded, closed.
void Load_History(INIClass & ini)
{
	CDFileClass file; // 0x47AA30
	file.OpenEx(HistoryFile, FileAccessMode::Read); // 0x47AF10
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                // 0x65D150
		file.BufferIOFileClass::Close();                // 0x4325C0
		file.OpenEx(HistoryFile, FileAccessMode::Read); // 0x47AF10
	}
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
} // ~CDFileClass 0x431B80

// The writers' save: a CDFileClass opened for writing, the INI saved.
void Save_History(INIClass & ini)
{
	CDFileClass file; // 0x47AA30
	file.OpenEx(HistoryFile, FileAccessMode::Write); // 0x47AF10, 2
	ini.Save(file); // 0x526420
} // ~CDFileClass 0x431B80

// A negative value read as 0 (`setl; dec; and`).
int Not_Negative(int value)
{
	return value < 0 ? 0 : value;
}

} // namespace

// gamemd 0x764B90 WorldDominationTour::Campaign::Campaign(Wstring const &, rc_ptr<WorldDominationTour::CampaignProperties> const &) (?)
Campaign::Campaign(Wstring const & section, rc_ptr<CampaignProperties> const & properties)
	: Conflicts(4, nullptr) // 0x765C90, then the vtable 0x7F6F4C, CapacityIncrement 10, Count 0
	, Section(section)      // 0x7B4690
{
	// RefCounted's part (count 0); Properties made (0x65D430, 0x7F6F6C).
	Properties.Assign(properties.Pointer); // 0x65D480
	auto const * const props = static_cast<CampaignProperties const *>(Properties.Pointer);
	// The executable reads the properties' state without a test (Make
	// never passes none).
	bool haveProperties = true;
	if constexpr (Fixes::Enabled) {
		// FIX WDTCampaignCtorNoProperties: the executable reads the
		// properties' state here through the pointer as it is, null for a
		// campaign made without them; this counts no properties as no
		// state (the id and turn read as 0 through Campaign_ID_Of and
		// Current_Turn_Of: see FIX WDTCampaignNoProperties).
		haveProperties = props != nullptr;
	}
	if (haveProperties) {
		History::Make(&Past, props->State); // 0x767B00: `result` this + 0x10, the properties' + 0x08
	}
	unknown_44 = 0;
	// The vtable 0x7F6F3C; LastDay zeroed (the members' defaults).

	auto const * const tour = haveProperties ? static_cast<WDTState const *>(props->State.Pointer) : nullptr; // +0x0C
	if (tour != nullptr) {
		rc_ptr<State> state; // made by Get_State in the executable (0x7F6F2C)
		auto const * const history = static_cast<History const *>(Past.Pointer);
		bool haveHistory = true;
		if constexpr (Fixes::Enabled) {
			// FIX WDTCampaignNoHistory: when the history could not be made
			// (operator new failed) the executable reads through the null
			// history; this gives no state then.
			haveHistory = history != nullptr;
		}
		if (haveHistory) {
			history->Get_State(&state, static_cast<unsigned>(props->Current_Turn())); // 0x76BFE0, 0x767BB0
		}
		auto const * const turn = static_cast<State const *>(state.Pointer);
		unsigned index = static_cast<unsigned>(tour->unknown_20); // +0x20
		while (index-- != 0) {
			bool haveTurn = true;
			if constexpr (Fixes::Enabled) {
				// FIX WDTCampaignNoState: the executable asks a null state
				// (none for the turn) for each territory's owner; this takes
				// it as owning nothing.
				haveTurn = turn != nullptr;
			}
			if (!haveTurn || turn->Owner(index) != 1) { // 0x76F600
				continue;
			}
			DynamicVectorClass<rc_ptr<WDTTerritory>> const & territories = tour->Territories; // +0x2C
			rc_ptr<WDTTerritory> const empty; // 0x65D430, 0x7EBFA4; destroyed right after the copy
			RefCountPtr const & item = index < static_cast<unsigned>(territories.Count) // +0x3C, unsigned
				? static_cast<RefCountPtr const &>(territories.Items[index]) // +0x30, 8 bytes an item
				: static_cast<RefCountPtr const &>(empty);
			rc_ptr<WDTTerritory> const target(item.Pointer); // 0x65D430, 0x7EBFA4, 0x65D480
			if (target.Pointer == nullptr) {
				continue;
			}
			rc_ptr<Conflict> conflict;
			Conflict::Make(&conflict, target); // 0x765F60
			// AddItem in line: room left, or (the block owned or none at
			// all) grown by CapacityIncrement through slot 2.
			if (Conflicts.Count < Conflicts.Capacity
				|| ((Conflicts.IsAllocated || Conflicts.Capacity == 0) && Conflicts.CapacityIncrement > 0
					&& Conflicts.SetCapacity(Conflicts.Capacity + Conflicts.CapacityIncrement, nullptr))) {
				Conflicts.Items[Conflicts.Count].Assign(conflict.Pointer); // 0x65D480
				++Conflicts.Count;
			}
		} // the conflict (0x7F6F34) and the target (0x7EBFA4) released each round
	} // the state released (0x7F6F2C, 0x65D460)

	CDFileClass file(HistoryFileUpper); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		return;
	}
	INIClass ini;
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
	{
		Wstring key("CampaignID"); // 0x847FD0
		CampaignID = Not_Negative(ini.ReadInteger(Section, key, -1)); // 0x5278F0
	}
	if (CampaignID == Campaign_ID_Of(*this)) { // 0x76BFA0
		for (int i = 0; i < 4; ++i) {
			Wstring key = Last_Day_Key(i);
			LastDay[i] = Not_Negative(ini.ReadInteger(Section, key, 0)); // +0x34
		}
		Wstring key("PlayerFaction"); // 0x84819C
		unknown_44 = ini.ReadInteger(Section, key, unknown_44);
	} else {
		LastDay[0] = 0;
		LastDay[1] = 0;
		LastDay[2] = 0;
		LastDay[3] = 0;
	}
} // ~INIClass 0x5256F0, ~CDFileClass 0x431B80

// gamemd 0x764B30 WorldDominationTour::Campaign::Make(rc_ptr<WorldDominationTour::Campaign> *, Wstring const &, rc_ptr<WorldDominationTour::CampaignProperties> const &) (?)
rc_ptr<Campaign> * Campaign::Make(rc_ptr<Campaign> * result, Wstring const & section,
	rc_ptr<CampaignProperties> const & properties)
{
	if (properties.Pointer == nullptr) { // +0x04
		return result; // RefCountPtr's constructor and the vtable 0x7F6F24 only
	}
	Campaign * const campaign = new (std::nothrow) Campaign(section, properties); // 0x7C8E17, 0x4C bytes; 0x764B90
	result->Assign(campaign); // 0x65D430, 0x7F6F24, 0x65D480
	return result;
}

// gamemd 0x765000 WorldDominationTour::Campaign::Mark_Read(int) (?)
void Campaign::Mark_Read(int index)
{
	CampaignID = Campaign_ID_Of(*this);          // 0x76BFA0, +0x30
	LastDay[index] = Current_Turn_Of(*this);     // 0x76BFE0, +0x34
	INIClass ini;
	Load_History(ini);
	Wstring key = Last_Day_Key(index);
	{
		Wstring idKey("CampaignID"); // 0x847FD0
		ini.WriteInteger(Section, idKey, CampaignID, 0); // 0x527640
	}
	ini.WriteInteger(Section, key, LastDay[index], 0);
	Save_History(ini);
}

// gamemd 0x765410 WorldDominationTour::Campaign::Set_Player_Faction(int) (?)
void Campaign::Set_Player_Faction(int faction)
{
	if (unknown_44 == faction) { // +0x44
		return;
	}
	unknown_44 = faction;
	INIClass ini;
	Load_History(ini);
	{
		Wstring key("PlayerFaction"); // 0x84819C
		ini.WriteInteger(Section, key, unknown_44, 0); // 0x527640
	}
	Save_History(ini);
}

// gamemd 0x764A20 WorldDominationTour::Campaign::Saved_Campaign_ID(Wstring &) (?)
int Campaign::Saved_Campaign_ID(Wstring & section)
{
	CDFileClass file(HistoryFileUpper); // 0x847FDC; 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		return -1;
	}
	INIClass ini;
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
	Wstring key("CampaignID");       // 0x847FD0
	return ini.ReadInteger(section, key, -1); // 0x5278F0, `section` as it came
} // ~Wstring, ~INIClass 0x5256F0, ~CDFileClass 0x431B80

// gamemd 0x7651D0 WorldDominationTour::Campaign::Clear_History() (?)
void Campaign::Clear_History()
{
	INIClass ini;
	Load_History(ini);
	{
		Wstring key("CampaignID"); // 0x847FD0
		ini.WriteInteger(Section, key, 0, 0); // 0x527640, +0x48
	}
	for (int i = 0; i < 4; ++i) {
		Wstring key = Last_Day_Key(i); // 0x7AF3D0, 0x7B4ED0
		ini.WriteInteger(Section, key, 0, 0);
	}
	Save_History(ini);
} // ~INIClass 0x5256F0

// gamemd 0x765580 WorldDominationTour::Load_History_File(INIClass &) (?)
void WorldDominationTour::Load_History_File(INIClass & ini)
{
	CDFileClass file; // 0x47AA30
	file.OpenEx("WDTHist.ini", FileAccessMode::Read); // 0x8481F0; 0x47AF10
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                  // 0x65D150
		file.BufferIOFileClass::Close();                  // 0x4325C0
		file.OpenEx("WDTHist.ini", FileAccessMode::Read); // 0x47AF10
	}
	ini.Load(file, false);            // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0; then the destructor (0x7E1668 stored, 0x431B80)
}
