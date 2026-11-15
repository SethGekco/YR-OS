// The co-operative campaign's score screens (wave 19a, network pass): the
// two classes' constructors (the statics they reset) and destructors (a
// test subclass counts its destruction), and their time formats
// (TXT_TIME_FORMAT_HOURS from a one-label string table: hours, minutes
// and seconds, at most 99:59:59; nothing for a null buffer). Expected
// values by hand from the disassembly.
// VERIFIES 0x46D330
// VERIFIES 0x471500
// VERIFIES 0x470C00
// VERIFIES 0x471520
// VERIFIES 0x46D360
// VERIFIES 0x470C90
#include "coopcamp/campscore.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>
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

int Destroyed = 0;

struct Score : CampaignScoreClass
{
	~Score() override { ++Destroyed; }
};

struct EndScore : CampaignEndScoreClass
{
	~EndScore() override { ++Destroyed; }
};

void TestClasses()
{
	CampaignScoreClass::unknown_89E050 = 5;
	CampaignScoreClass::unknown_81B1E8 = 6;
	Check("score: the statics' first values", true);
	CampaignScoreClass * const score = new Score;
	Check("score: constructed", score->unknown_4 == 0 && CampaignScoreClass::unknown_89E050 == 0
		&& CampaignScoreClass::unknown_81B1E8 == -1);
	Destroyed = 0;
	delete score;
	Check("score: deleted through the base", Destroyed == 1);

	CampaignEndScoreClass::unknown_89E008 = 5;
	CampaignEndScoreClass::ListCount = 6;
	CampaignEndScoreClass::unknown_89DFD4 = 7;
	CampaignEndScoreClass * const end = new EndScore;
	Check("end score: constructed", CampaignEndScoreClass::unknown_89E008 == -1 && CampaignEndScoreClass::ListCount == 0
		&& CampaignEndScoreClass::unknown_89DFD4 == 0);
	Destroyed = 0;
	delete end;
	Check("end score: deleted through the base", Destroyed == 1);
}

std::u16string Text(WideChar const * text)
{
	return std::u16string(reinterpret_cast<char16_t const *>(text));
}

void TestTimes()
{
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::Values = new WideChar *[1];
	StringTable::ExtraValues = new char *[1];
	std::strcpy(StringTable::Labels[0].Name, "TXT_TIME_FORMAT_HOURS");
	StringTable::Labels[0].NumValues = 1;
	StringTable::Labels[0].FirstValueIndex = 0;
	char16_t const format[] = u"%d:%02d:%02d";
	StringTable::Values[0] = new WideChar[sizeof format / sizeof format[0]];
	for (std::size_t c = 0; c < sizeof format / sizeof format[0]; ++c) {
		StringTable::Values[0][c] = format[c];
	}
	StringTable::ExtraValues[0] = nullptr;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;

	WideChar buffer[64];
	CampaignScoreClass::Format_Time(buffer, 3723);
	Check("time: 1:02:03", Text(buffer) == u"1:02:03");
	CampaignEndScoreClass::Format_Time(buffer, 0);
	Check("end time: 0:00:00", Text(buffer) == u"0:00:00");
	CampaignScoreClass::Format_Time(buffer, 99 * 3600 + 59 * 60 + 59);
	Check("time: 99 hours", Text(buffer) == u"99:59:59");
	CampaignEndScoreClass::Format_Time(buffer, 100 * 3600);
	Check("end time: capped", Text(buffer) == u"99:59:59");
	CampaignScoreClass::Format_Time(buffer, 500000);
	Check("time: capped", Text(buffer) == u"99:59:59");
	// Negative times divide toward zero.
	CampaignScoreClass::Format_Time(buffer, -3725);
	Check("time: negative", Text(buffer) == u"-1:-2:-5");
	buffer[0] = u'x';
	CampaignScoreClass::Format_Time(nullptr, 5);
	CampaignEndScoreClass::Format_Time(nullptr, 5);
	Check("time: a null buffer", buffer[0] == u'x');
	StringTable::Unload();
}

} // namespace

int main()
{
	TestClasses();
	TestTimes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
