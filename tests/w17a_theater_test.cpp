// Theater::Init (wave 17a): the scenario's theater set, the theater
// archives opened (the MD one for snow only), the theater and unit
// palettes read (or the ramp without a file), the reports of progress,
// and TechnoTypeClass::GeneratePalettes. Expected values by hand from the
// disassembly. The palettes are files the test writes into the working
// directory (URBANN.PAL and UNITUBN.PAL, theater 4); the archives are
// made without files (empty, outside MIXes). The progress reports
// (SessionClass::SetProgress, then ProgressScreenClass::SetPlayerProgress,
// real since wave 17b) are seen where the screen is redrawn: the screen has
// a window, sent WM_PAINT (Platform::SendMessageHandler records the own
// progress then); a report below the progress shown raises nothing.
// Game::CallBack (0x48D080, real since wave 19a) is counted at its in-game
// movie question (tests/w19l_callbackprobe.h). Not exercised: the
// colour schemes' light tables (no schemes are listed, so neither the
// remake nor the progress over them runs).
// VERIFIES 0x5349C0
// VERIFIES 0x717840
#include "w19l_callbackprobe.h"

#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "platform/window.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"
#include "ui/progressscreenclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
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

std::vector<int> progress;
int callbacks = 0;
char screenWindow = 0; // the progress screen's window (a tag)

std::intptr_t Repainted(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (window == &screenWindow && message == 0xF) { // WM_PAINT
		progress.push_back(static_cast<int>(ProgressScreenClass::Instance.PlayerProgresses[0]));
	}
	return 0;
}

char const * NameOf(MixFileClass const * archive)
{
	return archive != nullptr && archive->FileName != nullptr ? archive->FileName : "";
}

bool Is(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

void WriteFile(char const * name, unsigned char const * bytes, int size)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, size);
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

void Close(MixFileClass *& archive)
{
	delete archive;
	archive = nullptr;
}

void CloseAll()
{
	Close(MixFileClass::THEATER_TEMPERAT);
	Close(MixFileClass::THEATER_TEMPERATMD);
	Close(MixFileClass::THEATER_TEM);
	Close(MixFileClass::THEATER_ISOTEMP);
	Close(MixFileClass::THEATER_ISOTEM);
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	CallBackProbe::Probe breathe([] { ++callbacks; });
	// One player whose whole is 100: a report of p per cent sets p (100 x
	// 0.01 chops to 1.0 exactly).
	ProgressScreenClass & screen = ProgressScreenClass::Instance;
	screen.MainProgress = 100.0;
	screen.TotalPlayers = 1;
	screen.PlayerProgresses[0] = 0.0;
	screen.field_60 = false;
	screen.LoadManager = nullptr;
	screen.hWnd = &screenWindow;
	Platform::SendMessageHandler = &Repainted;

	// The types: one without a palette file, one with a name no palette
	// answers (null).
	// (Made with new and never freed: a type's destructor announces itself
	// to the rules, which this test does not have.)
	UnitTypeClass & plain = *new UnitTypeClass;
	UnitTypeClass & painted = *new UnitTypeClass;
	auto * const sentinel = reinterpret_cast<DynamicVectorClass<ColorScheme *> *>(&plain);
	plain.Palette = sentinel;
	painted.Palette = sentinel;
	std::strcpy(painted.PaletteFile, "NOSUCH");
	TechnoTypeClass * typeItems[2] = {&plain, &painted};
	DynamicVectorClass<TechnoTypeClass *> & types = TechnoTypeClass::Array;
	TechnoTypeClass ** const savedItems = types.Items;
	int const savedCount = types.Count;
	types.Items = typeItems;
	types.Count = 2;

	// The theater already loaded: only the scenario's field and 8 %.
	Theater::LastTheater = 0;
	scenario.Theater = 3;
	Theater::Init(0);
	Check("loaded already: the scenario's theater", scenario.Theater == 0);
	// (SessionClass::SetProgress ends with a Game::CallBack of its own.)
	Check("loaded already: 8 % only", progress.size() == 1 && progress[0] == 8 && callbacks == 1);
	Check("loaded already: no archive", MixFileClass::THEATER_TEMPERAT == nullptr && MixFileClass::THEATER_ISOTEM == nullptr);
	Check("loaded already: the types untouched", painted.Palette == sentinel);

	// Temperate, no files: the four archives, no MD one; the ramp.
	Theater::LastTheater = -1;
	progress.clear();
	screen.PlayerProgresses[0] = 0.0;
	callbacks = 0;
	for (int i = 0; i < 256; ++i) {
		FileSystem::UnitPalette[i] = ColorStruct{1, 2, 3};
	}
	FileSystem::TEMPERAT_PAL_Copy[7] = ColorStruct{9, 9, 9};
	Theater::Init(0);
	Check("temperate: the archives", std::strcmp(NameOf(MixFileClass::THEATER_TEMPERAT), "TEMPERAT.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_TEM), "TEM.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_ISOTEMP), "ISOTEMP.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_ISOTEM), "ISOTEMMD.MIX") == 0
		&& MixFileClass::THEATER_TEMPERATMD == nullptr);
	// Reported 8, 6, 12 and 25: the 6 is below the 8 shown, so not raised.
	Check("temperate: 8, (6), 12, 25", progress == std::vector<int>{8, 12, 25} && screen.PlayerProgresses[0] == 25.0);
	Check("temperate: one callback (no schemes) and the four reports' own", callbacks == 1 + 4);
	BytePalette const & pal = FileSystem::TEMPERAT_PAL;
	Check("no file: the ramp (red i, green 255 - i, blue 4i)", Is(pal[0], 0, 255, 0) && Is(pal[1], 1, 254, 4)
		&& Is(pal[100], 100, 155, 144) && Is(pal[255], 255, 0, 252));
	Check("the copy", std::memcmp(&FileSystem::TEMPERAT_PAL_Copy, &pal, sizeof pal) == 0);
	Check("no unit palette: still times four", Is(FileSystem::UnitPalette[0], 4, 8, 12) && Is(FileSystem::UnitPalette[255], 4, 8, 12));
	Check("the types: a palette file asked for", painted.Palette == nullptr && plain.Palette == sentinel);
	Check("LastTheater unchanged", Theater::LastTheater == -1 && scenario.Theater == 0);

	// Snow: the MD archive too, the others replaced.
	progress.clear();
	Theater::Init(1);
	Check("snow: the archives", std::strcmp(NameOf(MixFileClass::THEATER_TEMPERATMD), "SNOWMD.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_TEMPERAT), "SNOW.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_TEM), "SNO.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_ISOTEMP), "ISOSNOW.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::THEATER_ISOTEM), "ISOSNOMD.MIX") == 0);
	// Another theater after snow: the MD archive goes.
	Theater::Init(2);
	Check("urban after snow: no MD archive", MixFileClass::THEATER_TEMPERATMD == nullptr
		&& std::strcmp(NameOf(MixFileClass::THEATER_TEMPERAT), "URBAN.MIX") == 0);

	// New urban with both palettes on disk: each component times four.
	unsigned char theaterBytes[0x300];
	unsigned char unitBytes[0x300];
	for (int i = 0; i < 0x300; ++i) {
		theaterBytes[i] = static_cast<unsigned char>(i % 63);
		unitBytes[i] = static_cast<unsigned char>((i * 7) % 61);
	}
	WriteFile("URBANN.PAL", theaterBytes, sizeof theaterBytes);
	WriteFile("UNITUBN.PAL", unitBytes, sizeof unitBytes);
	callbacks = 0;
	Theater::Init(4);
	Check("files: the theater palette", Is(pal[0], 0, 4, 8) && Is(pal[21], (63 % 63) * 4, (64 % 63) * 4, (65 % 63) * 4)
		&& Is(pal[255], (765 % 63) * 4, (766 % 63) * 4, (767 % 63) * 4));
	Check("files: the copy", std::memcmp(&FileSystem::TEMPERAT_PAL_Copy, &pal, sizeof pal) == 0);
	// The unit palette read, then times four (bytes below 64 stay exact).
	Check("files: the unit palette", Is(FileSystem::UnitPalette[0], 0, 28, 56)
		&& Is(FileSystem::UnitPalette[10], ((30 * 7) % 61) * 4, ((31 * 7) % 61) * 4, ((32 * 7) % 61) * 4));
	Check("files: one callback and the four reports' own", callbacks == 1 + 4);
	RemoveFile("URBANN.PAL");
	RemoveFile("UNITUBN.PAL");

	CloseAll();
	MixFileClass::DestroyCache();
	types.Items = savedItems;
	types.Count = savedCount;
	Theater::LastTheater = -1;
	ScenarioClass::Instance = savedScenario;
	Platform::SendMessageHandler = nullptr;
	screen.hWnd = nullptr;
	screen.TotalPlayers = 0;
	screen.MainProgress = 0.0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_theater: all passed\n");
	return 0;
}
