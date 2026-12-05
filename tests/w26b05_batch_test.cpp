// Wave 26, batch B05: the score screen's number print and its animations'
// and fonts' constructors (0x68FB10, 0x6905B0 .. 0x690F30), the map
// transfer's timeout (0x693B50), the map's file name and tournament flag
// (0x69AD20, 0x69ADE0) and the session's chosen value and row and node
// lookups by name (0x69B740, 0x69BCC0, 0x69BD00). Expected values by hand
// from the disassembly.
// VERIFIES 0x68FB10
// VERIFIES 0x6905B0
// VERIFIES 0x690A10
// VERIFIES 0x690AE0
// VERIFIES 0x690BB0
// VERIFIES 0x690D10
// VERIFIES 0x690F20
// VERIFIES 0x690F30
// VERIFIES 0x693B50
// VERIFIES 0x69AD20
// VERIFIES 0x69ADE0
// VERIFIES 0x69B740
// VERIFIES 0x69BCC0
// VERIFIES 0x69BD00
#include "platform/time.h"
#include "score/legacyscore.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

unsigned Now = 0x1230;
unsigned Clock()
{
	return Now;
}

// A font that keeps what it prints: 7 a character wide, 12 high.
struct Pen : ScoreFontClass
{
	Pen() : ScoreFontClass(9, 12, nullptr, nullptr) {}
	int GetTextWidth(WideChar const * text) override { return 7 * static_cast<int>(std::u16string(text).size()); }
	void Print(Surface * surface, WideChar const * text, int x, int y, int frameOffset) override
	{
		Target = surface;
		Text = text;
		X = x;
		Y = y;
		Offset = frameOffset;
	}
	Surface * Target = nullptr;
	std::u16string Text;
	int X = 0;
	int Y = 0;
	int Offset = 0;
};

void TestScore()
{
	int const fonts = ScoreFontClass::InstanceCount;
	{
		Pen pen;
		Check("font: the four stored, counted in", pen.Width == 9 && pen.Height == 12 && pen.Shape == nullptr
			&& pen.Convert == nullptr && ScoreFontClass::InstanceCount == fonts + 1);

		LegacyScoreClass score;
		score.Font = &pen;
		Surface * const surface = reinterpret_cast<Surface *>(&pen);
		RectangleStruct const shown = score.Print_Number(surface, u"%d", 345, 1000, 50, 80);
		Check("number: below the limit", pen.Text == u"345" && pen.X == 50 && pen.Y == 68 && pen.Offset == 2
			&& pen.Target == surface && shown.X == 50 && shown.Y == 68 && shown.Width == 21 && shown.Height == 12);
		RectangleStruct const capped = score.Print_Number(nullptr, u"<%d>", 345, 99, 1, 2);
		Check("number: the limit", pen.Text == u"<99>" && capped.Width == 28 && capped.Y == -10);
		score.Print_Number(nullptr, u"%d", 7, 7, 0, 0);
		Check("number: equal to the limit", pen.Text == u"7");
	}
	Check("font: counted out", ScoreFontClass::InstanceCount == fonts);

	// The two shape fonts with loose shape files beside the test.
	{
		for (char const * const name : {"FULLFNT3.SHP", "BIGFONT.SHP"}) {
			std::FILE * const file = std::fopen(name, "wb");
			std::fputs(name[0] == 'F' ? "full" : "big!", file);
			std::fclose(file);
		}
		// MixFileClass::Retrieve finds the loose files here (the test's
		// directory), so the shapes are not read through CCFileClass and
		// the flag stays clear.
		ScoreFullFontClass full(nullptr);
		Check("full font: 11 by 21, found", full.Width == 11 && full.Height == 21 && full.Shape != nullptr
			&& !full.ShapeAllocated && full.Convert == nullptr);
		ScoreBigFontClass big(nullptr);
		Check("big font: 20 by 35, found", big.Width == 20 && big.Height == 35 && big.Shape != nullptr
			&& !big.ShapeAllocated);
		Check("shape fonts: counted in", ScoreFontClass::InstanceCount == fonts + 2);
	}

	TimeGetTimeHandler = Clock;
	Now = 0x4560;
	char const data = 0;
	ScoreAnimClass anim(3, 4, &data);
	Check("anim: stored, the timer due now", anim.XPos == 3 && anim.YPos == 4 && anim.Data == &data
		&& anim.Timer.StartTime == 0x456 && anim.Timer.TimeLeft == 0);
	ScoreTimeClass shape(5, 6, nullptr, 7, 8, nullptr);
	Check("shape anim: stored", shape.XPos == 5 && shape.YPos == 6 && shape.Stage == 0 && shape.Stages == 7
		&& shape.Delay == 8 && shape.Convert == nullptr && shape.Timer.StartTime == 0x456 && shape.Timer.TimeLeft == 0);
	ScorePrintClass print(u"abc", 9, 10, nullptr, true);
	Check("print anim: stored", print.XPos == 9 && print.YPos == 10 && print.Stage == 0 && print.Passes == 0
		&& print.Plain && print.Font == nullptr && print.Timer.StartTime == 0x456);
	TimeGetTimeHandler = nullptr;

	// Without a sound device the name is not kept: the destructor frees
	// nothing.
	auto * const sound = new ScoreSoundClass("BarGraph", 0);
	Check("sound: no name without a device", sound->Name == nullptr);
	delete sound;
}

void TestSession()
{
	Check("timeout: the internet", Transfer_Timeout(4) == 10800);
	Check("timeout: LAN", Transfer_Timeout(3) == 3600);
	Check("timeout: another", Transfer_Timeout(0) == 3600);

	MultiMission mission;
	char longName[0x200];
	std::memset(longName, 'a', sizeof(longName));
	longName[sizeof(longName) - 1] = '\0';
	mission.Set_Filename(longName);
	Check("file name: 259 characters", std::strlen(mission.FileName) == 0x103);
	mission.Set_Filename("MAP.MAP");
	Check("file name: a short one", std::strcmp(mission.FileName, "MAP.MAP") == 0);
	mission.Set_Filename(nullptr);
	Check("file name: none", std::strcmp(mission.FileName, "No File Name") == 0);
	mission.Set_Tournament(true);
	Check("tournament: set", mission.TournamentMap);
	mission.Set_Tournament(false);
	Check("tournament: cleared", !mission.TournamentMap);

	SessionClass & session = SessionClass::Instance;
	session.unknown_164 = 5;
	session.unknown_168 = -1;
	Check("chosen: the value", session.GetChosen_164() == 5);
	session.unknown_168 = -2;
	Check("chosen: hidden", session.GetChosen_164() == -2);
	session.unknown_164 = 0;
	session.unknown_168 = 0;

	// Eight rows with nodes ALPHA .. HOTEL; the array holds three of them
	// in another order.
	static NodeNameType nodes[8];
	char16_t const * const names[8] = {u"ALPHA", u"BRAVO", u"CHARLIE", u"DELTA", u"ECHO", u"FOXTROT", u"GOLF",
		u"HOTEL"};
	NodeNameType * saved[8];
	for (int row = 0; row < 8; ++row) {
		std::u16string const name(names[row]);
		std::memcpy(nodes[row].Name, name.c_str(), (name.size() + 1) * sizeof(char16_t));
		saved[row] = session.PlayerRowNodes[row];
		session.PlayerRowNodes[row] = &nodes[row];
	}
	Check("row of name: a match, any case", SessionClass::Row_Of_Name("echo") == 4);
	Check("row of name: the first row", SessionClass::Row_Of_Name("ALPHA") == 0);
	Check("row of name: none", SessionClass::Row_Of_Name("ZULU") == 0);

	int const savedCount = NodeNameType::Array.Count;
	NodeNameType::Array.Count = 0;
	NodeNameType::Array.AddItem(&nodes[6]);
	NodeNameType::Array.AddItem(&nodes[2]);
	NodeNameType::Array.AddItem(&nodes[4]);
	Check("node of row: CHARLIE is the second", SessionClass::Node_Of_Row(2) == 1);
	Check("node of row: ECHO is the third", SessionClass::Node_Of_Row(4) == 2);
	Check("node of row: none for BRAVO", SessionClass::Node_Of_Row(1) == 0);
	NodeNameType::Array.Count = 0;
	Check("node of row: an empty array", SessionClass::Node_Of_Row(2) == 0);
	NodeNameType::Array.Count = savedCount;
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = saved[row];
	}
}

} // namespace

int main()
{
	mkdir("w26b05_batch.d", 0755);
	if (chdir("w26b05_batch.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	TestScore();
	TestSession();
	if (Failures == 0) {
		std::printf("ok\n");
	}
	return Failures == 0 ? 0 : 1;
}
