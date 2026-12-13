// The game's start-up (wave 23a, foundation): Init_Game, the data loaded
// once (Init_Bulk_Data), the cache archives and the intro frame, from the
// executable's Init.CPP. See game/init.h.
#include "game/init.h"

#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "convert/palettefade.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "file/cdfileclass.h"
#include "file/filesystem.h"
#include "game/debugpages.h"
#include "game/game.h"
#include "game/gameclear.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/pipshapes.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxelpalette.h"
#include "graphics/voxeltables.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "rules/movies.h"
#include "movie/vqaclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "particle/particleclass.h"
#include "pending/seams_foundation.h"
#include "pending/seams_media.h"
#include "platform/findfile.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "shell/msengine.h"
#include "shell/msfont.h"
#include "sidebar/sidebarclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/titlepicture.h"
#include "ui/wwmessagebox.h"
#include "ui/wwmouseclass.h"
#include "unit/unitclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace Game {

float Unknown_88741C = 0.0F;      // 0x88741C
// gamemd 0x4E7DF0 Game::DropPodVoxels initializer (?)
// gamemd 0x4E7E10 Game::DropPodVoxels exit routine (?)
// The pair is a VoxelStruct in the executable: the initializer zeroes both
// words, its exit routine 0x4E7E10 releases them (VoxelStruct::Release,
// 0x5F61A0, with ECX 0xA8ECD8). Modelling: two pointers here, released at
// process exit by the holder below.
VoxLib * DropPodVoxels = nullptr; // 0xA8ECD8
MotLib * DropPodMotion = nullptr; // 0xA8ECDC

// (?) The exit routine's body: the pair released as VoxelStruct::Release
// does (each deleted, both words cleared). Named by behavior.
void Release_DropPodVoxels()
{
	VoxelStruct pair;
	pair.VXL = DropPodVoxels;
	pair.HVA = DropPodMotion;
	pair.Release(); // 0x5F61A0
	DropPodVoxels = pair.VXL;
	DropPodMotion = pair.HVA;
}

} // namespace Game

namespace {

// The routine run at process exit, as the CRT's atexit list runs 0x4E7E10.
struct DropPodVoxelsExit
{
	~DropPodVoxelsExit() { Game::Release_DropPodVoxels(); }
} const DropPodVoxelsAtExit;

char const InitFile[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

// One palette file of the archives into `palette` (memcpy 0x7CA090 of
// 0x300 bytes from MixFileClass::Retrieve(name, false), 0x5B40B0). The
// executable copies from null for a file the archives do not hold (FIX
// InitGamePaletteNull, named in Init_Game: the palette left as it was).
void Copy_Palette_File(char const * name, BytePalette & palette)
{
	void const * const data = MixFileClass::Retrieve(name, false);
	if constexpr (Fixes::Enabled) {
		// FIX InitGamePaletteNull (named in Init_Game): no copy from null.
		if (data == nullptr) {
			return;
		}
	}
	std::memcpy(palette.Entries, data, sizeof(palette.Entries));
}

// The six-bit palette made eight-bit: each of the 256 entries rebuilt
// (ColorStruct's constructor, 0x4355B0) from its three bytes shifted left
// by two (unsigned char: the top bits fall off). The loop's index is
// taken modulo 256 (signed, as the executable's code does; always 0 to
// 255 here).
void Scale_Palette(BytePalette & palette)
{
	for (int i = 0; i < 0x100; ++i) {
		ColorStruct & entry = palette.Entries[i];
		ColorStruct color;
		Drawing::MakeColor(&color, static_cast<unsigned char>(entry.R << 2), static_cast<unsigned char>(entry.G << 2),
			static_cast<unsigned char>(entry.B << 2));
		entry = color;
	}
}

// A drawer for `palette` to TEMPERAT_PAL on the primary surface with
// `shades` shades and the blitters (0x188 bytes, 0x7C8E17; null when that
// fails).
ConvertClass * New_Convert(BytePalette const & palette, int shades)
{
	return new (std::nothrow) ConvertClass(palette, FileSystem::TEMPERAT_PAL, DSurface::Primary, shades, false); // 0x48E740
}

// A palette file into the stack palette and a drawer made from it (the
// executable's four blocks for ANIM, PALETTE, UNITSNO, CAMEO and MOUSEPAL).
ConvertClass * Load_Palette_Convert(char const * name, BytePalette & scratch, int shades)
{
	Copy_Palette_File(name, scratch);
	Scale_Palette(scratch);
	return New_Convert(scratch, shades);
}

// The archives one search finds, appended to MixFileClass::Array (the
// executable's two loops; `stub` says whether each new archive is asked
// Stub_5B43F0(0), the ECACHE loop's, after the append whether or not the
// vector took it).
void Open_Found_Mixes(char const * pattern, bool stub)
{
	Platform::FindData data;
	void * const search = Platform::Find_First(pattern, &data); // 0x7E1208
	if (search == Platform::Find_Invalid()) {
		return;
	}
	do {
		if ((data.Attributes & 0x116) != 0) { // hidden, system, directory, temporary
			continue;
		}
		// 0x28 bytes (0x7C8E17); a failed allocation skips the file.
		MixFileClass * const mix = new (std::nothrow) MixFileClass(data.FileName, &MixFileClass::ArchiveKey); // 0x5B3C20; 0x886980
		if (mix == nullptr) {
			continue;
		}
		// DynamicVectorClass::AddItem in line: grown by the increment when
		// full (slot 2, SetCapacity); nothing when it may not grow.
		MixFileClass::Array.AddItem(mix); // 0x884D90
		if (stub) {
			MixFileClass::Stub_5B43F0(0); // 0x5B43F0 (the archive in ECX; not read)
		}
	} while (Platform::Find_Next(search, &data) != 0); // 0x7E120C
	Platform::Find_Close(search); // 0x7E1300
}

// The INI file `name` (an existing CCFileClass) read into `ini` with
// neither digest nor comments: false (with the log lines "Failed to find
// <name>!" or "Failed to load <name>!") when it does not exist or does not
// load. The executable writes the two lines out per file.
bool Read_Sound_INI(CCFileClass & file, CCINIClass & ini, char const * missing, char const * failed)
{
	if (!file.Exists(false)) { // 0x473C50
		Debug::Log(missing);
		return false;
	}
	if (ini.ReadCCFile(&file, false, false) == 0) { // 0x4741F0
		Debug::Log(failed);
		return false;
	}
	return true;
}

} // namespace

// gamemd 0x52BA60 Game::Init_Game() (?)
int Game::Init_Game()
{
	Debug::Log("Init Game\n"); // 0x826180
	// 0x3740 bytes (0x7C8E17); a failed allocation leaves null.
	ScenarioClass::Instance = new (std::nothrow) ScenarioClass(ScenarioClass::InitTag{}); // 0x6832C0; 0xA8B230
	if (ScenarioClass::Instance == nullptr) {
		Debug::Log("Failed to instantiate Scenario!\n"); // 0x82615C
		return -1;
	}
	RulesClass::Instance = new (std::nothrow) RulesClass(); // 0x18C0 bytes; 0x665650; 0x8871E0
	if (RulesClass::Instance == nullptr) {
		Debug::Log("Failed to instantiate Rules!\n"); // 0x82613C
		return -1;
	}
	Debug::Log("Bootstrap....."); // 0x82612C

	if (!Switch16) { // 0x8175B0
		Fade_Palette_To(FileSystem::BlackPalette, 0, nullptr); // 0x4A3C30; 0x884E80
	}
	if (Seam::Media_NoCD) { // 0x89E3A0
		CDDriveManagerClass::SetRequiredCD(-2); // 0x4790B0
	}
	do {
		if constexpr (Fixes::Enabled) {
			// FIX InitGameInputNull: the executable calls through the input
			// manager unchecked (null before WinMain makes it); this asks
			// nothing then, the wait the same.
			if (InputManagerClass::Instance != nullptr) { // 0x87F770
				InputManagerClass::Instance->Check(); // 0x54F000
			}
		} else {
			InputManagerClass::Instance->Check();
		}
	} while (!DSurface::IsFocused); // 0xA8ED80
	MSEngine::RedrawPending = false; // 0x8A00A0
	DebugPage * const page = DebugPages::Page(4); // 0x5BC450
	if constexpr (Fixes::Enabled) {
		// FIX InitGameDebugPageNull: the executable clears the page
		// unchecked (null when WinMain has not made the pages); this
		// clears none then.
		if (page != nullptr) {
			page->Clear(); // 0x5BCC90
		}
	} else {
		page->Clear();
	}

	// FIX InitGamePaletteNull: the executable copies a palette file the
	// archives do not hold from null (UNITSNO, TEMPERAT and WAYPOINT.PAL);
	// this leaves the palette as it was (in Copy_Palette_File).

	if (!MixFileClass::Bootstrap()) { // 0x5301A0
		Debug::Log("Failed to initialize bootstrap mixfiles!\n"); // 0x826100
		Report_Video_Check(" ..Failed to bootstrap!\n"); // 0x4A4AC0; 0x8260E4
		return -1;
	}

	// The printer is newed (4 bytes, 0x7C8E17; the pointer at 0x89C4B8)
	// and its constructor (0x434AD0) makes the game font; the printer is
	// an object here (bitfont/bitfont.h).
	BitText::Construct();
	Stub_60D430(); // 0x60D430
	Seam::OwnerDraw_Load_Frame_Art(); // 0x72AA40
	Audio::Start(Audio::SoundAllowed); // 0x406B10; 0x840A70
	if constexpr (Fixes::Enabled) {
		if (InputManagerClass::Instance != nullptr) { // FIX InitGameInputNull (the same guard)
			InputManagerClass::Instance->DoSomething(); // 0x54F720
		}
	} else {
		InputManagerClass::Instance->DoSomething();
	}

	Copy_Palette_File("UNITSNO.PAL", FileSystem::UnitPalette); // 0x8260D8; 0x886380
	Scale_Palette(FileSystem::UnitPalette);
	Copy_Palette_File("TEMPERAT.PAL", FileSystem::TEMPERAT_PAL); // 0x8260C8; 0x885780
	Scale_Palette(FileSystem::TEMPERAT_PAL);
	FileSystem::TEMPERAT_PAL_Copy = FileSystem::TEMPERAT_PAL; // 0x6260D0; 0x885A80
	MSFont::Palette = FileSystem::TEMPERAT_PAL;   // 0x886080
	FileSystem::WhitePalette.Entries[0] = FileSystem::BlackPalette.Entries[0]; // 0x885D80, 0x884E80
	Copy_Palette_File("WAYPOINT.PAL", FileSystem::WAYPOINT_PAL); // 0x8260B8; 0x885180
	Scale_Palette(FileSystem::WAYPOINT_PAL);

	{
		CCFileClass voxels("voxels.vpl"); // 0x4739F0; 0x8260AC
		VoxelDraw::LoadPalette(&voxels); // 0x753B70 (its answer dropped)
	} // (the executable destroys it at the end of the palette work)
	for (int i = 0; i < 0x100; ++i) {
		unsigned char const * const rgb = VoxelDraw::Palette[i]; // 0xB2FB78
		ColorStruct color;
		Drawing::MakeColor(&color, rgb[0], rgb[1], rgb[2]); // 0x4355B0
		FileSystem::VOXELS_PAL.Entries[i] = color; // 0x886680
	}
	Unknown_88741C = 0.9599027633666992F; // the float at 0x7E1E6C
	Unsorted::VPLRead = true; // 0x887418
	Matrix3D_MakeIdentity(&Drawing::VoxelTransformMatrix); // 0x5AE860; 0x887430
	VoxelDraw::SetLightAngle(0.7853749990463257F); // 0x754C00; the float at 0x7E1E68
	VoxelDraw::UseShades = 1; // 0xB43184
	VoxelDraw::UseBuffer = 0; // 0xB43180
	Init_Voxel_Tables(); // 0x754CB0

	FileSystem::x_PAL = New_Convert(FileSystem::TEMPERAT_PAL, 0x35); // 0x87F6B8
	// The stack palette (constructed in line: Runtime::ConstructArray of
	// 256 three-byte entries, 0x4B9BD0) each file passes through.
	BytePalette scratch;
	ParticleClass::AnimPalette = Load_Palette_Convert("ANIM.PAL", scratch, 0x35);       // 0x8260A0; 0x87F6C0
	ShapeButtonClass::PalettePal = Load_Palette_Convert("PALETTE.PAL", scratch, 0x35);  // 0x826094; 0x87F6C4
	FileSystem::UNITx_PAL = Load_Palette_Convert("UNITSNO.PAL", scratch, 0x35);         // 0x8260D8; 0x87F6B4
	FileSystem::CAMEO_PAL = Load_Palette_Convert("CAMEO.PAL", scratch, 0x35);           // 0x8204E0; 0x87F6B0
	WWMouseClass::MousePalette = Load_Palette_Convert("MOUSEPAL.PAL", scratch, 1);      // 0x826084; 0x87F6C8
	TerrainClass::TiberiumPalette = FileSystem::UNITx_PAL; // 0x87F6BC

	{
		CCFileClass palette("GRFXTXT.PAL"); // 0x826078
		if (palette.Exists(false)) { // 0x473C50
			FileSystem::GRFXTXT_PAL = static_cast<BytePalette *>(palette.ReadWholeFile()); // 0x4A3890; 0xA8F790
			palette.Close(); // 0x473CE0
			if constexpr (Fixes::Enabled) {
				// FIX InitGameGrfxtxtNull: the executable scales the file
				// read as nothing through null; this scales nothing then.
				if (FileSystem::GRFXTXT_PAL != nullptr) {
					Scale_Palette(*FileSystem::GRFXTXT_PAL);
				}
			} else {
				Scale_Palette(*FileSystem::GRFXTXT_PAL);
			}
		}
		if (FileSystem::GRFXTXT_PAL != nullptr) {
			FileSystem::GRFXTXT_Convert = New_Convert(*FileSystem::GRFXTXT_PAL, 1); // 0xA8F798
		}
		CCFileClass shape("GRFXTXT.SHP"); // 0x82606C
		if (shape.Exists(false)) {
			FileSystem::GRFXTXT_SHP = static_cast<SHPStruct *>(shape.ReadWholeFile()); // 0xA8F794
			shape.Close();
		}
		Init_Cache_Mixfiles(); // 0x530000
	}
	Report_Video_Check(" ...OK\n"); // 0x826064

	Debug::Log("Init Mouse\n"); // 0x826058
	MouseShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MOUSE.SHA", MouseShapeAllocated)); // 0x82604C; 0xB0BCF0, 0xB0BCF4
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 compressed mouse.sha (0.1): the frames unpacked.
		MouseShape = Library::Gamma1::Unpack_Mouse_Shape(MouseShape, MouseShapeAllocated);
	}
	if (MouseShape != nullptr) {
		bool mouse = true;
		if constexpr (Fixes::Enabled) {
			// FIX InitGameMouseNull: the executable calls through the mouse
			// unchecked; without one this does nothing more here.
			mouse = WWMouseClass::Instance != nullptr; // 0x887640
		}
		if (mouse) {
			WWMouseClass::Instance->HideCursor(); // slot 3 (+0x0C)
			Point2D const hotSpot{0, 0};
			WWMouseClass::Instance->SetCursor(&hotSpot, MouseShape, 0); // slot 1 (+0x04)
		}
	}
	DisplayClass::Instance.SetCursor(0, false); // 0x5BDA80; 0x87F7E8
	CallBack(); // 0x48D080

	Debug::Log("Init CDROM\n"); // 0x826040
	if (CDFileClass::First != nullptr) { // 0x89E410: the command line's -CD set the paths
		Debug::Log("-CD parameter was specified. No CD init - all files must be local\n"); // 0x825F2C
		CDDriveManagerClass::SetRequiredCD(-2);
	} else {
		Debug::Log("Calling Force_CD_Available\n"); // 0x826024
		// Each check is a stack CD of its own (only its vtable, 0x7E4C30,
		// written) asked slot 0.
		bool found = CD().ForceAvailable(-1);
		bool missing = true;
		while (found && missing) {
			// Every CD drive's root, "X:\" (sprintf 0x7C8EF4 of "%c:\\",
			// 0x81C4B4), ';' (0x81C8FC) between them, in a 0x200-byte
			// buffer of the executable's (strcat; cut to it here).
			char paths[0x200] = {};
			CDDriveManagerClass & drives = CDDriveManagerClass::Instance; // 0xA8E8E8
			for (int i = 0; i < drives.Count; ++i) { // +0x68, 0xA8E950
				char root[16];
				std::snprintf(root, sizeof root, "%c:\\", drives.Drives[i] + 'A');
				std::strncat(paths, root, sizeof(paths) - 1 - std::strlen(paths));
				if (i + 1 < drives.Count) {
					std::strncat(paths, ";", sizeof(paths) - 1 - std::strlen(paths));
				}
			}
			// True when no drive held the game's disc. (The executable also
			// tests for an answer of 2, which goes straight to the box; the
			// function answers only 0 or 1, so that branch is never taken.)
			missing = CDFileClass::SetSearchPaths(paths); // 0x47AB10
			found = CD().ForceAvailable(RequiredCD); // 0x81C1D0
			if (found && missing) {
				Fade_Palette_To(FileSystem::TEMPERAT_PAL, 0, nullptr); // 0x885780
				WWMessageBox box(u" "); // the caption at 0x82083C
				WideChar const * const cancel = StringTable::LoadString("TXT_CANCEL", nullptr, InitFile, 0x10B4); // 0x825FD0
				WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, InitFile, 0x10B4); // 0x825FB0
				WideChar const * const text = StringTable::LoadString("TXT_CD_DIALOG_1", nullptr, InitFile, 0x10B4); // 0x825FA0
				found = box.Process(text, ok, cancel, nullptr, false) != 1; // 0x5D3490
			}
		}
		if (!found) {
			Debug::Log("Failed to find disk (user cancel)!\n"); // 0x826000
			Debug::Log("Failed to initialize CDROM access!\n"); // 0x825FDC
			return 1;
		}
		CDDriveManagerClass::SetRequiredCD(-1);
	}

	Debug::Log("Init Secondary Mixfiles....."); // 0x825F80
	if (!Init_Secondary_Mixfiles()) { // 0x530460
		Report_Video_Check(" ...Failed!!!\n"); // 0x825F70
		return -1;
	}
	Report_Video_Check(" ...OK\n");
	bool logo = true;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 -NOLOGO (0.1): no logo movie.
		logo = !Library::Gamma1::Skip_Logo();
	}
	if (logo) {
		PlayMovie("EA_WWLOGO", -1, 1, 1, 1, 0); // 0x5BED40; 0x825F20
	}
	Show_Legal_Screen(); // 0x5312A0
	Debug::Log("Init Campaigns\n"); // 0x825F10
	Init_Campaigns(); // 0x52CB90
	Debug::Log("Init Heaps\n");             // 0x825F04
	Debug::Log("Init Threads\n");           // 0x825EF4
	Debug::Log("Reading Game Settings\n");  // 0x825EDC
	GameOptionsClass::Instance.Load_Settings(); // 0x5FA620; 0xA8EB60
	Debug::Log("Init Anim System\n"); // 0x825EC8
	VQAClass::ClearOptions(); // 0x75A790
	VQAClass::SetOption(0);   // 0x75A7D0
	Debug::Log("Init Color Remap Tables\n"); // 0x825EAC
	GadgetClass::ColorSchemeName = "Grey";   // 0x822724, 0x822728
	Debug::Log("Creating TacticalMap\n");    // 0x825E94
	delete TacticalClass::Instance;          // 0x887324; slot 8 (+0x20) with 1
	TacticalClass::Instance = new (std::nothrow) TacticalClass(); // 0xE18 bytes; 0x6D1C20
	if (TacticalClass::Instance == nullptr) {
		Debug::Log("Failed to create TacticalMap!\n"); // 0x825E74
		return -1;
	}
	DSurface::Temp = DSurface::Hidden; // 0x887314, 0x88730C

	Debug::Log("Reading SOUNDMD.INI\n"); // 0x825E5C
	CCFileClass soundFile("SOUNDMD.INI"); // 0x825E50
	CCINIClass soundIni; // INIClass's constructor (0x535AA0), Digested cleared, the vtable 0x7E1AF4
	if (!Read_Sound_INI(soundFile, soundIni, "Failed to find SOUNDMD.INI!\n", "Failed to load SOUNDMD.INI!\n")) { // 0x825E30, 0x825E10
		return -1;
	}
	VocClass::DeleteAll(); // 0x7513F0
	VocClass::ReadSoundList(&soundIni); // 0x7510D0

	Debug::Log("Reading EVAMD.INI\n"); // 0x825DFC
	CCFileClass evaFile("EVAMD.INI"); // 0x825DF0
	CCINIClass evaIni;
	if (!Read_Sound_INI(evaFile, evaIni, "Failed to find EVAMD.INI!\n", "Failed to load EVAMD.INI!\n")) { // 0x825DD4, 0x825DB8
		return -1;
	}
	VoxClass::DeleteAll(); // 0x7531A0
	VoxClass::ReadDialogList(&evaIni); // 0x753000

	Debug::Log("Reading THEMEMD.INI\n"); // 0x825DA0
	CCFileClass themeFile("THEMEMD.INI"); // 0x825D94
	CCINIClass themeIni; // 0x535B30
	if (!Read_Sound_INI(themeFile, themeIni, "Failed to find THEMEMD.INI!\n", "Failed to load THEMEMD.INI!\n")) { // 0x825D74, 0x825D54
		return -1;
	}
	ThemeClass::Instance.Clear();         // 0x720770; 0xA83D10
	ThemeClass::Instance.Init(themeIni);  // 0x720590
	ThemeClass::Instance.Scan();          // 0x7207F0

	Debug::Log("Init Bulk Data\n"); // 0x825D44
	if (!Init_Bulk_Data()) { // 0x531680
		return -1;
	}
	Debug::Log("Init Rules\n"); // 0x825D38
	if (!Read_Rules_Files()) { // 0x52CD70
		Debug::Log("Failed to initialize Rules!\n"); // 0x825D18
		return -1;
	}
	RulesClass::Instance->Read_Animations(CCINIClass::INI_Rules); // 0x6728B0; 0x887048
	for (int i = 0; i < AnimTypeClass::ArrayCount; ++i) { // 0x8B4160 read each time
		AnimTypeClass::ArrayItems[i]->LoadFromINI(&CCINIClass::INI_Art); // slot 25 (+0x64); 0x887180
	}
	RulesClass::Instance->Read_BuildingTypes(CCINIClass::INI_Rules); // 0x672660
	for (int i = 0; i < BuildingTypeClass::ArrayCount; ++i) { // 0xA83C78
		BuildingTypeClass::ArrayItems[i]->LoadFromINI(CCINIClass::INI_Rules); // slot 25
	}
	while (AudioGetTime() < LegalScreenEnds) { // 0x4093B0; 0xA8F788 (unsigned 64-bit)
	}
	Show_Intro_Frame(); // 0x52CB50

	SessionClass & session = SessionClass::Instance; // 0xA8B238
	session.MPlayerMax = RulesClass::Instance->Players; // +0x14D0; 0xA8B548
	GadgetClass::ColorSchemeName = "Grey";
	session.unknown_2344 = 0; // 0xA8D57C
	session.ScoreCount = 0;   // 0xA8D580
	session.ScoreColumn = 0;  // 0xA8D588
	for (CampaignScoreType & line : session.Scores) { // 0xA8D1FC, 0x70 bytes each
		line.Name[0] = 0;
		line.Survived = 0;
		for (int column = 0; column < 4; ++column) {
			line.Lost[column] = -1;
			line.Kills[column] = -1;
			line.Built[column] = -1;
			line.Score[column] = -1;
		}
	}
	for (bool & recipient : session.ChatRecipients) { // 0xA8D108: two dwords of 0x01010101
		recipient = true;
	}
	InitRandom(); // 0x52FC20
	Debug::Log("Init Commands\n"); // 0x825D08
	Init_Commands(); // 0x532150
	Debug::Log("Game Init Completed.\n"); // 0x825CF0
	MPGameModeClass::Init_Modes(); // 0x5D7CE0
	return 0;
}

// gamemd 0x531680 Game::Init_Bulk_Data() (?)
bool Game::Init_Bulk_Data()
{
	for (MixFileClass * mix : {MixFileClass::CONQMD, MixFileClass::CONQUER, MixFileClass::CAMEOMD, MixFileClass::CAMEO}) { // 0x884E38 .. 0x884E44
		if (mix == nullptr || !MixFileClass::Stub_5B43F0(0)) { // 0x5B43F0 (the archive in ECX)
			return false;
		}
	}
	CallBack(); // 0x48D080
	CallBack();
	MapClass::Instance.MouseOneTime(); // 0x5BDF30; 0x87F7E8
	GameOptionsClass::Instance.One_Time(); // 0x5FA430; 0xA8EB60
	SessionClass::Instance.One_Time(); // 0x697AD0; 0xA8B238
	FileSystem::Load_Pip_Shapes(); // 0x5F76B0
	BuildingTypeClass::One_Time(); // 0x45E750
	FileSystem::Load_Pip_Shapes();
	FileSystem::Load_Pip_Shapes();
	FileSystem::Load_Pip_Shapes();
	UnitClass::One_Time(); // 0x7473E0
	FileSystem::Load_Pip_Shapes();
	FileSystem::Load_Pip_Shapes();
	AircraftTypeClass::Load_Rotors(); // 0x41CAF0
	Stub_4F6EB0(); // 0x4F6EB0
	SpotlightClass::Build_Cache(); // 0x5FF420
	IonBlastClass::Init_Ripples(); // 0x53D330

	CCFileClass voxels("DPOD.VXL"); // 0x4739F0; 0x826900
	DropPodVoxels = new (std::nothrow) VoxLib(&voxels, false); // 0x1C bytes; 0x755CD0; 0xA8ECD8
	if (DropPodVoxels == nullptr) {
		Debug::Log("Failed to create VoxLib!\n"); // 0x8268E4
		return false;
	}
	CCFileClass motion("DPOD.HVA"); // 0x8268D8
	DropPodMotion = new (std::nothrow) MotLib(&motion); // 0x10 bytes; 0x5BD570; 0xA8ECDC
	if (DropPodMotion == nullptr) {
		Debug::Log("Failed to create MotLib!\n"); // 0x8268BC
		return false;
	}
	return true;
} // the two files destroyed in line (Buffer 0x43AE50, BufferIOFileClass 0x431B80)

// gamemd 0x530000 Game::Init_Cache_Mixfiles() (?)
bool Game::Init_Cache_Mixfiles()
{
	Open_Found_Mixes("ECACHE*.MIX", true);  // 0x826620
	Open_Found_Mixes("ELOCAL*.MIX", false); // 0x826614
	return true;
}

// gamemd 0x539320 Game::Play_Intro_Movie() (?)
void Game::Play_Intro_Movie()
{
	if ((EventClass::SpecialFlags & 4) != 0) { // 0xA8E960
		PlayMovieByIndex(Movies::FindIndex("INTRO"), -1, 0, 1, 1); // 0x48DF30; 0x5BF260; 0x8263A8
	}
}

// gamemd 0x52CB50 Game::Show_Intro_Frame() (?)
void Game::Show_Intro_Frame()
{
	if ((EventClass::SpecialFlags & 4) != 0) { // 0xA8E960
		PlayMovie("A00_F00E", -1, 1, 1, 1, 0); // 0x5BED40; 0x82618C
	}
	Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	CallBack(); // 0x48D080 (a jump)
}

// gamemd 0x60D430 FUN_0060d430
void Game::Stub_60D430()
{
}

// gamemd 0x4F6EB0 FUN_004f6eb0
void Game::Stub_4F6EB0()
{
}
