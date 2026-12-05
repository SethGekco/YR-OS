// Wave 26, batch C12: the old (RA2) score screen, LegacyScoreClass::
// Presentation (0x68CD20, with its part at 0x68E2E0), run whole twice:
// a player who ranks (the name typed through Input_Name, 0x68FBB0,
// converted by w26c17: "ACE" and Enter fed to the input queue once its
// cursor blinks) and one who does not (TXT_CLICK_CONTINUE and the wait
// for a key). Expected values by hand from the disassembly.
//
// The stage: the hidden surface says it is 800 x 600 (GetWidth and
// GetHeight) but has no area, so the screen's corner is (80, 100) and no
// shape or glyph is drawn anywhere; the surfaces record their copies,
// fills and whole copies. The panels' shapes are not there (null: nothing
// drawn); the two fonts' shapes are headers of no frames, so every
// character is 0 wide but the space (8) and a text is as wide as its
// characters plus one each. A typed line shows where it is through the
// background it copies from Alternate to Hidden: 8 left of it, as wide as
// the text and 10 more, the font's height high (21 for the body font, 35
// for TimeFont). The string table is not loaded: every label is the same
// fatal-error text. The clock moves one tick (16 ms) a Sleep.
// VERIFIES 0x68CD20
// VERIFIES 0x68E2E0
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "score/legacyscore.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "shell/msfont.h"
#include "text/stringtable.h"
#include "drawing/drawing.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "w13s_ddraw.h"
#include "w24u_b_standins.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The clock: a Sleep moves it one tick and, while KeysOn, puts a key in
// the input queue (for Wait_For_Key); while TypeOn, once the name entry's
// cursor has blinked (LastCursorX set) and the queue is empty, the next
// key of Typing (10 and a character, or 13). A run that never ends stops
// here.
unsigned Now = 0x100000;
int Sleeps = 0;
bool KeysOn = false;
bool TypeOn = false;
char const * Typing = "ACE\r";

unsigned Clock()
{
	return Now;
}

void Sleep(unsigned)
{
	Now += 16;
	if (++Sleeps > 200000) {
		std::printf("FAIL the screen never ends\n");
		std::exit(1);
	}
	if (KeysOn && InputManagerClass::Instance != nullptr) {
		InputManagerClass::Instance->Put_Key_Message(0x0D, false);
	}
	InputManagerClass * const input = InputManagerClass::Instance;
	if (TypeOn && *Typing != 0 && LegacyScoreClass::LastCursorX != 0 && input != nullptr && input->Is_Buffer_Empty()) {
		char const next = *Typing++;
		if (next == '\r') {
			input->Put_Element(13);
		} else {
			input->Put_Element(10);
			input->Put_Element(static_cast<unsigned char>(next));
		}
	}
}

struct Call
{
	char What; // 'c' CopyFromPart, 'w' CopyFromWhole, 'z' Fill
	Surface * Source;
	RectangleStruct To;
	RectangleStruct From;
	int Value;
};

// A surface of no area that keeps its copies and fills; Hidden says it
// is 800 x 600.
struct Page : Surface
{
	explicit Page(int reported = 0, int reportedHeight = 0)
		: Surface(0, 0), ReportedWidth(reported), ReportedHeight(reportedHeight) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetWidth() const override { return ReportedWidth; }
	int GetHeight() const override { return ReportedHeight; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool unknown1,
		bool unknown2) override
	{
		Calls.push_back(Call{'c', source, *to, *from, (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0)});
		return true;
	}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		Calls.push_back(Call{'w', source, RectangleStruct{}, RectangleStruct{}, (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0)});
		return true;
	}
	bool Fill(unsigned color) override
	{
		Calls.push_back(Call{'z', nullptr, RectangleStruct{}, RectangleStruct{}, static_cast<int>(color)});
		return true;
	}
	int ReportedWidth;
	int ReportedHeight;
	std::vector<Call> Calls;
};

struct Mouse : WWMouseClass
{
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
	void func_3C(Surface *, bool) override { ++Hidden; }
	void func_40(Surface *, bool) override { ++Shown; }
	int Hides = 0;
	int Shows = 0;
	int Hidden = 0;
	int Shown = 0;
};

// The width the fonts give a text (no glyph frames: 0 a character but the
// space's 8, one more each).
int WidthOf(WideChar const * text)
{
	int width = 0;
	for (; *text != 0; ++text) {
		width += (*text == u' ' ? 8 : 0) + 1;
	}
	return width;
}

int WidthOfNarrow(char const * text)
{
	return WidthOf(reinterpret_cast<WideChar const *>(text));
}

// Whether `page` copied the line typed at (`x`, `y`) of `width` in a font
// `height` high from Alternate.
bool Typed(Page const & page, int x, int y, int width, int height)
{
	int const left = x - 8 > 0 ? x - 8 : 0;
	RectangleStruct const line{left, y, width + 10, height};
	for (Call const & call : page.Calls) {
		if (call.What == 'c' && call.Source == DSurface::Alternate && Same(call.To, line) && Same(call.From, line)
			&& call.Value == 2) {
			return true;
		}
	}
	return false;
}

void Write(char const * name, void const * data, std::size_t size)
{
	std::FILE * const file = std::fopen(name, "wb");
	std::fwrite(data, 1, size, file);
	std::fclose(file);
}

using Entry = LegacyScoreClass::HallOfFameEntry;

// Nine lines scoring 90 down to 10, named "N0" to "N8", missions 1 to 9,
// side 0.
void WriteHallOfFame()
{
	Entry table[9] = {};
	for (int i = 0; i < 9; ++i) {
		std::snprintf(table[i].Name, sizeof(table[i].Name), "N%d", i);
		table[i].Score = 90 - i * 10;
		table[i].Mission = i + 1;
		table[i].Side = 0;
	}
	Write("HALLFAME.DAT", table, sizeof(table));
}

bool ReadHallOfFame(Entry (&table)[9])
{
	std::memset(table, 0, sizeof(table));
	std::FILE * const file = std::fopen("HALLFAME.DAT", "rb");
	if (file == nullptr) {
		return false;
	}
	std::size_t const got = std::fread(table, 1, sizeof(table), file);
	std::fclose(file);
	return got == sizeof(table);
}

struct Stage
{
	Stage()
	{
		Saved[0] = DSurface::Hidden;
		Saved[1] = DSurface::Alternate;
		Saved[2] = DSurface::Primary;
		SavedFocus = DSurface::IsFocused;
		SavedMouse = WWMouseClass::Instance;
		SavedDraw = Platform::DirectDraw;
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
		WWMouseClass::Instance = &Pointer;
		Platform::DirectDraw = &Draw;
	}
	~Stage()
	{
		DSurface::Hidden = Saved[0];
		DSurface::Alternate = Saved[1];
		DSurface::Primary = Saved[2];
		DSurface::IsFocused = SavedFocus;
		WWMouseClass::Instance = SavedMouse;
		Platform::DirectDraw = SavedDraw;
	}
	Page Hidden{800, 600};
	Page Alternate;
	Page Primary;
	Mouse Pointer;
	FakeDirectDraw Draw; // no surface made: Work has no area to draw on
	Surface * Saved[3] = {};
	bool SavedFocus = false;
	WWMouseClass * SavedMouse = nullptr;
	Platform::IDirectDraw * SavedDraw = nullptr;
};

// The player: 10000 credits of 20000 started with, so the efficiency is
// (0.5 + 0) * 0.5 * 100 = 25 (no house in the list: no build economy);
// with no credits it is 0. Side 1, mission 7, 121 seconds played.
HouseClass * MakePlayer(int balance)
{
	auto * const type = new HouseTypeClass(); // never deleted, as the game's
	type->SideIndex = 1;
	auto * const house = new HouseClass();
	house->Type = type;
	house->Balance = balance;
	house->StartingCredits = 20000;
	return house;
}

// What both runs show alike.
void CheckCommon(char const * run, Stage const & stage, LegacyScoreClass const & score, int efficiency,
	int fonts, int line1Score, int line1Mission)
{
	std::string const tag = std::string(run) + ": ";
	auto const say = [&tag](char const * what) {
		static std::string text;
		text = tag + what;
		return text.c_str();
	};
	Check(say("the corner (80, 100)"), score.X == 80 && score.Y == 100);
	// SIDEFNT3.PAL: entry 68 is (0x41, 0x20, 0x01): moved up two bits with
	// the 8-bit cut (0x04, 0x80, 0x04), and packed without it: (0x104 >>
	// 3) << 11 | (0x80 >> 2) << 5 | (0x04 >> 3) = 0x10400.
	ColorStruct const & entry = MSFont::Palette.Entries[68];
	Check(say("palette entry 68"), entry.R == 0x04 && entry.G == 0x80 && entry.B == 0x04);
	// Entry 1 is bytes 3 to 5: 6, 7, 8.
	Check(say("palette entry 1"), MSFont::Palette.Entries[1].R == 0x18 && MSFont::Palette.Entries[1].G == 0x1C
		&& MSFont::Palette.Entries[1].B == 0x20);
	CheckIs(say("the cursor colour packed"), score.unknown_18, 0x10400);
	Check(say("everything made freed"), score.Work == nullptr && score.Font == nullptr && score.TimeFont == nullptr
		&& score.Convert == nullptr && score.Animations.Count == 0 && score.Sounds.Count == 0);
	CheckIs(say("the fonts counted out"), ScoreFontClass::InstanceCount, fonts);
	Check(say("the mouse hidden once, shown once"), stage.Pointer.Hides == 1 && stage.Pointer.Shows == 1);
	Check(say("one surface asked for, Hidden's size"), stage.Draw.Creates == 1 && stage.Draw.Asked.Width == 800
		&& stage.Draw.Asked.Height == 600);

	// Work shown whole on Hidden and Alternate first.
	Check(say("Hidden: Work shown first"), !stage.Hidden.Calls.empty() && stage.Hidden.Calls[0].What == 'w'
		&& stage.Hidden.Calls[0].Value == 2 && stage.Hidden.Calls[0].Source != nullptr);
	Check(say("Alternate: Work shown first"), !stage.Alternate.Calls.empty() && stage.Alternate.Calls[0].What == 'w'
		&& stage.Hidden.Calls[0].Source == stage.Alternate.Calls[0].Source);
	// The panels kept on Alternate, in order.
	std::vector<RectangleStruct> const kept = {
		{80 + 0x1E0, 100 + 0x17, 0xA0, 0x78},
		{80 + 0x1E1, 100 + 0x94, 0x90, 0x56},
		{80 + 0x1E1, 100 + 0x94, 0x96, 0x78},
		{80 + 0x1BC, 100 + 0x111, 0xC4, 0x76},
		{80 + 0xBA, 100 + 0x36, 0x106, 0x146},
		{80, 100 + 0xBC, 0xB6, 0xD4},
	};
	std::size_t next = 0;
	for (Call const & call : stage.Alternate.Calls) {
		if (next < kept.size() && call.What == 'c' && call.Source == &stage.Hidden && Same(call.To, kept[next])
			&& Same(call.From, kept[next]) && call.Value == 2) {
			++next;
		}
	}
	CheckIs(say("the six panels kept on Alternate, in order"), static_cast<long long>(next), 6);

	// The titles, each the same text here.
	WideChar const * const label = StringTable::LoadString("TXT_CURRENCY", nullptr, "", 0);
	int const w = WidthOf(label);
	Check(say("efficiency title"), Typed(stage.Hidden, 80 - w / 2 + 0x228, 100 + 0xD, w, 21));
	Check(say("currency title"), Typed(stage.Hidden, 80 - w / 2 + 0x230, 100 + 0xC1, w, 21));
	Check(say("time title"), Typed(stage.Hidden, 80 - w / 2 + 0x21E, 100 + 0x16E, w, 21));
	Check(say("casualties title"), Typed(stage.Hidden, 80 - w / 2 + 0x13C, 100 + 0x12C, w, 21));
	Check(say("structures, twice at fixed places"), Typed(stage.Hidden, 80 + 0xC2, 100 + 0xF7, w, 21)
		&& Typed(stage.Hidden, 80 + 0x148, 100 + 0xF7, w, 21));
	Check(say("units, twice centred"), Typed(stage.Hidden, 80 - w / 2 + 0x122, 100 + 0xF7, w, 21)
		&& Typed(stage.Hidden, 80 - w / 2 + 0x1A6, 100 + 0xF7, w, 21));
	Check(say("best scores title"), Typed(stage.Hidden, 80 - w / 2 + 0x54, 100 + 0xD9, w, 21));
	// The efficiency in TimeFont at (X + 0x208, Y + 0x3C): "%3d%%".
	char number[16];
	std::snprintf(number, sizeof(number), "%3d%%", efficiency);
	std::u16string const wide(number, number + std::strlen(number));
	Check(say("the efficiency in TimeFont"), Typed(stage.Hidden, 80 + 0x208, 100 + 0x3C, WidthOf(wide.c_str()), 35));
	// The money (Print_Money): "10000" or "0" read as 16-bit characters at
	// X + 0x24E less 12 a character, Y + 0xD6.
	char money[24] = {};
	std::snprintf(money, sizeof(money), "%d", static_cast<int>(HouseClass::CurrentPlayer->Available_Money()));
	int const digits = static_cast<int>(std::strlen(money));
	Check(say("the money"), Typed(stage.Hidden, 80 + 0x24E - digits * 12, 100 + 0xD6, WidthOfNarrow(money), 21));
	// The time (Print_Time): 7260 ticks, 121 seconds, "00:02:01" centred
	// on X + 0x21E at Y + 0x142 in TimeFont.
	Check(say("the time, 121 seconds"), Typed(stage.Hidden, 80 - 8 / 2 + 0x21E, 100 + 0x142, 8, 35));
	// A hall of fame line with a score: line 1's score ("%d%%") at X +
	// 0x6D and its mission ("%02d") at X + 0x97, 16 below line 0 (Y +
	// 0xF2).
	char lineScore[8] = {};   // zero-padded: read as 16-bit characters
	char lineMission[8] = {};
	std::snprintf(lineScore, sizeof(lineScore), "%d%%", line1Score);
	std::snprintf(lineMission, sizeof(lineMission), "%02d", line1Mission);
	Check(say("line 1's score and mission"), Typed(stage.Hidden, 80 + 0x6D, 100 + 0x102, WidthOfNarrow(lineScore), 21)
		&& Typed(stage.Hidden, 80 + 0x97, 100 + 0x102, WidthOfNarrow(lineMission), 21));

	// The end: Hidden cleared, then shown at the window's corner (no
	// handler: (0, 0)) with the mouse hidden around it.
	Check(say("Hidden cleared last"), !stage.Hidden.Calls.empty() && stage.Hidden.Calls.back().What == 'z'
		&& stage.Hidden.Calls.back().Value == 0);
	Check(say("shown last"), !stage.Primary.Calls.empty()
		&& Same(stage.Primary.Calls.back().To, RectangleStruct{80, 100, 640, 400})
		&& Same(stage.Primary.Calls.back().From, RectangleStruct{80, 100, 640, 400})
		&& stage.Primary.Calls.back().Source == &stage.Hidden);
	Check(say("the mouse hidden around every showing"),
		stage.Pointer.Hidden == static_cast<int>(stage.Primary.Calls.size())
		&& stage.Pointer.Shown == static_cast<int>(stage.Primary.Calls.size()));
}

void Prepare()
{
	// SIDEFNT3.PAL: byte n is n % 0x40 + 3, entry 68 (0x41, 0x20, 0x01).
	unsigned char palette[0x300];
	for (int i = 0; i < 0x300; ++i) {
		palette[i] = static_cast<unsigned char>(i % 0x40 + 3);
	}
	palette[0xCC] = 0x41;
	palette[0xCD] = 0x20;
	palette[0xCE] = 0x01;
	Write("SIDEFNT3.PAL", palette, sizeof(palette));
	// The fonts: shape headers of no frames (8 by 8).
	short const header[4] = {0, 8, 8, 0};
	Write("FULLFNT3.SHP", header, sizeof(header));
	Write("BIGFONT.SHP", header, sizeof(header));
}

void Run(bool ranks)
{
	char const * const run = ranks ? "ranked" : "unranked";
	WriteHallOfFame();
	Stage stage;
	HouseClass * const saved = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = MakePlayer(ranks ? 10000 : 0);
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	auto * const scenario = new ScenarioClass();
	scenario->TechLevel = 7;
	scenario->ElapsedTimer.StartTime = -1;
	scenario->ElapsedTimer.TimeLeft = 7260;
	ScenarioClass::Instance = scenario;
	int const fonts = ScoreFontClass::InstanceCount;

	LegacyScoreClass score;
	KeysOn = !ranks;
	TypeOn = ranks;
	Typing = "ACE\r";
	LegacyScoreClass::LastCursorX = 0;
	score.Presentation();
	KeysOn = false;
	TypeOn = false;
	int const asked = *Typing == 0 ? 1 : 0;

	int const efficiency = ranks ? 25 : 0;
	// Line 1 is the old line 0 (90, mission 1) when the player took line
	// 0, else the old line 1 (80, mission 2).
	bool const tookFirst = ranks && !Fixes::Enabled;
	CheckCommon(run, stage, score, efficiency, fonts, tookFirst ? 90 : 80, tookFirst ? 1 : 2);

	Entry table[9];
	Check("the hall of fame written back", ReadHallOfFame(table));
	if (ranks) {
		// Default: the stray word (0) is beaten, rank 0. Fixes: the first
		// line scoring below 25 is line 7 (20).
		int const rank = Fixes::Enabled ? 7 : 0;
		CheckIs("ranked: the name typed whole", asked, 1);
		// Each character typed out at the cursor on the rank's line (X + 7
		// on), one pixel apart (a glyph of no width and one), as 16-bit
		// text of one character; the cursor ends past the third.
		int const line = 100 + rank * 16 + 0xF2;
		Check("ranked: the name at the rank's line", Typed(stage.Hidden, 87, line, 1, 21)
			&& Typed(stage.Hidden, 88, line, 1, 21) && Typed(stage.Hidden, 89, line, 1, 21)
			&& LegacyScoreClass::LastCursorX == 90);
		for (int i = 0; i < 9; ++i) {
			char expected[8];
			std::snprintf(expected, sizeof(expected), "N%d", i < rank ? i : i - 1);
			if (i == rank) {
				Check("ranked: the player's line", std::strcmp(table[i].Name, "ACE") == 0 && table[i].Score == 25
					&& table[i].Mission == 7 && table[i].Side == 1);
			} else {
				int const old = i < rank ? i : i - 1;
				Check("ranked: the others moved down", std::strcmp(table[i].Name, expected) == 0
					&& table[i].Score == 90 - old * 10 && table[i].Mission == old + 1);
			}
		}
	} else {
		// Rank 9 in both builds: the last line (10) is at least 0, so it
		// loses its score; nothing else changes.
		CheckIs("unranked: no name asked", LegacyScoreClass::LastCursorX, 0);
		for (int i = 0; i < 9; ++i) {
			char expected[8];
			std::snprintf(expected, sizeof(expected), "N%d", i);
			Check("unranked: the lines as they were", std::strcmp(table[i].Name, expected) == 0
				&& table[i].Mission == i + 1 && table[i].Score == (i == 8 ? 0 : 90 - i * 10));
		}
		WideChar const * const label = StringTable::LoadString("TXT_CLICK_CONTINUE", nullptr, "", 0);
		int const w = WidthOf(label);
		Check("unranked: click to continue, centred", Typed(stage.Hidden, (640 - w) / 2 + 80, 100 + 0x165 - 21 / 2,
			w, 21));
	}

	ScenarioClass::Instance = savedScenario;
	HouseClass::CurrentPlayer = saved;
}

} // namespace

int main()
{
	mkdir("w26c12_presentation.d", 0755);
	if (chdir("w26c12_presentation.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	auto * const savedClock = TimeGetTimeHandler;
	auto * const savedSleep = Platform::SleepHandler;
	TimeGetTimeHandler = Clock;
	Platform::SleepHandler = Sleep;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	Prepare();
	Run(true);
	Run(false);

	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	TimeGetTimeHandler = savedClock;
	Platform::SleepHandler = savedSleep;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
