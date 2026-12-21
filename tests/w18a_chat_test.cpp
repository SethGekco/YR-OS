// The chat line (wave 18a, foundation pass): the typed line of the message
// list (MessageListClass::AddEdit, RemoveEdit, Input), the input method's
// context switches it makes (OwnerDraw::EnableIME, DisableIME, IMEStub),
// a beacon's text (BeaconManagerClass::SetBeaconText), the name checksum
// of the chat packet (Game::Name_CRC) and the keyboard's chat handling
// (Game::Message_Input). Expected values by hand from the disassembly,
// but for the long name's checksum (from Python: rotate left by one, add
// the upper-cased character, over at most 79 characters).
//
// The test font (as w11m_messagelist_test): every lower-case letter 5
// pixels wide, a blank 4, the colon 3; the list is 1000 pixels wide (992
// stored) unless a case says otherwise, so every line fits. The string
// table holds the chat's labels with short texts ("from %s:" for
// TXT_FROM). The keyboard's To_ASCII answers the key's low byte (lower
// case for a letter) through a ToAscii stand-in. Three houses, all of a
// multiplayer country: "me" (the player, 0, colour 3: scheme 29), "you"
// (1, allied both ways) and "them" (2, no ally); the nodes in that order;
// two connections, "you" (id 1) and "them" (id 2), on a global channel
// that records what it is asked to send (as w18a_beacondelete_test). In
// an Internet game the online service's commands are the converted ones
// (wave 19a, session/wol.cpp) asking a stand-in chat object
// (w19n_fakechat.h); tests/w19n_wolcommands_test.cpp pins them.
// VERIFIES 0x5D4210
// VERIFIES 0x5D4390
// VERIFIES 0x5D4510
// VERIFIES 0x778170
// VERIFIES 0x778180
// VERIFIES 0x7781A0
// VERIFIES 0x431450
// VERIFIES 0x5DAC00
// VERIFIES 0x55E420
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/ime.h"
#include "platform/keyboard.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "session/framecrc.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"
#include "w19n_fakechat.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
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

bool Same(WideChar const * left, WideChar const * right)
{
	if (left == nullptr || right == nullptr) {
		return left == right;
	}
	while (*left != 0 && *left == *right) {
		++left;
		++right;
	}
	return *left == *right;
}

// ---- the font (w11m_messagelist_test's) --------------------------------

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4 * 4] = {
	4, 0, 0, 0,
	3, 0, 0, 0,
	2, 0, 0, 0,
	2, 0xC0, 0xC0, 0xC0,
};
BitFont::InternalData data{};

void Make_Font(BitFont & font)
{
	data.SymbolDataSize = 4;
	data.FontHeight = 3;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	symbols[u':'] = 3;
	symbols[u'_'] = 4;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// ---- the string table ---------------------------------------------------

void Load_Strings()
{
	std::vector<std::pair<char const *, char16_t const *>> entries = {
		{"TXT_BEACON_MESSAGE", u"beacon:"},
		{"TXT_CANT_SEND_BLANK_PAGE", u"blank page"},
		{"TXT_FROM", u"from %s:"},
		{"TXT_NAME_NOT_SPECIFIED", u"no pager"},
		{"TXT_NO_NAME_SPECIFIED", u"no name"},
		{"TXT_NO_ONE_WHOM_TO_REPLY", u"no one"},
		{"TXT_OBSERVER_CANT_SEND", u"observer"},
		{"TXT_ONLINE_COMMAND", u"/who "},
		{"TXT_PAGE_COMMAND", u"/page "},
		{"TXT_REPLY_COMMAND", u"/reply "},
		{"TXT_REPLY_COMMAND_SHORT", u"/r "},
	};
	// The table is searched case-insensitively: sorted that way.
	std::sort(entries.begin(), entries.end(), [](auto const & a, auto const & b) {
		std::string x = a.first;
		std::string y = b.first;
		for (char & c : x) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		for (char & c : y) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		return x < y;
	});
	int const count = static_cast<int>(entries.size());
	StringTable::Labels = new CSFLabel[static_cast<std::size_t>(count)]{};
	StringTable::Values = new WideChar *[static_cast<std::size_t>(count)];
	StringTable::ExtraValues = new char *[static_cast<std::size_t>(count)];
	for (int i = 0; i < count; ++i) {
		std::strcpy(StringTable::Labels[i].Name, entries[static_cast<std::size_t>(i)].first);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		char16_t const * const text = entries[static_cast<std::size_t>(i)].second;
		std::size_t length = 0;
		while (text[length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = text[c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = count;
	StringTable::ValueCount = count;
	StringTable::IsLoaded = true;
}

// ---- the platform stand-ins --------------------------------------------

std::vector<std::pair<void *, void *>> ImeCalls;

void * Record_Ime(void * window, void * context)
{
	ImeCalls.emplace_back(window, context);
	return nullptr;
}

// ToAscii: the key's low byte, a letter in lower case; one character.
int Fake_ToAscii(unsigned key, unsigned, unsigned char const *, unsigned short * characters, unsigned)
{
	unsigned char c = static_cast<unsigned char>(key & 0xFF);
	if (c >= 'A' && c <= 'Z') {
		c = static_cast<unsigned char>(c + ('a' - 'A'));
	}
	*characters = c;
	return 1;
}

// A global channel that records what it is asked to send.
struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass const * Address;
		int Ack;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen), address, ack_req});
		return 1;
	}
	std::vector<Sent> Packets;
};

int Word(std::vector<unsigned char> const & bytes, int at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

// The wide text at `at` in a packet equals `text`.
bool WideAt(unsigned char const * bytes, int at, char16_t const * text)
{
	for (int i = 0;; ++i) {
		WideChar c = 0;
		std::memcpy(&c, bytes + at + i * 2, 2);
		if (c != text[i]) {
			return false;
		}
		if (c == 0) {
			return true;
		}
	}
}

// ---- the world ------------------------------------------------------------

HouseTypeClass * Country = nullptr;
HouseClass * Houses[3] = {};
NodeNameType Nodes[3]{};
IPXAddressClass Addresses[2];
Channel * Global = nullptr;
InputManagerClass Input;

void Name(WideChar * to, char16_t const * text)
{
	for (int c = 0;; ++c) {
		to[c] = static_cast<WideChar>(text[c]);
		if (text[c] == 0) {
			break;
		}
	}
}

void Make_World()
{
	Country = new HouseTypeClass; // kept: its destructor would need the rules' lists
	Country->Multiplay = true;
	char16_t const * const names[3] = {u"me", u"you", u"them"};
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // kept, as the executable's houses
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = Country;
		Name(Houses[i]->UIName, names[i]);
		Name(Nodes[i].Name, names[i]);
		Nodes[i].HouseIndex = i;
		Nodes[i].Address[4] = static_cast<unsigned char>(0x10 + i);
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	Houses[0]->Allies = 1u << 1;
	Houses[1]->Allies = 1u << 0;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = Houses[0];
	SessionClass::Instance.PlayerColor = 3;

	IPXManagerClass & ipx = IPXManagerClass::Instance;
	Global = new Channel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = Global;
	for (int i = 0; i < 2; ++i) {
		unsigned char net[4] = {0, 0, 0, static_cast<unsigned char>(i + 1)};
		unsigned char node[6] = {1, 2, 3, 4, 5, static_cast<unsigned char>(0x20 + i)};
		Addresses[i].Set(net, node, 0);
		ipx.Connection[i] = new IPXConnClass(1, 1, 8, 1, &Addresses[i], i + 1, names[i + 1], 0);
	}
	ipx.NumConnections = 2;
	Name(Game::NetworkText, u"ab");
	InputManagerClass::Instance = &Input;
	Platform::Keyboard_ToAsciiHandler = Fake_ToAscii;
	Platform::ImeAssociateHandler = Record_Ime;
}

// A fresh list (the global one): 6 lines, `characters` characters (19
// typed at most), the typed line at (5, 6), overflow from 4 to 8
// characters.
void Fresh_List(int characters = 20)
{
	MessageListClass & list = MessageListClass::Instance;
	if (list.IsEdit) {
		list.RemoveEdit();
	}
	list.Init(10, 20, 6, characters, 0, 5, 6, 1, 4, 8, 1000);
	Global->Packets.clear();
	ImeCalls.clear();
	Game::ChatAudience = 0;
	SessionClass::Instance.MultiplayerObserver = 0;
	for (bool & to : SessionClass::Instance.ChatRecipients) {
		to = false;
	}
	OwnerDraw::IMEResultString[0] = 0;
	OwnerDraw::IMECompositionString[0] = 0;
	OwnerDraw::IMEComposing = 0;
	MapClass::Instance.RedrawBitfield = 0;
	MapClass::Instance.Redraws = 0;
}

int Lines()
{
	int count = 0;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		++count;
	}
	return count;
}

// The text of line `index` of the list, or null.
WideChar const * Line(int index)
{
	LinkClass * label = MessageListClass::Instance.MessageList;
	for (int i = 0; i < index && label != nullptr; ++i) {
		label = label->GetNext();
	}
	return label != nullptr ? static_cast<TextLabelClass *>(label)->Text : nullptr;
}

bool Starts(WideChar const * text, char16_t const * prefix)
{
	if (text == nullptr) {
		return false;
	}
	for (int i = 0; prefix[i] != 0; ++i) {
		if (text[i] != prefix[i]) {
			return false;
		}
	}
	return true;
}

// Message_Input with the input method's text `typed` first (null: none).
unsigned Key(unsigned key, char16_t const * typed = nullptr)
{
	if (typed != nullptr) {
		Name(OwnerDraw::IMEResultString, typed);
	}
	Game::Message_Input(key);
	return key;
}

// The key 10 that types `c` (the character a window message left).
unsigned Char(char c)
{
	Input.field_8 = static_cast<unsigned char>(c);
	return 10;
}

// ---- 0x778170, 0x778180, 0x7781A0 ---------------------------------------

void TestIme()
{
	int window = 0;
	int context = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &window;
	ImeCalls.clear();
	Unsorted::hIMC = nullptr;
	OwnerDraw::EnableIME();
	Check("EnableIME: no context, nothing", ImeCalls.empty());
	Unsorted::hIMC = &context;
	OwnerDraw::EnableIME();
	Check("EnableIME: the context to the window", ImeCalls.size() == 1 && ImeCalls[0].first == &window
		&& ImeCalls[0].second == &context);
	OwnerDraw::DisableIME();
	Check("DisableIME: none to the window", ImeCalls.size() == 2 && ImeCalls[1].first == &window
		&& ImeCalls[1].second == nullptr);
	OwnerDraw::IMEStub();
	Check("IMEStub: nothing", ImeCalls.size() == 2);
	Unsorted::hIMC = nullptr;
	Game::hWnd = savedWindow;
}

// ---- 0x5DAC00 --------------------------------------------------------------

void TestNameCrc()
{
	Check("Name_CRC: empty, 0", Game::Name_CRC(u"") == 0);
	// 'A' 0x41; rotated to 0x82, plus 'B' 0x42: 0xC4.
	Check("Name_CRC: ab", Game::Name_CRC(u"ab") == 0xC4);
	Check("Name_CRC: upper case the same", Game::Name_CRC(u"AB") == 0xC4 && Game::Name_CRC(u"aB") == 0xC4);
	Check("Name_CRC: the long name (Python)", Game::Name_CRC(u"the quick brown fox jumps over the lazy dog")
		== 0xC49A908Au);
	std::u16string const hundred(100, u'a');
	std::u16string const seventyNine(79, u'a');
	std::u16string const seventyEight(78, u'a');
	Check("Name_CRC: 79 characters at most", Game::Name_CRC(hundred.c_str()) == Game::Name_CRC(seventyNine.c_str())
		&& Game::Name_CRC(seventyNine.c_str()) == 0x1FFFBFu && Game::Name_CRC(seventyEight.c_str()) == 0xFFFBFu);
}

// ---- 0x5D4210, 0x5D4390, 0x5D4510 ---------------------------------------

void TestEdit()
{
	static MessageListClass list;
	// 3 lines, 12 characters, the line at (5, 6), overflow 4 to 8, 1000
	// wide (992).
	list.Init(10, 20, 3, 12, 0, 5, 6, 1, 4, 8, 1000);
	ImeCalls.clear();
	TextLabelClass * const label = list.AddEdit(7, 0x46, u"to:", '_', 300);
	Check("AddEdit: a label on the buffer", label != nullptr && label == list.EditLabel && label->Text == list.EditBuffer
		&& label->X == 5 && label->Y == 6 && label->ColorSchemeIndex == 7 && label->Style == 0x8046
		&& label->PixWidth == 300);
	Check("AddEdit: the prompt, the positions", Same(list.EditBuffer, u"to:") && list.EditInitialPos == 3
		&& list.EditCurrentPos == 3 && list.CursorCharacter == u'_' && list.OverflowBuffer[0] == 0);
	Check("AddEdit: up, focused", list.IsEdit && GadgetClass::Focused == label);
	Check("AddEdit: no input method context, none given", ImeCalls.empty());
	Check("AddEdit: again, null and nothing else", list.AddEdit(1, 0, u"x:", 0, 0) == nullptr
		&& list.EditLabel == label && Same(list.EditBuffer, u"to:"));
	Check("GetEditBuffer: after the prompt", list.GetEditBuffer() == list.EditBuffer + 3);

	// Characters handed in (the default character): typed.
	unsigned key = 0;
	Check("Input: h typed, 1", list.Input(key, u'h') == 1 && Same(list.EditBuffer, u"to:h") && list.EditCurrentPos == 4
		&& key == 0);
	Check("Input: a control character, 0", list.Input(key, 0x1F) == 0 && Same(list.EditBuffer, u"to:h"));
	Check("Input: backspace, 2", list.Input(key, 8) == 2 && Same(list.EditBuffer, u"to:") && list.EditCurrentPos == 3);
	Check("Input: backspace at the prompt, 0", list.Input(key, 8) == 0 && Same(list.EditBuffer, u"to:"));
	list.Input(key, u'x');
	// The key 8 itself takes nothing off (the window's character message
	// after it does): 0, the key cleared.
	key = 8;
	Check("Input: the key 8, nothing taken", list.Input(key, 8) == 0 && Same(list.EditBuffer, u"to:x") && key == 0);
	// The key 0x24 types a backspace (Key_Character 8): taken off.
	key = 0x24;
	Check("Input: the key 0x24, a backspace", list.Input(key, 0) == 2 && Same(list.EditBuffer, u"to:") && key == 0);

	// Full: 11 characters past the prompt (12 - 1). The next overflows:
	// TrimMessage cuts at the last blank among 8 down to 4 characters
	// ("ab cd " is 6), the character goes in behind the rest.
	for (char16_t const c : std::u16string(u"ab cd efghi")) {
		list.Input(key, c);
	}
	Check("Input: eleven typed", Same(list.EditBuffer, u"to:ab cd efghi") && list.EditCurrentPos == 14);
	Check("Input: the twelfth overflows, 4", list.Input(key, u'z') == 4 && Same(list.OverflowBuffer, u"ab cd ")
		&& Same(list.EditBuffer, u"to:efghiz") && list.EditCurrentPos == 9);
	// Without overflow a full line takes nothing.
	list.EnableOverflow = false;
	for (char16_t const c : std::u16string(u"jklmn")) {
		list.Input(key, c);
	}
	Check("Input: full without overflow, 0", list.Input(key, u'q') == 0 && Same(list.EditBuffer, u"to:efghizjklmn"));
	list.EnableOverflow = true;

	// Keys: a letter types nothing (Key_Character 0) and is taken.
	key = 0x41;
	Check("Input: a letter key, taken", list.Input(key, 0) == 0 && key == 0);
	// The character after key 10: typed unless shifted; a shifted digit
	// loses the shift.
	Fresh_List();
	list.Init(10, 20, 3, 12, 0, 5, 6, 1, 4, 8, 1000);
	list.AddEdit(7, 0x46, u"to:", 0, 300);
	key = Char('k');
	Check("Input: the character of key 10, 1", list.Input(key, 0) == 1 && Same(list.EditBuffer, u"to:k") && key == 0
		&& Input.field_8 == 0);
	key = Char('5') | 0x1000;
	Check("Input: a shifted digit typed", list.Input(key, 0) == 1 && Same(list.EditBuffer, u"to:k5") && key == 0);
	key = Char('m') | 0x1000;
	Check("Input: a shifted letter refused", list.Input(key, 0) == 0 && Same(list.EditBuffer, u"to:k5") && key == 0);
	key = Char('m') | 0x8000;
	Check("Input: with alt refused", list.Input(key, 0) == 0 && Same(list.EditBuffer, u"to:k5") && key == 0);
	// The left button: nothing; the right one (or its release) ends the
	// line, the key kept.
	key = 1;
	Check("Input: the left button, 0", list.Input(key, 0) == 0 && key == 1 && list.IsEdit);
	ImeCalls.clear();
	key = 0x802;
	Check("Input: the right button, 2", list.Input(key, 0) == 2 && key == 0x802 && !list.IsEdit);
	Check("RemoveEdit: the context let go", ImeCalls.size() == 1 && ImeCalls[0].second == nullptr);
	Check("Input: no line, 0, the key kept", list.Input(key = 0x41, 0) == 0 && key == 0x41);
	key = 2;
	Check("Input: no line, the right button, 0", list.Input(key, 0) == 0);

	// Enter: a blank behind the text, 3; on no text, 2.
	list.AddEdit(7, 0x46, u"to:", 0, 0);
	Check("AddEdit: width 0, the list's", list.EditLabel->PixWidth == 992);
	list.Input(key = 0, u'o');
	list.Input(key, u'k');
	key = 0x0D;
	Check("Input: Enter, 3", list.Input(key, 0) == 3 && Same(list.EditBuffer, u"to:ok ") && key == 0 && !list.IsEdit);
	Check("GetEditBuffer: the text sent", Same(list.GetEditBuffer(), u"ok "));
	list.AddEdit(7, 0x46, u"to:", 0, 0);
	key = 0x0D;
	Check("Input: Enter on nothing, 2", list.Input(key, 0) == 2 && !list.IsEdit && key == 0);
	list.AddEdit(7, 0x46, u"to:", 0, 0);
	key = 0x1B;
	Check("Input: Escape, 2", list.Input(key, 0) == 2 && !list.IsEdit && key == 0);
	// The cursor character sign-extended.
	list.AddEdit(7, 0x46, nullptr, static_cast<char>(0xE9), 0);
	Check("AddEdit: no prompt, the cursor sign-extended", list.EditBuffer[0] == 0 && list.EditInitialPos == 0
		&& list.CursorCharacter == 0xFFE9);
	list.RemoveEdit();
	ImeCalls.clear();
	list.RemoveEdit();
	Check("RemoveEdit: no line, the context let go all the same", ImeCalls.size() == 1 && !list.IsEdit);

	// Too wide: a list 40 wide (32); the line less ten pixels (22) holds
	// "to:a" (18) but not "to:ab" (23).
	list.Init(10, 20, 3, 12, 0, 5, 6, 0, 4, 8, 40);
	list.AddEdit(7, 0x46, u"to:", 0, 0);
	Check("Input: fits, 1", list.Input(key = 0, u'a') == 1 && Same(list.EditBuffer, u"to:a"));
	Check("Input: too wide, taken off, 0", list.Input(key, u'b') == 0 && Same(list.EditBuffer, u"to:a")
		&& list.EditCurrentPos == 4);
	list.RemoveEdit();

	// The list holds the typed line (the line at the list's place): a full
	// list loses its first line, the lines move down one, the count one
	// less; RemoveEdit puts them back.
	list.Init(10, 20, 2, 12, 0, -1, -1, 1, 4, 8, 1000);
	list.AddMessage(u"a", 1, u"one", 0, 0, -1, true);
	list.AddMessage(u"b", 1, u"two", 0, 0, -1, true);
	list.AddEdit(7, 0x46, u"to:", 0, 0);
	Check("AddEdit, adjusted: the first line gone", list.MessageList != nullptr && Same(list.MessageList->Text, u"b:two")
		&& list.MessageList->GetNext() == nullptr);
	Check("AddEdit, adjusted: at the list's place, the line below", list.EditLabel->X == 10 && list.EditLabel->Y == 20
		&& list.MessageList->Y == 39 && list.MaxMessageCount == 1);
	list.RemoveEdit();
	Check("RemoveEdit, adjusted: the line back up, the count back", list.MessageList->Y == 20
		&& list.MaxMessageCount == 2);
	list.Init(10, 20, 2, 12, 0, 5, 6, 1, 4, 8, 1000);
}

// ---- 0x431450 ----------------------------------------------------------------

void TestBeaconText()
{
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	SessionClass::Instance.GameMode = 0;
	BeaconClass * const own = new BeaconClass;
	own->HouseID = 0;
	own->Bitfield = BeaconClass::HasHouse;
	BeaconClass * const ally = new BeaconClass;
	ally->HouseID = 1;
	ally->Bitfield = BeaconClass::HasHouse;
	ally->Coord = CoordStruct{2560, 5120, 0};
	manager.Beacons[0][1] = own;
	manager.Beacons[1][0] = ally;

	// Nothing counted: the selected form finds none.
	manager.AllocatedCount = 0;
	own->Bitfield |= BeaconClass::Flag2;
	manager.SetBeaconText(u"hi", -1, -1, true);
	Check("SetBeaconText: none counted, nothing", own->Text[0] == 0);
	manager.AllocatedCount = 2;
	// By slot: the text, nothing more in a campaign.
	manager.SetBeaconText(u"hi", 1, 0, true);
	Check("SetBeaconText: by slot", Same(ally->Text, u"hi") && Global->Packets.empty());
	// An empty slot: nothing.
	manager.SetBeaconText(u"no", 2, 0, true);
	// A null text: empty.
	manager.SetBeaconText(nullptr, 1, 0, false);
	Check("SetBeaconText: null, empty", ally->Text[0] == 0);

	// A LAN game: the player's selected beacon, sent: the packet 0x22 to
	// the two other nodes.
	SessionClass::Instance.GameMode = 3;
	Global->Packets.clear();
	manager.SetBeaconText(u"go", -1, -1, true);
	Check("SetBeaconText: own, selected, the text", Same(own->Text, u"go"));
	Check("SetBeaconText: sent to two nodes", Global->Packets.size() == 2);
	for (std::size_t i = 0; i < Global->Packets.size() && i < 2; ++i) {
		Channel::Sent const & sent = Global->Packets[i];
		std::vector<unsigned char> const & bytes = sent.Bytes;
		Check("SetBeaconText: 0x1C7 bytes to the node, acknowledged", bytes.size() == 0x1C7
			&& sent.Address == reinterpret_cast<IPXAddressClass const *>(Nodes[i + 1].Address) && sent.Ack == 1);
		Check("SetBeaconText: command 0x22, the name, slot 1, house 0, the text", Word(bytes, 0) == 0x22
			&& std::memcmp(bytes.data() + 4, "me", 3) == 0 && bytes[0x2F] == 1 && bytes[0x30] == 0
			&& WideAt(bytes.data(), 0x31, u"go"));
	}
	// Not sent: the text only.
	Global->Packets.clear();
	manager.SetBeaconText(u"stay", -1, -1, false);
	Check("SetBeaconText: not sent", Same(own->Text, u"stay") && Global->Packets.empty());
	// A null text sent: an empty one.
	manager.SetBeaconText(nullptr, -1, -1, true);
	Check("SetBeaconText: null sent, empty", own->Text[0] == 0 && Global->Packets.size() == 2
		&& WideAt(Global->Packets[0].Bytes.data(), 0x31, u""));
	Global->Packets.clear();

	// The ally's selected (the player's not): a radar event at its cell
	// (10, 20), kind 0xB.
	own->Bitfield = BeaconClass::HasHouse;
	ally->Bitfield |= BeaconClass::Flag2;
	int const events = RadarEventClass::Array.Count;
	manager.SetBeaconText(u"look", -1, -1, true);
	Check("SetBeaconText: another house's, a radar event", Same(ally->Text, u"look") && Global->Packets.empty()
		&& RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 0xB
		&& RadarEventClass::Array.Items[events]->MapCoords.X == 10
		&& RadarEventClass::Array.Items[events]->MapCoords.Y == 20);
	// Not seen (house 2 is no ally): no event.
	ally->HouseID = 2;
	manager.SetBeaconText(u"far", -1, -1, true);
	Check("SetBeaconText: unseen, no event", RadarEventClass::Array.Count == events + 1);
	ally->HouseID = 1;
	// The event's memory only (it has no destructor; the update code that
	// ends events frees them so).
	for (int i = events; i < RadarEventClass::Array.Count; ++i) {
		::operator delete(RadarEventClass::Array.Items[i]);
	}
	RadarEventClass::Array.Count = events;

	manager.Beacons[0][1] = nullptr;
	manager.Beacons[1][0] = nullptr;
	manager.AllocatedCount = 0;
	delete own;
	delete ally;
	SessionClass::Instance.GameMode = 0;
}

// ---- 0x55E420 ------------------------------------------------------------------

void TestCampaignKeys()
{
	MessageListClass & list = MessageListClass::Instance;
	Fresh_List();
	SessionClass::Instance.GameMode = 0;
	// No line: Enter opens none in a campaign; the key goes on.
	Check("Message_Input: campaign, no line, the key kept", Key(0x0D) == 0x0D && !list.IsEdit);
	// The input method's text goes into a line that is up.
	list.AddEdit(0, 0, u"to:", 0, 0);
	Check("Message_Input: the composed text typed, the key 0 ends", Key(0, u"hi") == 0 && Same(list.EditBuffer, u"to:hi")
		&& OwnerDraw::IMEResultString[0] == 0);
	// A letter key: taken by the line.
	Check("Message_Input: a line takes a letter key", Key(0x41) == 0 && list.IsEdit);
	// Escape in a campaign: closed, no sidebar redraw.
	Check("Message_Input: Escape closes", Key(0x1B) == 0 && !list.IsEdit && MapClass::Instance.Redraws == 0);
}

// LIBRARY Delta6 AllowChatBoxInSinglePlayer= (Phobos 0.5): the line in a
// campaign and a skirmish, shown as the player's own, nobody told.
void TestSingleChat()
{
	MessageListClass & list = MessageListClass::Instance;
	SessionClass & session = SessionClass::Instance;
	CCINIClass ini;
	ini.WriteString("General", "AllowChatBoxInSinglePlayer", "yes");
	for (int mode : {0, 5}) {
		Fresh_List();
		session.GameMode = mode;
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&ini);
		Check("delta5 AllowChatBoxInSinglePlayer=yes: no line", Key(0x0D) == 0x0D && !list.IsEdit);
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		Check("delta6: Enter opens the line", Key(0x0D) == 0 && list.IsEdit && Same(list.EditBuffer, u"from me:"));
		std::size_t const packets = Global->Packets.size();
		Check("delta6: sent, shown as the player's, nobody told", Key(0x0D, u"hey") == 0 && !list.IsEdit
			&& Lines() == 1 && Starts(Line(0), u"me:hey") && Global->Packets.size() == packets
			&& Same(session.LastMessage, u"hey "));
	}
	Library::Clear();
	Fresh_List();
	session.GameMode = 0;
}

void TestOpen()
{
	MessageListClass & list = MessageListClass::Instance;
	Fresh_List();
	SessionClass::Instance.GameMode = 3;
	// Enter: to the chosen players (1), "from me:", overflow on.
	Check("open: Enter taken", Key(0x0D) == 0);
	Check("open: the line", list.IsEdit && Same(list.EditBuffer, u"from me:") && list.EditInitialPos == 8
		&& list.EditLabel->ColorSchemeIndex == 29 && list.EditLabel->Style == 0xC046
		&& list.EditLabel->PixWidth == 992 && !list.EditLabel->SkipDraw);
	Check("open: the audience, overflow", Game::ChatAudience == 1 && list.EnableOverflow);
	Check("open: the sidebar (0), no redraw counted", MapClass::Instance.Redraws == 0);
	// With a line up Enter types (sends) instead: closed here (no text).
	list.RemoveEdit();
	Check("open: '\\' (0x23) to everybody", Key(0x23) == 0 && Game::ChatAudience == 3 && list.IsEdit);
	list.RemoveEdit();
	Check("open: 0x24 (backspace) to the allies", Key(0x24) == 0 && Game::ChatAudience == 2 && list.IsEdit);
	list.RemoveEdit();
	Game::ChatAudience = 0;
	// With alt: nothing at all, the key kept.
	Check("open: alt, nothing", Key(0x800D) == 0x800D && !list.IsEdit && Game::ChatAudience == 0);
	// Another key: no line, the key kept.
	Check("open: a letter, nothing", Key(0x41) == 0x41 && !list.IsEdit);
	// A skirmish opens none.
	SessionClass::Instance.GameMode = 5;
	Check("open: skirmish, none", Key(0x0D) == 0x0D && !list.IsEdit);
	SessionClass::Instance.GameMode = 3;

	// Escape on an open line: closed, the sidebar redrawn (2), no audience.
	Key(0x0D);
	ImeCalls.clear();
	Check("Escape: taken", Key(0x1B) == 0 && !list.IsEdit);
	Check("Escape: the sidebar (2), the audience gone", MapClass::Instance.RedrawBitfield == 2
		&& MapClass::Instance.Redraws == 1 && Game::ChatAudience == 0 && Global->Packets.empty());
	// A character typed: the sidebar (0).
	Key(0x0D);
	Check("typed: 1, taken", Key(Char('q')) == 0 && Same(list.EditBuffer, u"from me:q"));
	list.RemoveEdit();
}

void TestSend()
{
	MessageListClass & list = MessageListClass::Instance;
	SessionClass & session = SessionClass::Instance;
	Fresh_List();
	session.GameMode = 3;
	session.ChatRecipients[1] = true;
	Key(0x0D); // to the chosen: "you"
	Check("send: Enter with the composed text", Key(0x0D, u"hey") == 0 && !list.IsEdit);
	Check("send: one packet, to you", Global->Packets.size() == 1
		&& Global->Packets[0].Address == &IPXManagerClass::Instance.Connection[0]->Address
		&& Global->Packets[0].Ack == 1);
	if (Global->Packets.size() == 1) {
		std::vector<unsigned char> const & bytes = Global->Packets[0].Bytes;
		Check("send: the chat packet", bytes.size() == 0x1C7 && Word(bytes, 0) == 0xC
			&& std::memcmp(bytes.data() + 4, "me", 3) == 0 && bytes[0x2F] == 0 && WideAt(bytes.data(), 0x30, u"hey ")
			&& Word(bytes, 0x110) == 3 && Word(bytes, 0x114) == 0xC4);
	}
	Check("send: shown and kept", Lines() == 1 && Starts(Line(0), u"me:hey")
		&& Same(session.LastMessage, u"hey "));
	Check("send: the sidebar (2), the audience gone", MapClass::Instance.Redraws == 1 && Game::ChatAudience == 0);

	// Everybody, overflowing: the front goes ("from me:" and 19 typed; the
	// twentieth cuts "abc "), the line stays up.
	Fresh_List();
	Key(0x23);
	Check("overflow: 4, taken", Key(Char('r'), u"abc defghij klmnopq") == 0 && list.IsEdit
		&& Same(list.GetEditBuffer(), u"defghij klmnopqr") && list.OverflowBuffer[0] == 0);
	Check("overflow: to both connections", Global->Packets.size() == 2
		&& Global->Packets[0].Address == &IPXManagerClass::Instance.Connection[0]->Address
		&& Global->Packets[1].Address == &IPXManagerClass::Instance.Connection[1]->Address
		&& WideAt(Global->Packets[1].Bytes.data(), 0x30, u"abc "));
	Check("overflow: shown, the audience kept", Lines() == 1 && Starts(Line(0), u"me:abc")
		&& Same(session.LastMessage, u"abc ") && Game::ChatAudience == 3);
	list.RemoveEdit();

	// The allies: "you" only.
	Fresh_List();
	Key(0x24);
	Key(0x0D, u"ok");
	Check("allies: to you only", Global->Packets.size() == 1
		&& Global->Packets[0].Address == &IPXManagerClass::Instance.Connection[0]->Address);

	// An observer chatting to the allies: "them" is none, so the warning
	// and nobody; the chat is shown all the same.
	Fresh_List();
	session.MultiplayerObserver = 1;
	Key(0x24);
	Key(0x0D, u"ok");
	Check("observer: nothing sent", Global->Packets.empty() && Game::ChatAudience == 0);
	Check("observer: the warning, then the chat", Lines() == 2 && Starts(Line(0), u"observer")
		&& Starts(Line(1), u"me:ok"));
	session.MultiplayerObserver = 0;

	// Through the route server: no channel known (-1, all bits), one
	// packet to the first node.
	Fresh_List();
	Game::Network::UseRouteServer = true;
	Key(0x23);
	Key(0x0D, u"ok");
	Check("route server: one packet to the first node", Global->Packets.size() == 1
		&& Global->Packets[0].Address == reinterpret_cast<IPXAddressClass const *>(Nodes[0].Address)
		&& Global->Packets[0].Bytes[0x2F] == 0xFF);
	Game::Network::UseRouteServer = false;

	// A modem game: the serial packet in the modem's buffer (not
	// connected: not sent).
	Fresh_List();
	session.GameMode = 1;
	char buffer[0xFA] = {};
	NullModemClass::Instance.unknown_04 = buffer;
	Key(0x0D);
	Key(0x0D, u"hi");
	int command = 0;
	std::memcpy(&command, buffer, 4);
	Check("modem: the packet", command == 0x68 && std::memcmp(buffer + 4, "me", 3) == 0 && buffer[0x18] == 3
		&& WideAt(reinterpret_cast<unsigned char const *>(buffer), 0x19, u"hi "));
	Check("modem: kept, the sidebar, nothing on the channel", Same(session.LastMessage, u"hi ")
		&& MapClass::Instance.Redraws == 1 && Global->Packets.empty() && Lines() == 0);
	NullModemClass::Instance.unknown_04 = nullptr;
	session.GameMode = 3;
}

void TestBeaconChat()
{
	MessageListClass & list = MessageListClass::Instance;
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	Fresh_List();
	SessionClass::Instance.GameMode = 3;
	BeaconClass * const beacon = new BeaconClass;
	beacon->HouseID = 0;
	beacon->Bitfield = BeaconClass::HasHouse | BeaconClass::Flag2;
	manager.Beacons[0][1] = beacon;
	manager.AllocatedCount = 1;

	Check("beacon: Enter opens", Key(0x0D) == 0 && list.IsEdit);
	Check("beacon: the prompt, wide, not drawn, no overflow", Same(list.EditBuffer, u"beacon:")
		&& list.EditLabel->PixWidth == 10000 && list.EditLabel->SkipDraw && !list.EnableOverflow
		&& Game::ChatAudience == 0);
	Check("beacon: the cursor as its text, not sent", Same(beacon->Text, u"_") && Global->Packets.empty());
	// A character: the beacon follows (with the composition and "_").
	Name(OwnerDraw::IMECompositionString, u"yz");
	Check("beacon: typed", Key(Char('x')) == 0 && Same(beacon->Text, u"xyz_") && Global->Packets.empty());
	OwnerDraw::IMECompositionString[0] = 0;
	// Enter: the text sent as the beacon's.
	Check("beacon: Enter", Key(0x0D, u"go") == 0 && !list.IsEdit);
	Check("beacon: the text sent", Same(beacon->Text, u"xgo ") && Global->Packets.size() == 2
		&& Word(Global->Packets[0].Bytes, 0) == 0x22 && WideAt(Global->Packets[0].Bytes.data(), 0x31, u"xgo "));
	Check("beacon: no chat", Lines() == 0 && MapClass::Instance.Redraws == 1);
	// Escape on a beacon's line: the text cleared and sent.
	Global->Packets.clear();
	Key(0x0D);
	Check("beacon: Escape", Key(0x1B) == 0 && beacon->Text[0] == 0 && Global->Packets.size() == 2);

	manager.Beacons[0][1] = nullptr;
	manager.AllocatedCount = 0;
	delete beacon;
}

void TestInternet()
{
	MessageListClass & list = MessageListClass::Instance;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	// The online service's commands (WOL::Page_Command, Online_Command,
	// Reply_Command, session/wol.cpp) ask a stand-in chat object.
	W19nFakeChat chat;
	WOL::IChat * const savedChat = WOL::Chat;
	WOL::Chat = &chat;
	using Page = std::pair<std::string, std::u16string>;

	// A page: the name, the message.
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/page  bob  hello there");
	Check("page: paged to bob", chat.Pages.size() == 1 && chat.Pages.back() == Page("bob", u"hello there "));
	Check("page: shown, nothing sent", Lines() == 1 && Starts(Line(0), u"me > bob:hello there")
		&& Global->Packets.empty());
	Check("page: no sidebar redraw, the audience kept", MapClass::Instance.Redraws == 0 && Game::ChatAudience == 1);
	// A name of eleven characters at most: the rest is the message.
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/page abcdefghijklmn hi");
	Check("page: the name cut at eleven", Lines() == 1 && Starts(Line(0), u"me > abcdefghijk:lmn hi")
		&& chat.Pages.size() == 1);
	// No name; no message.
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/page");
	Check("page: no name", Lines() == 1 && Starts(Line(0), u"no name"));
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/page bob");
	Check("page: no message", Lines() == 1 && Starts(Line(0), u"blank page") && chat.Pages.size() == 1);
	// Overflowing: the front "/page " is the page (no name); the rest is
	// typed on in a new line behind "/page " and the name (the colour as
	// its scheme, quirk).
	Fresh_List();
	Key(0x0D);
	Check("page overflow: taken", Key(Char('j'), u"/page bob abcdefghi") == 0);
	Check("page overflow: no name", Lines() == 1 && Starts(Line(0), u"no name"));
	Check("page overflow: the line again", list.IsEdit && Same(list.EditBuffer, u"from me:/page  bob abcdefghij")
		&& list.EditLabel->ColorSchemeIndex == 3 && list.OverflowBuffer[0] == 0);
	list.RemoveEdit();

	// A reply: to the last pager.
	std::strcpy(WOL::LastPagerName, "zed");
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/r  thanks");
	Check("reply: shown", Lines() == 1 && Starts(Line(0), u"me > zed:thanks") && Global->Packets.empty()
		&& chat.Pages.size() == 2 && chat.Pages.back() == Page("zed", u"thanks "));
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/reply yes");
	Check("reply: the long command", Lines() == 1 && Starts(Line(0), u"me > zed:yes")
		&& chat.Pages.size() == 3 && chat.Pages.back() == Page("zed", u"yes "));
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/r");
	Check("reply: no message", Lines() == 1 && Starts(Line(0), u"blank page") && chat.Pages.size() == 3);
	// No pager: the reply command says so itself (on the message list with
	// the in-game frame up) and the line ends there.
	WOL::LastPagerName[0] = 0;
	bool const savedFrame = session.InGameFrameActive;
	session.InGameFrameActive = true;
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/r hi");
	Check("reply: no pager", Lines() == 1 && Starts(Line(0), u"no one") && chat.Pages.size() == 3);
	session.InGameFrameActive = savedFrame;

	// An online command: the player looked for, nothing more.
	Fresh_List(40);
	Key(0x0D);
	Key(0x0D, u"/who bob");
	Check("online command: nothing", Lines() == 0 && Global->Packets.empty() && MapClass::Instance.Redraws == 0
		&& chat.Finds == std::vector<std::string>{"bob"});
	// None of them: a chat as in a LAN game.
	Fresh_List(40);
	Key(0x23);
	Key(0x0D, u"hello");
	Check("Internet chat: to both", Global->Packets.size() == 2 && Lines() == 1 && Starts(Line(0), u"me:hello")
		&& MapClass::Instance.Redraws == 1 && chat.Pages.size() == 3 && chat.Finds.size() == 1);
	session.GameMode = 3;
	WOL::Chat = savedChat;
}

} // namespace

int main()
{
	static BitFont font;
	Make_Font(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static RulesClass rules;
	rules.MessageDelay = 1.0;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	Load_Strings();
	Make_World();

	TestIme();
	TestNameCrc();
	TestEdit();
	TestBeaconText();
	TestCampaignKeys();
	TestSingleChat();
	TestOpen();
	TestSend();
	TestBeaconChat();
	TestInternet();

	Fresh_List();
	MessageListClass::Instance.Init(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	for (int i = 0; i < 2; ++i) {
		delete ipx.Connection[i];
		ipx.Connection[i] = nullptr;
	}
	ipx.NumConnections = 0;
	ipx.GlobalChannel = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	delete Global;
	NodeNameType::Array.Clear();
	Platform::Keyboard_ToAsciiHandler = nullptr;
	Platform::ImeAssociateHandler = nullptr;
	InputManagerClass::Instance = nullptr;
	SessionClass::Instance.GameMode = 0;
	StringTable::Unload();
	RulesClass::Instance = savedRules;
	BitFont::Instance = savedFont;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18a_chat: all passed\n");
	return 0;
}
