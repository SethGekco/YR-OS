// Wave 22a foundation, the frontier: BitText's constructor (its work as
// BitText::Construct: the game font made from GAME.FNT, here a file that
// is not there, so a font of the defaults), the random map settings
// clamped (MapSeedClass::Clamp_Settings) and the game options saved
// (GameOptionsClass::Save_Settings and what it writes,
// Save_Settings_To). The save writes RA2MD.INI into the working
// directory: the test runs it in a directory of its own under the
// system's temporary directory and removes it after. Expected values by
// hand from the disassembly. The shell's palette loader
// (MSFont::Load_Palette) reads a palette file the test writes in that
// same directory, its drawer made on a small 16-bit stand-in primary.
// VERIFIES 0x434AD0
// VERIFIES 0x5975E0
// VERIFIES 0x5FAD10
// VERIFIES 0x5CB590
#include "bitfont/bitfont.h"
#include "convert/convertclass.h"
#include "game/gameoptionsclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mapseed/mapseedclass.h"
#include "graphics/surface.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "shell/msfont.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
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

void TestBitText()
{
	BitFont * const before = BitFont::Instance;
	BitText::Construct();
	BitFont * const font = BitFont::Instance;
	Check("bittext: a new font", font != nullptr && font != before);
	Check("bittext: no GAME.FNT here, the defaults", font != nullptr && font->InternalPTR == nullptr
		&& font->Color == 0x7FFF && font->DefaultColor2 == 0x3555 && font->TabWidth == 0x40 && font->Bool_40
		&& font->field_41 && font->GlyphRowBytes == 1 && font->LineHeight == 1 && font->CharSpacing == 1);
	delete font;
	BitFont::Instance = before;
}

void TestClamp()
{
	MapSeedClass seed;
	seed.Theater = 99;
	seed.MapType = 5;
	seed.Resources = 4;
	seed.Ruggedness = 101;
	seed.Time = -1;
	seed.WaterAmount = -5;
	seed.NumPlayers = 1;
	seed.Tiberium = 0;
	seed.TiberiumLayout = 100;
	seed.Vegetation = 200;
	seed.UrbanPresence = -100;
	seed.Width = 3;
	seed.Height = 4;
	seed.Accessibility = 0;
	seed.RegionSize = 1000;
	seed.Seed = 0x10000;
	seed.Clamp_Settings();
	Check("clamp: the tops", seed.MapType == 4 && seed.Resources == 3 && seed.Ruggedness == 100 && seed.Vegetation == 100
		&& seed.Height == 3 && seed.RegionSize == 100 && seed.Seed == 0xFFFF);
	Check("clamp: the bottoms", seed.Time == 0 && seed.WaterAmount == 0 && seed.NumPlayers == 2 && seed.Tiberium == 1
		&& seed.UrbanPresence == 0);
	Check("clamp: in range kept", seed.TiberiumLayout == 100 && seed.Width == 3 && seed.Accessibility == 0);
	Check("clamp: Theater left", seed.Theater == 99);
	seed.NumPlayers = 9;
	seed.Seed = -1;
	seed.MapType = -3;
	seed.Clamp_Settings();
	Check("clamp: again", seed.NumPlayers == 8 && seed.Seed == 0 && seed.MapType == 0);
}

void Fill(GameOptionsClass & options)
{
	options.GameSpeed = 4;
	options.Difficulty = 1;
	options.CampDifficulty = 2;
	options.ScrollMethod = 1;
	options.ScrollRate = 3;
	options.AutoScroll = true;
	options.DetailLevel = 2;
	options.SidebarCameoText = false;
	options.UnitActionLines = true;
	options.ShowHidden = true;
	options.Tooltips = false;
	options.ScreenWidth = 1024;
	options.ScreenHeight = 768;
	options.StretchMovies = true;
	options.SoundVolume = 0.5f;
	options.VoiceVolume = 0.25f;
	options.MovieVolume = 0.75f;
	options.IsScoreRepeat = true;
	options.InGameMusic = false;
	options.IsScoreShuffle = true;
	options.SoundLatency = -2; // 0xFFFE: written as 65534
	options.Socket = 0x100;
	options.LastUnlockedSovMovie = 2;
	options.LastUnlockedAllMovie = -1;
	options.NetCard = 7;
	std::snprintf(options.NetID, sizeof options.NetID, "%s", "");
}

// "3 0" with every character complemented.
bool IsUnlocked(WideChar const * text)
{
	return text[0] == static_cast<WideChar>(~u'3') && text[1] == static_cast<WideChar>(~u' ')
		&& text[2] == static_cast<WideChar>(~u'0') && text[3] == 0;
}

void TestSaveTo()
{
	GameOptionsClass options;
	Fill(options);
	std::snprintf(options.NetID, sizeof options.NetID, "%s", "1.2.3.4");
	CCINIClass ini;
	options.Save_Settings_To(ini);
	Check("options: [Options]", ini.ReadInteger("Options", "GameSpeed", -1) == 4
		&& ini.ReadInteger("Options", "Difficulty", -1) == 1 && ini.ReadInteger("Options", "CampDifficulty", -1) == 2
		&& ini.ReadInteger("Options", "ScrollMethod", -1) == 1 && ini.ReadInteger("Options", "ScrollRate", -1) == 3
		&& ini.ReadBool("Options", "AutoScroll", false) && ini.ReadInteger("Options", "DetailLevel", -1) == 2
		&& !ini.ReadBool("Options", "SidebarCameoText", true) && ini.ReadBool("Options", "UnitActionLines", false)
		&& ini.ReadBool("Options", "ShowHidden", false) && !ini.ReadBool("Options", "ToolTips", true));
	Check("options: [Video]", ini.ReadInteger("Video", "ScreenWidth", -1) == 1024
		&& ini.ReadInteger("Video", "ScreenHeight", -1) == 768 && ini.ReadBool("Video", "StretchMovies", false));
	Check("options: [Audio]", ini.ReadDouble("Audio", "SoundVolume", -1.0) == 0.5
		&& ini.ReadDouble("Audio", "VoiceVolume", -1.0) == 0.25 && ini.ReadDouble("Audio", "ScoreVolume", -1.0) == 0.75
		&& ini.ReadBool("Audio", "IsScoreRepeat", false) && ini.ReadBool("Audio", "IsScoreShuffle", false)
		&& ini.ReadInteger("Audio", "SoundLatency", -1) == 65534 && !ini.ReadBool("Audio", "InGameMusic", true));
	char destNet[32] = {};
	ini.ReadString("Network", "DestNet", "", destNet, sizeof destNet);
	WideChar netID[16] = {};
	ini.ReadUnicodeString("Network", "NetID", u"", netID, 16);
	Check("options: [Network]", ini.ReadInteger("Network", "Socket", -1) == 0x100
		&& ini.ReadInteger("Network", "NetCard", -1) == 7 && std::strcmp(destNet, "1.2.3.4") == 0 && IsUnlocked(netID));
	// The order of [Options]' keys.
	char const * const order[] = {"GameSpeed", "Difficulty", "CampDifficulty", "ScrollMethod", "ScrollRate", "AutoScroll",
		"DetailLevel", "SidebarCameoText", "UnitActionLines", "ShowHidden", "ToolTips"};
	bool inOrder = true;
	for (int i = 0; i < 11; ++i) {
		char const * const key = ini.GetKeyName("Options", i);
		inOrder = inOrder && key != nullptr && std::strcmp(key, order[i]) == 0;
	}
	char const * const audio[] = {"SoundVolume", "VoiceVolume", "ScoreVolume", "IsScoreRepeat", "IsScoreShuffle",
		"SoundLatency", "InGameMusic"};
	for (int i = 0; i < 7; ++i) {
		char const * const key = ini.GetKeyName("Audio", i);
		inOrder = inOrder && key != nullptr && std::strcmp(key, audio[i]) == 0;
	}
	Check("options: the keys in order", inOrder);
}

void TestSave()
{
	namespace fs = std::filesystem;
	fs::path const saved = fs::current_path();
	fs::path const dir = fs::temp_directory_path() / "w22a_frontier_options";
	fs::remove_all(dir);
	fs::create_directories(dir);
	fs::current_path(dir);

	GameOptionsClass options;
	Fill(options);
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.Socket = 0;
	SessionClass::Instance.HasDestNet = 0;
	options.Save_Settings();
	std::ifstream in(dir / "RA2MD.INI", std::ios::binary);
	std::stringstream text;
	text << in.rdbuf();
	// Closed now: Windows refuses to delete a file still open (the clean-up
	// below).
	in.close();
	std::string const file = text.str();
	Check("save: RA2MD.INI written", file.find("[Options]") != std::string::npos
		&& file.find("GameSpeed=4") != std::string::npos && file.find("[Network]") != std::string::npos
		&& file.find("NetCard=7") != std::string::npos);
	Check("save: then the network settings (socket 0x100 + 0x4000, bytes swapped)", ipx.Socket == 0x0041
		&& SessionClass::Instance.HasDestNet == 0);
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);

	// The palette: entry i of the file is (i & 0x3F, 0x40 | i & 0x3F,
	// 0xFF); moved up two bits in 8 bits: (i & 0x3F) * 4 twice, 0xFC.
	{
		std::ofstream out(dir / "W22A.PAL", std::ios::binary);
		for (int i = 0; i < 0x100; ++i) {
			char const entry[3] = {static_cast<char>(i & 0x3F), static_cast<char>(0x40 | (i & 0x3F)),
				static_cast<char>(0xFF)};
			out.write(entry, 3);
		}
	}
	BSurface primary(4, 4);
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	Wstring const name("W22A.PAL");
	ConvertClass * const drawer = MSFont::Load_Palette(name);
	bool entries = true;
	for (int i = 0; i < 0x100; ++i) {
		ColorStruct const & color = MSFont::Palette.Entries[i];
		entries = entries && color.R == ((i & 0x3F) << 2) && color.G == ((i & 0x3F) << 2) && color.B == 0xFC;
	}
	Check("palette: a drawer", drawer != nullptr);
	Check("palette: the entries moved up two bits", entries);
	delete drawer;
	MSFont::Palette.Entries[5].R = 77;
	Check("palette: no file, nothing", MSFont::Load_Palette(Wstring("W22A_NONE.PAL")) == nullptr
		&& MSFont::Palette.Entries[5].R == 77);
	Check("palette: no name, nothing", MSFont::Load_Palette(Wstring()) == nullptr);
	DSurface::Primary = savedPrimary;

	fs::current_path(saved);
	fs::remove_all(dir);
}

} // namespace

int main()
{
	TestBitText();
	TestClamp();
	TestSaveTo();
	TestSave();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22a frontier: all passed\n");
	return 0;
}
