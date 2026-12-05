// Wave 26, batch C17: the old score screen's name entry,
// LegacyScoreClass::Input_Name (0x68FBB0, with its part at 0x68FD40).
// Expected values by hand from the disassembly.
//
// The stage: Hidden, Alternate, Primary and Work are surfaces of no area
// that keep their copies; the font is a ScoreFontClass whose characters
// are 4 wide ('W' 9, 'B' 7, the space 8), 21 high, its cell width 11 or 1.
// The keys come through the input queue (key 10 and the character, 8 for
// backspace, 13 for Enter), a batch put in by a Sleep whenever the queue
// is empty; the clock moves one tick (16 ms) a Sleep. The field starts at
// x = 100 on row y = 50: characters are typed while the cursor plus the
// cell width is at most x + 0x5A = 190, the cell under the cursor is
// erased first once the cursor plus the character's width and one reach
// x + 0x54 = 184, and the cursor moves on only below x + 0x57 = 187. An
// erased cell is (cursor, 51, width + 1, 16), put back from Work on
// Hidden and Alternate. A typed character is a ScorePrintClass at the
// cursor reading the narrow buffer from the character on as 16-bit text;
// its first update copies its line (8 left of it, its width and 10 more,
// 21 high) from Alternate to Hidden. No sound device: Play_Sound does
// nothing.
// VERIFIES 0x68FBB0
// VERIFIES 0x68FD40
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "score/legacyscore.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "w24u_b_standins.h"

#include <cstdio>
#include <cstdlib>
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

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The batches of keys, one put in by a Sleep when the queue is empty.
std::vector<std::vector<unsigned short>> Batches;
std::size_t NextBatch = 0;
unsigned Now = 0x100000;
int Sleeps = 0;

unsigned Clock()
{
	return Now;
}

void Sleep(unsigned)
{
	Now += 16;
	if (++Sleeps > 100000) {
		std::printf("FAIL the entry never ends\n");
		std::exit(1);
	}
	InputManagerClass * const input = InputManagerClass::Instance;
	if (NextBatch < Batches.size() && input->Is_Buffer_Empty()) {
		for (unsigned short const word : Batches[NextBatch]) {
			input->Put_Element(word);
		}
		++NextBatch;
	}
}

// A typed character's keys.
void Type(std::vector<unsigned short> & batch, char const * text)
{
	for (; *text != 0; ++text) {
		if (*text == '\b') {
			batch.push_back(8);
		} else if (*text == '\r') {
			batch.push_back(13);
		} else {
			batch.push_back(10);
			batch.push_back(static_cast<unsigned char>(*text));
		}
	}
}

struct Call
{
	Surface * Source;
	RectangleStruct To;
	RectangleStruct From;
};

// A surface of no area that keeps its copies.
struct Page : Surface
{
	Page() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool, bool) override
	{
		Calls.push_back(Call{source, *to, *from});
		return true;
	}
	std::vector<Call> Calls;
};

// Characters 4 wide but 'W' (9), 'B' (7) and the space (8), as the
// executable's font answers through slot 1; nothing drawn.
struct Font : ScoreFontClass
{
	explicit Font(int cell) : ScoreFontClass(cell, 21, nullptr, nullptr) {}
	int GetCharWidth(WideChar character) override
	{
		switch (character) {
		case u'W':
			return 9;
		case u'B':
			return 7;
		case u' ':
			return 8;
		default:
			return 4;
		}
	}
	void DrawChar(Surface *, char, int, int, int, int) override {}
};

struct Stage
{
	explicit Stage(int cell) : Glyphs(cell)
	{
		Saved[0] = DSurface::Hidden;
		Saved[1] = DSurface::Alternate;
		Saved[2] = DSurface::Primary;
		SavedFocus = DSurface::IsFocused;
		SavedMouse = WWMouseClass::Instance;
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
		WWMouseClass::Instance = nullptr;
		Score.Work = &Work;
		Score.Font = &Glyphs;
		LegacyScoreClass::LastCursorX = 0;
		InputManagerClass::Instance->DoSomething(); // the queue emptied
		Batches.clear();
		NextBatch = 0;
	}
	~Stage()
	{
		for (int i = 0; i < Score.Animations.Count; ++i) {
			delete Score.Animations.Items[i];
		}
		Score.Animations.Clear();
		Score.Work = nullptr;
		Score.Font = nullptr;
		DSurface::Hidden = Saved[0];
		DSurface::Alternate = Saved[1];
		DSurface::Primary = Saved[2];
		DSurface::IsFocused = SavedFocus;
		WWMouseClass::Instance = SavedMouse;
	}
	// The cells erased (put back from Work on Alternate, and on Hidden in
	// the same order: the cursor's own copies from Work are one row high).
	std::vector<RectangleStruct> Erased(Page const & page) const
	{
		std::vector<RectangleStruct> cells;
		for (Call const & call : page.Calls) {
			if (call.Source == &Work && call.To.Height == 16 && Same(call.To, call.From)) {
				cells.push_back(call.To);
			}
		}
		return cells;
	}
	bool ErasedAre(std::vector<RectangleStruct> const & expected) const
	{
		for (Page const * page : {&Hidden, &Alternate}) {
			std::vector<RectangleStruct> const cells = Erased(*page);
			if (cells.size() != expected.size()) {
				return false;
			}
			for (std::size_t i = 0; i < cells.size(); ++i) {
				if (!Same(cells[i], expected[i])) {
					return false;
				}
			}
		}
		return true;
	}
	// Whether a typed line at (`x`, 50) `width` wide copied its line.
	bool Typed(int x, int width) const
	{
		RectangleStruct const line{x - 8, 50, width + 10, 21};
		for (Call const & call : Hidden.Calls) {
			if (call.Source == &Alternate && Same(call.To, line) && Same(call.From, line)) {
				return true;
			}
		}
		return false;
	}
	Page Hidden;
	Page Alternate;
	Page Primary;
	Page Work;
	Font Glyphs;
	LegacyScoreClass Score;
	Surface * Saved[3] = {};
	bool SavedFocus = false;
	WWMouseClass * SavedMouse = nullptr;
};

// "AB", backspace, "C", Enter: the cursor 100, 105, 110, back to 105
// (B's cell erased), 110.
void TestTypeAndTakeBack()
{
	Stage stage(11);
	std::vector<unsigned short> keys;
	Type(keys, "AB\bC\r");
	Batches.push_back(keys);
	char name[0x68] = {};
	stage.Score.Input_Name(name, 100, 50);
	Check("type: the name", std::strcmp(name, "AC") == 0 && name[2] == 0);
	Check("type: every key read", NextBatch == 1 && InputManagerClass::Instance->Is_Buffer_Empty());
	Check("type: B's cell erased", stage.ErasedAre({RectangleStruct{105, 51, 8, 16}}));
	Check("type: the cursor at 110", LegacyScoreClass::LastCursorX == 110);
	// A typed at 100 and B at 105, each one character (the NUL after it)
	// on its first update: 5 and 8 wide; C at 105.
	Check("type: the typed lines", stage.Typed(100, 5) && stage.Typed(105, 8) && stage.Typed(105, 5));
	// The last line still in the list: C's, at the cursor, reading the
	// buffer from its place, the screen's font, not plain.
	ScoreAnimClass * const last = stage.Score.Animations.Count > 0
		? stage.Score.Animations.Items[stage.Score.Animations.Count - 1] : nullptr;
	auto const * const print = dynamic_cast<ScorePrintClass *>(last);
	Check("type: the last typed line", print != nullptr && print->XPos == 105 && print->YPos == 50
		&& print->Data == name + 1 && print->Font == &stage.Glyphs && !print->Plain);
	// Backspace at the start: nothing.
	stage.Hidden.Calls.clear();
	stage.Alternate.Calls.clear();
	Batches.push_back({8, 8, 10, 'W', 13});
	char other[0x68] = {};
	stage.Score.Input_Name(other, 100, 50);
	Check("backspace at the start: nothing erased", stage.ErasedAre({}) && std::strcmp(other, "W") == 0
		&& LegacyScoreClass::LastCursorX == 110);
}

// The field's end with a cell width of 1: eight 'W's to 180, 'B' to 188
// (the cell under the cursor erased first: 180 + 8 >= 184), then 'A' and
// 'C' each replace the last character (the cursor stays at 188, past
// 187), a backspace on 'C' types a space over it (erased twice), a
// backspace on the space takes 'B' back (the cursor to 180).
void TestFieldEnd()
{
	Stage stage(1);
	std::vector<unsigned short> keys;
	Type(keys, "WWWWWWWWBAC\b\b\r");
	Batches.push_back(keys);
	char name[0x68] = {};
	stage.Score.Input_Name(name, 100, 50);
	Check("end: the name", std::strcmp(name, "WWWWWWWW") == 0 && name[8] == 0 && name[9] == ' ' && name[10] == 0);
	Check("end: the cursor back at 180", LegacyScoreClass::LastCursorX == 180);
	Check("end: the cells erased", stage.ErasedAre({
		RectangleStruct{180, 51, 5, 16}, // before B: the NUL under the cursor
		RectangleStruct{188, 51, 5, 16}, // before A: the NUL
		RectangleStruct{188, 51, 5, 16}, // before C: A
		RectangleStruct{188, 51, 5, 16}, // backspace on C
		RectangleStruct{188, 51, 5, 16}, // before the space: C still there
		RectangleStruct{180, 51, 8, 16}, // backspace on the space: B taken back
	}));
	Check("end: the typed lines", stage.Typed(170, 10) && stage.Typed(180, 8) && stage.Typed(188, 5)
		&& stage.Typed(188, 9));
}

// At the field's limit (x + 0x5A) the rest of the queue is dropped:
// eight 'W's and two 'A's take the cursor to 190; reading 'B' then drops
// the backspace after it, and 'B' itself does not fit (190 + 1 > 190).
// Enter comes in the next batch.
void TestFlush()
{
	Stage stage(1);
	std::vector<unsigned short> keys;
	Type(keys, "WWWWWWWWAAB\b");
	Batches.push_back(keys);
	Batches.push_back({13});
	char name[0x68] = {};
	stage.Score.Input_Name(name, 100, 50);
	Check("flush: the backspace dropped, B not typed", std::strcmp(name, "WWWWWWWWAA") == 0);
	Check("flush: both batches read", NextBatch == 2 && InputManagerClass::Instance->Is_Buffer_Empty());
	Check("flush: the cursor at 190", LegacyScoreClass::LastCursorX == 190);
	// No room for a character once the cursor plus the cell width passes
	// 190: with a cell 11 wide the eighth 'W' (at 170: 181) is the last
	// typed; at 180 (191) the rest are read and dropped.
	Stage wide(11);
	std::vector<unsigned short> more;
	Type(more, "WWWWWWWWWW\r");
	Batches.push_back(more);
	char second[0x68] = {};
	wide.Score.Input_Name(second, 100, 50);
	Check("cell 11: eight W fit", std::strcmp(second, "WWWWWWWW") == 0 && LegacyScoreClass::LastCursorX == 180);
	// Control characters and bytes below 0x20 are not typed; Enter ends.
	Stage controls(11);
	Batches.push_back({10, 0x1F, 10, 9, 10, 'W', 0x1B, 13});
	char third[0x68] = {};
	controls.Score.Input_Name(third, 100, 50);
	Check("controls: only W typed", std::strcmp(third, "W") == 0 && LegacyScoreClass::LastCursorX == 110);
}

} // namespace

int main()
{
	auto * const savedClock = TimeGetTimeHandler;
	auto * const savedSleep = Platform::SleepHandler;
	TimeGetTimeHandler = Clock;
	Platform::SleepHandler = Sleep;

	TestTypeAndTakeBack();
	TestFieldEnd();
	TestFlush();

	TimeGetTimeHandler = savedClock;
	Platform::SleepHandler = savedSleep;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
