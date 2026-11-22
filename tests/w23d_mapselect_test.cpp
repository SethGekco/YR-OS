// The campaign map selection's data (wave 23a, dialog pass): MAPSELMD.INI
// read into stages, animations and sounds (MapSelectData::Load and the
// entries it makes), the lookups, Clear, and the screen's Process. The
// test writes MAPSELMD.INI into its own directory, w23d_mapselect.d.
// Expected values by hand from the disassembly; the token lists follow
// Wstring::GetToken, which leaves the token as it was at the end of the
// text (a missing token repeats the one before). Find_Sound (0x5CF840) is
// not in the ledger's index and is tested without a VERIFIES line.
// VERIFIES 0x5CEDD0
// VERIFIES 0x5CEE60
// VERIFIES 0x5CEEF0
// VERIFIES 0x5CF5F0
// VERIFIES 0x5CF6B0
// VERIFIES 0x5CF760
// VERIFIES 0x5CF810
// VERIFIES 0x5CF830
// VERIFIES 0x5CF8E0
// VERIFIES 0x5D0070
// VERIFIES 0x5D0290
// VERIFIES 0x5D0380
// VERIFIES 0x5AE4C0
// VERIFIES 0x5AE5A0
#include "shell/mapselect.h"

#include "audio/audiocontroller.h"
#include "platform/time.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstdio>
#include <unistd.h>
#include <sys/stat.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void WriteFile(char const * name, char const * text)
{
	FILE * const file = std::fopen(name, "wb");
	std::fputs(text, file);
	std::fclose(file);
}

char const Ini[] = "[MapSelect]\r\n"
	"1=Stage1\r\n"
	"2=Stage2\r\n"
	"4=Stage4\r\n"
	"Anims=AnimList\r\n"
	"Sounds=SoundList\r\n"
	"\r\n"
	"[Stage1]\r\n"
	"Scenario=ALL01SMD.MAP\r\n"
	"Description=MAP:Stage1\r\n"
	"VoiceOver=VO1\r\n"
	"MapVQ=MAP1.VQA\r\n"
	"Overlays=OVL1,OVL2\r\n"
	"ClickMap=CLICK1.PCX\r\n"
	"Text1=1,2,3,Hello\r\n"
	"Text3=4,5,6,World\r\n"
	"Targets=2,10,20,30,40\r\n"
	"0=Zero\r\n"
	"7=Seven\r\n"
	"255=Last\r\n"
	"\r\n"
	"[Stage2]\r\n"
	"Scenario=sov01smd.map\r\n"
	"Overlays=ONE\r\n"
	"Targets=1,5\r\n"
	"\r\n"
	"[Stage4]\r\n"
	"Scenario=NOTREAD.MAP\r\n"
	"\r\n"
	"[AnimList]\r\n"
	"TextRect=10,20,300\r\n"
	"Palette=MAPSEL.PAL\r\n"
	"1=GLOBE,1,2,3\r\n"
	"2=ARROW\r\n"
	"3=\r\n"
	"4=NOTREAD\r\n"
	"\r\n"
	"[SoundList]\r\n"
	"Click=CLICK,50\r\n"
	"Silent=QUIET,0\r\n"
	"Hover=\r\n"
	"\r\n"
	"[Empty]\r\n"
	"Anims=AnimList\r\n";

bool Same(RectangleStruct const & rect, int x, int y, int w, int h)
{
	return rect.X == x && rect.Y == y && rect.Width == w && rect.Height == h;
}

void TestLoad()
{
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(static_cast<std::uintptr_t>(0x5550));

	MapSelectData data;
	Check("new: empty", data.Stages.Count == 0 && data.Anims.Count == 0 && data.Sounds.Count == 0
		&& data.Palette.Buffer == nullptr && data.Stages.CapacityIncrement == 10);
	Wstring section("MapSelect");
	Check("load", data.Load(section));

	// The list ends at the missing "3": Stage4 is not read.
	Check("stages", data.Stages.Count == 2);
	MapStage const & one = *data.Stages.Items[0];
	Check("stage 1: strings", one.Name == "Stage1" && one.Scenario == "ALL01SMD.MAP" && one.VoiceOver == "VO1"
		&& one.MapVQ == "MAP1.VQA" && one.ClickMap == "CLICK1.PCX");
	WideChar const * const description = StringTable::LoadString("MAP:Stage1", nullptr, "", 0);
	Check("stage 1: description looked up", one.Description == description);
	Check("stage 1: overlays", one.OverlayCount == 2 && one.Overlays[0] == "OVL1" && one.Overlays[1] == "OVL2");
	Check("stage 1: texts", one.Texts.Count == 2 && one.Texts.Items[0]->Field00 == 1 && one.Texts.Items[0]->Field04 == 2
		&& one.Texts.Items[0]->Field08 == 3 && one.Texts.Items[0]->Text == u"Hello" && one.Texts.Items[1]->Field00 == 4
		&& one.Texts.Items[1]->Text == u"World");
	Check("stage 1: targets", one.Targets.Count == 2 && one.Targets.Items[0].X == 10 && one.Targets.Items[0].Y == 20
		&& one.Targets.Items[1].X == 30 && one.Targets.Items[1].Y == 40);
	Check("stage 1: choices", one.Selections.Count == 3 && one.Selections.Items[0]->Value == "Zero"
		&& one.Selections.Items[0]->Number == 0 && one.Selections.Items[1]->Value == "Seven"
		&& one.Selections.Items[1]->Number == 7 && one.Selections.Items[2]->Value == "Last"
		&& one.Selections.Items[2]->Number == 255);

	// Missing keys leave empty strings (not null); a lone overlay is taken
	// twice and a lone coordinate gives both.
	MapStage const & two = *data.Stages.Items[1];
	Check("stage 2: empty strings", two.Scenario == "sov01smd.map" && two.VoiceOver == "" && two.MapVQ == ""
		&& two.ClickMap == "" && two.Description == u"");
	Check("stage 2: one overlay twice", two.OverlayCount == 2 && two.Overlays[0] == "ONE" && two.Overlays[1] == "ONE");
	Check("stage 2: one coordinate", two.Targets.Count == 1 && two.Targets.Items[0].X == 5 && two.Targets.Items[0].Y == 5);
	Check("stage 2: no texts or choices", two.Texts.Count == 0 && two.Selections.Count == 0);

	// The animations' section: the height repeats the width's token; the
	// list ends at the empty "3".
	Check("text rect", Same(data.TextRect, 10, 20, 300, 300));
	Check("palette", data.Palette == "MAPSEL.PAL");
	Check("anims", data.Anims.Count == 2 && data.Anims.Items[0]->Name == "GLOBE" && data.Anims.Items[0]->Field04 == 1
		&& data.Anims.Items[0]->Field08 == 2 && data.Anims.Items[0]->Field0C == 3 && data.Anims.Items[1]->Name == "ARROW"
		&& data.Anims.Items[1]->Field04 == 0 && data.Anims.Items[1]->Field0C == 0);

	// The sounds: the empty "Hover" is not made; "Silent" (volume 0) keeps
	// an empty name and is still kept.
	Check("sounds", data.Sounds.Count == 2 && data.Sounds.Items[0]->Name == "Click" && data.Sounds.Items[0]->Volume == 127
		&& data.Sounds.Items[1]->Name == "" && data.Sounds.Items[1]->Volume == 0);

	// The lookups.
	Check("find stage", data.Find_Stage(Wstring("stage2")) == data.Stages.Items[1]
		&& data.Find_Stage(Wstring("STAGE1")) == data.Stages.Items[0] && data.Find_Stage(Wstring("Stage4")) == nullptr
		&& data.Find_Stage(Wstring()) == nullptr);
	Check("find scenario", data.Find_Scenario(Wstring("SOV01SMD.MAP")) == data.Stages.Items[1]
		&& data.Find_Scenario(Wstring("all01smd.map")) == data.Stages.Items[0]
		&& data.Find_Scenario(Wstring("Stage1")) == nullptr && data.Find_Scenario(Wstring()) == nullptr);
	Check("stage at", data.Stage_At(0) == data.Stages.Items[0] && data.Stage_At(1) == data.Stages.Items[1]
		&& data.Stage_At(2) == nullptr && data.Stage_At(0xFFFF) == nullptr);
	MapStage * const second = data.Stages.Items[1];
	MapStage * const none = nullptr;
	Check("index of", data.Index_Of(second) == 1 && data.Index_Of(none) == -1);
	Check("find sound", data.Find_Sound(Wstring("CLICK")) == data.Sounds.Items[0]
		&& data.Find_Sound(Wstring("")) == data.Sounds.Items[1] && data.Find_Sound(Wstring("Hover")) == nullptr
		&& data.Find_Sound(Wstring()) == nullptr);
	Audio::Device = nullptr;
	Check("find sound: no device", data.Find_Sound(Wstring("CLICK")) == nullptr);

	// Without a sound device no sounds are read.
	Check("load again", data.Load(section));
	Check("load again: no sounds", data.Stages.Count == 2 && data.Anims.Count == 2 && data.Sounds.Count == 0);

	// Clear: everything but the palette; the text box 640 x 400.
	data.Clear();
	Check("clear", data.Stages.Count == 0 && data.Anims.Count == 0 && data.Sounds.Count == 0
		&& Same(data.TextRect, 0, 0, 640, 400) && data.Palette == "MAPSEL.PAL");

	// A section without stages: false, after Clear (the text box reset
	// and nothing else read).
	data.TextRect = RectangleStruct{1, 2, 3, 4};
	Wstring empty("Empty");
	Check("no stages", !data.Load(empty) && data.Stages.Count == 0 && data.Anims.Count == 0
		&& Same(data.TextRect, 0, 0, 640, 400));

	Audio::Device = savedDevice;
}

int TimeCalls = 0;

unsigned Count_Time()
{
	++TimeCalls;
	return 0x1230;
}

void TestScreen()
{
	MapSelect * const screen = new MapSelect();
	TimeGetTimeHandler = &Count_Time;
	// No name: the clock is not asked.
	screen->PendingTimer.StartTime = 5;
	screen->Process();
	Check("process: no name", TimeCalls == 0);
	// A name, the timer stopped: not asked either.
	screen->PendingName = "VOICE";
	screen->PendingTimer.StartTime = -1;
	screen->Process();
	Check("process: stopped", TimeCalls == 0);
	// Both: asked once, nothing changed.
	screen->PendingTimer.StartTime = 5;
	screen->PendingTimer.TimeLeft = 9;
	screen->Process();
	Check("process: asked", TimeCalls == 1 && screen->PendingTimer.StartTime == 5 && screen->PendingTimer.TimeLeft == 9);
	TimeGetTimeHandler = nullptr;
	// The destructor frees the data too.
	Wstring section("MapSelect");
	Check("screen data", screen->Data.Load(section) && screen->Data.Stages.Count == 2);
	delete screen;
}

} // namespace

int main()
{
	mkdir("w23d_mapselect.d", 0755);
	if (chdir("w23d_mapselect.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteFile("MAPSELMD.INI", Ini);
	TestLoad();
	TestScreen();
	unlink("MAPSELMD.INI");
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	rmdir("w23d_mapselect.d");
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
