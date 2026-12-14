#include "library/gamma6.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "text/stricmp.h"
#include "theme/themeclass.h"
#include "ui/pcx.h"

#include <cstdio>
#include <new>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's score screens
// (new/sidescountries/scorescreens: [Side] CampaignScore.*,
// MultiplayerScore.*, GraphicalText.*); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

enum Key
{
	CampaignBackground,
	CampaignTransition,
	CampaignAnimation,
	CampaignPalette,
	UnderParTheme,
	OverParTheme,
	MultiplayerBackground,
	MultiplayerPalette,
	MultiplayerBars,
	WinTheme,
	LoseTheme,
	TextImage,
	TextPalette,
	KeyCount
};

char const * const Keys[KeyCount] = {
	"CampaignScore.Background",
	"CampaignScore.Transition",
	"CampaignScore.Animation",
	"CampaignScore.Palette",
	"CampaignScore.UnderParTheme",
	"CampaignScore.OverParTheme",
	"MultiplayerScore.Background",
	"MultiplayerScore.Palette",
	"MultiplayerScore.Bars",
	"MultiplayerScore.WinTheme",
	"MultiplayerScore.LoseTheme",
	"GraphicalText.Image",
	"GraphicalText.Palette",
};

struct SideScore
{
	std::string Values[KeyCount];
	// The graphical text, loaded on first use (Reset frees it).
	bool TextLoaded = false;
	SHPStruct * TextShape = nullptr;
	bool TextAllocated = false;
	BytePalette * TextColours = nullptr;
	ConvertClass * TextConvert = nullptr;
};

std::unordered_map<int, SideScore> Scores; // by side index

std::string const * Value(int side, Key key)
{
	auto const found = Scores.find(side);
	if (found == Scores.end() || found->second.Values[key].empty()) {
		return nullptr;
	}
	return &found->second.Values[key];
}

char const * File(int side, Key key, char const * fallback)
{
	std::string const * const value = In_Series() ? Value(side, key) : nullptr;
	return value != nullptr ? value->c_str() : fallback;
}

// A theme by name; "none" (any case) none (-1, Play's no music); a name
// that is no theme -1 too (what FindIndex answers).
int Theme(int side, Key key, int fallback)
{
	std::string const * const value = In_Series() ? Value(side, key) : nullptr;
	if (value == nullptr) {
		return fallback;
	}
	if (Game_stricmp(value->c_str(), "none") == 0) {
		return -1;
	}
	return ThemeClass::Instance.FindIndex(value->c_str());
}

void Release_Text(SideScore & score)
{
	if (score.TextAllocated && score.TextShape != nullptr) {
		score.TextShape->~SHPStruct();
		::operator delete(score.TextShape);
	}
	score.TextShape = nullptr;
	score.TextAllocated = false;
	::operator delete(score.TextColours);
	score.TextColours = nullptr;
	delete score.TextConvert;
	score.TextConvert = nullptr;
	score.TextLoaded = false;
}

// GRFXTXT.PAL's way (Game::Init_Game): the six-bit file scaled to eight
// bits, then a one-shade drawer over the theater palette on the primary
// surface.
void Load_Text_Palette(char const * name, SideScore & score)
{
	CCFileClass file(name);
	if (!file.Exists(false)) {
		return;
	}
	int const size = file.GetFileSize();
	unsigned char * const data = static_cast<unsigned char *>(file.ReadWholeFile());
	file.Close();
	if (data == nullptr) {
		return;
	}
	BytePalette * const made = new (std::nothrow) BytePalette;
	if (made != nullptr) {
		// Entries past a short file's end black.
		for (int i = 0; i < 0x100; ++i) {
			unsigned char component[3] = {0, 0, 0};
			for (int c = 0; c < 3; ++c) {
				if (i * 3 + c < size) {
					component[c] = static_cast<unsigned char>(data[i * 3 + c] << 2);
				}
			}
			made->Entries[i].R = component[0];
			made->Entries[i].G = component[1];
			made->Entries[i].B = component[2];
		}
		score.TextColours = made;
		score.TextConvert = new (std::nothrow) ConvertClass(*made, FileSystem::TEMPERAT_PAL, DSurface::Primary, 1, false);
	}
	::operator delete(data);
}

SideScore * Text(int side)
{
	if (!In_Series()) {
		return nullptr;
	}
	auto const found = Scores.find(side);
	if (found == Scores.end()) {
		return nullptr;
	}
	SideScore & score = found->second;
	if (!score.TextLoaded) {
		score.TextLoaded = true;
		if (!score.Values[TextImage].empty()) {
			score.TextShape = static_cast<SHPStruct *>(
				FileSystem::LoadWholeFileEx(score.Values[TextImage].c_str(), score.TextAllocated));
		}
		if (!score.Values[TextPalette].empty()) {
			Load_Text_Palette(score.Values[TextPalette].c_str(), score);
		}
	}
	return &score;
}

int Player_Side()
{
	return ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->PlayerSideIndex : -1;
}

} // namespace

void Read_Side_Scores(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Reset_Score();
	}
	char value[0x40];
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		SideClass const * const type = SideClass::Array.Items[side];
		if (type == nullptr) {
			continue;
		}
		for (int key = 0; key < KeyCount; ++key) {
			if (ini->ReadString(type->ID, Keys[key], "", value, sizeof(value)) == 0) {
				continue;
			}
			SideScore & score = Scores[side];
			if (key == TextImage || key == TextPalette) {
				Release_Text(score);
			}
			score.Values[key] = value;
		}
	}
}

char const * Campaign_Score_File(int side, int which, char const * fallback)
{
	static Key const keys[4] = {CampaignBackground, CampaignTransition, CampaignAnimation, CampaignPalette};
	return which >= 0 && which < 4 ? File(side, keys[which], fallback) : fallback;
}

char const * Multiplayer_Score_File(int side, bool palette, char const * fallback)
{
	return File(side, palette ? MultiplayerPalette : MultiplayerBackground, fallback);
}

bool Score_Bar_File(int side, int bar, char * name, int size)
{
	std::string const * const pattern = In_Series() ? Value(side, MultiplayerBars) : nullptr;
	if (pattern == nullptr || bar < 0 || bar > 9 || size <= 0) {
		return false;
	}
	// Every ~~ the bar's number, 01 to 10.
	char number[4];
	std::snprintf(number, sizeof(number), "%02d", bar + 1);
	std::string made;
	for (std::size_t at = 0; at < pattern->size(); ++at) {
		if ((*pattern)[at] == '~' && at + 1 < pattern->size() && (*pattern)[at + 1] == '~') {
			made += number;
			++at;
		} else {
			made += (*pattern)[at];
		}
	}
	std::snprintf(name, size, "%s", made.c_str());
	return true;
}

BSurface * Score_Bar(int side, int bar)
{
	char name[0x50];
	if (!Score_Bar_File(side, bar, name, sizeof(name))) {
		return nullptr;
	}
	BSurface * picture = PCX::Instance.GetSurface(name, nullptr);
	if (picture == nullptr && PCX::Instance.ForceLoadFile(name, 2, 0)) {
		picture = PCX::Instance.GetSurface(name, nullptr);
	}
	return picture;
}

int Campaign_Score_Theme(bool underPar, int fallback)
{
	return Theme(Player_Side(), underPar ? UnderParTheme : OverParTheme, fallback);
}

int Multiplayer_Score_Theme(int fallback)
{
	bool const won = HouseClass::CurrentPlayer != nullptr && HouseClass::CurrentPlayer->IsWinner;
	return Theme(Player_Side(), won ? WinTheme : LoseTheme, fallback);
}

SHPStruct * Text_Shape(SHPStruct * fallback)
{
	SideScore const * const score = Text(Player_Side());
	return score != nullptr && score->TextShape != nullptr ? score->TextShape : fallback;
}

ConvertClass * Text_Convert(ConvertClass * fallback)
{
	SideScore const * const score = Text(Player_Side());
	return score != nullptr && score->TextConvert != nullptr ? score->TextConvert : fallback;
}

void Reset_Score()
{
	for (auto & entry : Scores) {
		Release_Text(entry.second);
	}
	Scores.clear();
}

} // namespace Gamma6
} // namespace Library
