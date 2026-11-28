// VERIFIES 0x623E40
// VERIFIES 0x623EA0
// VERIFIES 0x623F60
// VERIFIES 0x623FC0
// VERIFIES 0x624020
//
// The owner-drawn controls' text readers (wave 22u, fork B2): a control's
// own text (WM_GETTEXTLENGTH, then 0x4B5 narrow or 0x4B3 wide with the
// length + 1; nothing read and 0 answered for a length not above 0, the
// text released) and an item's text of a list (LB_GETTEXTLEN 0x18A, then
// 0x4B6 wide) or a combo box (CB_GETLBTEXTLEN 0x149, then 0x4BD narrow or
// 0x4C3 wide; the text released for a length not above 0 but read all the
// same). Expected values by hand from the disassembly.
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/ownerdraw.h"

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

// The control: the length it answers, the texts it writes (none when
// Writes is false) and its answer to the read.
struct Control
{
	int Length = 0;
	std::string Narrow;
	std::u16string Wide;
	bool Writes = true;
	std::intptr_t Answer = 0;
};
Control Box;

struct Message
{
	unsigned Id;
	std::uintptr_t WParam;
	bool HasBlock;

	bool operator==(Message const &) const = default;
};
std::vector<Message> Messages;

std::intptr_t Handler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Messages.push_back(Message{message, wParam, lParam != 0});
	if (window != &Box) {
		return -99;
	}
	switch (message) {
	case 0x0E:
	case 0x18A:
	case 0x149:
		return Box.Length;
	case 0x4B5:
	case 0x4BD:
		if (Box.Writes) {
			std::memcpy(reinterpret_cast<char *>(lParam), Box.Narrow.c_str(), Box.Narrow.size() + 1);
		}
		return Box.Answer;
	case 0x4B3:
	case 0x4B6:
	case 0x4C3:
		if (Box.Writes) {
			std::memcpy(reinterpret_cast<char16_t *>(lParam), Box.Wide.c_str(), (Box.Wide.size() + 1) * 2);
		}
		return Box.Answer;
	default:
		return 0;
	}
}

void Reset(int length, char const * narrow, char16_t const * wide, std::intptr_t answer)
{
	Box = Control{};
	Box.Length = length;
	Box.Narrow = narrow;
	Box.Wide = wide;
	Box.Answer = answer;
	Messages.clear();
}

bool Is(Wstring const & text, char const * expected)
{
	return text.Buffer != nullptr && std::strcmp(text.Buffer, expected) == 0;
}

bool Is(WideWstring const & text, char16_t const * expected)
{
	return text.Buffer != nullptr && std::u16string(text.Buffer) == expected;
}

void TestWindowText()
{
	Reset(5, "Hello", u"", 42);
	Wstring text("old");
	std::intptr_t answer = OwnerDraw::Get_Window_Text(&Box, &text);
	Check("window: the text", Is(text, "Hello") && answer == 42);
	Check("window: length, then 0x4B5 with length + 1",
		Messages == std::vector<Message>{{0x0E, 0, false}, {0x4B5, 6, true}});

	Reset(0, "never", u"", 42);
	answer = OwnerDraw::Get_Window_Text(&Box, &text);
	Check("window: no length, released, 0", text.Buffer == nullptr && answer == 0
		&& Messages == std::vector<Message>{{0x0E, 0, false}});
	Reset(-1, "never", u"", 42);
	text = "kept?";
	answer = OwnerDraw::Get_Window_Text(&Box, &text);
	Check("window: a negative length too", text.Buffer == nullptr && answer == 0 && Messages.size() == 1);

	Reset(3, "", u"Wid", 7);
	WideWstring wide(u"old");
	answer = OwnerDraw::Get_Window_Wide_Text(&Box, &wide);
	Check("window wide: the text", Is(wide, u"Wid") && answer == 7);
	Check("window wide: length, then 0x4B3 with length + 1",
		Messages == std::vector<Message>{{0x0E, 0, false}, {0x4B3, 4, true}});
	Reset(0, "", u"never", 7);
	answer = OwnerDraw::Get_Window_Wide_Text(&Box, &wide);
	Check("window wide: no length, released, 0", wide.Buffer == nullptr && answer == 0 && Messages.size() == 1);

	if constexpr (Fixes::Enabled) {
		// A control that writes nothing: an empty text (FIX
		// ListTextBlockCleared: the executable reads the uncleared block).
		Reset(4, "", u"", 1);
		Box.Writes = false;
		OwnerDraw::Get_Window_Wide_Text(&Box, &wide);
		Check("window wide: nothing written, empty", Is(wide, u""));
	}
}

void TestItemText()
{
	Reset(4, "", u"Item", 9);
	WideWstring wide;
	std::intptr_t answer = OwnerDraw::Get_List_Item_Wide_Text(&Box, 3, &wide);
	Check("list wide: the text", Is(wide, u"Item") && answer == 9);
	Check("list wide: LB_GETTEXTLEN then 0x4B6, both with the index",
		Messages == std::vector<Message>{{0x18A, 3, false}, {0x4B6, 3, true}});
	// Not above 0: released, then read all the same.
	Reset(0, "", u"Still", 11);
	answer = OwnerDraw::Get_List_Item_Wide_Text(&Box, 1, &wide);
	Check("list wide: no length, released and read", Is(wide, u"Still") && answer == 11 && Messages.size() == 2);

	Reset(5, "Combo", u"", 13);
	Wstring narrow;
	answer = OwnerDraw::Get_Combo_Item_Text(&Box, 2, &narrow);
	Check("combo: the text", Is(narrow, "Combo") && answer == 13);
	Check("combo: CB_GETLBTEXTLEN then 0x4BD",
		Messages == std::vector<Message>{{0x149, 2, false}, {0x4BD, 2, true}});
	if constexpr (Fixes::Enabled) {
		// FIX ListTextBlockCleared: the executable reads the uncleared
		// block.
		Reset(-1, "", u"", 0);
		Box.Writes = false;
		answer = OwnerDraw::Get_Combo_Item_Text(&Box, 0, &narrow);
		Check("combo: LB_ERR, released, an empty text read", Is(narrow, "") && Messages.size() == 2);
	}

	Reset(2, "", u"Hi", 17);
	answer = OwnerDraw::Get_Combo_Item_Wide_Text(&Box, 5, &wide);
	Check("combo wide: the text", Is(wide, u"Hi") && answer == 17);
	Check("combo wide: CB_GETLBTEXTLEN then 0x4C3",
		Messages == std::vector<Message>{{0x149, 5, false}, {0x4C3, 5, true}});
}

} // namespace

int main()
{
	Platform::SendMessageHandler = &Handler;
	TestWindowText();
	TestItemText();
	Platform::SendMessageHandler = nullptr;
	if (failures == 0) {
		std::printf("w22u_b2_texts: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
