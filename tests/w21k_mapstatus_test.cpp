// Wave 21a (lobby pass): a player's map status (NetShare::SetMapStatus,
// 0x5E39C0): the first player of NodeNameType::Array whose narrowed name
// is the name given (case ignored) gets the status at +0x7F; this
// computer's player (the network name) always 1; status 0 and 2 print a
// line to the chat output with the player's and the map's names.
//
// Expected values by hand from the disassembly. The chat output is the
// stand-in list box of w20w_chatlist.h on a dialog pushed on the stack,
// measured with the one-column font of w15a_textspy.h; the two labels come
// from a small string table installed here.
// VERIFIES 0x5E39C0
#include "game/globals.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w15a_textspy.h"
#include "w20w_chatlist.h"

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

void Load_Strings()
{
	// Sorted as _stricmp sorts them.
	static char const * const labels[2] = {"GUI:HostMapTransfer", "GUI:HostNoMap"};
	static char16_t const * const texts[2] = {u"%s gets %s", u"%s lacks %s"};
	StringTable::Labels = new CSFLabel[2]{};
	StringTable::Values = new WideChar *[2];
	StringTable::ExtraValues = new char *[2];
	for (int i = 0; i < 2; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::IsLoaded = true;
}

char Lobby = 0;
W20wChat::Box Output;

void * Item(void * dialog, int id)
{
	return dialog == &Lobby && id == 0x53F ? &Output : nullptr;
}

void Name(NodeNameType & node, char16_t const * name)
{
	node = NodeNameType{};
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	node.Name[i] = 0;
	node.unknown_int_7F = 9;
}

std::vector<std::u16string> Lines()
{
	std::vector<std::u16string> lines;
	for (W20wChat::Box::Item const & item : Output.Items) {
		lines.push_back(item.Text);
	}
	return lines;
}

void TestStatus()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType host;
	NodeNameType alice;
	NodeNameType alice2;
	Name(host, u"Host");
	Name(alice, u"Alice");
	Name(alice2, u"ALICE");
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&host);
	NodeNameType::Array.AddItem(&alice);
	NodeNameType::Array.AddItem(&alice2);
	std::strcpy(session.Handle, "Host");
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");
	char16_t const map[] = u"Lake";
	std::memcpy(session.Config.MapDescription, map, sizeof map);

	// Status 0 for alice (the name's case ignored): the first match gets
	// it; the line printed in colour -1.
	NetShare::SetMapStatus("aLiCe", 0);
	Check("status 0: the first match", alice.unknown_int_7F == 0 && alice2.unknown_int_7F == 9);
	Check("status 0: GUI:HostNoMap", Lines() == std::vector<std::u16string>{u"Alice lacks Lake"}
		&& Output.Items[0].Color == -1);

	// Status 2: GUI:HostMapTransfer.
	Output.Items.clear();
	NetShare::SetMapStatus("ALICE", 2);
	Check("status 2", alice.unknown_int_7F == 2 && Lines() == std::vector<std::u16string>{u"Alice gets Lake"});

	// Status 1 (or any other): no line.
	Output.Items.clear();
	NetShare::SetMapStatus("Alice", 5);
	Check("status 5: no line", alice.unknown_int_7F == 5 && Output.Items.empty());

	// The network name: 1 whatever is given (compared with case, wcscmp);
	// null means the handle.
	NetShare::SetMapStatus("Host", 0);
	Check("the network name: 1", host.unknown_int_7F == 1 && Output.Items.empty());
	host.unknown_int_7F = 9;
	NetShare::SetMapStatus(nullptr, 2);
	Check("null: the handle, 1", host.unknown_int_7F == 1 && Output.Items.empty());
	// Another case is not the network name, but finds the node (_stricmp).
	NetShare::SetMapStatus("host", 0);
	Check("the network name in another case", host.unknown_int_7F == 0
		&& Lines() == std::vector<std::u16string>{u"Host lacks Lake"});
	// The handle not the network name: the status as given.
	Output.Items.clear();
	std::strcpy(session.Handle, "Alice");
	NetShare::SetMapStatus(nullptr, 2);
	Check("null: the handle Alice", alice.unknown_int_7F == 2 && Lines() == std::vector<std::u16string>{u"Alice gets Lake"});

	// Nobody of that name: nothing.
	Output.Items.clear();
	NetShare::SetMapStatus("Bob", 0);
	Check("nobody: nothing", Output.Items.empty() && alice.unknown_int_7F == 2 && alice2.unknown_int_7F == 9
		&& host.unknown_int_7F == 0);
	NodeNameType::Array.Clear();
}

} // namespace

int main()
{
	W15aText::Font font;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		Platform::DialogItemHandler = &Item;
		UI::DialogStack[0].Window = &Lobby;
		UI::DialogCount = 1;
		UI::TopDialog = &Lobby;
		Load_Strings();
		TestStatus();
		UI::DialogStack[0].Window = nullptr;
		UI::DialogCount = 0;
		UI::TopDialog = nullptr;
	}
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
