// The old (RA2) score screen's pieces (wave 24a, fork B): its fonts, its
// animations, its round of animations, its tick wait and its bar graph.
// The old screen itself (0x68CD20) is outside the ledger and no longer
// reached; these are tested directly.
// VERIFIES 0x690580
// VERIFIES 0x6905F0
// VERIFIES 0x691040
// VERIFIES 0x6910A0
// VERIFIES 0x691100
// VERIFIES 0x690640
// VERIFIES 0x6907E0
// VERIFIES 0x6907A0
// VERIFIES 0x690910
// VERIFIES 0x690850
// VERIFIES 0x690FE0
// VERIFIES 0x690F70
// VERIFIES 0x690FC0
// VERIFIES 0x691000
// VERIFIES 0x690C00
// VERIFIES 0x691020
// VERIFIES 0x690D60
// VERIFIES 0x690EF0
// VERIFIES 0x691160
// VERIFIES 0x690360
// VERIFIES 0x690160
// VERIFIES 0x68F060
//
// Expected values by hand from the disassembly. Drawing is seen two ways:
// the fonts' and the shape animation's glyphs through the shape spy
// (tests/w12u_shapespy.h: a run's pixel is the point plus the frame's
// corner, these calls not being centred), the rest through surfaces and a
// font that record what they are asked. The system clock is the test's
// (TimeGetTimeHandler, 16 ms a tick); every Sleep moves it on one tick.
#include "audio/audiocontroller.h"
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "score/legacyscore.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "shell/msengine.h"
#include "w12u_shapespy.h"

#include <cstdio>
#include <functional>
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

// The test's clock, in milliseconds; a Sleep moves it on one tick (16 ms)
// and runs OnSleep for the long ones.
unsigned Now = 0x100000;
int Sleeps = 0;
int LongSleeps = 0;
std::function<void()> OnLongSleep;

unsigned Clock()
{
	return Now;
}

void Sleep(unsigned milliseconds)
{
	++Sleeps;
	Now += 16;
	if (milliseconds == 500) {
		++LongSleeps;
		if (OnLongSleep) {
			OnLongSleep();
		}
	}
}

int Tick()
{
	return static_cast<int>(Now >> 4);
}

// A surface of no size that keeps what it is asked to fill and copy.
struct Call
{
	char What;            // 'f' FillRectTrans, 'c' CopyFromPart, 'z' Fill, 'w' CopyFromWhole
	Surface * Source;
	RectangleStruct To;
	RectangleStruct From;
	ColorStruct Color;
	int Value;            // the opacity, the fill colour, or the two flags (1, 2)
};

struct Page : Surface
{
	Page() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectTrans(RectangleStruct const * clip, ColorStruct const * color, int opacity) override
	{
		Calls.push_back(Call{'f', nullptr, *clip, RectangleStruct{}, *color, opacity});
		return true;
	}
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool unknown1,
		bool unknown2) override
	{
		Calls.push_back(Call{'c', source, *to, *from, ColorStruct{}, (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0)});
		return true;
	}
	bool Fill(unsigned color) override
	{
		Calls.push_back(Call{'z', nullptr, RectangleStruct{}, RectangleStruct{}, ColorStruct{}, static_cast<int>(color)});
		return true;
	}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		Calls.push_back(Call{'w', source, RectangleStruct{}, RectangleStruct{}, ColorStruct{},
			(unknown1 ? 1 : 0) | (unknown2 ? 2 : 0)});
		return true;
	}
	std::vector<Call> Calls;
};

// A font that keeps what it is asked: every character 5 wide, a text 6 a
// character, 12 high.
struct Printed
{
	char What;            // 'p' Print, 'd' DrawChar, 'w' GetCharWidth, 't' GetTextWidth
	Surface * Target;
	std::u16string Text;
	int X;
	int Y;
	int Offset;
	int Unused;
};

struct Pen : ScoreFontClass
{
	Pen() : ScoreFontClass(9, 12, nullptr, nullptr) {}
	int GetCharWidth(WideChar character) override
	{
		Log.push_back(Printed{'w', nullptr, std::u16string(1, character), 0, 0, 0, 0});
		return 5;
	}
	int GetTextWidth(WideChar const * text) override
	{
		Log.push_back(Printed{'t', nullptr, text, 0, 0, 0, 0});
		return 6 * static_cast<int>(std::u16string(text).size());
	}
	void Print(Surface * surface, WideChar const * text, int x, int y, int frameOffset) override
	{
		Log.push_back(Printed{'p', surface, text, x, y, frameOffset, 0});
	}
	void DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused) override
	{
		Log.push_back(Printed{'d', surface,
			std::u16string(1, static_cast<WideChar>(static_cast<unsigned char>(character))), x, y, frameOffset, unused});
	}
	std::vector<Printed> Log;
	std::vector<Printed> Only(char what) const
	{
		std::vector<Printed> only;
		for (Printed const & entry : Log) {
			if (entry.What == what) {
				only.push_back(entry);
			}
		}
		return only;
	}
};

// An animation that keeps its updates, pauses and resumes.
struct Probe : ScoreAnimClass
{
	Probe(int id, bool done, std::vector<int> & log, int & gone)
		: ScoreAnimClass(0, 0, nullptr), Id(id), Done(done), Log(log), Gone(gone) {}
	~Probe() override { ++Gone; }
	bool Update(Surface * surface) override
	{
		Log.push_back(Id);
		Seen = surface;
		return Done;
	}
	void Pause() override
	{
		++Paused;
		ScoreAnimClass::Pause();
	}
	void Resume() override
	{
		++Resumed;
		ScoreAnimClass::Resume();
	}
	int Id;
	bool Done;
	std::vector<int> & Log;
	int & Gone;
	Surface * Seen = nullptr;
	int Paused = 0;
	int Resumed = 0;
};

// The surfaces the code under test draws on, lent for a test's life.
struct Pages
{
	Pages()
	{
		SavedHidden = DSurface::Hidden;
		SavedAlternate = DSurface::Alternate;
		SavedPrimary = DSurface::Primary;
		SavedFocus = DSurface::IsFocused;
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
	}
	~Pages()
	{
		DSurface::Hidden = SavedHidden;
		DSurface::Alternate = SavedAlternate;
		DSurface::Primary = SavedPrimary;
		DSurface::IsFocused = SavedFocus;
	}
	Page Hidden;
	Page Alternate;
	Page Primary;
	Surface * SavedHidden = nullptr;
	Surface * SavedAlternate = nullptr;
	Surface * SavedPrimary = nullptr;
	bool SavedFocus = false;
};

void TestFonts()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	// 120 frames of 8 pixels. 'A' is glyph 32 (frames 96 to 98): frame 98,
	// the measure, is 6 wide at left 2, frame 97 at left 1, frame 96 at
	// left 0; '!' (glyph 0) is measured 3 wide.
	ShapeSpy::Sprite glyphs(10, 12, 120, 8);
	glyphs.Frame(96, 0, 0, 8, 1);
	glyphs.Frame(97, 1, 0, 7, 1);
	glyphs.Frame(98, 2, 0, 6, 1);
	glyphs.Frame(2, 0, 0, 3, 1);
	spy.Watch(glyphs);

	int const before = ScoreFontClass::InstanceCount;
	int marker = 0;
	ScoreFontClass::Sounds[1] = ScoreFontClass::Sound{&marker, true};
	ScoreFontClass * const font = new ScoreFullFontClass(glyphs.Get(), palette.Get());
	CheckIs("full font: counted", ScoreFontClass::InstanceCount, before + 1);
	CheckIs("full font: 11 wide", font->Width, 11);
	CheckIs("full font: 21 high", font->Height, 21);
	Check("no device: the sounds left alone", ScoreFontClass::Sounds[1].Data == &marker);

	// Widths: the space 8; 'A' its measure; only the low byte counts; a
	// control character, a byte from 0x80 on and a space in the low byte
	// of another character give negative glyphs, of no size.
	CheckIs("space", font->GetCharWidth(u' '), 8);
	CheckIs("A", font->GetCharWidth(u'A'), 6);
	CheckIs("bang", font->GetCharWidth(u'!'), 3);
	CheckIs("0x141: the low byte, A", font->GetCharWidth(static_cast<WideChar>(0x141)), 6);
	CheckIs("tab", font->GetCharWidth(u'\t'), 0);
	CheckIs("0xC1", font->GetCharWidth(static_cast<WideChar>(0xC1)), 0);
	CheckIs("0x120: not a space", font->GetCharWidth(static_cast<WideChar>(0x120)), 0);
	CheckIs("B: an unchanged frame, 8", font->GetCharWidth(u'B'), 8);
	CheckIs("text A!", font->GetTextWidth(u"A!"), 6 + 1 + 3 + 1);
	CheckIs("text A A", font->GetTextWidth(u"A A"), 7 + 9 + 7);
	CheckIs("empty text", font->GetTextWidth(u""), 0);

	// Print: 'A' as frame 96 at the pen less 2 (the measure's left), then
	// the space moves the pen 9, then 'A' again.
	spy.Clear();
	font->Print(&spy.Screen, u"A A", 100, 50, 0);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws();
	Check("print: two glyphs", draws.size() == 2);
	if (draws.size() == 2) {
		Check("print: frame 96 at (98, 50)", draws[0].Frame == 96 && draws[0].Pixel.X == 98 && draws[0].Pixel.Y == 50);
		Check("print: frame 96 at (114, 50)", draws[1].Frame == 96 && draws[1].Pixel.X == 114
			&& draws[1].Pixel.Y == 50);
		Check("print: the font's palette", draws[0].Convert == palette.Get());
	}
	// Frame offset 1: frame 97, at left 1.
	spy.Clear();
	font->Print(&spy.Screen, u"A", 100, 50, 1);
	draws = spy.Draws();
	Check("print offset 1: frame 97 at (99, 50)", draws.size() == 1 && draws[0].Frame == 97 && draws[0].Pixel.X == 99);
	// DrawChar: one glyph; a space draws nothing.
	spy.Clear();
	font->DrawChar(&spy.Screen, 'A', 40, 30, 2, 7);
	draws = spy.Draws();
	Check("draw char: frame 98 at (40, 30)", draws.size() == 1 && draws[0].Frame == 98 && draws[0].Pixel.X == 40
		&& draws[0].Pixel.Y == 30);
	spy.Clear();
	font->DrawChar(&spy.Screen, ' ', 40, 30, 2, 0);
	CheckIs("draw char: space, nothing", static_cast<long long>(spy.Count()), 0);

	// A second font; the last one out clears the sounds' pairs.
	ScoreFontClass * const big = new ScoreBigFontClass(glyphs.Get(), palette.Get());
	CheckIs("big font: 35 high", big->Height, 35);
	CheckIs("two fonts", ScoreFontClass::InstanceCount, before + 2);
	delete font;
	Check("one left: the sounds kept", ScoreFontClass::Sounds[1].Data == &marker);
	delete big;
	CheckIs("none left", ScoreFontClass::InstanceCount, before);
	Check("none left: the sounds cleared", ScoreFontClass::Sounds[1].Data == nullptr && !ScoreFontClass::Sounds[1].Read);

	// A default font: no shape, no sizes; counted in and out.
	ScoreFontClass * const plain = new ScoreFontClass();
	Check("default font: empty", plain->Shape == nullptr && plain->Convert == nullptr && plain->Height == 0);
	// (Its glyphs are not measured: the executable reads them through the
	// null shape.)
	delete plain;
	CheckIs("default font: counted out", ScoreFontClass::InstanceCount, before);

	// A font whose shape it read itself is freed with it.
	ScoreFontClass * const owner = new ScoreFontClass();
	owner->Shape = static_cast<SHPStruct *>(::operator new(16));
	owner->ShapeAllocated = true;
	delete owner;
	CheckIs("owner: counted out", ScoreFontClass::InstanceCount, before);
}

void TestSounds()
{
	// In a directory of its own: TEXT1.AUD and TEXT3.AUD exist, TEXT2.AUD
	// does not.
	char saved[4096];
	Check("cwd", getcwd(saved, sizeof(saved)) != nullptr);
	mkdir("w24a_b_score.d", 0755);
	Check("chdir", chdir("w24a_b_score.d") == 0);
	std::remove("TEXT2.AUD");
	for (char const * name : {"TEXT1.AUD", "TEXT3.AUD"}) {
		std::FILE * file = std::fopen(name, "wb");
		if (file != nullptr) {
			std::fputs(name, file);
			std::fclose(file);
		}
	}
	AudioDeviceTag device;
	device.Channels.InitHead();
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = &device;
	int const before = ScoreFontClass::InstanceCount;
	ScoreFontClass * const font = new ScoreFontClass();
	Audio::Device = savedDevice;
	// Found by the archives' lookup (which reads loose files as well):
	// not marked as read; the missing one is looked for again as a file,
	// not found, and marked as read.
	Check("TEXT1: had", ScoreFontClass::Sounds[0].Data != nullptr && !ScoreFontClass::Sounds[0].Read
		&& std::string(static_cast<char const *>(ScoreFontClass::Sounds[0].Data), 9) == "TEXT1.AUD");
	Check("TEXT2: missing, marked read", ScoreFontClass::Sounds[1].Data == nullptr && ScoreFontClass::Sounds[1].Read);
	Check("TEXT3: had", ScoreFontClass::Sounds[2].Data != nullptr
		&& std::string(static_cast<char const *>(ScoreFontClass::Sounds[2].Data), 9) == "TEXT3.AUD");
	delete font;
	CheckIs("sounds font counted out", ScoreFontClass::InstanceCount, before);
	Check("sounds cleared", ScoreFontClass::Sounds[0].Data == nullptr && ScoreFontClass::Sounds[2].Data == nullptr);
	Check("chdir back", chdir(saved) == 0);

	// The sound list's entries: a name only with a device.
	ScoreSoundClass silent("BarGraph", 7);
	Check("sound without a device: no name", silent.Name == nullptr && silent.Data == nullptr && !silent.Loaded);
	Audio::Device = &device;
	ScoreSoundClass named("BarGraph", 7);
	Audio::Device = savedDevice;
	Check("sound with a device: its name copied", named.Name != nullptr && std::string(named.Name) == "BarGraph"
		&& named.Data == nullptr && !named.Loaded);
}

void TestAnimBase()
{
	Now = 0x100000;
	int data = 0;
	ScoreAnimClass * const anim = new ScoreAnimClass(3, 4, &data);
	Check("anim: made", anim->XPos == 3 && anim->YPos == 4 && anim->Data == &data);
	CheckIs("anim: started now", anim->Timer.StartTime, Tick());
	CheckIs("anim: nothing left", anim->Timer.TimeLeft, 0);
	Check("anim: the base's update, false", !anim->Update(nullptr));
	anim->Timer.TimeLeft = 10;
	Now += 3 * 16;
	anim->Pause();
	CheckIs("pause: 7 left", anim->Timer.TimeLeft, 7);
	CheckIs("pause: stopped", anim->Timer.StartTime, -1);
	Now += 5 * 16;
	anim->Pause();
	CheckIs("pause again: unchanged", anim->Timer.TimeLeft, 7);
	anim->Resume();
	CheckIs("resume: from now", anim->Timer.StartTime, Tick());
	int const started = Tick();
	Now += 16;
	anim->Resume();
	CheckIs("resume again: unchanged", anim->Timer.StartTime, started);
	Now += 20 * 16;
	anim->Pause();
	CheckIs("pause after the time ran out: 0", anim->Timer.TimeLeft, 0);
	delete anim;
}

void TestTimeAnim()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite frames(4, 2, 3, 2);
	spy.Watch(frames);
	BSurface other(ShapeSpy::Spy::Width, ShapeSpy::Spy::Height);
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Hidden = &spy.Screen;
	DSurface::Alternate = &other;

	Now = 0x200000;
	ScoreAnimClass * const anim = new ScoreTimeClass(30, 40, frames.Get(), 3, 4, palette.Get());
	ScoreTimeClass * const time = static_cast<ScoreTimeClass *>(anim);
	// Due at once: stage 1 drawn on Hidden and on Alternate.
	spy.Clear();
	Check("time: never finished", !anim->Update(nullptr));
	std::vector<ShapeSpy::Drawn> draws = spy.Draws();
	CheckIs("time: stage 1", time->Stage, 1);
	Check("time: frame 1 on Hidden at (30, 40), then on Alternate", draws.size() == 2 && draws[0].Frame == 1
		&& draws[0].Target == &spy.Screen && draws[0].Pixel.X == 30 && draws[0].Pixel.Y == 40
		&& draws[1].Frame == 1 && draws[1].Target == nullptr && draws[0].Convert == palette.Get());
	Check("time: restarted with its delay", time->Timer.StartTime == Tick() && time->Timer.TimeLeft == 4);
	// Not due: nothing.
	spy.Clear();
	Now += 3 * 16;
	anim->Update(nullptr);
	Check("time: not due, nothing", spy.Count() == 0 && time->Stage == 1);
	Now += 16;
	anim->Update(nullptr);
	CheckIs("time: stage 2", time->Stage, 2);
	// Stage 3 wraps to 0.
	spy.Clear();
	Now += 4 * 16;
	anim->Update(nullptr);
	draws = spy.Draws();
	CheckIs("time: wrapped to stage 0", time->Stage, 0);
	Check("time: frame 0 drawn", draws.size() == 2 && draws[0].Frame == 0);
	delete anim;

	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
}

void TestPrintAnim()
{
	Pages pages;
	Pen pen;
	Now = 0x300000;
	ScorePrintClass * const print = new ScorePrintClass(u"AB", 50, 60, &pen, false);
	ScoreAnimClass * const anim = print;

	// Update 1 (due at once): the background under the line copied back,
	// 'A' typed as frame offset 0.
	ScorePrintClass::Printing = false;
	Check("print 1: not finished", !anim->Update(nullptr));
	Check("print 1: Printing set", ScorePrintClass::Printing);
	Check("print 1: restarted with 2", print->Timer.StartTime == Tick() && print->Timer.TimeLeft == 2);
	Check("print 1: the line's background", pages.Hidden.Calls.size() == 1 && pages.Hidden.Calls[0].What == 'c'
		&& pages.Hidden.Calls[0].Source == &pages.Alternate
		&& Same(pages.Hidden.Calls[0].To, RectangleStruct{42, 60, 22, 12})
		&& Same(pages.Hidden.Calls[0].From, RectangleStruct{42, 60, 22, 12}) && pages.Hidden.Calls[0].Value == 2);
	std::vector<Printed> drawn = pen.Only('d');
	Check("print 1: A at offset 0 on Hidden", drawn.size() == 1 && drawn[0].Text == u"A" && drawn[0].Target == &pages.Hidden
		&& drawn[0].X == 50 && drawn[0].Y == 60 && drawn[0].Offset == 0 && drawn[0].Unused == 1);
	CheckIs("print 1: stage 1", print->Stage, 1);

	// Not due: Printing set again, nothing else.
	pen.Log.clear();
	pages.Hidden.Calls.clear();
	ScorePrintClass::Printing = false;
	anim->Update(nullptr);
	Check("print, not due: Printing only", ScorePrintClass::Printing && pen.Log.empty() && pages.Hidden.Calls.empty());

	// Update 2: 'A' at 1, 'B' at 0, the pen moved by the width and one.
	Now += 2 * 16;
	pen.Log.clear();
	anim->Update(nullptr);
	drawn = pen.Only('d');
	Check("print 2: A at 1, B at 0", drawn.size() == 2 && drawn[0].Offset == 1 && drawn[1].Text == u"B"
		&& drawn[1].Offset == 0 && drawn[1].X == 56);
	CheckIs("print 2: stage 2", print->Stage, 2);

	// Update 3: 'A' at 2 on both pages, 'B' at 1, the end reached: a pass.
	Now += 2 * 16;
	pen.Log.clear();
	anim->Update(nullptr);
	drawn = pen.Only('d');
	Check("print 3: A at 2 on Hidden and Alternate, B at 1", drawn.size() == 3 && drawn[0].Offset == 2
		&& drawn[0].Target == &pages.Hidden && drawn[1].Offset == 2 && drawn[1].Target == &pages.Alternate
		&& drawn[1].Unused == 0 && drawn[2].Text == u"B" && drawn[2].Offset == 1);
	Check("print 3: one pass, stage 3", print->Passes == 1 && print->Stage == 3);

	// Updates 4 and 5: past the end, passes 2 and 3; update 6 finishes.
	Now += 2 * 16;
	anim->Update(nullptr);
	Now += 2 * 16;
	Check("print 5: not finished yet", !anim->Update(nullptr));
	Check("print 5: three passes, stage 5", print->Passes == 3 && print->Stage == 5);
	Now += 2 * 16;
	pen.Log.clear();
	Check("print 6: finished", anim->Update(nullptr));
	Check("print 6: nothing drawn", pen.Log.empty());
	delete anim;

	// Plain: no background copy, every character at 2 on both pages; a
	// position below 8 clips the background to 0.
	pages.Hidden.Calls.clear();
	pen.Log.clear();
	ScorePrintClass plain(u"AB", 5, 60, &pen, true);
	plain.Stage = 1;
	plain.Update(nullptr);
	drawn = pen.Only('d');
	Check("plain: no copy", pages.Hidden.Calls.empty());
	Check("plain: A and B at 2 on both pages", drawn.size() == 4 && drawn[0].Offset == 2 && drawn[1].Offset == 2
		&& drawn[2].Offset == 2 && drawn[3].Offset == 2 && drawn[3].Target == &pages.Alternate);
	ScorePrintClass near(u"A", 5, 60, &pen, false);
	near.Update(nullptr);
	Check("near the edge: the background from 0", pages.Hidden.Calls.size() == 1
		&& Same(pages.Hidden.Calls[0].To, RectangleStruct{0, 60, 16, 12}));

	// The low byte of each character, sign-extended for the width.
	pen.Log.clear();
	WideChar const odd[] = {static_cast<WideChar>(0x141), static_cast<WideChar>(0xC1), 0};
	ScorePrintClass wide(odd, 0, 0, &pen, true);
	wide.Stage = 1;
	wide.Update(nullptr);
	std::vector<Printed> widths = pen.Only('w');
	drawn = pen.Only('d');
	Check("low bytes drawn", drawn.size() == 4 && drawn[0].Text == u"A" && drawn[2].Text[0] == 0xC1);
	Check("widths asked sign-extended", widths.size() == 2 && widths[0].Text[0] == 0x41 && widths[1].Text[0] == 0xFFC1);

	// A negative stage draws nothing and moves on.
	pen.Log.clear();
	ScorePrintClass early(u"AB", 50, 60, &pen, true);
	early.Stage = -1;
	early.Update(nullptr);
	Check("negative stage: nothing, stage 0", pen.Only('d').empty() && early.Stage == 0 && early.Passes == 0);
}

void TestAnimate()
{
	Pages pages;
	Page work;
	LegacyScoreClass score;
	score.Work = &work;
	std::vector<int> log;
	int gone = 0;
	ScoreAnimClass * made[4] = {
		new Probe(1, false, log, gone), new Probe(2, true, log, gone), new Probe(3, false, log, gone),
		new Probe(4, false, log, gone)};
	for (ScoreAnimClass * anim : made) {
		Check("added", score.Animations.AddItem(anim)); // 0x691160
	}
	CheckIs("list: four", score.Animations.Count, 4);
	CheckIs("list: grown by its increment", score.Animations.Capacity, 10);

	// The second finishes and goes; the third moves into its place and is
	// not updated in this round.
	ScorePrintClass::Printing = true;
	MSEngine::RedrawPending = false;
	score.Animate_Score_Objs();
	Check("round: 1, 2, 4", log == std::vector<int>{1, 2, 4});
	CheckIs("round: one gone", gone, 1);
	Check("round: 1, 3, 4 left", score.Animations.Count == 3 && score.Animations.Items[0] == made[0]
		&& score.Animations.Items[1] == made[2] && score.Animations.Items[2] == made[3]);
	Check("round: Printing cleared", !ScorePrintClass::Printing);
	Check("round: Work handed over", static_cast<Probe *>(made[0])->Seen == &work);
	Check("round: no redraw", pages.Hidden.Calls.empty());

	// A pending redraw: Hidden filled with 0 and Alternate copied over it.
	log.clear();
	MSEngine::RedrawPending = true;
	score.Animate_Score_Objs();
	Check("redraw: cleared", !MSEngine::RedrawPending);
	Check("redraw: fill 0, then Alternate whole", pages.Hidden.Calls.size() == 2 && pages.Hidden.Calls[0].What == 'z'
		&& pages.Hidden.Calls[0].Value == 0 && pages.Hidden.Calls[1].What == 'w'
		&& pages.Hidden.Calls[1].Source == &pages.Alternate && pages.Hidden.Calls[1].Value == 2);
	Check("redraw: all three updated", log == std::vector<int>{1, 3, 4});

	for (int i = 0; i < score.Animations.Count; ++i) {
		delete score.Animations.Items[i];
	}
	score.Animations.Count = 0;
}

void TestDelay()
{
	Pages pages;
	LegacyScoreClass score;
	score.X = 80;
	score.Y = 100;
	std::vector<int> log;
	int gone = 0;
	Probe * const probe = new Probe(1, false, log, gone);
	score.Animations.AddItem(probe);

	auto * const savedRect = Platform::ClientRectHandler;
	auto * const savedScreen = Platform::ClientToScreenHandler;
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 800, 600};
		return 1;
	};
	Platform::ClientToScreenHandler = [](void *, Point2D * point) {
		point->X += 100;
		point->Y += 50;
		return 1;
	};

	// Three ticks: three rounds, each showing the screen.
	Now = 0x400000;
	Sleeps = 0;
	score.Delay(3);
	CheckIs("delay 3: three rounds", static_cast<long long>(log.size()), 3);
	CheckIs("delay 3: three copies", static_cast<long long>(pages.Primary.Calls.size()), 3);
	if (!pages.Primary.Calls.empty()) {
		Call const & copy = pages.Primary.Calls[0];
		Check("delay: Hidden's 640 x 400 at (80, 100) to (180, 150)", copy.What == 'c' && copy.Source == &pages.Hidden
			&& Same(copy.To, RectangleStruct{180, 150, 640, 400}) && Same(copy.From, RectangleStruct{80, 100, 640, 400})
			&& copy.Value == 2);
	}
	Check("delay 3: a tick waited each round", Sleeps >= 3);

	// No more than one round for 0 or fewer.
	log.clear();
	score.Delay(0);
	CheckIs("delay 0: one round", static_cast<long long>(log.size()), 1);
	log.clear();
	score.Delay(-5);
	CheckIs("delay -5: one round", static_cast<long long>(log.size()), 1);

	// Out of focus: the animations paused, half-second sleeps until the
	// focus is back, then resumed.
	log.clear();
	DSurface::IsFocused = false;
	LongSleeps = 0;
	int naps = 0;
	OnLongSleep = [&]() {
		if (++naps == 2) {
			DSurface::IsFocused = true;
		}
	};
	score.Delay(1);
	OnLongSleep = nullptr;
	CheckIs("unfocused: two naps", LongSleeps, 2);
	Check("unfocused: paused and resumed once", probe->Paused == 1 && probe->Resumed == 1);
	Check("unfocused: the animation running again", probe->Timer.StartTime != -1);
	CheckIs("unfocused: one round", static_cast<long long>(log.size()), 1);

	Platform::ClientRectHandler = savedRect;
	Platform::ClientToScreenHandler = savedScreen;
	delete probe;
	score.Animations.Count = 0;
}

void TestBarGraph()
{
	Pages pages;
	Page work;
	Pen pen;
	LegacyScoreClass score;
	score.X = 10;
	score.Y = 20;
	score.Work = &work;
	score.Font = &pen;
	Now = 0x500000;

	// 3 and 1: the larger below 20, 5 rows a unit: 15 and 5 rows, standing
	// on 264, at 110 and 242.
	score.Draw_Bar_Graph(3, 1, 100);
	Check("bars: six stripes", work.Calls.size() == 6);
	if (work.Calls.size() == 6) {
		Check("first stripes", Same(work.Calls[0].To, RectangleStruct{110, 249, 4, 15}) && work.Calls[0].Value == 25
			&& Same(work.Calls[1].To, RectangleStruct{114, 249, 7, 15}) && work.Calls[1].Value == 50
			&& Same(work.Calls[2].To, RectangleStruct{121, 249, 4, 15}) && work.Calls[2].Value == 25
			&& work.Calls[0].Color.R == 0xFD && work.Calls[0].Color.G == 0xB5 && work.Calls[0].Color.B == 0x1C);
		Check("second stripes", Same(work.Calls[3].To, RectangleStruct{242, 259, 4, 5}) && work.Calls[3].Value == 25
			&& Same(work.Calls[4].To, RectangleStruct{246, 259, 7, 5}) && work.Calls[4].Value == 50
			&& Same(work.Calls[5].To, RectangleStruct{253, 259, 4, 5}) && work.Calls[5].Value == 25
			&& work.Calls[3].Color.R == 0xFA && work.Calls[3].Color.G == 0x1C && work.Calls[3].Color.B == 0x1C);
	}
	// Eight rounds (rows 1 to 15 by 2) and the 20 ticks at the end.
	CheckIs("rounds shown", static_cast<long long>(pages.Primary.Calls.size()), 8 + 20);
	std::vector<Printed> prints = pen.Only('p');
	CheckIs("prints", static_cast<long long>(prints.size()), 8 * 2 + 4);
	if (prints.size() == 20) {
		// The first bar counts 3 * rows / 15: 0 0 1 1 1 2 2 3, above the
		// growing bar (row 263 less 2 a round, less the font's 12).
		char16_t const firsts[8] = {u'0', u'0', u'1', u'1', u'1', u'2', u'2', u'3'};
		bool countsOk = true;
		for (int round = 0; round < 8; ++round) {
			Printed const & first = prints[round * 2];
			countsOk = countsOk && first.Text == std::u16string(1, firsts[round]) && first.X == 110
				&& first.Y == 263 - 2 * round - 12 && first.Offset == 2 && first.Target == &pages.Hidden;
		}
		Check("first bar: counting up", countsOk);
		// The second grows for 3 rounds (rows 1, 3, 5: 0 each), then
		// shows 1 on its top.
		Check("second bar: 0 while it grows", prints[1].Text == u"0" && prints[1].X == 242 && prints[1].Y == 251
			&& prints[5].Text == u"0" && prints[5].Y == 247);
		Check("second bar: then 1 on its top", prints[7].Text == u"1" && prints[7].Y == 247 && prints[15].Text == u"1");
		Check("end: the counts on Hidden then Alternate", prints[16].Text == u"3" && prints[16].Target == &pages.Hidden
			&& prints[16].Y == 237 && prints[17].Target == &pages.Alternate && prints[17].Y == 237
			&& prints[18].Text == u"1" && prints[18].X == 242 && prints[18].Y == 247
			&& prints[19].Target == &pages.Alternate);
	}
	// Hidden: round 1 grows each bar one row from Work; round 2 first
	// copies the last labels away from Alternate.
	std::vector<Call> const & hidden = pages.Hidden.Calls;
	Check("round 1: one row of each bar", hidden.size() > 2 && Same(hidden[0].To, RectangleStruct{110, 263, 15, 1})
		&& hidden[0].Source == &work && Same(hidden[1].To, RectangleStruct{242, 263, 15, 1}) && hidden[1].Source == &work);
	Check("round 2: the first label away, then three rows", hidden.size() > 5
		&& Same(hidden[2].To, RectangleStruct{110, 251, 6, 12}) && hidden[2].Source == &pages.Alternate
		&& Same(hidden[3].To, RectangleStruct{110, 261, 15, 3}) && hidden[3].Source == &work
		&& Same(hidden[4].To, RectangleStruct{242, 251, 6, 12}) && Same(hidden[5].To, RectangleStruct{242, 261, 15, 3}));
	// Round 4 (rows 7): the first label away, seven rows of the first bar,
	// the second label away and no row for the second bar (done); round 5
	// starts with the first label again.
	Check("round 4: the second bar done", hidden.size() > 13 && Same(hidden[10].To, RectangleStruct{110, 247, 6, 12})
		&& Same(hidden[11].To, RectangleStruct{110, 257, 15, 7}) && Same(hidden[12].To, RectangleStruct{242, 247, 6, 12})
		&& Same(hidden[13].To, RectangleStruct{110, 245, 6, 12}));
	// The end: the bars on Alternate.
	std::vector<Call> const & alternate = pages.Alternate.Calls;
	Check("end: both bars on Alternate", alternate.size() == 2 && Same(alternate[0].To, RectangleStruct{110, 249, 15, 15})
		&& alternate[0].Source == &work && Same(alternate[1].To, RectangleStruct{242, 259, 15, 5}));

	// 280 and 70: 140 and 35 rows; 70 rounds; the counts end at 280 and 70.
	work.Calls.clear();
	pages.Primary.Calls.clear();
	pen.Log.clear();
	score.Draw_Bar_Graph(280, 70, 0);
	Check("large: 140 and 35 rows", work.Calls.size() == 6 && Same(work.Calls[0].To, RectangleStruct{10, 124, 4, 140})
		&& Same(work.Calls[3].To, RectangleStruct{142, 229, 4, 35}));
	CheckIs("large: rounds", static_cast<long long>(pages.Primary.Calls.size()), 70 + 20);
	prints = pen.Only('p');
	Check("large: the first count after round 1 is 280 / 140, 2", prints.size() > 2 && prints[0].Text == u"2");
	Check("large: ends 280 and 70", prints.size() >= 4 && prints[prints.size() - 4].Text == u"280"
		&& prints[prints.size() - 2].Text == u"70");

	// Nothing to count: no rounds, bars of no height, "0" twice each.
	work.Calls.clear();
	pages.Primary.Calls.clear();
	pen.Log.clear();
	score.Draw_Bar_Graph(0, 0, 0);
	prints = pen.Only('p');
	CheckIs("zero: the 20 ticks only", static_cast<long long>(pages.Primary.Calls.size()), 20);
	Check("zero: four zeros", prints.size() == 4 && prints[0].Text == u"0" && prints[0].Y == 264 - 12);
}

} // namespace

int main()
{
	auto * const savedClock = TimeGetTimeHandler;
	auto * const savedSleep = Platform::SleepHandler;
	TimeGetTimeHandler = Clock;
	Platform::SleepHandler = Sleep;

	TestFonts();
	TestSounds();
	TestAnimBase();
	TestTimeAnim();
	TestPrintAnim();
	TestAnimate();
	TestDelay();
	TestBarGraph();

	TimeGetTimeHandler = savedClock;
	Platform::SleepHandler = savedSleep;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
