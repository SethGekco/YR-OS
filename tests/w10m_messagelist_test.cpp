// VERIFIES 0x5D3BA0 (MessageListClass::AddMessage).
// Expected values by hand from the disassembly: with the test font every
// letter is 5 pixels wide (4 and one of spacing), a blank 4, the colon 3.
//
// The sound a line makes (RulesClass::IncomingMessage) is not pinned: no
// sound system runs in a test.
#include "messagelist/messagelistclass.h"

#include "bitfont/bitfont.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"

#include <cstdint>
#include <cstdio>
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
	while (*left != 0 && *left == *right) {
		++left;
		++right;
	}
	return *left == *right;
}

int IdOf(TextLabelClass const * label)
{
	return static_cast<int>(reinterpret_cast<std::intptr_t>(label->UserData2));
}

int DeadlineOf(TextLabelClass const * label)
{
	return static_cast<int>(reinterpret_cast<std::intptr_t>(label->UserData1));
}

TextLabelClass * Next(TextLabelClass const * label)
{
	return static_cast<TextLabelClass *>(label->GetNext());
}

int Lines(MessageListClass const & list)
{
	int count = 0;
	for (TextLabelClass * label = list.MessageList; label != nullptr; label = Next(label)) {
		++count;
	}
	return count;
}

void Test()
{
	// The font: a to z 4 wide, blank 3, colon 2, one pixel between.
	static std::vector<unsigned short> symbols(0x10000, 0);
	static unsigned char bitmaps[32] = {};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	bitmaps[0] = 4;
	symbols[u' '] = 2;
	bitmaps[1] = 3;
	symbols[u':'] = 3;
	bitmaps[2] = 2;
	static BitFont font;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	static MessageListClass list;
	// Three lines at (10, 20), the typed line elsewhere, 200 pixels wide
	// (192 stored).
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 200);

	// No font, no text: nothing.
	BitFont::Instance = nullptr;
	Check("no font: null", list.AddMessage(nullptr, 1, u"abc", 0, 0, 10, true) == nullptr && list.MessageList == nullptr);
	BitFont::Instance = &font;
	Check("no text: null", list.AddMessage(u"bob", 1, nullptr, 0, 0, 10, true) == nullptr && list.MessageList == nullptr);

	// A plain line.
	list.MessageBuffers[0][50] = u'x';
	list.MessageBuffers[0][100] = u'y';
	int const before = TickStopwatch::Instance.Value();
	TextLabelClass * const first = list.AddMessage(nullptr, 7, u"abc", 2, 0x10, 100, true);
	int const after = TickStopwatch::Instance.Value();
	Check("a line: answered and listed", first != nullptr && list.MessageList == first && Lines(list) == 1);
	Check("a line: its text in the first buffer", first->Text == list.MessageBuffers[0] && Same(first->Text, u"abc")
		&& list.BufferAvail[0] == 0 && list.BufferAvail[1] == 1);
	Check("a line: only the first 81 characters of the buffer are cleared", list.MessageBuffers[0][50] == 0
		&& list.MessageBuffers[0][80] == 0 && list.MessageBuffers[0][100] == u'y');
	Check("a line: at the list's place", first->X == 10 && first->Y == 20);
	Check("a line: colour, style with 0x8000, id, width", first->ColorSchemeIndex == 2 && first->Style == 0x8010u
		&& IdOf(first) == 7 && first->PixWidth == 192);
	Check("a line: the deadline is the stopwatch plus the timeout", DeadlineOf(first) >= before + 100
		&& DeadlineOf(first) <= after + 100);
	Check("a line: a silent line does not type itself out", !first->Animate);

	// With a name, no deadline, aloud: "bob:" in front; it types itself
	// out (outside network games).
	TextLabelClass * const second = list.AddMessage(u"bob", 8, u"hi", 0, 0, -1, false);
	Check("named: the name and a colon in front", second != nullptr && Same(second->Text, u"bob:hi")
		&& second->Text == list.MessageBuffers[1]);
	Check("named: appended below the first", Next(first) == second && second->Y == 20 + 19 && Lines(list) == 2);
	Check("named: -1 is no deadline", second->UserData1 == nullptr);
	Check("named: a line added aloud types itself out", second->Animate);

	// In a LAN game (3) and an Internet game (4) the typing follows the
	// two flags.
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.AnimateLanMessages = false;
	SessionClass::Instance.AnimateInternetMessages = true;
	TextLabelClass * const third = list.AddMessage(nullptr, 9, u"c", 0, 0, -1, false);
	Check("LAN: not without the LAN flag", third != nullptr && !third->Animate && Lines(list) == 3);

	// A fourth line: the list is full (three), the first line goes and its
	// buffer is used again.
	SessionClass::Instance.AnimateLanMessages = true;
	TextLabelClass * const fourth = list.AddMessage(nullptr, 10, u"d", 0, 0, -1, false);
	Check("full: the first line goes", fourth != nullptr && list.MessageList == second && Lines(list) == 3);
	Check("full: its buffer is used again", fourth->Text == list.MessageBuffers[0] && Same(fourth->Text, u"d"));
	Check("full: the lines move up", second->Y == 20 && third->Y == 39 && fourth->Y == 58);
	Check("LAN: with the LAN flag", fourth->Animate);
	TextLabelClass * const silentLan = list.AddMessage(nullptr, 11, u"e", 0, 0, -1, true);
	Check("LAN: never when silent", silentLan != nullptr && !silentLan->Animate);
	SessionClass::Instance.GameMode = 4;
	TextLabelClass * const internet = list.AddMessage(nullptr, 12, u"f", 0, 0, -1, false);
	Check("Internet: with the Internet flag", internet != nullptr && internet->Animate);
	SessionClass::Instance.AnimateInternetMessages = false;
	TextLabelClass * const internetOff = list.AddMessage(nullptr, 13, u"g", 0, 0, -1, false);
	Check("Internet: not without it", internetOff != nullptr && !internetOff->Animate);
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.AnimateLanMessages = false;

	// A text too long for the line is cut at a word and goes on in lines
	// of its own. 58 wide stores 50; 42 are left for the text: "aaaa " is
	// 24 wide, "bbbb" would reach 44.
	list.Init(10, 20, 10, 100, 0, 5, 5, 0, 0, 0, 58);
	TextLabelClass * const wrapped = list.AddMessage(nullptr, 20, u"aaaa bbbb cccc", 0, 0, -1, false);
	Check("wrapped: three lines", wrapped != nullptr && list.MessageList == wrapped && Lines(list) == 3);
	TextLabelClass * const line2 = Next(wrapped);
	TextLabelClass * const line3 = line2 != nullptr ? Next(line2) : nullptr;
	Check("wrapped: the pieces", Same(wrapped->Text, u"aaaa ") && line2 != nullptr && Same(line2->Text, u"bbbb ")
		&& line3 != nullptr && Same(line3->Text, u"cccc"));
	Check("wrapped: the same id on each", IdOf(line2) == 20 && IdOf(line3) == 20);
	Check("wrapped: the continuation lines are silent", wrapped->Animate && !line2->Animate && !line3->Animate);

	// Control characters at the break are skipped; a text that ends there
	// adds no further line.
	list.Init(10, 20, 10, 100, 0, 5, 5, 0, 0, 0, 58);
	TextLabelClass * const broken = list.AddMessage(nullptr, 21, u"aaaaaaaa\n\ncc", 0, 0, -1, true);
	Check("break: control characters are skipped", broken != nullptr && Lines(list) == 2
		&& Same(Next(broken)->Text, u"cc"));
	list.Init(10, 20, 10, 100, 0, 5, 5, 0, 0, 0, 58);
	TextLabelClass * const ending = list.AddMessage(nullptr, 22, u"aaaaaaaa\n", 0, 0, -1, true);
	Check("break: nothing after the control characters", ending != nullptr && Lines(list) == 1);

	// A name that leaves no room: nine letters and the colon are 48 wide,
	// 50 - 48 - 8 is below 1.
	list.Init(10, 20, 10, 100, 0, 5, 5, 0, 0, 0, 58);
	Check("no room beside the name: null", list.AddMessage(u"aaaaaaaaa", 1, u"b", 0, 0, -1, true) == nullptr
		&& list.MessageList == nullptr);
	// Seven letters and the colon are 38 wide: 4 pixels are left, not
	// enough for a letter, so an empty first piece and the rest again and
	// again would follow; the list takes "name:" lines until its buffers
	// run out. (Kept as the executable does it: the recursion ends when no
	// buffer is free.)
	list.Init(10, 20, 0, 100, 0, 5, 5, 0, 0, 0, 58);
	TextLabelClass * const narrow = list.AddMessage(u"aaaaaaa", 1, u"b", 0, 0, -1, true);
	Check("a text that never fits fills every buffer with the name", narrow != nullptr && Lines(list) == 14
		&& Same(narrow->Text, u"aaaaaaa:"));

	// No free buffer: the new label is dropped.
	Check("no free buffer: null", list.AddMessage(nullptr, 1, u"b", 0, 0, -1, true) == nullptr && Lines(list) == 14);

	// A typed line at the top of the list counts as a line and pushes the
	// others down.
	list.Init(10, 20, 2, 100, 0, 5, 5, 0, 0, 0, 200);
	list.IsEdit = true;
	list.AdjustEdit = true;
	TextLabelClass * const under = list.AddMessage(nullptr, 30, u"a", 0, 0, -1, true);
	Check("typed line: the first line sits one lower", under != nullptr && under->Y == 39);
	TextLabelClass * const pushed = list.AddMessage(nullptr, 31, u"b", 0, 0, -1, true);
	Check("typed line: it counts toward the limit", pushed != nullptr && list.MessageList == pushed && Lines(list) == 1);
	// A full list without a first line (a limit of 1 with the typed line):
	// nothing can be added.
	list.IsEdit = false;
	list.Init(10, 20, 1, 100, 0, 5, 5, 0, 0, 0, 200);
	list.IsEdit = true;
	list.AdjustEdit = true;
	Check("typed line alone fills a list of one: null", list.AddMessage(nullptr, 32, u"c", 0, 0, -1, true) == nullptr);
	list.IsEdit = false;
	list.AdjustEdit = false;

	// An over-long name is cut to what the 162-character line holds (under
	// Fixes; the executable's wcscpy runs past the line on its stack).
	if constexpr (Fixes::Enabled) {
		list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);
		static WideChar longName[400];
		for (int i = 0; i < 399; ++i) {
			longName[i] = u'a';
		}
		longName[399] = 0;
		TextLabelClass * const cut = list.AddMessage(longName, 40, u"b", 0, 0, -1, true);
		int length = 0;
		if (cut != nullptr) {
			while (cut->Text[length] != 0) {
				++length;
			}
		}
		Check("an over-long name is cut to the buffer (fixed)", cut != nullptr && length == 161 && cut->Text[160] == u':');
	}

	list.Init(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 640);
	BitFont::Instance = savedFont;
	RulesClass::Instance = savedRules;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
