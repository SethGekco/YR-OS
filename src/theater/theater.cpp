#include "theater/theater.h"

#include "platform/stricmp.h"

// The bytes at 0x7E1B78 + 0x70 * n.
Theater const Theater::Array[6] = {
	{"TEMPERATE", "Name:Temperate", "TEMPERAT", "ISOTEMP", "ISOTEM", "TEM", "MMT", "T", 1.0f, 1.6f, 1.0, -1, 0},
	{"SNOW", "Name:Snow", "SNOW", "ISOSNOW", "ISOSNO", "SNO", "MMS", "A", 0.8f, 1.1f, 0.75, -1, 0},
	{"URBAN", "Name:Urban", "URBAN", "ISOURB", "ISOURB", "URB", "MMU", "U", 1.0f, 1.6f, 1.0, 0, 0},
	{"DESERT", "Name:Desert", "DESERT", "ISODES", "ISODES", "DES", "MMD", "D", 1.0f, 1.6f, 1.0, -1, 0},
	{"NEWURBAN", "Name:New Urban", "URBANN", "ISOUBN", "ISOUBN", "UBN", "MMT", "N", 1.0f, 1.6f, 1.0, -1, 0},
	{"LUNAR", "Name:Lunar", "LUNAR", "ISOLUN", "ISOLUN", "LUN", "MML", "L", 1.0f, 1.6f, 1.0, -1, 0},
};
static_assert(sizeof(Theater) == 0x70, "Theater is 0x70 bytes");

int Theater::LastTheater = -1; // 0x822CF8

// gamemd 0x48DBE0 Theater::FindIndex(char const *)
int Theater::FindIndex(char const * id)
{
	// The original walks the table from "TEMPERATE" to its end address
	// (0x7E1E18) and passes a null ID straight to _stricmp; null is
	// answered with -1 here.
	if (id != nullptr) {
		for (int i = 0; i < 6; ++i) {
			if (Platform_Stricmp(id, Array[i].ID) == 0) {
				return i;
			}
		}
	}
	return -1;
}

#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "game/game.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

#include <cstdio>

namespace {

// One theater archive replaced: the old one deleted (slot 0 with 1), the
// new one made (operator new 0x28, 0x5B3C20 with the game's key); null
// when there is no memory.
void Reopen(MixFileClass *& archive, char const * name)
{
	if (archive != nullptr) {
		delete archive;
	}
	archive = GameNew<MixFileClass>(name, &MixFileClass::ArchiveKey); // 0x886980
}

} // namespace

// gamemd 0x5349C0 Theater::Init(TheaterType)
void Theater::Init(int theater)
{
	// 0x7E1B78 + 0x70 * theater, not checked: a theater outside the table
	// reads the bytes around it.
	Theater const * where = Array + theater; // unchecked
	if constexpr (Fixes::Enabled) {
		// FIX TheaterOutsideTable: the executable reads a theater outside the table from the bytes around it (0x7E1B78 + 0x70 * theater); C++ cannot reproduce those bytes (the default reads around this table); this gives such a theater empty names.
		static Theater const none{};
		if (theater < 0 || theater >= 6) {
			where = &none;
		}
	}
	Theater const & entry = *where;
	// wsprintfA (0x7E14B0) into 16-byte buffers: "%s.MIX" (0x827D64) and
	// "%sMD.MIX" (0x827D58).
	char control[16];
	char art[16];
	char extension[16];
	char paletteMD[16];
	char controlMD[16];
	std::snprintf(control, sizeof control, "%s.MIX", entry.ControlFileName);
	std::snprintf(art, sizeof art, "%s.MIX", entry.ArtFileName);
	std::snprintf(extension, sizeof extension, "%s.MIX", entry.Extension);
	std::snprintf(paletteMD, sizeof paletteMD, "%sMD.MIX", entry.PaletteFileName);
	std::snprintf(controlMD, sizeof controlMD, "%sMD.MIX", entry.ControlFileName);
	// ("Init theater %s\n" goes to 0x4068E0, an empty function.)
	ScenarioClass::Instance->Theater = theater; // 0xA8B230 +0x1258
	SessionClass::Instance.SetProgress(8);      // 0xA8B238; 0x69AE90
	if (ScenarioClass::Instance->Theater == LastTheater) { // read back; 0x822CF8
		return;
	}
	if (MixFileClass::THEATER_TEMPERATMD != nullptr) {
		delete MixFileClass::THEATER_TEMPERATMD;
	}
	MixFileClass::THEATER_TEMPERATMD = nullptr;
	if (ScenarioClass::Instance->Theater == 1) { // snow
		MixFileClass::THEATER_TEMPERATMD = GameNew<MixFileClass>(controlMD, &MixFileClass::ArchiveKey);
		MixFileClass::Stub_5B43F0(0);
	}
	Reopen(MixFileClass::THEATER_TEMPERAT, control);
	Reopen(MixFileClass::THEATER_TEM, extension);
	MixFileClass::Stub_5B43F0(0);
	MixFileClass::Stub_5B43F0(0);
	SessionClass::Instance.SetProgress(6);
	Reopen(MixFileClass::THEATER_ISOTEM, paletteMD);
	Reopen(MixFileClass::THEATER_ISOTEMP, art);
	SessionClass::Instance.SetProgress(12);

	// The theater palette ("%s.PAL", 0x827D3C, into the first buffer).
	std::snprintf(control, sizeof control, "%s.PAL", entry.ControlFileName);
	unsigned char const * data = static_cast<unsigned char const *>(MixFileClass::Retrieve(control, false)); // 0x5B40B0
	BytePalette & palette = FileSystem::TEMPERAT_PAL; // 0x885780
	for (int i = 0; i < 0x100; ++i) {
		ColorStruct & color = palette[i];
		if (data == nullptr) {
			// No file: red the index, green 255 less it, blue four times
			// it (as a byte). Quirk kept: not a grey ramp.
			color.R = static_cast<unsigned char>(i);
			color.G = static_cast<unsigned char>(0xFF - i);
			color.B = static_cast<unsigned char>(i << 2);
		} else {
			color.R = static_cast<unsigned char>(data[3 * i] << 2);
			color.G = static_cast<unsigned char>(data[3 * i + 1] << 2);
			color.B = static_cast<unsigned char>(data[3 * i + 2] << 2);
		}
	}
	FileSystem::TEMPERAT_PAL_Copy = palette; // 0x885A80; 0x6260D0

	// The unit palette ("UNIT%s.PAL", 0x827D30).
	std::snprintf(control, sizeof control, "UNIT%s.PAL", entry.Extension);
	BytePalette const * const units = static_cast<BytePalette const *>(MixFileClass::Retrieve(control, false));
	Game::CallBack(); // 0x48D080
	if (units != nullptr) {
		FileSystem::UnitPalette = *units; // 0x886380; 0x6260D0
	}
	// Quirk kept: times four whether a file was found or not.
	for (int i = 0; i < 0x100; ++i) {
		ColorStruct & color = FileSystem::UnitPalette[i];
		color.R = static_cast<unsigned char>(color.R << 2);
		color.G = static_cast<unsigned char>(color.G << 2);
		color.B = static_cast<unsigned char>(color.B << 2);
	}

	// Every scheme's light table, the progress from 12 toward 25 in
	// thirteen steps of a thirteenth of the schemes each.
	int const step = ColorScheme::Array.Count / 13; // 0xB054E0
	int shown = 12;
	for (int i = 0; i < ColorScheme::Array.Count; ++i) {
		ColorScheme::Array.Items[i]->RemakeLightConvert(&FileSystem::UnitPalette, &FileSystem::TEMPERAT_PAL, 1000, 1000,
			1000); // 0xB054D4; 0x68C860
		// The executable divides by the step, which is 0 with fewer than
		// 13 schemes (a divide error).
		bool divide = true;
		if constexpr (Fixes::Enabled) {
			// FIX TheaterProgressStepZero: the executable divides the
			// scheme's index by the step unchecked, a divide error with
			// fewer than 13 colour schemes (the step 0); this leaves the
			// progress as it was then.
			divide = step != 0;
		}
		if (divide) {
			int progress = i / step + 12;
			if (progress >= 25) {
				progress = 25;
			}
			if (progress != shown) {
				SessionClass::Instance.SetProgress(progress);
				shown = progress;
			}
		}
		Game::CallBack();
	}
	ColorScheme::SetPaletteTheater(theater); // 0x6267A0
	TechnoTypeClass::GeneratePalettes();     // 0x717840
	SessionClass::Instance.SetProgress(25);
}
