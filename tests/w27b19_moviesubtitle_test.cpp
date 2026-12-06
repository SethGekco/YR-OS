// Game::ShowSubtitleLine and MovieInfo::Array's exit routine (wave 27,
// w27b19). Expected values by hand from the disassembly.
// ShowSubtitleLine (0x5BF360): a null line does nothing; else
// MessageListClass::AddMessage (0x5D3BA0) on the list at 0xA8BC60 with no
// name, id 0, the line's Text (+0x14), colour 0, style 0x4046, the line's
// Duration (+0x04) as the timeout and 0 (spoken: the line types itself
// out). The exit routine (0x5BF810): the VectorClass vtable (0x7EE0D4)
// back, the block freed only when the vector owns it (Items then null),
// IsAllocated and Capacity cleared, Count and the strings left alone.
#include "bitfont/bitfont.h"
#include "messagelist/messagelistclass.h"
#include "movie/movie.h"
#include "movie/moviesubtitles.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <type_traits>
#include <vector>

namespace {

bool Watching = false;
void * Freed[64];
int FreedCount = 0;

bool WasFreed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == block) {
			return true;
		}
	}
	return false;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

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

int Lines(MessageListClass const & list)
{
	int count = 0;
	for (TextLabelClass * label = list.MessageList; label != nullptr;
		label = static_cast<TextLabelClass *>(label->GetNext())) {
		++count;
	}
	return count;
}

// VERIFIES 0x5BF360
void TestShowSubtitleLine()
{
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
	static BitFont font;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 200);

	Game::ShowSubtitleLine(nullptr);
	Check("null line: nothing added", list.MessageList == nullptr);

	SubTitle line;
	WideChar text[] = u"hello";
	line.Text = text;
	line.Duration = 300;
	line.Color = 0x123456;
	line.Row = 3;
	line.Align = SubTitle::Left;
	int const before = TickStopwatch::Instance.Value();
	Game::ShowSubtitleLine(&line);
	int const after = TickStopwatch::Instance.Value();
	TextLabelClass * const label = list.MessageList;
	Check("a line: one message", label != nullptr && Lines(list) == 1);
	if (label != nullptr) {
		Check("a line: the line's text, no name in front", Same(label->Text, u"hello"));
		Check("a line: colour 0 and style 0x4046 (0x8000 added by the list), not the line's colour",
			label->ColorSchemeIndex == 0 && label->Style == 0xC046u);
		Check("a line: id 0", label->UserData2 == nullptr);
		int const deadline = static_cast<int>(reinterpret_cast<std::intptr_t>(label->UserData1));
		Check("a line: Duration is the timeout", deadline >= before + 300 && deadline <= after + 300);
		Check("a line: spoken, so it types itself out", label->Animate);
	}
	line.Duration = 0xFFFFFFFFu;
	Game::ShowSubtitleLine(&line);
	TextLabelClass * const second = label != nullptr ? static_cast<TextLabelClass *>(label->GetNext()) : nullptr;
	Check("Duration 0xFFFFFFFF is a timeout of -1: no deadline", second != nullptr && second->UserData1 == nullptr);
	line.Text = nullptr; // not the line's to free

	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 200);
	BitFont::Instance = savedFont;
	RulesClass::Instance = savedRules;
	SessionClass::Instance.GameMode = savedMode;
}

// MovieInfo::Array is a DynamicVectorClass<char const *>; its exit routine
// is that type's destructor in line, run here on vectors made in storage.
// VERIFIES 0x5BF810
void TestArrayExitRoutine()
{
	using Vector = DynamicVectorClass<char const *>;
	static_assert(std::is_same_v<decltype(MovieInfo::Array), Vector>, "MovieInfo::Array is a vector of names");

	char const * const names[2] = {"A00_F00E", "A01_F00e"};
	{
		alignas(Vector) unsigned char storage[sizeof(Vector)];
		Vector * const vector = new (storage) Vector;
		vector->AddItem(names[0]);
		vector->AddItem(names[1]);
		void * const items = vector->Items;
		bool const owned = items != nullptr && vector->IsAllocated && vector->Count == 2;
		FreedCount = 0;
		Watching = true;
		vector->~Vector();
		Watching = false;
		Check("owned: the block freed and nothing else", owned && WasFreed(items) && FreedCount == 1);
		Check("owned: Items, IsAllocated and Capacity cleared", vector->Items == nullptr && !vector->IsAllocated
			&& vector->Capacity == 0);
		Check("owned: Count left as it was", vector->Count == 2);
	}
	{
		char const * buffer[4] = {names[0], names[1], nullptr, nullptr};
		alignas(Vector) unsigned char storage[sizeof(Vector)];
		Vector * const vector = new (storage) Vector(4, buffer);
		vector->Count = 2;
		bool const lent = vector->Items == buffer && !vector->IsAllocated && vector->Capacity == 4;
		FreedCount = 0;
		Watching = true;
		vector->~Vector();
		Watching = false;
		Check("lent: nothing freed", lent && FreedCount == 0);
		Check("lent: Items kept, Capacity cleared", vector->Items == buffer && !vector->IsAllocated
			&& vector->Capacity == 0);
		Check("lent: the names untouched", buffer[0] == names[0] && buffer[1] == names[1]);
	}
	{
		alignas(Vector) unsigned char storage[sizeof(Vector)];
		Vector * const vector = new (storage) Vector;
		FreedCount = 0;
		Watching = true;
		vector->~Vector();
		Watching = false;
		Check("empty: nothing freed, all cleared", FreedCount == 0 && vector->Items == nullptr
			&& !vector->IsAllocated && vector->Capacity == 0);
	}
}

} // namespace

int main()
{
	TestShowSubtitleLine();
	TestArrayExitRoutine();
	if (failures == 0) {
		std::printf("w27b19_moviesubtitle: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
