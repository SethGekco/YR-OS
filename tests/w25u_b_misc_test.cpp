// Wave 25b, upper range, fork B: the small functions of 0x630000-0x6BFFFF
// that nothing calls by address: the power bar's in-line pieces, RadBeam's
// accessors and line, RefCountPtr's two constructors, the file line
// reader, the old linear congruential RandomClass, PKStraw's key lengths,
// SavegameInformation's accessors and the two lone rets. Expected values by
// hand from the disassembly: the LCG's values were stepped by hand (seed
// * 0x41C64E6D + 0x3039, bits 10 to 24: 12, 30469, 16649, 6471 from seed
// 0); the power bar's split at scale 51 (excess 10, surplus 20, drain 21)
// is the one tests/w15g_power_test.cpp pins; the table root of 250000 is
// 500 (tests/w19u_radbeam_test.cpp); the screen points of a line's ends go
// through the converted TacticalClass::CoordsToClient (pinned by its own
// tests), HeightToPixelFactor 1.0 making AdjustForZ of a small height the
// height itself.
// VERIFIES 0x63F810
// VERIFIES 0x63F8F0
// VERIFIES 0x63F940
// VERIFIES 0x63FDC0
// VERIFIES 0x63FE30
// VERIFIES 0x659560
// VERIFIES 0x659570
// VERIFIES 0x659580
// VERIFIES 0x659590
// VERIFIES 0x6599C0
// VERIFIES 0x65D440
// VERIFIES 0x65D4B0
// VERIFIES 0x65D510
// VERIFIES 0x65D5B0
// VERIFIES 0x65C630
// VERIFIES 0x65C640
// VERIFIES 0x65C660
// VERIFIES 0x633300
// VERIFIES 0x633330
// VERIFIES 0x681070
// VERIFIES 0x681150
// VERIFIES 0x681180
// VERIFIES 0x681190
// VERIFIES 0x6811B0
// VERIFIES 0x6811F0
// VERIFIES 0x681220
// VERIFIES 0x681260
// VERIFIES 0x6812A0
// VERIFIES 0x67FDC0
// VERIFIES 0x697B60
// VERIFIES 0x633B20
// VERIFIES 0x660950
// VERIFIES 0x660A10
// VERIFIES 0x660AD0
// VERIFIES 0x660AE0
// VERIFIES 0x660AF0
// VERIFIES 0x6B0260
// VERIFIES 0x653750
// VERIFIES 0x65FB70
// VERIFIES 0x65FD00
// VERIFIES 0x6615D0
// VERIFIES 0x661640
// VERIFIES 0x632CB0
// VERIFIES 0x632D60
// VERIFIES 0x632F30
// VERIFIES 0x632F60
// VERIFIES 0x65C910
// VERIFIES 0x661700
// VERIFIES 0x661730
// VERIFIES 0x661750
// VERIFIES 0x661960
// VERIFIES 0x661A60
// VERIFIES 0x661B70
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "file/ramfileclass.h"
#include "graphics/surface.h"
#include "graphics/voxelcachepool.h"
#include "planning/planningtokenclass.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "radbeam/radbeam.h"
#include "runtime/pkey.h"
#include "runtime/pkpipe.h"
#include "runtime/pkstraw.h"
#include "runtime/randomclass.h"
#include "runtime/randomstraw.h"
#include "runtime/readline.h"
#include "runtime/refcountptr.h"
#include "runtime/systemtimer.h"
#include "scenario/savegameinformation.h"
#include "session/sessionclass.h"
#include "rules/rulesclass.h"
#include "sidebar/sidebarclass.h"
#include "spawn/slavemanagerclass.h"
#include "tactical/tacticalclass.h"

#include <climits>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

// Check, CheckIs and failures are the wave 10a world's (w10a_world.h).

// ---- PowerClass ------------------------------------------------------------

// The player's two buildings: power 300 and drain 100 (scale 51 of 101).
struct Plant
{
	Plant()
	{
		Generator.Power = 300;
		Consumer.Drain = 100;
		First.Type = &Generator;
		Second.Type = &Consumer;
		Items[0] = &First;
		Items[1] = &Second;
	}
	~Plant()
	{
		Retire(First);
		Retire(Second);
	}
	BuildingTypeClass Generator;
	BuildingTypeClass Consumer;
	FakeBuilding First;
	FakeBuilding Second;
	BuildingClass * Items[2];
};

void SetRuns(PowerClass & power, int excess, int surplus, int drain)
{
	power.unknown_152C = excess;
	power.unknown_1530 = surplus;
	power.unknown_1534 = drain;
}

bool Runs(PowerClass const & power, int excess, int surplus, int drain)
{
	return power.unknown_152C == excess && power.unknown_1530 == surplus && power.unknown_1534 == drain;
}

void TestPower(HouseClass & player)
{
	PowerClass & power = PowerClass::Instance;
	int const savedStrip = SidebarClass::StripHeight;
	int const saved152C = power.unknown_152C;
	int const saved1530 = power.unknown_1530;
	int const saved1534 = power.unknown_1534;
	int const saved151C = power.unknown_151C;
	CDTimerClass const savedTimer = power.unknown_timer_1510;

	// The height: (StripHeight + 3) / 3, toward zero.
	SidebarClass::StripHeight = 300;
	CheckIs("bar height: 303 / 3", PowerClass::BarHeight(), 101);
	SidebarClass::StripHeight = 31;
	CheckIs("bar height: 34 / 3", PowerClass::BarHeight(), 11);
	SidebarClass::StripHeight = -10;
	CheckIs("bar height: -7 / 3 toward zero", PowerClass::BarHeight(), -2);

	SidebarClass::StripHeight = 300;
	Plant plant;
	LentArray<BuildingClass *> lent(player.Buildings, plant.Items, 2);
	player.PowerOutput = 250;
	player.PowerDrain = 100;
	CheckIs("power: the scale the tests rest on", power.BarScale(), 51);

	// The step delay: the runs' sum (at most the scale) / scale * 5.
	SetRuns(power, 10, 20, 21);
	CheckIs("delay: the whole scale", power.StepDelay(), 5);
	SetRuns(power, 30, 20, 21);
	CheckIs("delay: held to the scale", power.StepDelay(), 5);
	SetRuns(power, 5, 10, 10);
	CheckIs("delay: 25 / 51 * 5 = 2.45", power.StepDelay(), 2);
	SetRuns(power, 0, 0, 0);
	CheckIs("delay: no runs", power.StepDelay(), 0);

	// Shrinking: excess first, then drain, then surplus; one step only.
	SetRuns(power, 12, 22, 25);
	power.ShrinkLongRun();
	Check("shrink: the excess first", Runs(power, 11, 22, 25));
	SetRuns(power, 10, 22, 25);
	power.ShrinkLongRun();
	Check("shrink: then the drain", Runs(power, 10, 22, 24));
	SetRuns(power, 10, 22, 21);
	power.ShrinkLongRun();
	Check("shrink: then the surplus", Runs(power, 10, 21, 21));
	SetRuns(power, 9, 19, 20);
	power.ShrinkLongRun();
	Check("shrink: none above its share", Runs(power, 9, 19, 20));

	// Growing: drain first, then excess, then surplus.
	SetRuns(power, 8, 18, 19);
	power.GrowShortRun();
	Check("grow: the drain first", Runs(power, 8, 18, 20));
	SetRuns(power, 8, 18, 21);
	power.GrowShortRun();
	Check("grow: then the excess", Runs(power, 9, 18, 21));
	SetRuns(power, 10, 18, 21);
	power.GrowShortRun();
	Check("grow: then the surplus", Runs(power, 10, 19, 21));
	SetRuns(power, 11, 21, 22);
	power.GrowShortRun();
	Check("grow: none below its share", Runs(power, 11, 21, 22));

	// The blink: 10 blinks, the blink timer on the system clock for 3.
	power.unknown_151C = 0;
	power.unknown_timer_1510.StartTime = -1;
	power.unknown_timer_1510.Clock = 7;
	power.unknown_timer_1510.TimeLeft = 99;
	unsigned const before = SystemTimer::GetTime();
	power.StartBlink();
	unsigned const after = SystemTimer::GetTime();
	CheckIs("blink: 10 blinks", power.unknown_151C, 10);
	CheckIs("blink: 3 ticks", power.unknown_timer_1510.TimeLeft, 3);
	CheckIs("blink: the clock word", power.unknown_timer_1510.Clock, 0);
	unsigned const start = static_cast<unsigned>(power.unknown_timer_1510.StartTime);
	Check("blink: started on the system clock", start - before <= after - before);

	power.unknown_152C = saved152C;
	power.unknown_1530 = saved1530;
	power.unknown_1534 = saved1534;
	power.unknown_151C = saved151C;
	power.unknown_timer_1510 = savedTimer;
	SidebarClass::StripHeight = savedStrip;
}

// ---- RadBeam -----------------------------------------------------------------

struct Line
{
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	unsigned Color;
	unsigned StartDepth;
	unsigned EndDepth;
	bool WriteDepth;
};

// A surface that keeps every line asked of it.
struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startDepth, unsigned endDepth, bool writeDepth) override
	{
		Lines.push_back(Line{clip, *start, *end, color, startDepth, endDepth, writeDepth});
		return true;
	}
	std::vector<Line> Lines;
};

Point2D Screen(CoordStruct const & coords)
{
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

void TestRadBeam()
{
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{-100, -100};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 1.0;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	LineRecorder canvas;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &canvas;

	RadBeam beam(RadBeamType::RadBeam);
	Check("beam: drawing from the start", beam.IsDrawing());
	beam.StopDrawing();
	Check("beam: stopped", !beam.IsDrawing() && !beam.unknown_9);
	beam.SetStep(-7);
	Check("beam: the step as a double", beam.unknown_18 == -7.0);

	// The measure: the line and its table root.
	beam.SourceLocation = CoordStruct{10, 20, 30};
	beam.TargetLocation = CoordStruct{310, 420, 30};
	beam.MeasureBeam();
	Check("measure: the line", beam.unknown_5C == 300 && beam.unknown_60 == 400 && beam.unknown_64 == 0);
	Check("measure: its length", beam.unknown_68 == 500.0);

	// A line on the screen: the colour sign-extended, the depths from the
	// Z adjustment and the ends' heights.
	beam.unknown_C = 50;
	CoordStruct const from{0, 0, 10};
	CoordStruct const to{90, 0, 20};
	beam.DrawLine(&from, &to, static_cast<short>(-2));
	CheckIs("line: drawn once", static_cast<long long>(canvas.Lines.size()), 1);
	if (canvas.Lines.size() == 1) {
		Line const & line = canvas.Lines[0];
		Point2D const start = Screen(from);
		Point2D const end = Screen(to);
		Check("line: the view's rectangle", line.Clip == &DSurface::ViewBounds);
		Check("line: the ends", line.Start == start && line.End == end);
		CheckIs("line: the colour sign-extended", line.Color, 0xFFFFFFFEu);
		CheckIs("line: the near depth 50 - 10 - 2", static_cast<int>(line.StartDepth), 38);
		CheckIs("line: the far depth -2 - 20", static_cast<int>(line.EndDepth), -22);
		Check("line: no depth written", !line.WriteDepth);
	}
	// Both ends far right of the view: clipped away, nothing drawn.
	CoordStruct const farFrom{256 * 100, 0, 0};
	CoordStruct const farTo{256 * 100 + 90, 0, 0};
	Check("line: the far ends right of the view", Screen(farFrom).X >= 640 && Screen(farTo).X >= 640);
	beam.DrawLine(&farFrom, &farTo, 5);
	CheckIs("line: clipped away", static_cast<long long>(canvas.Lines.size()), 1);

	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedView;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
}

// ---- RefCountPtr ---------------------------------------------------------------

class Counted : public RefCounted
{
public:
	void Release() override
	{
		--RefCount;
		++Releases;
	}
	int Releases = 0;
};

void TestRefCountPtr()
{
	Counted a;
	{
		RefCountPtr p(&a);
		Check("ptr: holds the object", p.Pointer == &a && a.RefCount == 1);
		{
			RefCountPtr q(p);
			Check("copy: holds it too", q.Pointer == &a && a.RefCount == 2 && a.Releases == 0);
		}
		Check("copy: released at its end", a.RefCount == 1 && a.Releases == 1);
		RefCountPtr none(static_cast<RefCounted *>(nullptr));
		Check("ptr: null held", none.Pointer == nullptr);
		RefCountPtr noneCopy(none);
		Check("copy: null held", noneCopy.Pointer == nullptr);
	}
	Check("ptr: released at its end", a.RefCount == 0 && a.Releases == 2);
}

// ---- Read_Line(FileClass &) ------------------------------------------------------

void TestReadLine()
{
	char text[] = "ab\r\ncdef\nlast";
	char line[8];
	bool eof = false;
	{
		// A closed file: the straw opens it and closes it again, so each
		// read starts at the top.
		RAMFileClass file(text, static_cast<int>(std::strlen(text)));
		CheckIs("line: the first", Read_Line(file, line, sizeof(line), eof), 2);
		Check("line: ab, no end", std::strcmp(line, "ab") == 0 && !eof);
		Check("line: the file closed again", !file.IsOpen);
		CheckIs("line: the first again", Read_Line(file, line, sizeof(line), eof), 2);
		Check("line: ab again", std::strcmp(line, "ab") == 0);
	}
	{
		// An open file: read on from where it is, and left open.
		RAMFileClass file(text, static_cast<int>(std::strlen(text)));
		file.Open(FileAccessMode::Read);
		Read_Line(file, line, sizeof(line), eof);
		CheckIs("open: the second", Read_Line(file, line, sizeof(line), eof), 4);
		Check("open: cdef", std::strcmp(line, "cdef") == 0 && !eof && file.IsOpen);
		// Back to the top: cdef cut to two in a buffer of 3, the rest of
		// its line read and dropped.
		file.Seek(0, FileSeekMode::Set);
		Read_Line(file, line, sizeof(line), eof);
		CheckIs("open: cut to the buffer", Read_Line(file, line, 3, eof), 2);
		Check("open: cd", std::strcmp(line, "cd") == 0 && !eof);
		CheckIs("open: the last", Read_Line(file, line, sizeof(line), eof), 4);
		Check("open: last, the end", std::strcmp(line, "last") == 0 && eof);
		eof = false;
		CheckIs("open: nothing for no length", Read_Line(file, line, 0, eof), 0);
		CheckIs("open: nothing for no buffer", Read_Line(file, nullptr, 8, eof), 0);
		Check("open: no end flagged", !eof);
		file.Close();
	}
}

// ---- RandomClass -----------------------------------------------------------------

void TestRandomClass()
{
	RandomClass random(0);
	CheckIs("lcg: the seed", random.Seed, 0);
	CheckIs("lcg: the first", random(), 12);
	CheckIs("lcg: the second", random(), 30469);
	CheckIs("lcg: the third", random(), 16649);
	CheckIs("lcg: the fourth", random(), 6471);
	CheckIs("lcg: the seed after four", random.Seed, 0xD6651C2Cu);

	RandomClass ranged(0);
	CheckIs("range: equal, no step", ranged(5, 5), 5);
	CheckIs("range: equal left the seed", ranged.Seed, 0);
	// 10..3 swapped: magnitude 7, mask 7; 12 & 7 = 4, plus 3.
	CheckIs("range: swapped", ranged(10, 3), 7);
	CheckIs("range: one step", ranged.Seed, 0x3039u);

	// 0..100 from seed 1: magnitude 100, mask 127; 31 at once.
	RandomClass hundred(1);
	CheckIs("range: 0..100", hundred(0, 100), 31);
	CheckIs("range: 0..100 one step", hundred.Seed, 0x41C67EA6u);

	// 0..0x10000: bits 0 to 14 clear, mask 1; 12 & 1 = 0.
	RandomClass wide(0);
	CheckIs("range: past 0x7FFF, the low bit only", wide(0, 0x10000), 0);
	// 0..INT_MAX: magnitude + 1 wraps to INT_MIN, not above it: answered at
	// once without a step.
	RandomClass widest(0);
	CheckIs("range: INT_MAX wraps", widest(0, INT_MAX), INT_MIN);
	CheckIs("range: INT_MAX no step", widest.Seed, 0);

	// HashRandom's range, against a twin's numbers (Next is pinned by its
	// own tests): the low bits up to the magnitude's top bit, retried past
	// the magnitude.
	HashRandom hash(0x1234, 5);
	HashRandom twin(0x1234, 5);
	CheckIs("hash range: equal", hash.Ranged(9, 9), 9);
	CheckIs("hash range: equal, no step", hash.Index, 5);
	int expected = 0;
	do {
		expected = static_cast<int>(twin.Next() & 127u);
	} while (expected > 100);
	CheckIs("hash range: 0..100 swapped", hash.Ranged(100, 0), expected);
	Check("hash range: the twin's steps", hash.Index == twin.Index);
	int const fromSeven = static_cast<int>(twin.Next() & 7u) + 3;
	CheckIs("hash range: 3..10", hash.Ranged(3, 10), fromSeven);
	unsigned const index = hash.Index;
	CheckIs("hash range: 0..INT_MAX wraps", hash.Ranged(0, INT_MAX), INT_MIN);
	Check("hash range: 0..INT_MAX no step", hash.Index == index);
	unsigned big = 0;
	do {
		big = twin.Next() & 0x7FFFFFFFu; // bit 30 the top: 31 bits
	} while (big > 0x40000000u);
	CheckIs("hash range: 0..0x40000000", hash.Ranged(0, 0x40000000), static_cast<long long>(big));
	Check("hash range: the twin's steps again", hash.Index == twin.Index);
}

// ---- PKStraw ---------------------------------------------------------------------

void TestPKStraw()
{
	PKStraw straw(PKStraw::Decipher, nullptr);
	CheckIs("pk: no key, no cipher length", straw.EncryptedKeyLength(), 0);
	CheckIs("pk: no key, no plain length", straw.PlainKeyLength(), 0);
	PKey key;
	key.BitPrecision = 0x41; // 8 plain bytes a block
	straw.Key(&key);
	CheckIs("pk: 7 blocks of 9", straw.EncryptedKeyLength(), 63);
	CheckIs("pk: 7 blocks of 8", straw.PlainKeyLength(), 56);
	key.BitPrecision = 0x200; // 63 plain bytes a block
	CheckIs("pk: 1 block of 64", straw.EncryptedKeyLength(), 64);
	CheckIs("pk: 1 block of 63", straw.PlainKeyLength(), 63);
	key.BitPrecision = 0x39; // (0x38) / 8 = 7
	CheckIs("pk: 8 blocks of 8", straw.EncryptedKeyLength(), 64);
	CheckIs("pk: 8 blocks of 7", straw.PlainKeyLength(), 56);

	// The pipe: made with no key, the exchange to come; Key sets it.
	PKPipe pipe(PKPipe::Decipher, nullptr);
	Check("pk pipe: made", pipe.IsGettingKey && pipe.CipherKey == nullptr && pipe.Control == 1
		&& pipe.Counter == 0 && pipe.BytesLeft == 0 && pipe.Rand == nullptr);
	CheckIs("pk pipe: no key, no cipher length", pipe.EncryptedKeyLength(), 0);
	CheckIs("pk pipe: no key, no plain length", pipe.PlainKeyLength(), 0);
	pipe.Key(nullptr);
	Check("pk pipe: no key ends the exchange", !pipe.IsGettingKey && pipe.CipherKey == nullptr);
	key.BitPrecision = 0x41;
	pipe.Key(&key);
	Check("pk pipe: a key, deciphering: a whole ciphered key expected", pipe.IsGettingKey
		&& pipe.CipherKey == &key && pipe.Counter == 63 && pipe.BytesLeft == 63);
	CheckIs("pk pipe: 7 blocks of 9", pipe.EncryptedKeyLength(), 63);
	CheckIs("pk pipe: 7 blocks of 8", pipe.PlainKeyLength(), 56);
	PKPipe enciphering(PKPipe::Encipher, nullptr);
	enciphering.Key(&key);
	Check("pk pipe: enciphering, the counts left", enciphering.IsGettingKey && enciphering.Counter == 0
		&& enciphering.BytesLeft == 0);
}

// ---- SavegameInformation and the lone rets -----------------------------------------

void TestSavegameInformation()
{
	SavegameInformation info;
	info.SetVersion(7);
	CheckIs("info: the version", info.GetVersion(), 7);
	info.SetUnknown190("mission");
	Check("info: the 0x190 text", info.GetUnknown190() == info.unknown_190
		&& std::strcmp(info.GetUnknown190(), "mission") == 0);
	info.SetPlayerName("Tanya");
	Check("info: the player", info.GetPlayerName() == info.PlayerName
		&& std::strcmp(info.GetPlayerName(), "Tanya") == 0);
	info.SetExecutableName("gamemd.exe");
	Check("info: the executable", info.GetExecutableName() == info.ExecutableName
		&& std::strcmp(info.GetExecutableName(), "gamemd.exe") == 0);
	unsigned const startIn[2] = {1, 2};
	unsigned const playIn[2] = {3, 4};
	unsigned const lastIn[2] = {5, 6};
	info.SetStartTime(startIn);
	info.SetPlayTime(playIn);
	info.SetLastSaveTime(lastIn);
	unsigned out[2] = {0, 0};
	info.GetStartTime(out);
	Check("info: the start time", out[0] == 1 && out[1] == 2);
	info.GetPlayTime(out);
	Check("info: the play time", out[0] == 3 && out[1] == 4);
	info.GetLastSaveTime(out);
	Check("info: the last save time", out[0] == 5 && out[1] == 6);

	// The lone rets: nothing to see but that they return.
	SavegameInformation::DoNothing();
	SessionClass::DoNothing();
	RadarClass::DoNothing(1, 2);
	Check("info: unchanged by the lone ret", info.GetVersion() == 7);
}

// ---- The gap rows' code ------------------------------------------------------------

void TestGapCode()
{
	PlanningBranchClass branch;
	branch.MemberCount = 6;
	branch.ClearMemberCount();
	CheckIs("branch: the count cleared (0x633B20)", branch.MemberCount, 0);
	CheckIs("branch: the pixel left alone", branch.unknown_74, -1);
}

// ---- RadarEventClass's kind accessors --------------------------------------------

void TestRadarEventKinds()
{
	// The accessors read only Type: an event's bare storage with that field
	// set stands in for an event (the constructor needs the radar).
	alignas(RadarEventClass) unsigned char storage[sizeof(RadarEventClass)] = {};
	RadarEventClass * const event = reinterpret_cast<RadarEventClass *>(storage);
	auto colour = [event](int type, bool bright) {
		event->Type = type;
		ColorStruct color{1, 2, 3};
		ColorStruct * const answer = bright ? event->GetBrightColor(&color) : event->GetDimColor(&color);
		return answer == &color ? (color.R << 16) | (color.G << 8) | color.B : -1;
	};
	CheckIs("kind colour: 0 magenta", colour(0, true), 0xFF00FF);
	CheckIs("kind colour: 4 magenta", colour(4, true), 0xFF00FF);
	CheckIs("kind colour: 2 yellow", colour(2, true), 0xFFFF00);
	CheckIs("kind colour: 12 yellow", colour(12, true), 0xFFFF00);
	CheckIs("kind colour: 5 cyan", colour(5, true), 0x00FFFF);
	CheckIs("kind colour: 7 black", colour(7, true), 0);
	CheckIs("kind colour: 13 black", colour(13, true), 0);
	CheckIs("kind colour: -1 black (unsigned)", colour(-1, true), 0);
	CheckIs("dim colour: 3", colour(3, false), 0x800080);
	CheckIs("dim colour: 11", colour(11, false), 0x808000);
	CheckIs("dim colour: 5", colour(5, false), 0x008080);
	CheckIs("dim colour: 10 black", colour(10, false), 0);
	event->Type = 3;
	Check("kind 3: 200, 600, 8", event->GetVisibilityDuration() == 200 && event->GetDuration() == 600
		&& event->GetMinDistance() == 8);
	event->Type = 9;
	Check("kind 9: 0, 400, 5", event->GetVisibilityDuration() == 0 && event->GetDuration() == 400
		&& event->GetMinDistance() == 5);
	Check("kind: 0, 3 and 15 suppress near, 1, 9 and 13 do not", RadarEventClass::SuppressesNear(0)
		&& RadarEventClass::SuppressesNear(3) && RadarEventClass::SuppressesNear(15)
		&& !RadarEventClass::SuppressesNear(1) && !RadarEventClass::SuppressesNear(9)
		&& !RadarEventClass::SuppressesNear(13));

	// Remove: found and taken out, the rest moved down; an event not in
	// the list leaves it alone. The array is lent (the events are bare
	// storage, never freed).
	DynamicVectorClass<RadarEventClass *> & array = RadarEventClass::Array;
	RadarEventClass ** const savedItems = array.Items;
	int const savedCount = array.Count;
	int const savedCapacity = array.Capacity;
	bool const savedAllocated = array.IsAllocated;
	alignas(RadarEventClass) unsigned char more[3][sizeof(RadarEventClass)] = {};
	RadarEventClass * const a = reinterpret_cast<RadarEventClass *>(more[0]);
	RadarEventClass * const b = reinterpret_cast<RadarEventClass *>(more[1]);
	RadarEventClass * const c = reinterpret_cast<RadarEventClass *>(more[2]);
	RadarEventClass * items[3] = {a, b, c};
	array.Items = items;
	array.Count = 3;
	array.Capacity = 3;
	array.IsAllocated = false;
	RadarEventClass::Remove(b);
	Check("remove: the middle one out", array.Count == 2 && items[0] == a && items[1] == c && items[2] == c);
	RadarEventClass::Remove(event);
	Check("remove: one not listed, nothing", array.Count == 2 && items[0] == a && items[1] == c);
	RadarEventClass::Remove(c);
	Check("remove: the last one out", array.Count == 1 && items[0] == a);
	array.Items = savedItems;
	array.Count = savedCount;
	array.Capacity = savedCapacity;
	array.IsAllocated = savedAllocated;
}

// ---- SlaveManagerClass::IsOreNear --------------------------------------------------

// An owner whose ore scan answers Ore and keeps what it was asked.
class OreScanner : public FakeBuilding
{
public:
	~OreScanner() { Retire(*this); }
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		++Scans;
		Range = range;
		Flag = unknown;
		*result = Ore;
		return result;
	}
	CellStruct Ore{};
	mutable int Scans = 0;
	mutable int Range = -1;
	mutable int Flag = -1;
};

void TestIsOreNear()
{
	RulesClass & rules = *RulesClass::Instance;
	int const savedScan = rules.SlaveMinerShortScan;
	OreScanner owner;
	SlaveManagerClass manager;
	manager.Owner = &owner;
	rules.SlaveMinerShortScan = 1300; // 5 cells and a bit
	owner.Ore = CellStruct{12, 7};
	Check("ore near: a cell, true", manager.IsOreNear());
	Check("ore near: asked once, 5 cells, flag 0", owner.Scans == 1 && owner.Range == 5 && owner.Flag == 0);
	owner.Ore = CellStruct{0, 0};
	Check("ore near: the zero cell, false", !manager.IsOreNear());
	owner.Ore = CellStruct{0, 3};
	Check("ore near: only X zero, true", manager.IsOreNear());
	rules.SlaveMinerShortScan = -300; // toward zero: -1
	manager.IsOreNear();
	CheckIs("ore near: the range toward zero", owner.Range, -1);
	rules.SlaveMinerShortScan = savedScan;
	manager.Owner = nullptr;
}

// ---- ZeroRun's unpacking -------------------------------------------------------------

void TestZeroRun()
{
	unsigned char const packed[] = {5, 0, 3, 7, 0, 0, 9};
	unsigned char out[16];
	std::memset(out, 0xEE, sizeof(out));
	CheckIs("zero run: six bytes", ZeroRun::Decode(packed, out, 7), 6);
	unsigned char const wanted[] = {5, 0, 0, 0, 7, 9, 0xEE};
	Check("zero run: the bytes, a run of 0 writing none", std::memcmp(out, wanted, sizeof(wanted)) == 0);
	// A zero as the last counted byte reads its length one past the count.
	unsigned char const tail[] = {3, 0, 2};
	std::memset(out, 0xEE, sizeof(out));
	CheckIs("zero run: the length past the count read", ZeroRun::Decode(tail, out, 2), 3);
	Check("zero run: 3, 0, 0", out[0] == 3 && out[1] == 0 && out[2] == 0 && out[3] == 0xEE);
	CheckIs("zero run: nothing for no count", ZeroRun::Decode(packed, out, 0), 0);
	// A row: the length 9 (seven packed bytes and its two).
	unsigned char const line[] = {9, 0, 1, 0, 2, 4, 0, 1, 8};
	std::memset(out, 0xEE, sizeof(out));
	CheckIs("zero run line: six bytes", ZeroRun::DecodeLine(line, out), 6);
	unsigned char const lineWanted[] = {1, 0, 0, 4, 0, 8, 0xEE};
	Check("zero run line: the bytes", std::memcmp(out, lineWanted, sizeof(lineWanted)) == 0);
	// The packing undone: Encode's row back through DecodeLine.
	unsigned char const row[] = {0, 0, 0, 4, 4, 0, 6, 1};
	unsigned char row2[16] = {};
	int const length = ZeroRun::EncodeLine(row, row2, 7);
	std::memset(out, 0xEE, sizeof(out));
	CheckIs("zero run: a row packed and unpacked", ZeroRun::DecodeLine(row2, out), 7);
	Check("zero run: the same row", length > 2 && std::memcmp(out, row, 7) == 0);
}

// ---- RandomStraw's seeders --------------------------------------------------------

void TestRandomStraw()
{
	{
		RandomStraw straw;
		CheckIs("straw: 0x800 bits wanted", straw.Seed_Bits_Needed(), 0x800);
		straw.SeedBits = 0x7FF;
		CheckIs("straw: one wanted", straw.Seed_Bits_Needed(), 1);
		straw.SeedBits = 0x800;
		CheckIs("straw: none at 0x800", straw.Seed_Bits_Needed(), 0);
		straw.SeedBits = 0x900;
		CheckIs("straw: none past it", straw.Seed_Bits_Needed(), 0);
		straw.SeedBits = -5;
		CheckIs("straw: a negative count, signed", straw.Seed_Bits_Needed(), 0x805);

		straw.Current = 7;
		straw.Random[3].Seed = 9;
		straw.Random[31].Index = 4;
		straw.Reset();
		bool clear = straw.SeedBits == 0 && straw.Current == 0;
		for (HashRandom const & random : straw.Random) {
			clear = clear && random.Seed == 0 && random.Index == 0;
		}
		Check("straw: reset, all clear", clear);

		// -32767 (0x8001): bit 0 and bit 15 set, lowest first.
		straw.Seed_Short(static_cast<short>(-32767));
		Check("straw: a short's bits", straw.SeedBits == 16 && straw.Random[0].Seed == 0x8001u);
		straw.Reset();
		straw.Seed_Long(-2);
		Check("straw: a long's bits", straw.SeedBits == 32 && straw.Random[0].Seed == 0xFFFFFFFEu
			&& straw.Random[0].Index == 0);
	}
	// The scramble alone equals the one Seed_Bit makes at the 0x800th bit
	// (a zero bit, so the bytes are the same before it), the count left.
	RandomStraw bySeed;
	RandomStraw alone;
	for (int i = 0; i < 32; ++i) {
		bySeed.Random[i].Seed = alone.Random[i].Seed = 0x01010101u * static_cast<unsigned>(i + 1);
		bySeed.Random[i].Index = alone.Random[i].Index = static_cast<unsigned>(i * 77);
	}
	bySeed.SeedBits = 0x7FF;
	bySeed.Seed_Bit(0);
	alone.Scramble_Seed();
	bool same = alone.SeedBits == 0;
	bool changed = false;
	for (int i = 0; i < 32; ++i) {
		same = same && alone.Random[i].Seed == bySeed.Random[i].Seed && alone.Random[i].Index == bySeed.Random[i].Index;
		changed = changed || alone.Random[i].Seed != 0x01010101u * static_cast<unsigned>(i + 1);
	}
	Check("straw: the scramble alone, as the seeding's", same && changed && bySeed.SeedBits == 0x800);
}

} // namespace

int main()
{
	static World world;
	RulesToTheEnd();
	static HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	TestPower(player);
	HouseClass::CurrentPlayer = savedPlayer;

	TestRadBeam();
	TestRefCountPtr();
	TestReadLine();
	TestRandomClass();
	TestPKStraw();
	TestSavegameInformation();
	TestGapCode();
	TestRadarEventKinds();
	TestIsOreNear();
	TestZeroRun();
	TestRandomStraw();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
