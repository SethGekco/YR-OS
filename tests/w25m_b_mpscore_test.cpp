// The multiplayer score screen's dialog procedure (0x5C9B10: its command
// and the messages it leaves) and its helpers: the number shown (0x5C9850),
// the lines sorted (0x5C9AA0) by their comparison (0x5C9AE0); wave 25b
// (middle range), on the stage of tests/w23d_stage.h. The start (0x497:
// the theme, the string table, the scenario's timer, the score table) and
// the paint (the alternate surface) are not run here. Expected values by
// hand from the disassembly.
// VERIFIES 0x5C9B10
// VERIFIES 0x5C9850
// VERIFIES 0x5C9AA0
// VERIFIES 0x5C9AE0
#include "w23d_stage.h"

#include "mpgamemode/mpscore.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Compare(int a, int b)
{
	CampaignScoreType left{};
	CampaignScoreType right{};
	left.Score[0] = a;
	right.Score[0] = b;
	CampaignScoreType * const l = &left;
	CampaignScoreType * const r = &right;
	return MPScore::Compare_Lines(&l, &r);
}

void TestCompare()
{
	Check("compare: equal 0", Compare(5, 5) == 0);
	Check("compare: lower first is 1", Compare(3, 9) == 1);
	Check("compare: higher first is -1", Compare(9, 3) == -1);
	Check("compare: negative scores", Compare(-1, -2) == -1 && Compare(-2, -1) == 1);
}

void TestSort()
{
	SessionClass & session = SessionClass::Instance;
	for (CampaignScoreType * & line : MPScore::Lines) {
		line = nullptr;
	}
	session.ScoreCount = 3;
	session.Scores[0].Score[0] = 10;
	session.Scores[1].Score[0] = 30;
	session.Scores[2].Score[0] = 20;
	MPScore::Sort_Lines();
	Check("sort: the highest score first", MPScore::Lines[0] == &session.Scores[1]
		&& MPScore::Lines[1] == &session.Scores[2] && MPScore::Lines[2] == &session.Scores[0]);
	Check("sort: the rest untouched", MPScore::Lines[3] == nullptr);
	// One line: taken, not sorted.
	session.ScoreCount = 1;
	MPScore::Lines[0] = nullptr;
	MPScore::Sort_Lines();
	Check("sort: one line", MPScore::Lines[0] == &session.Scores[0]);
	// None: nothing.
	session.ScoreCount = 0;
	MPScore::Lines[0] = nullptr;
	MPScore::Sort_Lines();
	Check("sort: no lines", MPScore::Lines[0] == nullptr);
}

void TestShowNumber()
{
	W23dStage::Install();
	MPScore::Show_Number(&W23dStage::Windows[0], 0x6A5, -42);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("number: one text", sent.size() == 1 && sent[0].Window == W23dStage::Item(0x6A5)
		&& sent[0].Message == 0x4B2 && sent[0].WParam == 0);
	// The text's buffer is the call's own; it is gone after (only its
	// message is checked).
	W23dStage::Remove();
}

void TestProcedure()
{
	W23dStage::Install();
	void * const dialog = &W23dStage::Windows[0];
	int answer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	// Another button, another message: nothing, 0.
	Check("procedure: another button 0", MPScore::Dialog_Procedure(dialog, 0x111, 0x6D0, 0) == 0 && answer == 0);
	Check("procedure: another message 0", MPScore::Dialog_Procedure(dialog, 0x400, 0, 0) == 0 && answer == 0);
	// Continue (0x6D1, whatever the notification): the answer 1.
	Check("procedure: continue 0", MPScore::Dialog_Procedure(dialog, 0x111, 0x10006D1, 0) == 0);
	Check("procedure: continue answers 1", answer == 1);
	// The standard procedure first: WM_ERASEBKGND is its 1.
	Check("procedure: the standard procedure's answer", MPScore::Dialog_Procedure(dialog, 0x14, 0, 0) == 1);
	W23dStage::Remove();
}

} // namespace

int main()
{
	TestCompare();
	TestSort();
	TestShowNumber();
	TestProcedure();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
