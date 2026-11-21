// The chat line's online service commands (wave 19a, network pass):
// WOL::Online_Command (TXT_ONLINE_COMMAND compared case sensitively; the
// name, at most 10 characters, looked for; with none, TXT_NO_NAME used as
// a format goes to the top dialog's chat outputs, 0x5E2700 and 0x5E2790,
// real since wave 20a (WOL pass) and read off the stand-in list boxes of
// w20w_chatlist.h: formatted a second time there, so a lone "%" at the end
// is dropped), and to the message list with the in-game frame up), WOL::Page_Command (case insensitively; a name of 11 characters or
// none sends nothing; an observer may not page a player of the game) and
// WOL::Reply_Command (the long command case insensitively, the short one
// case sensitively, the message cut at the short one's length unless the
// long one matches case sensitively; no pager, an observer's pager in the
// game). A stand-in chat object (w19n_fakechat.h) records the finds and
// pages. The test font is w18a_chat_test's (every character fits the
// 1000-pixel list). Expected values by hand from the disassembly.
// VERIFIES 0x78A470
// VERIFIES 0x78A6B0
// VERIFIES 0x78A8F0
#include "bitfont/bitfont.h"
#include "messagelist/messagelistclass.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "ui/ui.h"
#include "w15a_ownedfont.h"
#include "w19n_fakechat.h"
#include "w20w_chatlist.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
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

// ---- the font (w18a_chat_test's) -----------------------------------------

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
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// ---- the string table ----------------------------------------------------

void Load_Strings()
{
	std::vector<std::pair<char const *, char16_t const *>> entries = {
		{"TXT_NO_NAME", u"no name 100%%"},
		{"TXT_NO_ONE_WHOM_TO_REPLY", u"no one"},
		{"TXT_OBSERVER_CANT_PAGE", u"observer page"},
		{"TXT_ONLINE_COMMAND", u"/find "},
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

// ---- the stand-ins -------------------------------------------------------

W19nFakeChat * chat = nullptr;
using Page = std::pair<std::string, std::u16string>;

// The top dialog's controls: which of the chat outputs it has.
bool HasOutput = false;
bool HasOutput5B5 = false;
int Dialog = 0;

// The chat outputs (stand-in list boxes, 1,000 pixels wide).
W20wChat::Box Output;
W20wChat::Box Output5B5;

void * Item(void * dialog, int id)
{
	if (dialog != &Dialog) {
		return nullptr;
	}
	if (id == 0x53F && HasOutput) {
		return &Output;
	}
	if (id == 0x5B5 && HasOutput5B5) {
		return &Output5B5;
	}
	return nullptr;
}

// What the chat outputs were given: the control (0x53F, 0x5B5), the
// colour and the text, read off the boxes' log.
struct Printed
{
	int Control;
	int Color;
	std::u16string Text;
};

struct PrintLog
{
	std::size_t size() const { return W20wChat::Log().size(); }
	bool empty() const { return W20wChat::Log().empty(); }
	Printed operator[](std::size_t i) const
	{
		W20wChat::Added const & added = W20wChat::Log()[i];
		return Printed{added.Where == &Output ? 0x53F : 0x5B5, added.Color, added.Text};
	}
	void clear()
	{
		W20wChat::Log().clear();
		Output.Items.clear();
		Output5B5.Items.clear();
	}
} Prints;

std::u16string Text(WideChar const * text)
{
	return std::u16string(reinterpret_cast<char16_t const *>(text));
}

int Lines()
{
	int count = 0;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		++count;
	}
	return count;
}

std::u16string Line(int index)
{
	LinkClass * label = MessageListClass::Instance.MessageList;
	for (int i = 0; i < index && label != nullptr; ++i) {
		label = label->GetNext();
	}
	return label != nullptr ? Text(static_cast<TextLabelClass *>(label)->Text) : std::u16string(u"(none)");
}

void Fresh(bool frame, void * top)
{
	MessageListClass::Instance.Init(10, 20, 6, 60, 0, 5, 6, 1, 4, 8, 1000);
	chat->Finds.clear();
	chat->Pages.clear();
	Prints.clear();
	SessionClass::Instance.InGameFrameActive = frame;
	UI::TopDialog = top;
}

int Online(char16_t const * text)
{
	return WOL::Online_Command(reinterpret_cast<WideChar const *>(text));
}

int PageTo(char16_t const * text)
{
	return WOL::Page_Command(reinterpret_cast<WideChar const *>(text));
}

int Reply(char16_t const * text)
{
	return WOL::Reply_Command(reinterpret_cast<WideChar const *>(text));
}

// ---- the commands --------------------------------------------------------

void TestOnline()
{
	Fresh(true, &Dialog);
	Check("online: not the command", Online(u"hello") == 0 && chat->Finds.empty() && Lines() == 0);
	Check("online: compared case sensitively", Online(u"/FIND bob") == 0 && chat->Finds.empty());
	Check("online: the command needs its space", Online(u"/find") == 0 && chat->Finds.empty());
	Check("online: found", Online(u"/find    bob extra") == 1 && chat->Finds == std::vector<std::string>{"bob"}
		&& std::strcmp(WOL::FindName, "bob") == 0 && Lines() == 0 && Prints.empty());
	// At most ten characters: the eleventh starts nothing new.
	Check("online: the name cut at ten", Online(u"/find abcdefghijklm") == 1
		&& chat->Finds.back() == "abcdefghij" && std::strcmp(WOL::FindName, "abcdefghij") == 0);

	// No name: TXT_NO_NAME (formatted: "%%" is one "%") to both chat
	// outputs (colour -1; formatted again there, so the lone "%" at the
	// end goes) and the message list (colour 0).
	HasOutput = true;
	HasOutput5B5 = true;
	Fresh(true, &Dialog);
	Check("online: no name", Online(u"/find   ") == 1 && chat->Finds.empty());
	Check("online, no name: both outputs", Prints.size() == 2 && Prints[0].Control == 0x53F && Prints[0].Color == -1
		&& Prints[0].Text == u"no name 100" && Prints[1].Control == 0x5B5 && Prints[1].Color == -1
		&& Prints[1].Text == u"no name 100");
	Check("online, no name: the message list", Lines() == 1 && Line(0) == u"no name 100%"
		&& static_cast<TextLabelClass *>(MessageListClass::Instance.MessageList)->UserData2 == nullptr);
	// Only the outputs the top dialog has; none without a top dialog; the
	// message list only with the in-game frame up.
	HasOutput = false;
	Fresh(false, &Dialog);
	Check("online, no name: one output, no frame", Online(u"/find ") == 1 && Prints.size() == 1
		&& Prints[0].Control == 0x5B5 && Lines() == 0);
	Fresh(false, nullptr);
	Check("online, no name: no dialog", Online(u"/find ") == 1 && Prints.empty() && Lines() == 0);
	HasOutput5B5 = false;
}

void TestPage()
{
	Fresh(true, nullptr);
	Check("page: not the command", PageTo(u"hello") == 0 && chat->Pages.empty());
	Check("page: the command cut short", PageTo(u"/pag") == 0);
	Check("page: case insensitively", PageTo(u"/PAGE  bob   hi there") == 1 && chat->Pages.size() == 1
		&& chat->Pages.back() == Page("bob", u"hi there"));
	Check("page: ten characters", PageTo(u"/page abcdefghij hi") == 1 && chat->Pages.size() == 2
		&& chat->Pages.back() == Page("abcdefghij", u"hi"));
	Check("page: eleven characters, nothing sent", PageTo(u"/page abcdefghijk hi") == 1 && chat->Pages.size() == 2);
	Check("page: no message", PageTo(u"/page bob  ") == 1 && chat->Pages.size() == 2);
	Check("page: no name", PageTo(u"/page ") == 1 && chat->Pages.size() == 2 && Lines() == 0);

	// An observer may not page a player of the game (names compared case
	// insensitively); others he may.
	static NodeNameType bob{};
	static NodeNameType eve{};
	std::memcpy(bob.Name, u"Bob", sizeof(u"Bob"));
	std::memcpy(eve.Name, u"eve", sizeof(u"eve"));
	NodeNameType::Array.AddItem(&bob);
	NodeNameType::Array.AddItem(&eve);
	Check("page: a player may page a player", PageTo(u"/page bob hi") == 1 && chat->Pages.size() == 3);
	SessionClass::Instance.MultiplayerObserver = 1;
	Fresh(false, nullptr);
	Check("page: an observer may not", PageTo(u"/page bob hi") == 2 && chat->Pages.empty() && Lines() == 1
		&& Line(0) == u"observer page");
	Check("page: an observer pages others", PageTo(u"/page zed hi") == 1 && chat->Pages.size() == 1
		&& chat->Pages.back() == Page("zed", u"hi"));
	// A name too long or none is answered first.
	Check("page: an observer, no name", PageTo(u"/page ") == 1 && Lines() == 1);
	SessionClass::Instance.MultiplayerObserver = 0;
}

void TestReply()
{
	std::strcpy(WOL::LastPagerName, "zed");
	Fresh(true, &Dialog);
	Check("reply: not the command", Reply(u"hello") == 0 && chat->Pages.empty());
	Check("reply: the short command", Reply(u"/r  thanks") == 1 && chat->Pages.size() == 1
		&& chat->Pages.back() == Page("zed", u"thanks"));
	Check("reply: the long command", Reply(u"/reply yes") == 1 && chat->Pages.size() == 2
		&& chat->Pages.back() == Page("zed", u"yes"));
	// The long command in capitals: taken, but cut at the short one's
	// length (quirk).
	Check("reply: the long command in capitals", Reply(u"/REPLY yes") == 1 && chat->Pages.size() == 3
		&& chat->Pages.back() == Page("zed", u"PLY yes"));
	Check("reply: the short command is case sensitive", Reply(u"/R hi") == 0 && chat->Pages.size() == 3);
	Check("reply: the short command needs its space", Reply(u"/r") == 0);
	Check("reply: no message", Reply(u"/r   ") == 1 && chat->Pages.size() == 3 && Lines() == 0);

	// No pager: TXT_NO_ONE_WHOM_TO_REPLY where the online command's
	// TXT_NO_NAME goes.
	WOL::LastPagerName[0] = 0;
	HasOutput = true;
	Fresh(true, &Dialog);
	Check("reply: no pager", Reply(u"/r hi") == 2 && chat->Pages.empty() && Prints.size() == 1
		&& Prints[0].Control == 0x53F && Prints[0].Color == -1 && Prints[0].Text == u"no one" && Lines() == 1
		&& Line(0) == u"no one");
	HasOutput = false;

	// An observer whose pager is in the game (case insensitively) is told
	// so, even with no message; others he may answer.
	SessionClass::Instance.MultiplayerObserver = 1;
	std::strcpy(WOL::LastPagerName, "BOB");
	Fresh(false, nullptr);
	Check("reply: an observer may not", Reply(u"/r") == 0 && Reply(u"/r ") == 2 && chat->Pages.empty()
		&& Lines() == 1 && Line(0) == u"observer page");
	std::strcpy(WOL::LastPagerName, "zed");
	Check("reply: an observer answers others", Reply(u"/r ok") == 1 && chat->Pages.size() == 1
		&& chat->Pages.back() == Page("zed", u"ok"));
	WOL::LastPagerName[0] = 0;
	Fresh(true, nullptr);
	Check("reply: an observer, no pager", Reply(u"/r ok") == 2 && Lines() == 1 && Line(0) == u"no one");
	SessionClass::Instance.MultiplayerObserver = 0;
	NodeNameType::Array.Clear();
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
	static W19nFakeChat fake;
	chat = &fake;
	WOL::Chat = &fake;
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	{
		W20wChat::Scope boxes;
		Output.Rect = LTRBStruct{0, 0, 1000, 100};
		Output5B5.Rect = LTRBStruct{0, 0, 1000, 100};
		W20wChat::Boxes() = {&Output, &Output5B5};
		TestOnline();
		TestPage();
		TestReply();
	}
	Platform::DialogItemHandler = savedItems;
	UI::TopDialog = nullptr;
	WOL::Chat = nullptr;
	MessageListClass::Instance.Init(10, 20, 6, 60, 0, 5, 6, 1, 4, 8, 1000);
	StringTable::Unload();
	RulesClass::Instance = savedRules;
	BitFont::Instance = savedFont;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
