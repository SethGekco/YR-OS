// The modem lobby's two dialog procedures, wave 25b (middle range): the
// guest's (0x5B4B10) and the host's (0x5B7970), on the stage of
// tests/w23d_stage.h (the dialog's object in its window long 8; each
// control's answers by message: the check boxes' states, the trackbars'
// positions, the combos' selections and data, the name box's text). The
// null modem's connection records what is sent. The chat lines (the null
// modem's service, the chat list) and the map button (the map list) are not
// run here. Expected values by hand from the disassembly.
// VERIFIES 0x5B4B10
// VERIFIES 0x5B7970
// VERIFIES 0x5B7B30
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w23d_stage.h"

#include "ipx/connectionclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "scenario/previewclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "file/rawfileclass.h"
#include "session/multimission.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using W23dStage::Item;

void * Dialog()
{
	return &W23dStage::Windows[0];
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
}

// --- the controls ----------------------------------------------------------

std::map<int, std::intptr_t> States;    // BM_GETCHECK per box
std::map<int, std::intptr_t> Positions; // TBM_GETPOS per trackbar
std::map<int, std::intptr_t> Selected;  // CB_GETCURSEL per combo
std::map<int, std::vector<std::intptr_t>> ItemData; // CB_GETITEMDATA
std::u16string NameText;                // what the name box (0x5C1) holds
std::u16string NameSet;                 // the text it was given (0x4B2)
int NameSets = 0;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	switch (message) {
	case 0xF0: // BM_GETCHECK
		return States.count(id) != 0 ? States[id] : 0;
	case 0x400: // TBM_GETPOS
		return Positions.count(id) != 0 ? Positions[id] : 0;
	case 0x147: // CB_GETCURSEL
		return Selected.count(id) != 0 ? Selected[id] : -1;
	case 0x150: { // CB_GETITEMDATA
		std::vector<std::intptr_t> const & data = ItemData[id];
		std::size_t const index = static_cast<std::size_t>(wParam);
		return index < data.size() ? data[index] : -1;
	}
	case 0x4B3: // the wide text into lParam (at most wParam - 1 characters)
		if (id == 0x5C1 && wParam > 0) {
			std::size_t const n = NameText.size() < wParam - 1 ? NameText.size() : wParam - 1;
			char16_t * const out = reinterpret_cast<char16_t *>(lParam);
			NameText.copy(out, n);
			out[n] = 0;
			return static_cast<std::intptr_t>(n);
		}
		return 0;
	case 0x4B2:
		if (id == 0x5C1) {
			NameSet = reinterpret_cast<char16_t const *>(lParam);
			++NameSets;
		}
		return 0;
	default:
		return 0;
	}
}

// --- the null modem's connection -------------------------------------------

struct Recorder : ConnectionClass
{
	using ConnectionClass::ConnectionClass;
	std::vector<std::vector<unsigned char>> Packets;
	std::vector<int> Acks;
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.emplace_back(bytes, bytes + buflen);
		Acks.push_back(ack_req);
		return 1;
	}
	int Get_Packet(void *, int *) override
	{
		return 0;
	}
};

Recorder * Link = nullptr;

int Validated = 0;

void Fresh(void * self)
{
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(self);
	Platform::ValidateRectHandler = [](void *, void const *) {
		++Validated;
		return 1;
	};
	Validated = 0;
	States.clear();
	Positions.clear();
	Selected.clear();
	ItemData.clear();
	NameText.clear();
	NameSet.clear();
	NameSets = 0;
	Link->Packets.clear();
	Link->Acks.clear();
	SessionClass::Instance.Config = GameOptionsType{};
}

std::uintptr_t Words(int id, unsigned code)
{
	return static_cast<std::uintptr_t>(id) | static_cast<std::uintptr_t>(code) << 16;
}

// --- the guest -------------------------------------------------------------

std::intptr_t Guest(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return ModemGuest::Dialog_Proc(Dialog(), message, wParam, lParam);
}

void TestGuest()
{
	SessionClass & session = SessionClass::Instance;
	ModemGuest guest;
	guest.Window = Dialog();

	// OK: the button disabled, command 0x74 sent with acknowledgement (the
	// rest of the 0xFA bytes zero).
	Fresh(&guest);
	Check("guest OK: 0", Guest(0x111, Words(1, 0)) == 0);
	std::vector<W23dStage::Call> const enabled = W23dStage::Calls('E');
	Check("guest OK: the button disabled", enabled.size() == 1 && enabled[0].Window == Item(1) && enabled[0].WParam == 0);
	bool zero = Link->Packets.size() == 1 && Link->Packets[0].size() == 0xFA && Link->Acks[0] == 1;
	if (zero) {
		unsigned command = 0;
		std::memcpy(&command, Link->Packets[0].data(), 4);
		zero = command == 0x74;
		for (std::size_t i = 4; i < Link->Packets[0].size(); ++i) {
			zero = zero && Link->Packets[0][i] == 0;
		}
	}
	Check("guest OK: command 0x74", zero);
	// Another notification: nothing.
	Fresh(&guest);
	Guest(0x111, Words(1, 5));
	Check("guest OK, another code: nothing", Link->Packets.empty() && W23dStage::Calls('E').empty());

	// Cancel: the dialog read (the name, the colour, the side), Result 2.
	Fresh(&guest);
	guest.Result = -1;
	NameText = u"Ann";
	Selected[0x405] = 4;
	Selected[0x667] = 1;
	ItemData[0x667] = {7, 9};
	Guest(0x111, Words(2, 0));
	Check("guest cancel: Result 2", guest.Result == 2);
	Check("guest cancel: read", std::strcmp(session.Handle, "Ann") == 0 && session.PlayerColor == 4
		&& session.idxSide == 9);

	// The name box: trimmed, given back on 0x501 only, narrowed into the
	// handle; both flags.
	Fresh(&guest);
	NameText = u"  Bob  ";
	guest.OptionsChanged = false;
	guest.SettingsChanged = false;
	Guest(0x111, Words(0x5C1, 0x300));
	Check("guest name, changed: the handle", std::strcmp(session.Handle, "Bob") == 0 && NameSets == 0
		&& guest.OptionsChanged && guest.SettingsChanged);
	Guest(0x111, Words(0x5C1, 0x501));
	Check("guest name, entered: given back", NameSets == 1 && NameSet == u"Bob");
	guest.OptionsChanged = false;
	Guest(0x111, Words(0x5C1, 0x400));
	Check("guest name, another code: nothing", !guest.OptionsChanged && NameSets == 1);

	// WM_PAINT without a preview: validated; WM_DESTROY deletes the preview.
	Fresh(&guest);
	ModemLobby::Preview = nullptr;
	Check("guest paint: 0", Guest(0xF) == 0 && Validated == 1);
	ModemLobby::Preview = new PreviewClass();
	Guest(2);
	Check("guest destroy: the preview deleted", ModemLobby::Preview == nullptr);
	// Another message: 0.
	Check("guest, another message: 0", Guest(0x400) == 0);
}

// --- the host --------------------------------------------------------------

std::intptr_t Host(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return ModemHost::Dialog_Proc(Dialog(), message, wParam, lParam);
}

void TestHost()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	ModemHost host;
	host.Window = Dialog();

	// The unit count's trackbar (by the control in lParam).
	Fresh(&host);
	Positions[0x669] = 6;
	host.OptionsChanged = false;
	Check("host units: 0", Host(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x669))) == 0);
	Check("host units: read", config.UnitCount == 6 && host.OptionsChanged);
	// Another control: nothing read.
	host.OptionsChanged = false;
	Host(0x115, 0, reinterpret_cast<std::intptr_t>(Item(0x123)));
	Check("host, another trackbar: nothing", !host.OptionsChanged);

	// The check boxes, any notification.
	Fresh(&host);
	States[0x54C] = 1;
	States[0x54D] = 1;
	States[0x624] = 1;
	Host(0x111, Words(0x54C, 7));
	Host(0x111, Words(0x54D, 0));
	Host(0x111, Words(0x624, 0));
	Check("host boxes: read", config.Crates && config.FogOfWar && config.BridgeDestruction && host.OptionsChanged);
	// Short game on: the bases box checked too.
	Fresh(&host);
	States[0x54E] = 1;
	Host(0x111, Words(0x54E, 0));
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	bool checked = false;
	for (W23dStage::Call const & call : sent) {
		checked = checked || (call.Window == Item(0x66A) && call.Message == 0xF1 && call.WParam == 1);
	}
	Check("host short game: bases checked", config.ShortGame && config.Bases && checked);
	// Bases off: the short game box cleared.
	Fresh(&host);
	config.ShortGame = true;
	States[0x66A] = 0;
	Host(0x111, Words(0x66A, 0));
	sent = W23dStage::Calls('S');
	bool cleared = false;
	for (W23dStage::Call const & call : sent) {
		cleared = cleared || (call.Window == Item(0x54E) && call.Message == 0xF1 && call.WParam == 0);
	}
	Check("host bases off: short game cleared", !config.Bases && !config.ShortGame && cleared);
	// The build-off-ally box (0x69D) goes into ShortGame (quirk kept).
	Fresh(&host);
	States[0x69D] = 1;
	Host(0x111, Words(0x69D, 0));
	Check("host 0x69D: into ShortGame", config.ShortGame && !config.BuildOffAlly);

	// The side: an item without data ignored.
	Fresh(&host);
	session.idxSide = 3;
	Selected[0x667] = 0;
	ItemData[0x667] = {-1, 5};
	Host(0x111, Words(0x667, 1));
	Check("host side, no data: kept", session.idxSide == 3);
	Selected[0x667] = 1;
	Host(0x111, Words(0x667, 1));
	Check("host side: read", session.idxSide == 5);

	// The name: 0x13 characters at most, trimmed, into the handle.
	Fresh(&host);
	NameText = u" Cy ";
	Host(0x111, Words(0x5C1, 0x501));
	Check("host name: the handle, given back", std::strcmp(session.Handle, "Cy") == 0 && NameSets == 1
		&& NameSet == u"Cy");

	// Cancel: Result 2. The dialog is read first, which wants a map of
	// two places at least (no slider: two), else a message box (not run
	// here): a map file of two waypoints, the session's scenario 0.
	{
		char const text[] = "[Waypoints]\n0=100\n1=200\n";
		RawFileClass file("w25m_b_two.map");
		file.Open(FileAccessMode::Write);
		file.WriteBytes(text, static_cast<int>(sizeof(text) - 1));
		file.Close();
	}
	static MultiMission two;
	std::strcpy(two.FileName, "w25m_b_two.map");
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&two);
	config.ScenarioIndex = 0;
	Fresh(&host);
	host.Result = -1;
	Host(0x111, Words(2, 0));
	Check("host cancel: Result 2", host.Result == 2);
	session.MultiMission.Clear();
	std::remove("w25m_b_two.map");
	// WM_DESTROY deletes the preview; WM_PAINT validates.
	ModemLobby::Preview = new PreviewClass();
	Host(2);
	Check("host destroy: the preview deleted", ModemLobby::Preview == nullptr);
	Validated = 0;
	Check("host paint: 0", Host(0xF) == 0 && Validated == 1);
}

} // namespace

int main()
{
	Link = new Recorder(4, 4, 700, 0x1234, 2, 3, 60, 0);
	Link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.Connection = Link;
	modem.Connected = 1;
	TestGuest();
	TestHost();
	modem.Connected = 0;
	modem.Connection = nullptr;
	W23dStage::Remove();
	Platform::ValidateRectHandler = nullptr;
	delete Link;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
