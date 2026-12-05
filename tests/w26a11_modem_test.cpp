// Wave 26 (w26a11, middle range): the modem lobby dialogs' handlers out of
// line that send no packet (the side and name boxes, the host's chat
// list). The controls are stand-ins as in w21m_modemlobby_test.cpp.
// Expected values by hand from the disassembly.
// VERIFIES 0x5B93F0
// VERIFIES 0x5B94C0
// VERIFIES 0x5B5A50
// VERIFIES 0x5BAA80
#include "w24m_g1_standins.h"
#include "w15a_textspy.h"
#include "ipx/modemlobby.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

char dialogWindow = 0;
void * const Dialog = &dialogWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::set<int> Missing;
std::map<int, std::intptr_t> Selected;
std::map<int, std::map<int, std::intptr_t>> ItemData;
std::u16string NameText;
std::vector<std::string> Log;
bool InListAdd = false;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog != Dialog || Missing.count(id) != 0) {
			return nullptr;
		}
		return WindowOf(id);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (id == 0x53F) {
			if (message == 0x49D) {
				InListAdd = lParam == 1;
			} else if (InListAdd && message == 0x4CD) {
				Log.push_back("list " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			} else if (InListAdd && message == 0x498) {
				Log.back() += " colour " + std::to_string(lParam);
			}
			return InListAdd && message == 0x1A1 ? 1000 : 0;
		}
		switch (message) {
		case 0x147:
			return Selected.count(id) != 0 ? Selected[id] : -1;
		case 0x150:
			return ItemData[id][static_cast<int>(wParam)];
		case 0x4B3: {
			Log.push_back("get text " + std::to_string(id) + " " + std::to_string(wParam));
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; i < NameText.size(); ++i) {
				out[i] = NameText[i];
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		case 0x4B2:
			Log.push_back("text " + std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 1;
		default:
			return 0;
		}
	};
}

void Fresh()
{
	Missing.clear();
	Selected.clear();
	ItemData.clear();
	Log.clear();
}

bool Logged(std::vector<std::string> const & want)
{
	return Log == want;
}

void TestHost()
{
	SessionClass & session = SessionClass::Instance;
	ModemHost host;
	host.Window = Dialog;

	// The side: no selection, an item without data, then data.
	Fresh();
	session.idxSide = 7;
	host.Read_Side();
	Check("host side: no selection", session.idxSide == 7 && !host.OptionsChanged);
	Selected[0x667] = 2;
	ItemData[0x667][2] = -1;
	host.Read_Side();
	Check("host side: no data", session.idxSide == 7 && !host.OptionsChanged);
	ItemData[0x667][2] = 4;
	host.Read_Side();
	Check("host side: data", session.idxSide == 4 && host.OptionsChanged && host.SettingsChanged);

	// The name: trimmed, written back unless changing.
	Fresh();
	host.OptionsChanged = false;
	host.SettingsChanged = false;
	NameText = u"  Hostess  ";
	host.Read_Name(false);
	Check("host name: entered", std::string(session.Handle) == "Hostess" && host.OptionsChanged
		&& host.SettingsChanged && Logged({"get text 1473 20", "text 1473 Hostess"}));
	Fresh();
	NameText = u"Hal";
	host.Read_Name(true);
	Check("host name: changing", std::string(session.Handle) == "Hal" && Logged({"get text 1473 20"}));
	Fresh();
	Missing.insert(0x5C1);
	host.OptionsChanged = false;
	host.Read_Name(false);
	Check("host name: no box", std::string(session.Handle) == "Hal" && !host.OptionsChanged && Logged({}));

	// A chat line shown.
	Fresh();
	host.Show_Chat(u"Ann", 3, u"hi");
	Check("host chat", Logged({"list [Ann] hi colour " + std::to_string(0x2ED13E)}));
	Fresh();
	host.Show_Chat(u"Ann", 9, u"hi");
	Check("host chat: no colour", Logged({"list [Ann] hi colour " + std::to_string(0x40FFFF)}));
	Fresh();
	host.Show_Chat(u"Ann", 3, nullptr);
	Missing.insert(0x53F);
	host.Show_Chat(u"Ann", 3, u"hi");
	Check("host chat: none", Logged({}));
}

void TestGuest()
{
	SessionClass & session = SessionClass::Instance;
	ModemGuest guest;
	guest.Window = Dialog;
	Fresh();
	NameText = u" Ann ";
	guest.Read_Name(false);
	Check("guest name: entered", std::string(session.Handle) == "Ann" && guest.OptionsChanged && guest.SettingsChanged
		&& Logged({"get text 1473 21", "text 1473 Ann"}));
	Fresh();
	guest.OptionsChanged = false;
	NameText = u"Bo";
	guest.Read_Name(true);
	Check("guest name: changing", std::string(session.Handle) == "Bo" && guest.OptionsChanged
		&& Logged({"get text 1473 21"}));
}

} // namespace

int main()
{
	// The chat lines go through NetShare::List_Add_Text, which measures with
	// the game font and the list's rectangle (both read from the stack or
	// through null in the executable when missing): stage both.
	W15aText::Font font;
	RulesClass::Instance = new RulesClass;
	Install();
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 600, 200};
		return 1;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 0, 0};
		return 1;
	};
	TestHost();
	TestGuest();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
