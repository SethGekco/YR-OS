// The dot added to the chat output (NetShare::Add_Chat_Dot, wave 23a,
// dialog pass): the chat list (control 0x53F of the top dialog that has
// one) is the stand-in box of tests/w20w_chatlist.h, which this test also
// lets answer the item text questions (LB_GETTEXTLEN and the wide text
// message 0x4B6); no font, so every line fits. Expected values by hand
// from the disassembly.
// VERIFIES 0x5E2AC0
#include "w20w_chatlist.h"

#include "bitfont/bitfont.h"
#include "ui/ui.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)
#include "runtime/fixes.h"

#include <algorithm>
#include <cstdio>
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

W20wChat::Box box;
char Top = 0;
char Bottom = 0;
void * OwnerOfBox = &Top;
std::vector<void *> Invalidated;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == &box && (message == 0x18A || message == 0x4B6)) {
		box.Messages.push_back(message);
		if (wParam >= box.Items.size()) {
			return -1; // LB_ERR
		}
		std::u16string const & text = box.Items[wParam].Text;
		if (message == 0x4B6) {
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::copy(text.begin(), text.end(), out);
			out[text.size()] = 0;
		}
		return static_cast<std::intptr_t>(text.size());
	}
	return W20wChat::Send(window, message, wParam, lParam);
}

void * Item(void * dialog, int id)
{
	return dialog == OwnerOfBox && id == 0x53F ? static_cast<void *>(&box) : nullptr;
}

std::vector<std::u16string> Texts()
{
	std::vector<std::u16string> texts;
	for (W20wChat::Box::Item const & item : box.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

void Fill(std::vector<std::u16string> const & texts)
{
	box.Items.clear();
	box.Messages.clear();
	Invalidated.clear();
	for (std::u16string const & text : texts) {
		box.Items.push_back(W20wChat::Box::Item{text, -1, 0});
	}
}

bool Sent(unsigned message)
{
	return std::find(box.Messages.begin(), box.Messages.end(), message) != box.Messages.end();
}

void Test()
{
	W20wChat::Scope scope;
	W20wChat::Boxes().push_back(&box);
	Platform::SendMessageHandler = &Send;
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	auto * const savedInvalidate = Platform::InvalidateRectHandler;
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		if (rect == nullptr && erase == 0) {
			Invalidated.push_back(window);
		}
		return 1;
	};
	// No game font: every line fits, as with a glyphless one. Measured
	// through null in the executable, so the default build keeps the lent
	// glyphless font (FIX ChatTextFontNull).
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = Fixes::Enabled ? nullptr : savedFont;

	// No dialog: nothing.
	UI::TopDialog = nullptr;
	UI::DialogCount = 0;
	Fill({u"Waiting"});
	NetShare::Add_Chat_Dot();
	Check("no dialog", box.Messages.empty() && Texts() == std::vector<std::u16string>{u"Waiting"} && Invalidated.empty());

	UI::DialogStack[0].Window = &Top;
	UI::DialogCount = 1;
	UI::TopDialog = &Top;

	// A short last line gets the dot: taken out and added again.
	Fill({u"first", u"Waiting"});
	NetShare::Add_Chat_Dot();
	Check("short line: dotted", Texts() == std::vector<std::u16string>({u"first", u"Waiting."}));
	Check("short line: no colour, invalidated", box.Items[1].Color == -1 && !Sent(0x498) && Invalidated.size() == 1
		&& Invalidated[0] == &box);
	NetShare::Add_Chat_Dot();
	Check("short line: twice", Texts() == std::vector<std::u16string>({u"first", u"Waiting.."}));

	// 35 characters: dotted to 36; 36: a line of its own.
	std::u16string const line35(35, u'x');
	Fill({line35});
	NetShare::Add_Chat_Dot();
	Check("35 characters", Texts() == std::vector<std::u16string>{line35 + u"."});
	box.Messages.clear();
	NetShare::Add_Chat_Dot();
	Check("36 characters: a new line", Texts() == std::vector<std::u16string>({line35 + u".", u"."}) && !Sent(0x182));

	// An empty box: LB_DELETESTRING (-1) and a lone dot; no text asked.
	Fill({});
	NetShare::Add_Chat_Dot();
	Check("empty box", Texts() == std::vector<std::u16string>{u"."} && Sent(0x182) && !Sent(0x18A));

	// An empty last line: released (null), then the dot.
	Fill({u"a", u""});
	NetShare::Add_Chat_Dot();
	Check("empty line", Texts() == std::vector<std::u16string>({u"a", u"."}));

	// The box in the dialog below the top one.
	UI::DialogStack[0].Window = &Bottom;
	UI::DialogStack[1].Window = &Top;
	UI::DialogCount = 2;
	OwnerOfBox = &Bottom;
	Fill({u"below"});
	NetShare::Add_Chat_Dot();
	Check("dialog below", Texts() == std::vector<std::u16string>{u"below."});
	// No dialog has it: nothing.
	OwnerOfBox = nullptr;
	Fill({u"none"});
	NetShare::Add_Chat_Dot();
	Check("no control", Texts() == std::vector<std::u16string>{u"none"} && box.Messages.empty());

	UI::TopDialog = nullptr;
	UI::DialogStack[0].Window = nullptr;
	UI::DialogStack[1].Window = nullptr;
	UI::DialogCount = 0;
	BitFont::Instance = savedFont;
	Platform::DialogItemHandler = savedItems;
	Platform::InvalidateRectHandler = savedInvalidate;
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_chatdot: all passed\n");
	return 0;
}
