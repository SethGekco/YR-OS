// The lobby's marks of its players (wave 19a, network pass):
// NetShare::Node_Mark (the game's own name, the session's handle for
// none, the last node of the name without case, none) and
// Ask_Guest_To_Accept (a host or an accepted guest: nothing; a guest who
// has not accepted: the accept button sent 0x4DC and the chat output told
// GUI:HostGameStartJoiner, 0x5E2700, real since wave 20a (WOL pass): the
// line read off a stand-in list box of w20w_chatlist.h). The dialog calls
// go to recorders; the string table has no labels, so the text reads
// "MISSING:'GUI:HostGameStartJoiner'". Expected values by hand from the
// disassembly.
// VERIFIES 0x5DBEC0
// VERIFIES 0x5E2340
#include "game/globals.h"
#include "platform/window.h"
#include "session/netsharemarks.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <cstdint>
#include <cstdio>
#include <cstring>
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

void Copy(WideChar * out, char16_t const * text)
{
	for (int i = 0;; ++i) {
		out[i] = text[i];
		if (text[i] == 0) {
			break;
		}
	}
}

std::vector<std::string> Log;

NodeNameType Nodes[3] = {};

// Nodes "Ann" (mark 5), "bob" (mark 7) and "ANN" (mark 9); the game named
// "host"; this computer's handle "bob".
void Fresh()
{
	char16_t const * const names[3] = {u"Ann", u"bob", u"ANN"};
	unsigned const marks[3] = {5, 7, 9};
	NodeNameType::Array.Clear();
	for (int i = 0; i < 3; ++i) {
		std::memset(&Nodes[i], 0, sizeof Nodes[i]);
		Copy(Nodes[i].Name, names[i]);
		Nodes[i].unknown_int_77 = marks[i];
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	Copy(Game::NetworkText, u"host");
	std::strcpy(SessionClass::Instance.Handle, "bob");
	Log.clear();
}

void TestMark()
{
	Fresh();
	Check("mark: the game's own name", NetShare::Node_Mark("host") == 1);
	Check("mark: the game's name with case is not it", NetShare::Node_Mark("HOST") == -1);
	Check("mark: the last node of the name, without case", NetShare::Node_Mark("ann") == 9);
	Check("mark: the handle for none", NetShare::Node_Mark(nullptr) == 7);
	Check("mark: nobody", NetShare::Node_Mark("cid") == -1);
	std::strcpy(SessionClass::Instance.Handle, "host");
	Check("mark: the handle is the game's name", NetShare::Node_Mark(nullptr) == 1);
}

char topDialog = 0;
W20wChat::Box ChatOutput; // control 0x53F

void TestAsk()
{
	// A guest marked 7: asked.
	Fresh();
	NetShare::Ask_Guest_To_Accept();
	Check("ask: the button, then the chat output", Log == std::vector<std::string>{"item 0x59F",
		"message 0x4DC to 0x59F 0 1", "item 0x53F"});
	Check("ask: the chat output's line", ChatOutput.Items.size() == 1
		&& ChatOutput.Items[0].Text == u"MISSING:'GUI:HostGameStartJoiner'" && ChatOutput.Items[0].Color == -1);
	ChatOutput.Items.clear();

	// Accepted (mark 1), or the host: the button looked up, nothing more.
	Fresh();
	Nodes[1].unknown_int_77 = 1;
	NetShare::Ask_Guest_To_Accept();
	Check("ask: an accepted guest", Log == std::vector<std::string>{"item 0x59F"});
	Fresh();
	Copy(Game::NetworkText, u"bob");
	NetShare::Ask_Guest_To_Accept();
	Check("ask: the host", Log == std::vector<std::string>{"item 0x59F"});
}

} // namespace

int main()
{
	static CSFLabel noLabels[1] = {};
	StringTable::Labels = noLabels;
	StringTable::LabelCount = 0;
	UI::TopDialog = &topDialog;
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		char text[32];
		std::snprintf(text, sizeof text, "item 0x%X", static_cast<unsigned>(id));
		Log.emplace_back(dialog == &topDialog ? text : "item of another dialog");
		if (id == 0x53F) {
			return &ChatOutput;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									   std::intptr_t lParam) -> std::intptr_t {
		char text[64];
		std::snprintf(text, sizeof text, "message 0x%X to 0x%X %d %d", message,
			static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window) - 0x10000), static_cast<int>(wParam),
			static_cast<int>(lParam));
		Log.emplace_back(text);
		return 0;
	};
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&ChatOutput};
		TestMark();
		TestAsk();
	}

	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	UI::TopDialog = nullptr;
	StringTable::Labels = nullptr;
	NodeNameType::Array.Clear();
	Game::NetworkText[0] = 0;
	SessionClass::Instance.Handle[0] = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
