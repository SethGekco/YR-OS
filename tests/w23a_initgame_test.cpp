// VERIFIES 0x52BA60
// VERIFIES 0x531680
// VERIFIES 0x530000
// VERIFIES 0x52CB50
// VERIFIES 0x5F76B0
// VERIFIES 0x7473E0
// VERIFIES 0x60D430
// VERIFIES 0x4F6EB0
//
// Wave 23a (foundation): the game's start-up (Game::Init_Game) three
// times: the CD given up (1), the command line's -CD without the
// secondary archives (-1), and all the way through (0) with the bulk data,
// the intro frame and the session's reset; then the pip shapes and the
// vehicles' one-time loading on their own. Expected values by hand from
// the disassembly.
//
// The files are written into this test's own directory (w23a_initgame.d):
// loose palette files the archives' lookup (MixFileClass::Retrieve) finds
// on disk. The searches go through the find-file shim (handlers answering
// listed names). The primary surface is a two-byte one (so the fade to
// black returns at once); the dialog frame is set up as in
// tests/w23a_mainmenu_test.cpp (empty, no shapes). The CD's message box is
// a dialog whose value the window-long handler answers with 1 (Cancel)
// as soon as the box hands it over. The dialog frame's art loader
// (OwnerDraw::LoadAllArt 0x72AA40, converted in wave 23b) runs for real:
// the frame counts as loaded, so it reads the dialogs' shapes (none here)
// and palettes (DIALOG.PAL, written into the test's directory); each
// load is seen as a new DIALOG.PAL convert, released after it is
// counted. The spotlight pictures (0x5FF420, real since wave 23b) are
// made. The mouse and the tool tips are doubles, the other surfaces
// small BSurfaces (the map's one-time set-up measures them); the audio
// clock is the millisecond one over a timeGetTime that moves 1,000 per
// reading.
#include "audio/audiocontroller.h"
#include "cddrive/cddrivemanagerclass.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "spotlight/spotlightclass.h"
#include "file/cdfileclass.h"
#include "file/filesystem.h"
#include "game/debugpages.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/init.h"
#include "graphics/pipshapes.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "graphics/voxeldraw.h"
#include "mix/mixfileclass.h"
#include "particle/particleclass.h"
#include "pending/seams_media.h"
#include "platform/findfile.h"
#include "platform/perfcounter.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "shell/msengine.h"
#include "session/sessionclass.h"
#include "shell/msfont.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "unit/unitclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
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

void Write(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
		std::fclose(file);
	}
}

// A palette file: byte k is `make(k)`.
template <typename F>
void WritePalette(char const * name, F make)
{
	std::vector<unsigned char> bytes(0x300);
	for (int k = 0; k < 0x300; ++k) {
		bytes[static_cast<std::size_t>(k)] = static_cast<unsigned char>(make(k));
	}
	Write(name, bytes);
}

// --- the find-file shim: per pattern, the names listed, in order ---

struct Found
{
	std::string Name;
	unsigned Attributes;
};
std::vector<std::string> patterns;
std::vector<Found> matches;
std::size_t nextMatch = 0;
int handle = 0x77;

void * FindFirst(char const * pattern, Platform::FindData * data)
{
	patterns.emplace_back(pattern);
	matches.clear();
	if (std::strcmp(pattern, "ECACHE*.MIX") == 0) {
		matches = {{"ECACHE01.MIX", Platform::FILE_ATTRIBUTE_NORMAL}, {"ECACHEH.MIX", 0x02},
			{"ECACHE02.MIX", Platform::FILE_ATTRIBUTE_NORMAL}};
	} else if (std::strcmp(pattern, "ELOCAL*.MIX") == 0) {
		matches = {{"ELOCALD", Platform::FILE_ATTRIBUTE_DIRECTORY}, {"ELOCAL01.MIX", Platform::FILE_ATTRIBUTE_NORMAL}};
	}
	nextMatch = 0;
	if (matches.empty()) {
		return Platform::Find_Invalid();
	}
	*data = Platform::FindData{};
	std::strcpy(data->FileName, matches[0].Name.c_str());
	data->Attributes = matches[0].Attributes;
	nextMatch = 1;
	return &handle;
}

int FindNext(void *, Platform::FindData * data)
{
	if (nextMatch >= matches.size()) {
		return 0;
	}
	*data = Platform::FindData{};
	std::strcpy(data->FileName, matches[nextMatch].Name.c_str());
	data->Attributes = matches[nextMatch].Attributes;
	++nextMatch;
	return 1;
}

int closed = 0;
int FindClose(void *)
{
	++closed;
	return 1;
}

// --- the message box: one dialog answering Cancel (1) at once ---

char Template = 0;
char Dialog = 0;
int TemplateId = 0;
int Made = 0;
std::vector<std::string> boxTexts;

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

void InstallBox()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		TemplateId = static_cast<int>(reinterpret_cast<std::uintptr_t>(name));
		return &Template;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * {
		++Made;
		return &Dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &Dialog && index == 8 && value != 0) {
			*reinterpret_cast<int *>(value) = 1; // Cancel
		}
		return 0;
	};
	Platform::DialogItemHandler = [](void *, int id) {
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x30000 + id));
	};
	Platform::SendMessageHandler = [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		if (message == 0x4B2) {
			boxTexts.push_back(Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void *) { return 1; };
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
}

// A hidden surface that does nothing (the dialog frame's).
struct Target : BSurface
{
	Target()
		: BSurface(32, 20)
	{
	}

	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

bool IsIdentity(Matrix3D const & m)
{
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			if (m.row[r][c] != (r == c ? 1.0F : 0.0F)) {
				return false;
			}
		}
	}
	return true;
}

bool Named(MixFileClass const * mix, char const * name)
{
	return mix != nullptr && mix->FileName != nullptr && std::strcmp(mix->FileName, name) == 0;
}

InputManagerClass input;

// The mouse: its calls in order ('H' hide, 'S' show, 'C' cursor set).
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) override
	{
		Calls += 'C';
		if (Image != nullptr) {
			return; // the first one kept
		}
		HotX = hotSpot->X;
		HotY = hotSpot->Y;
		Image = image;
		Frame = frame;
	}
	int GetRefCount() const override { return Count; }
	void ShowCursor() override
	{
		++Count;
		Calls += 'S';
	}
	void HideCursor() override
	{
		--Count;
		Calls += 'H';
	}
	int Count = 0;
	std::string Calls;
	int HotX = -1;
	int HotY = -1;
	SHPStruct * Image = nullptr;
	int Frame = -1;
};
Mouse mouse;

// The game's tool tips (WinMain makes them): the sidebar's set-up adds
// its tips.
class Tips : public ToolTipManager
{
public:
	explicit Tips(void * window) : ToolTipManager(window) {}
	WideChar const * GetToolTipText(unsigned) override { return u"Tip"; }
};

// The art loader's work seen: a DIALOG.PAL palette and convert made (one
// more load), released again so the next load is seen too.
void Count_Art(int & loads)
{
	if (OwnerDraw::DialogConvert != nullptr) {
		Check("art: DIALOG.PAL read", OwnerDraw::DialogPalette != nullptr && OwnerDraw::DialogPalette->Entries[1].R == 4
			&& OwnerDraw::DialogPalette->Entries[1].B == 12);
		++loads;
		OwnerDraw::ReleaseDialogPalettes();
	}
}

void TestCDGivenUp(int & artLoads)
{
	// The palettes before: UNITSNO.PAL and TEMPERAT.PAL exist, WAYPOINT.PAL
	// does not under the fix (the palette is kept, then scaled); the
	// executable copies a missing one from null, so here the file holds
	// the old palette's bytes.
	WritePalette("UNITSNO.PAL", [](int k) { return k & 0x3F; });
	WritePalette("TEMPERAT.PAL", [](int k) { return (k * 7) & 0xFF; });
	WritePalette("GRFXTXT.PAL", [](int) { return 0x10; });
	Write("GRFXTXT.SHP", {1, 2, 3, 4});
	Write("MOUSE.SHA", {9, 8, 7});
	for (int i = 0; i < 0x100; ++i) {
		FileSystem::WAYPOINT_PAL.Entries[i] = ColorStruct{static_cast<unsigned char>(i), 0x41, 0};
		VoxelDraw::Palette[i][0] = static_cast<unsigned char>(i);
		VoxelDraw::Palette[i][1] = static_cast<unsigned char>(0xFF - i);
		VoxelDraw::Palette[i][2] = 7;
	}
	if constexpr (!Fixes::Enabled) {
		WritePalette("WAYPOINT.PAL", [](int k) { return k % 3 == 0 ? k / 3 : k % 3 == 1 ? 0x41 : 0; });
	}
	FileSystem::BlackPalette.Entries[0] = ColorStruct{1, 2, 3};
	FileSystem::WhitePalette.Entries[0] = ColorStruct{9, 9, 9};
	VoxelDraw::UseShades = 5;
	VoxelDraw::UseBuffer = 7;
	Unsorted::VPLRead = false;
	Drawing::VoxelTransformMatrix = Matrix3D{};
	int const arrayBefore = MixFileClass::Array.Count;

	Seam::Media_NoCD = true;
	CDFileClass::First = nullptr;
	CDDriveManagerClass::Instance.Count = 0;
	Game::RequiredCD = 4;
	Made = 0;
	boxTexts.clear();
	patterns.clear();
	int const answer = Game::Init_Game();
	Check("cd: given up, 1", answer == 1);
	Check("cd: scenario and rules made", ScenarioClass::Instance != nullptr && RulesClass::Instance != nullptr);
	// The executable's constructor (0x6832C0): the flags reset (ore
	// spreads, bits 3 and 15), tech level 1, no campaign.
	Check("cd: the scenario as 0x6832C0 makes it", ScenarioClass::Instance != nullptr
		&& ScenarioClass::Instance->SpecialFlags == 0x8088u && ScenarioClass::Instance->TechLevel == 1
		&& ScenarioClass::Instance->CampaignIndex == -1);
	Count_Art(artLoads);
	Check("cd: the frame's art asked once", artLoads == 1);
	Check("cd: the redraw flag cleared", !MSEngine::RedrawPending);

	bool unitOk = true;
	bool temperatOk = true;
	bool waypointOk = true;
	bool voxelsOk = true;
	for (int i = 0; i < 0x100; ++i) {
		ColorStruct const & u = FileSystem::UnitPalette.Entries[i];
		unitOk = unitOk && u.R == static_cast<unsigned char>(((3 * i) & 0x3F) << 2)
			&& u.G == static_cast<unsigned char>(((3 * i + 1) & 0x3F) << 2)
			&& u.B == static_cast<unsigned char>(((3 * i + 2) & 0x3F) << 2);
		ColorStruct const & t = FileSystem::TEMPERAT_PAL.Entries[i];
		temperatOk = temperatOk && t.R == static_cast<unsigned char>(((3 * i) * 7) << 2)
			&& t.G == static_cast<unsigned char>(((3 * i + 1) * 7) << 2)
			&& t.B == static_cast<unsigned char>(((3 * i + 2) * 7) << 2);
		ColorStruct const & w = FileSystem::WAYPOINT_PAL.Entries[i];
		waypointOk = waypointOk && w.R == static_cast<unsigned char>(i << 2) && w.G == 4 && w.B == 0;
		ColorStruct const & v = FileSystem::VOXELS_PAL.Entries[i];
		voxelsOk = voxelsOk && v.R == VoxelDraw::Palette[i][0] && v.G == VoxelDraw::Palette[i][1]
			&& v.B == VoxelDraw::Palette[i][2];
	}
	Check("cd: UNITSNO.PAL times four", unitOk);
	Check("cd: TEMPERAT.PAL times four, the top bits gone", temperatOk);
	Check("cd: TEMPERAT_PAL copied twice", std::memcmp(&FileSystem::TEMPERAT_PAL_Copy, &FileSystem::TEMPERAT_PAL, 0x300) == 0
		&& std::memcmp(&MSFont::Palette, &FileSystem::TEMPERAT_PAL, 0x300) == 0);
	Check("cd: white's first entry black's", FileSystem::WhitePalette.Entries[0].R == 1
		&& FileSystem::WhitePalette.Entries[0].G == 2 && FileSystem::WhitePalette.Entries[0].B == 3);
	Check(Fixes::Enabled ? "cd: no WAYPOINT.PAL: the old one times four (fix)" : "cd: WAYPOINT.PAL (the old bytes) times four",
		waypointOk);
	Check("cd: the voxel colours as they are", voxelsOk);
	Check("cd: the voxel set-up", Game::Unknown_88741C == 0.9599027633666992F && Unsorted::VPLRead
		&& IsIdentity(Drawing::VoxelTransformMatrix) && VoxelDraw::LightAngle == 0.7853749990463257F
		&& VoxelDraw::UseShades == 1 && VoxelDraw::UseBuffer == 0);

	Check("cd: the drawers", FileSystem::x_PAL != nullptr && FileSystem::x_PAL->ShadeCount == 0x35
		&& ParticleClass::AnimPalette != nullptr && ParticleClass::AnimPalette->ShadeCount == 0x35
		&& ShapeButtonClass::PalettePal != nullptr && FileSystem::UNITx_PAL != nullptr
		&& FileSystem::CAMEO_PAL != nullptr && WWMouseClass::MousePalette != nullptr
		&& WWMouseClass::MousePalette->ShadeCount == 1);
	Check("cd: the ore drawer the units'", TerrainClass::TiberiumPalette == FileSystem::UNITx_PAL);
	Check("cd: GRFXTXT.PAL read whole, times four", FileSystem::GRFXTXT_PAL != nullptr
		&& FileSystem::GRFXTXT_PAL->Entries[5].R == 0x40 && FileSystem::GRFXTXT_PAL->Entries[255].B == 0x40);
	Check("cd: its drawer, one shade", FileSystem::GRFXTXT_Convert != nullptr && FileSystem::GRFXTXT_Convert->ShadeCount == 1);
	Check("cd: GRFXTXT.SHP read whole", FileSystem::GRFXTXT_SHP != nullptr
		&& reinterpret_cast<unsigned char const *>(FileSystem::GRFXTXT_SHP)[3] == 4);

	Check("cd: the cache searches", patterns == std::vector<std::string>{"ECACHE*.MIX", "ELOCAL*.MIX"} && closed == 2);
	Check("cd: three cache archives listed", MixFileClass::Array.Count == arrayBefore + 3
		&& Named(MixFileClass::Array.Items[arrayBefore], "ECACHE01.MIX")
		&& Named(MixFileClass::Array.Items[arrayBefore + 1], "ECACHE02.MIX")
		&& Named(MixFileClass::Array.Items[arrayBefore + 2], "ELOCAL01.MIX"));
	// The archives' lookup finds the loose file too (and keeps it): not
	// allocated for the caller.
	Check("cd: MOUSE.SHA through the archives' lookup", Game::MouseShape != nullptr && !Game::MouseShapeAllocated
		&& reinterpret_cast<unsigned char const *>(Game::MouseShape)[2] == 7);

	Check("cd: the mouse hidden, then given MOUSE.SHA", mouse.Calls.substr(0, 2) == "HC"
		&& mouse.Image == Game::MouseShape && mouse.Frame == 0 && mouse.HotX == 0 && mouse.HotY == 0);
	Check("cd: one box, OK and Cancel (0x120)", Made == 1 && TemplateId == 0x120 && boxTexts.size() == 3);
}

void TestCDParameter(int & artLoads)
{
	// The command line's -CD set a search path: no disc required; then the
	// secondary archives fail (no CONQMD.MIX): -1.
	static CDFileClass::SearchPath path{nullptr, "C:\\"};
	CDFileClass::First = &path;
	Made = 0;
	Game::RequiredCD = 4;
	int const answer = Game::Init_Game();
	Check("-cd: -1", answer == -1);
	Check("-cd: no disc required", Game::RequiredCD == -2);
	Check("-cd: no box", Made == 0);
	Count_Art(artLoads);
	Check("-cd: the frame's art asked again", artLoads == 2);
	CDFileClass::First = nullptr;
}

// The audio clock (Audio::Start picks the millisecond one: no performance
// counter): timeGetTime moves 1,000 per reading.
unsigned clockNow = 0;
unsigned Clock()
{
	clockNow += 1000;
	return clockNow;
}

bool NoCounter(long long *)
{
	return false;
}

void WriteText(char const * name, char const * text)
{
	Write(name, std::vector<unsigned char>(text, text + std::strlen(text)));
}

void TestThrough(int & artLoads)
{
	// Everything there (with -CD): the archives empty old ones, the INI
	// files nearly empty; the audio clock moves 1,000 per reading, so the
	// legal screen's wait ends.
	std::vector<unsigned char> const archive(10, 0);
	int const disc = CDDriveManagerClass::GetCurrentCDNumber(0x3C) + 1;
	char mapsMD[32];
	char movies[32];
	std::snprintf(mapsMD, sizeof mapsMD, "MAPSMD%02d.MIX", disc);
	std::snprintf(movies, sizeof movies, "MOVIES%02d.MIX", disc);
	for (char const * name : {"CONQMD.MIX", "CONQUER.MIX", "CAMEOMD.MIX", "CAMEO.MIX", "MULTIMD.MIX", "THEME.MIX",
			 static_cast<char const *>(mapsMD), static_cast<char const *>(movies)}) {
		Write(name, archive);
	}
	WriteText("SOUNDMD.INI", "[SoundList]\n");
	WriteText("EVAMD.INI", "[DialogList]\n");
	WriteText("THEMEMD.INI", "[Themes]\n");
	WriteText("RULESMD.INI", "[General]\n");
	WriteText("ARTMD.INI", "[Movies]\n");
	Platform::QueryPerformanceFrequencyHandler = NoCounter;
	TimeGetTimeHandler = Clock;
	// The spotlight pictures (SpotlightClass::Build_Cache 0x5FF420, real
	// since wave 23b): not made before.
	bool const spotlightsBefore = SpotlightClass::CacheBuilt;

	static CDFileClass::SearchPath path{nullptr, "C:\\"};
	CDFileClass::First = &path;
	Seam::Media_NoCD = false;
	SessionClass & session = SessionClass::Instance;
	session.ScoreCount = 5;
	session.ScoreColumn = 2;
	session.unknown_2344 = 9;
	session.Scores[3].Name[0] = 'A';
	session.Scores[3].Survived = 1;
	session.Scores[3].Kills[2] = 44;
	session.Scores[7].Score[3] = 12;
	session.ChatRecipients[5] = false;
	session.MPlayerMax = 3;
	GadgetClass::ColorSchemeName = "Red";
	TacticalClass::Instance = nullptr;
	DSurface::Temp = nullptr;
	FileSystem::PIPS_SHP = nullptr;
	UnitClass::TerrainPaletteSurface = nullptr;
	UnitClass::TerrainPaletteConvert = nullptr;
	int const answer = Game::Init_Game();
	Check("through: 0", answer == 0);
	Count_Art(artLoads);
	Check("through: the frame's art asked a third time", artLoads == 3);
	Check("through: the spotlight pictures made", !spotlightsBefore && SpotlightClass::CacheBuilt
		&& SpotlightClass::SurfaceCache[0] != nullptr && SpotlightClass::SurfaceCache[73] != nullptr);
	Check("through: a tactical map, the temporary surface the hidden one", TacticalClass::Instance != nullptr
		&& DSurface::Temp == DSurface::Hidden);
	Check("through: the drop pod's voxels", Game::DropPodVoxels != nullptr && Game::DropPodMotion != nullptr);
	Check("through: the vehicles' surface made", UnitClass::TerrainPaletteSurface != nullptr
		&& UnitClass::TerrainPaletteConvert != nullptr);
	// The legal screen's end is its reading plus 5,000; the clock is past
	// it now.
	unsigned long long const now = Game::AudioGetTime();
	Check("through: the legal screen waited for", Game::LegalScreenEnds != 0 && now > Game::LegalScreenEnds);
	Check("through: the session's players the rules'", session.MPlayerMax == RulesClass::Instance->Players);
	Check("through: the scheme Grey", std::strcmp(GadgetClass::ColorSchemeName, "Grey") == 0);
	Check("through: the score counters cleared", session.ScoreCount == 0 && session.ScoreColumn == 0
		&& session.unknown_2344 == 0);
	bool linesOk = true;
	for (CampaignScoreType const & line : session.Scores) {
		linesOk = linesOk && line.Name[0] == 0 && line.Survived == 0;
		for (int column = 0; column < 4; ++column) {
			linesOk = linesOk && line.Lost[column] == -1 && line.Kills[column] == -1 && line.Built[column] == -1
				&& line.Score[column] == -1;
		}
	}
	Check("through: the score lines emptied", linesOk);
	bool chatOk = true;
	for (bool recipient : session.ChatRecipients) {
		chatOk = chatOk && recipient;
	}
	Check("through: every chat recipient", chatOk);
	CDFileClass::First = nullptr;
	TimeGetTimeHandler = nullptr;
	Platform::QueryPerformanceFrequencyHandler = nullptr;
}

void TestPips()
{
	// PIPBRD.SHP on disk: read whole, allocated; PIPS.SHP set already: kept;
	// PIPS2.SHP nowhere: null, not allocated (the archives have none).
	Write("PIPBRD.SHP", {5, 6});
	SHPStruct * const kept = reinterpret_cast<SHPStruct *>(&handle);
	FileSystem::PIPBRD_SHP = nullptr;
	FileSystem::PIPS_SHP = kept;
	FileSystem::PIPS2_SHP = nullptr;
	FileSystem::PIPS_SHP_Allocated = false;
	FileSystem::PIPS2_SHP_Allocated = true;
	FileSystem::Load_Pip_Shapes();
	Check("pips: PIPBRD.SHP from disk", FileSystem::PIPBRD_SHP != nullptr && FileSystem::PIPBRD_SHP_Allocated
		&& reinterpret_cast<unsigned char const *>(FileSystem::PIPBRD_SHP)[1] == 6);
	Check("pips: PIPS.SHP kept", FileSystem::PIPS_SHP == kept && !FileSystem::PIPS_SHP_Allocated);
	Check("pips: PIPS2.SHP nowhere", FileSystem::PIPS2_SHP == nullptr && !FileSystem::PIPS2_SHP_Allocated);
	SHPStruct * const first = FileSystem::PIPBRD_SHP;
	FileSystem::Load_Pip_Shapes();
	Check("pips: loaded once", FileSystem::PIPBRD_SHP == first);
	FileSystem::PIPS_SHP = nullptr;
}

void TestUnitOneTime()
{
	UnitClass::TerrainPaletteSurface = nullptr;
	UnitClass::TerrainPaletteConvert = nullptr;
	UnitClass::One_Time();
	Surface * const surface = UnitClass::TerrainPaletteSurface;
	Check("units: a 256 x 256 surface of one byte a pixel", surface != nullptr && surface->GetWidth() == 0x100
		&& surface->GetHeight() == 0x100 && surface->GetBytesPerPixel() == 1);
	Check("units: its drawer, one shade", UnitClass::TerrainPaletteConvert != nullptr
		&& UnitClass::TerrainPaletteConvert->ShadeCount == 1);
	Check("units: no visceroid shapes in the archives", UnitClass::SmallVisceroidShape == nullptr
		&& UnitClass::LargeVisceroidShape == nullptr);
	ConvertClass * const convert = UnitClass::TerrainPaletteConvert;
	UnitClass::One_Time();
	Check("units: made once", UnitClass::TerrainPaletteSurface == surface && UnitClass::TerrainPaletteConvert == convert);
}

} // namespace

int main()
{
	mkdir("w23a_initgame.d", 0755);
	if (chdir("w23a_initgame.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	DSurface::Hidden = &hidden;
	BSurface primary(16, 16);
	DSurface::Primary = &primary;
	// The surfaces WinMain makes; the map's one-time set-up (the sidebar's
	// gadgets) measures them.
	BSurface alternate(16, 16);
	BSurface sidebar(168, 400);
	BSurface composite(16, 16);
	DSurface::Alternate = &alternate;
	DSurface::Sidebar = &sidebar;
	DSurface::Composite = &composite;
	DSurface::IsFocused = true;
	InputManagerClass::Instance = &input;
	WWMouseClass::Instance = &mouse;
	// Debug page 4 (WinMain makes the pages; the start-up clears it).
	static DebugPage page4{};
	DebugPages::Pages[4] = &page4;
	Tips tips(reinterpret_cast<void *>(0x1234));
	ToolTipManager::GameInstance = &tips;
	Audio::SoundAllowed = 0;
	Platform::FindFirstHandler = FindFirst;
	Platform::FindNextHandler = FindNext;
	Platform::FindCloseHandler = FindClose;
	InstallBox();
	int artLoads = 0;
	{
		// DIALOG.PAL for the art loader: entry 1 is (1, 2, 3).
		unsigned char bytes[768] = {};
		bytes[3] = 1;
		bytes[4] = 2;
		bytes[5] = 3;
		if (FILE * const file = std::fopen("DIALOG.PAL", "wb")) {
			std::fwrite(bytes, 1, sizeof(bytes), file);
			std::fclose(file);
		}
	}

	// The palettes the start-up makes drawers from: the executable copies
	// a missing one from null (FIX InitGamePaletteNull), so both builds
	// find them here (all 0).
	for (char const * name : {"ANIM.PAL", "PALETTE.PAL", "CAMEO.PAL", "MOUSEPAL.PAL"}) {
		std::vector<unsigned char> const bytes(0x300, 0);
		if (std::FILE * const file = std::fopen(name, "wb")) {
			std::fwrite(bytes.data(), 1, bytes.size(), file);
			std::fclose(file);
		}
	}

	TestCDGivenUp(artLoads);
	TestCDParameter(artLoads);
	TestThrough(artLoads);
	TestPips();
	TestUnitOneTime();
	Game::Stub_60D430();
	Game::Stub_4F6EB0();

	if (chdir("..") != 0) {
		++failures;
	}
	if (failures == 0) {
		std::printf("w23a_initgame: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
