// Wave 22b (middle range): the mode list read from MPModesMD.ini:
// MPGameModeClass::Load_Modes (0x5D7590, one section with one maker) and
// Init_Modes (0x5D7CE0, the list emptied, then the six sections).
//
// Expected values by hand from the disassembly. The file is written in a
// folder of the test's own. The string table has three labels (sorted, as
// its bsearch wants): GUI:Battle, GUI:BattleTip and GUI:Empty (an empty
// text); other labels give the table's "MISSING:'label'" text, compared
// with what the table answers for them. The cooperative mode is made
// since wave 23a converted its last slots (its file does not exist: no
// campaigns).
// VERIFIES 0x5D7590
// VERIFIES 0x5D7CE0
#include "mpgamemode/mpgamemodeclass.h"
#include "text/stringtable.h"

#include <sys/stat.h>
#include <unistd.h>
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

bool Same(WideWstring const & text, WideChar const * expected)
{
	WideChar const * got = text.PeekBuffer();
	if (got == nullptr) {
		return expected[0] == 0;
	}
	return std::u16string(got) == std::u16string(expected);
}

bool Same(Wstring const & text, char const * expected)
{
	char const * got = text.PeekBuffer();
	return std::string(got != nullptr ? got : "") == expected;
}

WideChar * WideCopy(WideChar const * text)
{
	std::size_t n = std::char_traits<char16_t>::length(text);
	WideChar * copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

void SetLabel(CSFLabel & label, char const * name, int index)
{
	std::memset(&label, 0, sizeof(label));
	std::strcpy(label.Name, name);
	label.NumValues = 1;
	label.FirstValueIndex = index;
}

void Install_Table()
{
	CSFLabel * const labels = new CSFLabel[3];
	SetLabel(labels[0], "GUI:Battle", 0);
	SetLabel(labels[1], "GUI:BattleTip", 1);
	SetLabel(labels[2], "GUI:Empty", 2);
	WideChar ** const values = new WideChar *[3];
	values[0] = WideCopy(u"Battle!");
	values[1] = WideCopy(u"Battle tip");
	values[2] = WideCopy(u"");
	char ** const extras = new char *[3]{};
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 3;
	StringTable::ValueCount = 3;
	StringTable::MaxLabelLen = 13;
	StringTable::IsLoaded = true;
}

void Write(char const * text)
{
	std::FILE * const out = std::fopen("MPModesMD.ini", "wb");
	Check("the file written", out != nullptr && std::fputs(text, out) >= 0);
	if (out != nullptr) {
		std::fclose(out);
	}
}

DynamicVectorClass<MPGameModeClass *> & Modes()
{
	return *MPGameModeClass::ModeList();
}

void Empty_List()
{
	for (int i = 0; i < Modes().Count; ++i) {
		delete Modes().Items[i];
	}
	Modes().Clear();
}

int Deleted = 0;

struct Probe : MPBattleClass
{
	~Probe() override { ++Deleted; }
};

void TestOneSection()
{
	Empty_List();
	Write("[Battle]\n"
		  "3=GUI:Battle, GUI:BattleTip ,  MPBattleMD.ini , standard\n"
		  "1=GUI:One,GUI:OneTip,one.ini,std,false\n"
		  "2= GUI:Two , GUI:TwoTip , two.ini , filter , FALSE \n"
		  "7=GUI:Seven,GUI:SevenTip,seven.ini,f7,yes\n"
		  "5=GUI:NoFilter,GUI:Tip,x.ini\n"
		  "6=,GUI:Tip,x.ini,f\n"
		  "8=GUI:Empty,GUI:Tip,x.ini,f\n"
		  "9=GUI:Nine,,x.ini,f\n"
		  "4=GUI:Four,GUI:Tip,,f\n"
		  "[Other]\n"
		  "3=GUI:Late,GUI:LateTip,late.ini,late\n");
	MPGameModeClass::Initializer<MPBattleClass> maker;
	Wstring section("Battle");
	MPGameModeClass::Load_Modes(section, &maker);
	Check("one section: four modes", Modes().Count == 4);
	if (Modes().Count == 4) {
		MPGameModeClass * const one = Modes().Items[0];
		MPGameModeClass * const two = Modes().Items[1];
		MPGameModeClass * const three = Modes().Items[2];
		MPGameModeClass * const seven = Modes().Items[3];
		Check("sorted by index", one->MPModeIndex == 1 && two->MPModeIndex == 2 && three->MPModeIndex == 3
			&& seven->MPModeIndex == 7);
		Check("the labels' texts", Same(three->UIName, u"Battle!") && Same(three->CSFTooltip, u"Battle tip"));
		Check("trimmed names", Same(three->INIFilename, "MPBattleMD.ini") && Same(three->MapFilter, "standard"));
		Check("a missing label's text", Same(one->UIName, StringTable::LoadString("GUI:One", nullptr, "", 0))
			&& Same(one->CSFTooltip, StringTable::LoadString("GUI:OneTip", nullptr, "", 0)));
		Check("trimmed labels", Same(two->UIName, StringTable::LoadString("GUI:Two", nullptr, "", 0))
			&& Same(two->INIFilename, "two.ini") && Same(two->MapFilter, "filter"));
		Check("no fifth piece: computers allowed", three->AIAllowed);
		Check("false: none", !one->AIAllowed);
		Check("FALSE: none (case folded)", !two->AIAllowed);
		Check("yes: allowed", seven->AIAllowed);
	}

	// A second section with the same index goes after the first's.
	MPGameModeClass * const before = Modes().Count == 4 ? Modes().Items[2] : nullptr;
	Wstring other("Other");
	MPGameModeClass::Load_Modes(other, &maker);
	Check("same index after", Modes().Count == 5 && Modes().Items[2] == before && Modes().Items[3]->MPModeIndex == 3
		&& Same(Modes().Items[3]->INIFilename, "late.ini"));

	// No such section: nothing.
	Wstring none("None");
	MPGameModeClass::Load_Modes(none, &maker);
	Check("no section: nothing added", Modes().Count == 5);

	// The cooperative mode's maker: index 1 goes after the first mode
	// (index 1).
	Write("[Cooperative]\n1=GUI:Coop,GUI:CoopTip,coop.ini,coop\n");
	MPGameModeClass::Initializer<MPCooperativeClass> coop;
	Wstring cooperative("Cooperative");
	MPGameModeClass::Load_Modes(cooperative, &coop);
	Check("a cooperative mode", Modes().Count == 6
		&& dynamic_cast<MPCooperativeClass *>(Modes().Items[1]) != nullptr && Modes().Items[1]->MPModeIndex == 1
		&& Same(Modes().Items[1]->INIFilename, "coop.ini"));

	// No file: nothing.
	std::remove("MPModesMD.ini");
	MPGameModeClass::Load_Modes(section, &maker);
	Check("no file: nothing added", Modes().Count == 6);
	Empty_List();
}

void TestAllSections()
{
	Empty_List();
	Probe * const old1 = new Probe;
	Probe * const old2 = new Probe;
	Modes().AddItem(old1);
	Modes().AddItem(nullptr);
	Modes().AddItem(old2);
	Deleted = 0;
	Write("[Battle]\n2=GUI:Battle,GUI:BattleTip,b.ini,b\n"
		  "[ManBattle]\n1=GUI:Man,GUI:ManTip,m.ini,m\n"
		  "[Siege]\n5=GUI:Siege,GUI:SiegeTip,s.ini,s\n"
		  "[Unholy]\n4=GUI:Unholy,GUI:UnholyTip,u.ini,u\n"
		  "[FreeForAll]\n3=GUI:FFA,GUI:FFATip,f.ini,f\n"
		  "[Cooperative]\n0=GUI:Coop,GUI:CoopTip,c.ini,c\n");
	MPGameModeClass::Init_Modes();
	Check("all: the old modes deleted", Deleted == 2);
	Check("all: six modes", Modes().Count == 6);
	if (Modes().Count == 6) {
		char const * const files[6] = {"c.ini", "m.ini", "b.ini", "f.ini", "u.ini", "s.ini"};
		bool ok = true;
		for (int i = 0; i < 6; ++i) {
			ok = ok && Modes().Items[i]->MPModeIndex == i && Same(Modes().Items[i]->INIFilename, files[i]);
		}
		Check("all: sorted across the sections", ok);
		Check("all: each section's mode class", dynamic_cast<MPCooperativeClass *>(Modes().Items[0]) != nullptr
			&& dynamic_cast<MPManBattleClass *>(Modes().Items[1]) != nullptr
			&& dynamic_cast<MPBattleClass *>(Modes().Items[2]) != nullptr
			&& dynamic_cast<MPFreeForAllClass *>(Modes().Items[3]) != nullptr
			&& dynamic_cast<MPUnholyAllianceClass *>(Modes().Items[4]) != nullptr
			&& dynamic_cast<MPSiegeClass *>(Modes().Items[5]) != nullptr);
	}
	Empty_List();
	std::remove("MPModesMD.ini");
}

} // namespace

int main()
{
	Install_Table();
	mkdir("w22m_modes.d", 0755);
	if (chdir("w22m_modes.d") != 0) {
		std::printf("FAIL cannot enter w22m_modes.d\n");
		return 1;
	}
	TestOneSection();
	TestAllSections();
	if (chdir("..") == 0) {
		rmdir("w22m_modes.d");
	}
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
