// The campaign's map selection screen (shell/mapselect.h, class MapSelect):
// its constructor, the two entries Do_Win calls and the members they run
// (wave 23b, middle range; MapSel.CPP in the executable). The members of
// MAPSELMD.INI's data are in shell/mapselect.cpp.

#include "shell/mapselect.h"

#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "shell/msanim.h"
#include "shell/msfont.h"
#include "side/sideclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/wwmessagebox.h"

#include <cstring>
#include <new>

namespace {

char const SelectFile[] = "D:\\ra2mdpost\\MapSel.CPP"; // 0x82C11C

// The box both entries show when the screen fails: "MSG:UnableMapSelect"
// (0x82C108) with a TXT_OK (0x825FB0) button, the caption " " (0x82083C).
// The OK text is looked up first.
void Show_Failure(int line)
{
	WWMessageBox box(u" ");
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, SelectFile, line); // 0x734E60
	WideChar const * const text = StringTable::LoadString("MSG:UnableMapSelect", nullptr, SelectFile, line);
	box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
}

// The side of the player's house type (inlined three times): SideClass::
// Array (0x8B4124) at the SideIndex (+0xBC) of HouseTypeClass::Array
// (0xA83C9C) at the scenario's HumanPlayerHouseTypeIndex (+0x1C74). The
// indices are not checked, as in the executable.
SideClass * Player_Side(ScenarioClass const * scenario)
{
	HouseTypeClass const * const house = HouseTypeClass::ArrayItems[scenario->HumanPlayerHouseTypeIndex];
	return SideClass::Array.Items[house->SideIndex];
}

} // namespace

MapSelect::MapSelect()
{
	// The members and the base are made as declared (the engine 0x5D1AA0,
	// Data 0x5CEDD0, PendingName 0x7B4620). The timer: its StartTime the
	// clock's time (0x6C8C40, asked with the clock word +0xD0 as its
	// object), TimeLeft 0; the clock word is not written.
	PendingTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0xCC
	PendingTimer.TimeLeft = 0;                                         // +0xD4
}

// gamemd 0x5AE5A0 MapSelect::~MapSelect() (deleting)
MapSelect::~MapSelect()
{
	// PendingName (0x7B46F0), Data (0x5CEE60) and the engine (0x5D1B30)
	// go as the members' and the base's destructors.
}

// gamemd 0x5AE4F0 FUN_005ae4f0
int MapSelect::Stub_5AE4F0(int)
{
	return 0;
}

// gamemd 0x5AE4C0 MapSelect::Process() (?)
void MapSelect::Process()
{
	if (PendingName != static_cast<char const *>(nullptr) && PendingTimer.StartTime != -1) { // 0x7B47F0; +0xCC
		static_cast<void>(SystemTimer::GetTime()); // 0x6C8C40 on the clock word +0xD0; the answer is not used
	}
}

// gamemd 0x5ADD10 ScenarioClass::Map_Selection() (?)
char const * MapSelect::Map_Selection(ScenarioClass * scenario)
{
	bool done = false;
	{
		MapSelect screen; // on the stack; its destructor inlined
		done = screen.Run(scenario); // 0x5AE100
	}
	if (!done) {
		Show_Failure(0x86);
		return nullptr;
	}
	char const * const name = scenario->FileName; // +0x125C
	Debug::Log("MapSelect: Scenario - %s, Stage - %ld\n", name, static_cast<long>(static_cast<unsigned short>(scenario->Stage))); // 0x82C0E0; +0x35A0 zero-extended
	return std::strlen(name) != 0 ? name : nullptr;
}

// gamemd 0x5ADE20 Next_Mission(ScenarioClass *, char const *) (?)
char const * MapSelect::Next_Mission(ScenarioClass * scenario, char const * name)
{
	bool done = false;
	{
		Wstring wanted(name); // 0x7B4630, made before the screen and destroyed after it
		{
			MapSelect screen;
			done = screen.Choose_Next(scenario, wanted); // 0x5ADF20
		}
	}
	if (!done) {
		Show_Failure(0x98);
		return nullptr;
	}
	return name;
}

// gamemd 0x5ADF20 MapSelect::Choose_Next(ScenarioClass *, Wstring const &) (?)
bool MapSelect::Choose_Next(ScenarioClass * scenario, Wstring const & name)
{
	if (scenario == nullptr || name == static_cast<char const *>(nullptr)) { // 0x7B4710
		return false;
	}
	SideClass * const side = Player_Side(scenario);
	if (side == nullptr) {
		Debug::Log("MapSelect: Invalid side!\n"); // 0x82C190
		return false;
	}
	char const * const sideName = side->ID; // +0x24
	Debug::Log("MapSelect: Side %s\n", sideName); // 0x82C17C
	bool loaded = false;
	{
		Wstring section(sideName);
		loaded = Data.Load(section); // 0x5CEEF0
	}
	if (!loaded) {
		Data.Clear(); // 0x5CF5F0
		Debug::Log("MapSelect: Unable to initialize choices!\n"); // 0x82C150
		return false;
	}
	MapStage * const stage = Data.Stage_At(static_cast<unsigned short>(scenario->Stage)); // 0x5CF810; +0x35A0
	if (stage == nullptr) {
		Data.Clear();
		Debug::Log("MapSelect: Invalid stage!\n"); // 0x82C134
		return false;
	}
	scenario->SetFileName(""); // 0x686700; 0x889F64
	for (int i = 0; i < stage->Selections.Count; ++i) { // +0x64, read again each round
		MapSelection * const choice = stage->Selections.Items[i]; // +0x58
		if (choice == nullptr) {
			continue;
		}
		MapStage * const next = Data.Find_Stage(choice->Value); // 0x5CF6B0
		// The next stage's Scenario is copied before `next` is tested.
		// FIX MapSelectNoNextStage: the executable copies the Scenario of
		// a null stage (+0x04 of null) when the choice names none; this
		// copy is empty, and the test below discards it.
		Wstring found(Fixes::Enabled && next == nullptr ? Wstring() : next->Scenario); // 0x7B4690
		found.ToLower();                                             // 0x7B5B30
		Wstring wanted(name);
		wanted.ToLower();
		if (next != nullptr && found == wanted) { // 0x7B4780
			scenario->SetFileName(next->Scenario.PeekBuffer()); // 0x7B5440
			scenario->Stage = static_cast<short>(Data.Index_Of(next)); // 0x5CF830
			break;
		}
	}
	Data.Clear();
	return std::strlen(scenario->FileName) != 0;
}

// gamemd 0x5AE100 MapSelect::Run(ScenarioClass *) (?)
bool MapSelect::Run(ScenarioClass * scenario)
{
	if (!Init(scenario)) { // 0x5AE220
		return false;
	}
	ScenarioClass::WasGameSaved = false; // 0xABCE08
	MapStage * stage = nullptr;
	{
		Wstring file(scenario->FileName); // +0x125C
		stage = Data.Find_Scenario(file); // 0x5CF760
	}
	// No stage for the file name happens only when the stages changed
	// since Init found one.
	bool found = true;
	if constexpr (Fixes::Enabled) {
		// FIX MapSelectRunNoStage: the executable logs the name of a null
		// stage (a read of address 0); this ends the choosing.
		found = stage != nullptr;
	}
	if (found) {
		Debug::Log("MapSelect: Stage: %s\n", stage->Name.PeekBuffer()); // 0x82C1C4
		if (stage->MapVQ != static_cast<char const *>(nullptr)) { // 0x7B47F0; +0x08
			ThemeClass::Instance.Play(ThemeClass::Instance.FindIndex("LOADING")); // 0x721210, 0x720BB0; 0x82C1BC
			// The first choice, Items[0] of the vector, whatever its count.
			bool any = true;
			if constexpr (Fixes::Enabled) {
				// FIX MapSelectRunNoChoice: the executable reads Items[0] of a
				// stage without choices (past the vector, or through a null
				// item); this chooses nothing.
				any = stage->Selections.Count > 0 && stage->Selections.Items[0] != nullptr;
			}
			char * const choice = any
				? stage->Selections.Items[0]->Value.PeekBuffer() // +0x58; 0x7B5440
				: nullptr;
			if (choice != nullptr) {
				Debug::Log("Selected %s\n", choice); // 0x82C1AC
				MapStage * next = nullptr;
				{
					Wstring wanted(choice);
					next = Data.Find_Stage(wanted); // 0x5CF6B0
				}
				bool named = true;
				if constexpr (Fixes::Enabled) {
					// FIX MapSelectNoNextStage (a choice naming no stage
					// chooses nothing; the executable copies +0x04 of null)
					named = next != nullptr;
				}
				if (named) {
					Wstring file(next->Scenario); // 0x7B4690
					if (file.Length() != 0) {     // 0x7B54B0
						scenario->SetFileName(file.PeekBuffer()); // 0x7B5400; 0x686700
						scenario->Stage = static_cast<short>(Data.Index_Of(next)); // 0x5CF830
					}
				}
			}
		}
	}
	Shutdown(); // 0x5AE460
	return true;
}

// gamemd 0x5AE220 MapSelect::Init(ScenarioClass *) (?)
bool MapSelect::Init(ScenarioClass * scenario)
{
	Unknown_AC = nullptr; // +0xAC
	Unknown_B0 = nullptr; // +0xB0
	Font = nullptr;       // +0xB4
	if (scenario == nullptr) {
		Debug::Log("MapSelect: Invalid Scenario pointer!\n"); // 0x82C200
		return false;
	}
	SideClass * const side = Player_Side(scenario);
	if (side == nullptr) {
		Debug::Log("MapSelect: Invalid side!\n");
		return false;
	}
	char const * const sideName = side->ID;
	Debug::Log("MapSelect: Side %s\n", sideName);
	bool loaded = false;
	{
		Wstring section(sideName);
		loaded = Data.Load(section);
	}
	if (!loaded) {
		Data.Clear();
		Debug::Log("MapSelect: Unable to initialize choices!\n");
		return false;
	}
	MapStage * stage = nullptr;
	{
		Wstring file(scenario->FileName);
		stage = Data.Find_Scenario(file);
	}
	if (stage == nullptr) {
		Debug::Log("MapSelect: Invalid stage!\n");
		Shutdown();
		return false;
	}
	Font = new (std::nothrow) MSFont(true); // 0x7C8E17 of 0x20; 0x5D2E00
	if (Font == nullptr) {
		Debug::Log("MapSelect: Unable to create font!\n"); // 0x82C1DC
		Shutdown();
		return false;
	}
	OffsetX = (DSurface::Hidden->GetWidth() - 640) / 2;  // slot 31; 0x88730C
	OffsetY = (DSurface::Hidden->GetHeight() - 400) / 2; // slot 32
	TextRect = Data.TextRect; // +0x68
	TextRect.X += OffsetX;
	TextRect.Y += OffsetY;
	int index = 0;
	do {
		// Quirk kept: the wrapped text is a copy dropped at once, so the
		// descriptions stay as they were.
		WideWstring text(stage->Description); // 0x7B6720; +0x10
		Wrap_Text(text, Font, TextRect.Width); // 0x5CD850
		++index;
		stage = Data.Stage_At(static_cast<unsigned short>(index));
	} while (stage != nullptr);
	PendingName = static_cast<char const *>(nullptr); // 0x7B48D0
	PendingTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0xCC
	PendingTimer.TimeLeft = 0; // +0xD4; the clock word +0xD0 gets an unset stack word: left as it is
	Unknown_D8 = -1; // +0xD8
	return true;
}

// gamemd 0x5AE460 MapSelect::Shutdown() (?)
void MapSelect::Shutdown()
{
	if (Font != nullptr) {
		delete Font; // slot 0 with 1
		Font = nullptr;
	}
	if (Unknown_B0 != nullptr) {
		delete Unknown_B0;
		Unknown_B0 = nullptr;
	}
	if (Unknown_AC != nullptr) {
		delete Unknown_AC;
		Unknown_AC = nullptr;
	}
	Data.Clear(); // 0x5CF5F0
}

// gamemd 0x5AE500 MapSelect::Play_Sound(Wstring const &) (?)
void MapSelect::Play_Sound(Wstring const & name)
{
	if (name != static_cast<char const *>(nullptr)) { // 0x7B47F0
		if (MSSfxEntry * const sound = Data.Find_Sound(name)) { // 0x5CF840
			sound->Play(); // 0x5D0590
		}
	}
}

// gamemd 0x5AE530 MapSelect::Set_Pending(Wstring const &, int) (?)
void MapSelect::Set_Pending(Wstring const & name, int time)
{
	PendingName = name; // 0x7B4940
	PendingTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	PendingTimer.TimeLeft = time; // the clock word gets an unset stack word: left as it is
}

// gamemd 0x5CDB90 MapSelect::Page_Text(WideWstring &, MSFont *, int) (?)
int MapSelect::Page_Text(WideWstring & text, MSFont * font, int height)
{
	if (text == static_cast<WideChar const *>(nullptr) || font == nullptr || height < font->Height) { // 0x7B6780; +0x08
		return 0;
	}
	int filled = 0;
	int pages = 0;
	unsigned i = 0;
	if (text.GetChar(0) == 0) { // 0x7B7180
		return pages;
	}
	do {
		while (text.GetChar(i) != 0 && text.GetChar(i) != 10) {
			++i;
		}
		if (text.GetChar(i) != 10) {
			filled += font->Height;
			if (filled >= height) {
				filled = 0;
				++pages;
				text.SetChar(0x0C, i); // 0x7B7660, at the end: nothing
			}
			++i;
		} else if constexpr (Fixes::Enabled) {
			// FIX MapSelectPageTextLineBreak: the executable never steps
			// past a line break and loops on it for ever; this passes it.
			++i;
		}
	} while (text.GetChar(i) != 0);
	return pages;
}

// gamemd 0x5CD850 MapSelect::Wrap_Text(WideWstring &, MSFont *, int) (?)
int MapSelect::Wrap_Text(WideWstring & text, MSFont * font, int width)
{
	int widest = 0;
	if (text == static_cast<WideChar const *>(nullptr) || font == nullptr || width <= font->Width) { // 0x7B6780; +0x04
		return 0;
	}
	int const limit = width - font->Width;
	int pos = 0;
	auto at = [&text](int index) { return text.GetChar(static_cast<unsigned>(index)); }; // 0x7B7180
	auto measure = [font](WideChar c) { return font->GetCharWidth(c); }; // slot 1
	// The line break inserted at `cut`: the first `cut` characters, "\n"
	// (0x830174), the rest (0x7B6720, 0x7B78D0, 0x7B6D90, 0x7B66D0, two
	// 0x7B6CB0 and 0x7B68E0).
	auto split = [&text](int cut) {
		WideWstring head(text);
		head.Resize(static_cast<unsigned>(cut));
		WideWstring tail(text);
		tail.TrimRange(0, cut);
		WideWstring const newline(u"\n");
		text = head + newline + tail;
	};
	if (at(0) == 0) {
		return widest;
	}
	do {
		int line = 0;
		int const start = pos;
		bool back = true; // whether the line backs up to a separator
		if (limit > 0) {
			while (true) {
				WideChar const c = at(pos);
				if (c == 0 || c == u'\n' || c == u'@') {
					if (line < limit) {
						back = false; // the line ends here (0x5CD960)
					}
					break;
				}
				line += measure(at(pos));
				++pos;
				if (line >= limit) {
					break;
				}
			}
		}
		if (back) {
			while (at(pos) != 0 && at(pos) != u' ' && at(pos) != u'\n') {
				if (pos == start) {
					break;
				}
				--pos;
				line -= measure(at(pos));
			}
		}
		if (pos == start) {
			// A word longer than the line (or an empty line): measured on.
			bool separator = false;
			if (line < limit) {
				while (true) {
					WideChar const c = at(pos);
					if (c == 0 || c == u' ' || c == u'\n' || c == u'@' || c == u'-') {
						separator = true;
						break;
					}
					line += measure(at(pos));
					++pos;
					if (line >= limit) {
						break;
					}
				}
			}
			if (separator && line < limit) {
				// Broken after the separator.
				++pos;
				split(pos);
			} else {
				// Quirk kept: the character after the last one measured
				// is taken off.
				line -= measure(at(pos));
				split(pos);
			}
		}
		if (line > widest) {
			widest = line;
		}
		if (at(pos) != 0) {
			text.SetChar(u'\n', static_cast<unsigned>(pos)); // 0x7B7660
			++pos;
		}
	} while (at(pos) != 0);
	return widest;
}
