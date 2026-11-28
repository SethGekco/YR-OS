// Wave 24b middle: ListClass::Delete_All_Items (0x5DAC80, no caller in the
// executable): line 0 asked for and removed by its text, then freed, while
// the count is not 0; a redraw after. Checked through a list that records
// its virtual calls (the order and the arguments) and through the real
// slots (every line gone). Expected values by hand from the disassembly.
// VERIFIES 0x5DAC80
#include "bitfont/bitfont.h"
#include "ui/listclass.h"

#include <cstdio>
#include <cstring>
#include <new>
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

// A line on the heap, as the function frees it.
WideChar const * Line(char16_t const * text)
{
	std::size_t const units = std::char_traits<char16_t>::length(text) + 1;
	void * const block = ::operator new(units * sizeof(char16_t));
	std::memcpy(block, text, units * sizeof(char16_t));
	return static_cast<WideChar const *>(block);
}

// Records the slots the function calls and passes them on.
struct Recorder : ListClass
{
	using ListClass::ListClass;
	int GetCount() override
	{
		Calls.push_back("count");
		return ListClass::GetCount();
	}
	WideChar const * GetItem(int index) override
	{
		Calls.push_back("item " + std::to_string(index));
		return ListClass::GetItem(index);
	}
	void RemoveItem(WideChar const * text) override
	{
		Calls.push_back(text == First ? "remove first" : text == Second ? "remove second" : "remove other");
		ListClass::RemoveItem(text);
	}
	void MarkRedraw() override
	{
		Calls.push_back("redraw");
		ListClass::MarkRedraw();
	}
	std::vector<std::string> Calls;
	WideChar const * First = nullptr;
	WideChar const * Second = nullptr;
};

} // namespace

int main()
{
	BitFont font;
	font.LineHeight = 4;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	{
		Recorder list(1, 0, 0, 60, 31, 0, nullptr, nullptr);
		list.First = Line(u"ONE");
		list.Second = Line(u"TWO");
		list.List.AddItem(list.First);
		list.List.AddItem(list.Second);
		list.Delete_All_Items();
		Check("delete all: line 0 twice, removed in order, then a redraw",
			list.Calls == std::vector<std::string>{"count", "item 0", "remove first", "count", "item 0", "remove second",
				"count", "redraw"});
		Check("delete all: no lines left", list.List.Count == 0);

		list.Calls.clear();
		list.Delete_All_Items();
		Check("delete all: empty, only the count and the redraw", list.Calls == std::vector<std::string>{"count", "redraw"});
	}
	BitFont::Instance = savedFont;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
