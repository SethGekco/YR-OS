// Library Gamma 3 (Ares 0.3): the FPS counter (src/library/gamma3fps.cpp,
// the AresFPSCounter command) and the INI reader's log line for an R,G,B
// value without three numbers (Note_Bad_Triple, through Gamma 1's weapon
// colours); the observer's country pictures (Read_Observer_Keys,
// Observer_File).
//
// Expected values from the pages (ui-features/keyboardcommandshotkeys,
// migration, new/sidescountries) and the modelled words in
// docs/LIBRARIES.md.
#include "w10a_world.h"

#include "command/commandclass.h"
#include "game/fpscounter.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

std::string Logged;

void Capture(char const * text)
{
	Logged += text;
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

CommandClass * Command(char const * name)
{
	for (int i = 0; i < CommandClass::Array.Count; ++i) {
		if (std::strcmp(CommandClass::Array.Items[i]->GetName(), name) == 0) {
			return CommandClass::Array.Items[i];
		}
	}
	return nullptr;
}

void Drop_Commands(int before)
{
	while (CommandClass::Array.Count > before) {
		CommandClass * const made = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete made;
	}
}

void TestCounter()
{
	int const before = CommandClass::Array.Count;
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Gamma1::Add_Commands();
	Check("gamma2: no FPS command", Command("AresFPSCounter") == nullptr);
	Drop_Commands(before);

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Gamma1::Add_Commands();
	CommandClass * const fps = Command("AresFPSCounter");
	Check("gamma3: the FPS command added", fps != nullptr && CommandClass::Array.Count == before + 5);
	Check("gamma3: hidden at first", !Library::Gamma3::Fps_Shown());
	if (fps != nullptr) {
		fps->Execute(0);
	}
	Check("gamma3: the command shows it", Library::Gamma3::Fps_Shown());

	FPSCounter::CurrentFrameRate = 57;
	FPSCounter::TotalFramesElapsed = 600;
	FPSCounter::TotalTimeElapsed = 10;
	WideChar text[0x40];
	Library::Gamma3::Fps_Text(text, 0x40);
	Check("gamma3: the current and average rate", Narrow(text) == "FPS: 57  Average: 60");
	FPSCounter::TotalTimeElapsed = 0;
	Library::Gamma3::Fps_Text(text, 0x40);
	Check("gamma3: no average before a second", Narrow(text) == "FPS: 57  Average: 0");
	Library::Gamma3::Fps_Text(text, 8);
	Check("gamma3: cut to the room", Narrow(text) == "FPS: 57");
	Library::Gamma3::Draw_Fps(nullptr); // no surface: nothing

	if (fps != nullptr) {
		fps->Execute(0);
	}
	Check("gamma3: again hides it", !Library::Gamma3::Fps_Shown());
	Library::Gamma3::Toggle_Fps();
	Library::Clear();
	Check("gamma3: Clear hides it", !Library::Gamma3::Fps_Shown());
	Drop_Commands(before);
	FPSCounter::CurrentFrameRate = 0;
	FPSCounter::TotalFramesElapsed = 0;
}

void TestTriples()
{
	WeaponTypeClass & weapon = *new WeaponTypeClass("G3BEAM"); // kept
	CCINIClass ini;
	ini.WriteString("G3BEAM", "IsRadBeam", "yes");
	ini.WriteString("G3BEAM", "Beam.Color", "255,0");
	auto const read = [&]() {
		Logged.clear();
		Library::Read_Weapon_Type(&weapon, &ini);
		return Logged;
	};
	void (*const sink)(char const *) = Debug::LogSink;
	Debug::LogSink = Capture;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: two numbers, nothing logged", read().find("Beam.Color") == std::string::npos);

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	std::string const line = read();
	Check("gamma3: two numbers logged", line.find("[G3BEAM]Beam.Color=255,0: three comma-separated numbers expected")
		!= std::string::npos);
	ini.WriteString("G3BEAM", "Beam.Color", "255,0,0");
	Check("gamma3: three numbers, nothing logged", read().find("Beam.Color") == std::string::npos);

	Debug::LogSink = sink;
	Library::Clear();
}

void TestObserver()
{
	HouseTypeClass & land = *new HouseTypeClass("G3OBSLAND"); // kept: types outlive the arrays
	HouseTypeClass & plain = *new HouseTypeClass("G3OBSPLAIN");
	HouseTypeClass & odd = *new HouseTypeClass("G3OBSODD");
	CCINIClass ini;
	ini.WriteString("G3OBSLAND", "File.ObserverBackground", "ObsBack.PCX");
	ini.WriteString("G3OBSLAND", "File.ObserverFlag", "G3Flag.shp");
	ini.WriteString("G3OBSLAND", "File.ObserverFlagAltPalette", "yes");
	ini.WriteString("G3OBSPLAIN", "Name", "Plain");
	ini.WriteString("G3OBSODD", "File.ObserverFlag", "flag.tga");

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Gamma3::Read_Observer_Keys(&ini);
	Check("gamma2: no observer pictures", Library::Gamma3::Observer_File(&land, false) == nullptr
		&& Library::Gamma3::Observer_File(&land, true) == nullptr && !Library::Gamma3::Observer_Alt_Palette(&land));

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Gamma3::Read_Observer_Keys(&ini);
	char const * const back = Library::Gamma3::Observer_File(&land, false);
	char const * const flag = Library::Gamma3::Observer_File(&land, true);
	Check("gamma3: the background, lower case", back != nullptr && std::strcmp(back, "obsback.pcx") == 0);
	Check("gamma3: the flag and its palette", flag != nullptr && std::strcmp(flag, "g3flag.shp") == 0
		&& Library::Gamma3::Observer_Alt_Palette(&land));
	Check("gamma3: a country without keys, gamemd's", Library::Gamma3::Observer_File(&plain, false) == nullptr
		&& !Library::Gamma3::Draw_Observer_Piece(&plain, true, Point2D{0, 0}));
	Check("gamma3: another extension, gamemd's", !Library::Gamma3::Draw_Observer_Piece(&odd, true, Point2D{0, 0}));
	Library::Clear();
	Check("gamma3: forgotten by Clear", Library::Gamma3::Observer_File(&land, false) == nullptr);
}

} // namespace

int main()
{
	TestCounter();
	TestTriples();
	TestObserver();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
