// The quick match request and the match pings (wol/matchrequest.h), wave
// 23w (WOL pass, fork A).

#include "wol/matchrequest.h"

#include "game/init.h"
#include "game/initialvalues.h"
#include "game/gameoptionsclass.h"
#include "ipx/ipxaddressclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "session/netsharechat.h"
#include "session/netsharesetup.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "winsock/firewallhelperclass.h"
#include "wol/dictionaries.h"
#include "wol/pings.h"
#include "wol/wdt.h"

#include <ctime>

// gamemd 0x77CEB0 WOL::PendingPings initializer (?)
// gamemd 0x77CED0 WOL::PendingPings exit routine (?)
WOL::GlobalList<Wstring> WOL::PendingPings; // 0xB76970
int WOL::PendingPingsAnswered = 0;    // 0xB736F4
// RefCountPtr's constructor (0x65D430) and the vtable 0x7F3F44 stored; the
// atexit destructor 0x77D140 (the vtable stored, 0x65D460) is the C++ one.
// gamemd 0x77D120 WOL::HeldProfile initializer (?)
// gamemd 0x77D140 WOL::HeldProfile exit routine (?)
RefCountPtr WOL::HeldProfile; // 0xB75E48

namespace {

int Now()
{
	return static_cast<int>(std::time(nullptr)); // 0x7CA67F
}

// Campaign +0x44 (wol/wdt.h, declared by the wave 23w WDT work).
int State_Of(WorldDominationTour::Campaign const * campaign)
{
	return campaign->unknown_44; // +0x44
}

void Set_State_Of(WorldDominationTour::Campaign * campaign, int state)
{
	campaign->unknown_44 = state; // +0x44
}

// The match machine's state set (the words 0xB77E14, 0xB73A20, 0xB77D70,
// 0xB77A88; inline at each exit).
void Set_Match_State(int result, int state, int timeout)
{
	WOL::MatchResult = result;   // 0xB77E14
	WOL::MatchState = state;     // 0xB73A20
	WOL::MatchTimeout = timeout; // 0xB77D70
	WOL::MatchStateTime = Now(); // 0xB77A88
}

// The decimal text of `value` appended (Wstring::FromInteger 0x7B6290 into
// a temporary, operator+= 0x7B4CD0, the temporary destroyed).
void Append_Number(Wstring & text, int value)
{
	Wstring number;
	number.FromInteger(value);
	text += number;
}

// Whether the bucket of `key` holds it: the table's bucket walked without
// a look at Count (the first of the two inline lookups in Request_Match).
bool Bucket_Has(Dictionary<Wstring, int> const & table, Wstring const & key)
{
	for (auto const * node = table.Table[table.KeyHash(key)]; node != nullptr; node = node->Next) {
		if (node->Key == key) { // 0x7B4780
			return true;
		}
	}
	return false;
}

} // namespace

int WOL::Campaign_State(WorldDominationTour::Campaign const * campaign)
{
	return State_Of(campaign);
}

void WOL::Set_Campaign_State(WorldDominationTour::Campaign * campaign, int state)
{
	Set_State_Of(campaign, state);
}

// gamemd 0x7B0370 WOL::Current_Campaign() (?)
rc_ptr<WorldDominationTour::Campaign> * WOL::Current_Campaign()
{
	return &CurrentCampaign; // 0xB77F68
}

// gamemd 0x7A1060 WOL::Request_Match_Pings() (?)
void WOL::Request_Match_Pings()
{
	bool refused = false;
	TUser found; // zeroed (0x1B words), kept across names
	if (GamePhase != 0) { // 0xB77E28
		return;
	}
	Debug::Log("Requesting match pings, request list is %d long, pending list is %d long\n", PingQueue.Count,
		PendingPings.Count); // 0x84D2C8; 0xB76AD0, 0xB76970
	while (PingQueue.Count != 0 && PendingPings.Count < 10 && !refused) {
		Wstring name; // 0x7B4620
		if (PingQueue.Count > 0) {
			name = PingQueue.Items[0]; // 0x7B4940
		}
		Debug::Log("Got %s from request list\n", name.PeekBuffer()); // 0x84D2AC
		int index = -1;
		{
			Wstring copy(name.PeekBuffer()); // 0x7B4630
			for (int i = 0; i < Users.Count; ++i) { // 0xB77900
				if (Game_stricmp(copy.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; +0x24; 0x7C8D20
					index = i;
					break;
				}
			}
		} // 0x7B46F0
		if (index == -1) {
			if (PingQueue.Count > 0) {
				name = PingQueue.Items[0];
				PingQueue.Remove(0); // inline: the first destroyed, the rest moved down, shrunk at a third
			}
			Debug::Log("%s not found in info\n", name.PeekBuffer()); // 0x84D254
			continue;
		}
		found = Users.Items[index]; // the 0x1B words copied
		unsigned const address = found.ipaddr; // +0x18
		if (address == 0) {
			if (PingQueue.Count > 0) {
				name = PingQueue.Items[0];
				PingQueue.Remove(0); // 0x7ACD60
			}
			Debug::Log("%s ipaddr is zero\n", name.PeekBuffer()); // 0x84D26C
			continue;
		}
		Debug::Log("Pinging %s\n", name.PeekBuffer()); // 0x84D2A0
		int handle = 0;
		long result = -1;
		bool haveNetUtil = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLMatchPingsNullNetUtil: the executable calls through a
			// null net-util object (0xAC1170); this takes it as a refused
			// request.
			haveNetUtil = NetUtil != nullptr;
		}
		if (haveNetUtil) {
			result = NetUtil->RequestPing(Address_Text(address), 1000, &handle); // 0x7C8986; 0xAC1170, slot +0x18
		}
		if (result == 0 && handle >= 0) {
			PendingPings.Insert(name, PendingPings.Count); // 0x7AE5D0
			if (PingQueue.Count > 0) {
				name = PingQueue.Items[0];
				PingQueue.Remove(0); // 0x7ACD60
			}
			Debug::Log("Removing %s from request list\n", name.PeekBuffer()); // 0x84D280
		} else {
			refused = true;
		}
	}
}

// gamemd 0x7A1330 WOL::Send_Ping_List() (?)
void WOL::Send_Ping_List()
{
	TUser found; // zeroed (0x1B words), kept across names
	int sent = 0;
	if (GamePhase != 0) { // 0xB77E28
		return;
	}
	Wstring pings("Pings "); // 0x84D3AC; 0x7B4630
	Debug::Log("Sending ping list, pending list is %d long\n", PendingPings.Count); // 0x84D380
	while (PendingPings.Count != 0) { // 0xB76970
		Wstring name; // 0x7B4620
		int const last = PendingPings.Count - 1;
		if (last >= 0 && last < PendingPings.Count) {
			name = PendingPings.Items[last]; // 0x7B4940
			PendingPings.Remove(last); // inline: destroyed (0x7AD330), memmove, shrunk at a third (0x7AE730)
		}
		Debug::Log("Removed %s from ping pending list\n", name.PeekBuffer()); // 0x84D35C
		int index = -1;
		{
			Wstring copy(name.PeekBuffer()); // 0x7B4630
			for (int i = 0; i < Users.Count; ++i) { // 0xB77900
				if (Game_stricmp(copy.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; +0x24; 0x7C8D20
					index = i;
					break;
				}
			}
		} // 0x7B46F0
		if (index == -1) {
			Debug::Log("%s not found in info\n", name.PeekBuffer()); // 0x84D254
			continue;
		}
		found = Users.Items[index]; // the 0x1B words copied
		unsigned const address = found.ipaddr; // +0x18
		if (address == 0) {
			Debug::Log("%s ipaddr is zero\n", name.PeekBuffer()); // 0x84D26C
			continue;
		}
		int average = -1;
		NetUtil->GetAvgPing(address, &average); // 0xAC1170, slot +0x20
		if (average == -1) {
			Debug::Log("Error measuring %s/'s ping\n", name.PeekBuffer()); // 0x84D32C
			continue;
		}
		Debug::Log("%s avg ping is %d\n", name.PeekBuffer(), average); // 0x84D348
		Wstring const separator(";"); // 0x81C8FC
		Wstring number;
		number.FromInteger(average); // 0x7B6290 (into the unconstructed temporary)
		Wstring const comma(","); // 0x817F70
		pings += name + comma + number + separator; // 0x7B4ED0 three times; 0x7B4CD0
		++sent;
	}
	PendingPingsAnswered = 0; // 0xB736F4
	if (sent > 0 && Users.Count > 0) {
		if (TUser * const server = First_Flagged_User()) { // inline; 0xB777B0
			Chat->RequestPrivateMessage(server, const_cast<char *>(pings.PeekBuffer())); // 0xAC116C, slot +0x30
			Debug::Log("Sending ping list : %s\n", pings.PeekBuffer()); // 0x84D314
		}
	}
}

// gamemd 0x7A0690 WOL::Request_Match() (?)
bool WOL::Request_Match()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	InitialValues::g_b76ac4.ReleaseBuffer(); // 0xB76AC4; 0x7B5340
	if (void * const dialog = UI::FindDialog(0x11F)) { // 0x775940
		UI::CloseDialog(dialog, 0); // 0x7757E0
	}
	GamePhase = 0; // 0xB77E28
	NetShare::Init_Network(); // 0x52F3F0
	if (Users.Count < 2) { // 0xB77900
		Set_Match_State(1, 0, -1);
		return false;
	}
	PingQueue.Clear();   // inline: each destroyed, Count 0; 0xB76AD0
	PendingPings.Clear(); // 0xB76970
	PendingPingsAnswered = 0; // 0xB736F4
	Queue_User_Pings(); // 0x7A0430
	Debug::Log("User list is %d long, adding to ping request queue\n", Users.Count); // 0x84D13C
	int flagged = -1;
	for (int i = 0; i < Users.Count; ++i) {
		if ((Users.Items[i].flags & 1) != 0) { // a copy of each tested
			flagged = i;
		}
	}
	if (flagged == -1) {
		Set_Match_State(1, 0, -1);
		return false;
	}
	TUser server = Users.Items[flagged]; // the 0x1B words copied
	server.next = nullptr; // +0x20
	WOLAPIOptions options; // both words zeroed
	options.Read(); // 0x5175F0
	RefCountPtr profileHolder; // rc_ptr<PlayerProfile> (vtable 0x7F3F44); 0x65D430
	if (options.IsBit1Clear()) { // 0x5176B0
		RefCountPtr loaded;
		PlayerProfile::Load(loaded, InitialValues::g_b73e40); // 0x778A20; 0xB73E40
		profileHolder.Assign(loaded.Pointer); // 0x65D480
	} else {
		profileHolder.Assign(HeldProfile.Pointer); // 0xB75E4C
	}
	auto const * const profile = static_cast<PlayerProfile const *>(profileHolder.Pointer);
	int country = 0;
	if constexpr (Fixes::Enabled) {
		// FIX WOLRequestMatchNoProfile: the executable reads the country
		// through a null profile; this reads it as 0.
		country = profile != nullptr ? profile->Country : 0; // +0x1C
	} else {
		country = profile->Country; // +0x1C
	}
	Wstring head("Match "); // 0x84D1F0
	Wstring tour;           // 0x7B4620
	if (session.unknown_0C == 3) { // +0x0C
		head = "MatchWDT "; // 0x84D1E4
		RefCountPtr campaignHolder; // rc_ptr<Campaign> (vtable 0x7F6F24)
		campaignHolder.Assign(Current_Campaign()->Pointer); // 0x7B0370; 0x65D480
		auto const * const campaign = static_cast<WorldDominationTour::Campaign const *>(campaignHolder.Pointer);
		if (campaign == nullptr) {
			tour = ", WDS=0"; // 0x84D1DC
		} else {
			int const state = Campaign_State(campaign); // +0x44
			if (state == 2) {
				tour = ", WDS=0";
				if (country > 4) {
					country = -1;
				}
			} else if (state == 3) {
				tour = ", WDS=1"; // 0x84D1D4
				if (country < 0 || country > 4) {
					country = -1;
				}
			} else {
				Set_Match_State(0, 0, -1);
				return false;
			}
		}
		tour += ", WDT="; // 0x84D1CC; 0x7B4C20
		Append_Number(tour, session.unknown_08); // +0x08
	}
	NetShare::Print_To_Chat_Output(0xFF8080, Wonline_Text("WOL:RequestingMatch", 0x6EEB)); // 0x7EEF30; 0x84D1B8; 0x5E2700
	Wstring request(head); // 0x7B4690
	request += "COU="; // 0x84D1B0
	Append_Number(request, country);
	request += ", COL="; // 0x84D1A8
	Append_Number(request, profile != nullptr ? profile->Color : 0); // +0x20
	request += ", MBR="; // 0x84D1A0
	request += profile != nullptr && profile->MatchByRes ? "1" : "0"; // +0x38; 0x831898, 0x82BFAC
	Wstring key(InitialValues::g_b73e40); // 0xB73E40; 0x7B4690
	key.ToLower(); // 0x7B5B30
	if (Bucket_Has(Locales, key)) { // 0xB76530
		int locale = 0;
		if (int const * const value = Locales.Find(key)) {
			locale = *value;
		}
		request += ", LOC="; // 0x84D198
		Append_Number(request, locale);
	}
	request += ", RAT="; // 0x84D190
	Append_Number(request, Game::Machine_Rating()); // 0x5355D0
	request += ", RES="; // 0x84D188
	Append_Number(request, GameOptionsClass::Instance.ScreenWidth); // 0xA8EB84
	unsigned char network[4] = {};
	unsigned char node[6] = {};
	unsigned short port = 0;
	session.unknown_2988.Get(network, node, &port); // 0xA8DBC0; 0x53ED60
	int const address = static_cast<int>(node[0] | node[1] << 8 | node[2] << 16 | static_cast<unsigned>(node[3]) << 24);
	request += ", ADR="; // 0x84D180
	Append_Number(request, address);
	request += ", NAT="; // 0x84D178
	Append_Number(request, static_cast<int>(FirewallHelperClass::Instance.Behavior & 0xFFFF)); // 0xABFEC8
	request += ", PRT="; // 0x84D170
	Append_Number(request, session.unknown_2FF0); // 0xA8E228
	request += tour;
	bool haveChat = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLRequestMatchNullChat: the executable calls through a null
		// chat object (0xAC116C); this sends nothing.
		haveChat = Chat != nullptr;
	}
	if (haveChat) {
		Chat->RequestPrivateMessage(&server, const_cast<char *>(request.PeekBuffer())); // 0xAC116C, slot +0x30
	}
	Set_Match_State(0, 4, 0xB4);
	Request_Match_Pings(); // 0x7A1060
	return true;
}

// The match machine's state set out of line (no caller reaches it).
// gamemd 0x79FC10 WOL::Put_Match_State(int, int, int) (?)
void WOL::Put_Match_State(int state, int timeout, int result)
{
	MatchResult = result;   // 0xB77E14
	MatchState = state;     // 0xB73A20
	MatchTimeout = timeout; // 0xB77D70
	MatchStateTime = static_cast<int>(std::time(nullptr)); // 0xB77A88; 0x7CA67F
}
