#include "library/gamma1.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "command/commandclass.h"
#include "drawing/drawing.h"
#include "file/fileclass.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/videomode.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "pending/seams_media.h"
#include "platform/dircopy.h"
#include "platform/ddrawmode.h"
#include "runtime/debuglog.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>

// Not game functions: library Gamma 1's tools and user interface changes
// (the release manual's "User Interface Features": the start-up notice,
// the debug log and except.txt, bitmap screenshots, the four hotkeys, the
// command line, the resolutions, lone skirmish and ares.ini's
// [Graphics.Advanced]); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// -NOLOGO seen.
bool NoLogo = false;
bool AIControl = false; // -AI-CONTROL (Gamma 2)
bool Strict = false;    // -STRICT (Gamma 2)
// The debug log while it is written, and its name.
std::FILE * LogFile = nullptr;
char LogName[0x40] = {};
// A stamp handed in by a test (null: the clock's).
char const * FixedStamp = nullptr;

// ares.ini [Graphics.Advanced], read at start-up.
struct SurfaceKeys
{
	bool HasMemory = false;
	bool System = false;
	bool HasForce3D = false;
	bool Force3D = false;
};
SurfaceKeys Surfaces[SurfaceCount];
bool AnySurfaceKey = false;

char const * const SurfaceNames[SurfaceCount] = {"Composite", "Alternate", "Hidden", "Sidebar", "Tile"};

// Whether `arg` is `name` in any letter case.
bool Same_Switch(char const * arg, char const * name)
{
	std::size_t index = 0;
	for (; name[index] != '\0'; ++index) {
		char c = arg[index];
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
		if (c != name[index]) {
			return false;
		}
	}
	return arg[index] == '\0';
}

bool Same_Word(char const * value, char const * word)
{
	return Same_Switch(value, word);
}

// The local date and time as YYYYMMDD-HHMMSS.
void Stamp(char * out, std::size_t size)
{
	if (FixedStamp != nullptr) {
		std::snprintf(out, size, "%s", FixedStamp);
		return;
	}
	std::time_t const now = std::time(nullptr);
	std::tm const * const local = std::localtime(&now);
	if (local == nullptr || std::strftime(out, size, "%Y%m%d-%H%M%S", local) == 0) {
		std::snprintf(out, size, "00000000-000000");
	}
}

void Write_Log(char const * text)
{
	if (LogFile != nullptr) {
		std::fputs(text, LogFile);
		std::fflush(LogFile);
	}
}

void Read_Graphics()
{
	for (SurfaceKeys & keys : Surfaces) {
		keys = SurfaceKeys{};
	}
	AnySurfaceKey = false;
	// Gamma 2 (0.2): "hardware is the default".
	Platform::DirectDrawDriver = Gamma_Series() >= 2 ? 1 : 0;
	RawFileClass file("ares.ini");
	if (!file.Exists(false)) {
		return;
	}
	INIClass ini;
	ini.Load(file, false);
	char const section[] = "Graphics.Advanced";
	char value[0x20];
	if (ini.ReadString(section, "DirectX.Force", "", value, sizeof value) > 0) {
		if (Same_Word(value, "HARDWARE")) {
			Platform::DirectDrawDriver = 1; // DDCREATE_HARDWAREONLY
		} else if (Same_Word(value, "EMULATION")) {
			Platform::DirectDrawDriver = 2; // DDCREATE_EMULATIONONLY
		}
	}
	// Gamma 2 (0.2): the surface keys are obsolete.
	int const surfaces = Gamma_Series() >= 2 ? 0 : SurfaceCount;
	for (int which = 0; which < surfaces; ++which) {
		SurfaceKeys & keys = Surfaces[which];
		char key[0x40];
		std::snprintf(key, sizeof key, "Surface.%s.Memory", SurfaceNames[which]);
		if (ini.ReadString(section, key, "", value, sizeof value) > 0) {
			if (Same_Word(value, "SYSTEM")) {
				keys.HasMemory = true;
				keys.System = true;
			} else if (Same_Word(value, "VRAM")) {
				keys.HasMemory = true;
				keys.System = false;
			}
		}
		std::snprintf(key, sizeof key, "Surface.%s.Force3D", SurfaceNames[which]);
		if (ini.Exists(section, key)) {
			keys.HasForce3D = true;
			keys.Force3D = ini.ReadBool(section, key, false);
		}
		AnySurfaceKey = AnySurfaceKey || keys.HasMemory || keys.HasForce3D;
	}
}

// The four commands: their names in keyboardmd.ini and their labels
// (hard-coded in 0.1: "the labels for these hotkeys are presently
// hard-coded"), in the options' Interface category.
class ToolCommand : public CommandClass
{
public:
	ToolCommand(char const * name, WideChar const * label, WideChar const * description, void (*run)())
		: Name(name), Label(label), Description(description), Run(run)
	{
	}
	virtual ~ToolCommand() {}

	virtual char const * GetName() const
	{
		return Name;
	}
	virtual WideChar const * GetUIName() const
	{
		return Label;
	}
	virtual WideChar const * GetUICategory() const
	{
		return StringTable::LoadString("TXT_INTERFACE", nullptr, "gamma1tools.cpp", 0);
	}
	virtual WideChar const * GetUIDescription() const
	{
		return Description;
	}
	virtual void Execute(unsigned) const
	{
		Run();
	}

private:
	char const * Name;
	WideChar const * Label;
	WideChar const * Description;
	void (*Run)();
};

void Add(char const * name, WideChar const * label, WideChar const * description, void (*run)())
{
	CommandClass * const command = new (std::nothrow) ToolCommand(name, label, description, run);
	if (command != nullptr) {
		CommandClass::Array.AddItem(command);
	}
}

template <typename Type>
void Log_Count(char const * kind)
{
	Debug::Log("  %s: %d\n", kind, Type::Array.Count);
}

// Little-endian words into a header.
void Put16(unsigned char * at, unsigned value)
{
	at[0] = static_cast<unsigned char>(value & 0xFF);
	at[1] = static_cast<unsigned char>((value >> 8) & 0xFF);
}

void Put32(unsigned char * at, std::uint32_t value)
{
	Put16(at, value & 0xFFFF);
	Put16(at + 2, value >> 16);
}

} // namespace

void Start_Up(int argc, char const * const * argv)
{
	NoLogo = false;
	if (!In_Series()) {
		return;
	}
	AIControl = false;
	Strict = false;
	bool debug = false;
	bool log = false;
	bool noCD = false;
	for (int index = 1; index < argc; ++index) {
		if (argv[index] == nullptr) {
			continue;
		}
		NoLogo = NoLogo || Same_Switch(argv[index], "-NOLOGO");
		debug = debug || Same_Switch(argv[index], "-DEBUG");
		log = log || Same_Switch(argv[index], "-LOG");
		noCD = noCD || Same_Switch(argv[index], "-CD");
		AIControl = AIControl || Same_Switch(argv[index], "-AI-CONTROL");
		Strict = Strict || Same_Switch(argv[index], "-STRICT");
	}
	if (noCD) {
		// -CD: no disc asked for (gamemd's own no-CD state).
		Seam::Media_NoCD = true;
	}
	if (Gamma_Series() < 2) {
		AIControl = false;
		Strict = false;
	}
	Read_Graphics();
	// Gamma 2 (0.2): -LOG in place of -DEBUG.
	if (Gamma_Series() >= 2 ? log : debug) {
		Open_Log();
	}
}

bool Skip_Logo()
{
	return In_Series() && NoLogo;
}

WideChar const * Start_Notice()
{
	if (!In_Series()) {
		return nullptr;
	}
	// Gamma 2 (0.2): its own version.
	return Gamma_Series() >= 2 ? u"Gamma 2 (Ares 0.2) is active."
		: u"Gamma 1 (Ares 0.1) is active. This is a test version.";
}

bool Open_Log()
{
	if (LogFile != nullptr) {
		return true;
	}
	// A log another tool or library installed is left.
	if (Debug::LogSink != nullptr) {
		return false;
	}
	Platform::Create_Directory("Debug"); // 0 when it is there already
	char stamp[0x20];
	Stamp(stamp, sizeof stamp);
	std::snprintf(LogName, sizeof LogName, "Debug/debug.%s.log", stamp);
	LogFile = std::fopen(LogName, "w");
	if (LogFile == nullptr) {
		LogName[0] = '\0';
		return false;
	}
	Debug::LogSink = Write_Log;
	return true;
}

void Close_Log()
{
	if (LogFile == nullptr) {
		return;
	}
	if (Debug::LogSink == Write_Log) {
		Debug::LogSink = nullptr;
	}
	std::fclose(LogFile);
	LogFile = nullptr;
}

bool Logging()
{
	return LogFile != nullptr;
}

char const * Log_Name()
{
	return LogFile != nullptr ? LogName : nullptr;
}

void Set_Stamp(char const * stamp)
{
	FixedStamp = stamp;
}

char const * Except_Name(char const * name)
{
	if (!In_Series()) {
		return name;
	}
	// "except.txt may include a timestamp in the filename to prevent an
	// existing except.txt file being overwritten". Kept in static storage:
	// the exception handler asks for it with the game stopped.
	static char named[0x40];
	char stamp[0x20];
	Stamp(stamp, sizeof stamp);
	std::snprintf(named, sizeof named, "except.%s.txt", stamp);
	return named;
}

bool Screenshot_Name(char * name, unsigned size, int number)
{
	if (!In_Series()) {
		return false;
	}
	if (Gamma_Series() >= 2) {
		// Gamma 2 (0.2): time-stamped names.
		char stamp[0x20];
		Stamp(stamp, sizeof stamp);
		if (number == 0) {
			std::snprintf(name, size, "SCRN.%s.bmp", stamp);
		} else {
			std::snprintf(name, size, "SCRN.%s.%d.bmp", stamp, number);
		}
		return true;
	}
	std::snprintf(name, size, "SCRN%04d.bmp", number);
	return true;
}

bool Write_Screenshot(FileClass * file, Surface * surface)
{
	if (!In_Series() || file == nullptr || surface == nullptr) {
		return false;
	}
	int const width = surface->GetWidth();
	int const height = surface->GetHeight();
	int const bytes = surface->GetBytesPerPixel();
	if (width <= 0 || height <= 0 || (bytes != 1 && bytes != 2)) {
		return false;
	}
	// A 16-bit picture keeps the surface's own pixels (BI_BITFIELDS with
	// Drawing's colour layout); an 8-bit one has no palette of its own
	// here, so its index is written as grey. Lines top first (a negative
	// height: "written in reverse line order"), each padded to 4 bytes.
	int const line = (width * bytes + 3) & ~3;
	int const masks = bytes == 2 ? 12 : 256 * 4;
	int const offset = 14 + 40 + masks;
	unsigned char header[14 + 40 + 12] = {};
	header[0] = 'B';
	header[1] = 'M';
	Put32(header + 2, static_cast<std::uint32_t>(offset + line * height));
	Put32(header + 10, static_cast<std::uint32_t>(offset));
	Put32(header + 14, 40);
	Put32(header + 18, static_cast<std::uint32_t>(width));
	Put32(header + 22, static_cast<std::uint32_t>(-height));
	Put16(header + 26, 1);
	Put16(header + 28, static_cast<unsigned>(bytes * 8));
	Put32(header + 30, bytes == 2 ? 3 : 0); // BI_BITFIELDS, BI_RGB
	Put32(header + 34, static_cast<std::uint32_t>(line * height));
	Put32(header + 38, 2835);
	Put32(header + 42, 2835);
	bool const opened = !file->HasHandle();
	if (opened && !file->Open(FileAccessMode::Write)) {
		return true; // nothing more to try: the PCX could not be written either
	}
	if (bytes == 2) {
		auto const mask = [](int left, int right) {
			return static_cast<std::uint32_t>((0xFFu >> right) << left) & 0xFFFFu;
		};
		Put32(header + 54, mask(Drawing::RedShiftLeft, Drawing::RedShiftRight));
		Put32(header + 58, mask(Drawing::GreenShiftLeft, Drawing::GreenShiftRight));
		Put32(header + 62, mask(Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
		file->WriteBytes(header, 14 + 40 + 12);
	} else {
		file->WriteBytes(header, 14 + 40);
		unsigned char grey[256 * 4];
		for (int index = 0; index < 256; ++index) {
			grey[index * 4] = grey[index * 4 + 1] = grey[index * 4 + 2] = static_cast<unsigned char>(index);
			grey[index * 4 + 3] = 0;
		}
		file->WriteBytes(grey, sizeof grey);
	}
	unsigned char * const row = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(line)));
	std::memset(row, 0, static_cast<std::size_t>(line));
	for (int y = 0; y < height; ++y) {
		void const * const pixels = surface->Lock(0, y);
		if (pixels != nullptr) {
			std::memcpy(row, pixels, static_cast<std::size_t>(width * bytes));
			surface->Unlock();
		} else {
			std::memset(row, 0, static_cast<std::size_t>(line));
		}
		file->WriteBytes(row, line);
	}
	::operator delete(row);
	if (opened) {
		file->Close();
	}
	return true;
}

bool Hi_Res_Modes()
{
	return In_Series();
}

bool Lone_Skirmish()
{
	return In_Series();
}

void Add_Commands()
{
	if (!In_Series()) {
		return;
	}
	Add("AresMapSnapshot", u"Map Snapshot", u"Saves the map as it is now as a YRM map file.", Take_Snapshot);
	Add("AresDebugLog", u"Debug Logging", u"Turns writing the debug log on or off.", Toggle_Log);
	Add("AresDumpTypes", u"Dump Type Data", u"Writes the type data and AI trigger weights to the debug log.", Dump_Types);
	// Gamma 2 (0.2): only with -AI-CONTROL.
	if (Gamma_Series() < 2 || AIControl) {
		Add("AresAIControl", u"AI Assume Control", u"Has the computer take over your base.", Assume_Control);
	}
	if (Gamma_Series() >= 2) {
		Add("AresDumpAIBasePlan", u"Dump AI Base Plan", u"Writes the computer players' base plans to the debug log.",
			Dump_Base_Plan);
	}
	if (Gamma_Series() >= 3) {
		Add("AresFPSCounter", u"FPS Counter", u"Shows or hides the current and average frame rate.", Gamma3::Toggle_Fps);
	}
}

void Snapshot_Name(char * name, unsigned size)
{
	char stamp[0x20];
	Stamp(stamp, sizeof stamp);
	std::snprintf(name, size, "snapshot.%s.yrm", stamp);
}

void Take_Snapshot()
{
	if (Gamma2::Debug_Key_Refused(u"Map Snapshot")) {
		return;
	}
	char name[0x40];
	Snapshot_Name(name, sizeof name);
	// "save a snapshot of the current game as a YRM map file": a
	// multiplayer map whatever the game.
	ScenarioClass::Write_Scenario_INI(name, true);
}

void Toggle_Log()
{
	if (Logging()) {
		Debug::Log("Debug log closed.\n");
		Close_Log();
	} else {
		Open_Log();
	}
}

void Dump_Types()
{
	if (Gamma2::Debug_Key_Refused(u"Dump Type Data")) {
		return;
	}
	// "debug.log file writing must be turned on otherwise the data will
	// not be written".
	if (!Logging()) {
		return;
	}
	Debug::Log("Type data:\n");
	Log_Count<InfantryTypeClass>("InfantryTypes");
	Log_Count<UnitTypeClass>("VehicleTypes");
	Log_Count<AircraftTypeClass>("AircraftTypes");
	Log_Count<BuildingTypeClass>("BuildingTypes");
	Log_Count<AITriggerTypeClass>("AITriggerTypes");
	Debug::Log("AI trigger weights (ID, name, current, minimum, maximum, enabled, executed, completed):\n");
	for (int index = 0; index < AITriggerTypeClass::Array.Count; ++index) {
		AITriggerTypeClass const * const trigger = AITriggerTypeClass::Array.Items[index];
		if (trigger == nullptr) {
			continue;
		}
		Debug::Log("  %s, %s, %.2f, %.2f, %.2f, %s, %d, %d\n", trigger->ID, trigger->Name, trigger->Weight_Current,
			trigger->Weight_Minimum, trigger->Weight_Maximum, trigger->IsEnabled ? "yes" : "no", trigger->TimesExecuted,
			trigger->TimesCompleted);
	}
}

void Dump_Base_Plan()
{
	if (Gamma2::Debug_Key_Refused(u"Dump AI Base Plan") || !Logging()) {
		return;
	}
	Debug::Log("AI base plans (house: nodes; type, cell, placed or not):\n");
	for (int index = 0; index < HouseClass::ArrayCount; ++index) {
		HouseClass const * const house = HouseClass::ArrayItems[index];
		if (house == nullptr || house->IsControlledByHuman()) {
			continue;
		}
		DynamicVectorClass<BaseNodeClass> const & nodes = house->Base.BaseNodes;
		Debug::Log("  %s: %d\n", house->Type != nullptr ? house->Type->ID : "?", nodes.Count);
		for (int node = 0; node < nodes.Count; ++node) {
			BaseNodeClass const & entry = nodes.Items[node];
			int const type = entry.BuildingTypeIndex;
			char const * const id = type >= 0 && type < BuildingTypeClass::Array.Count
				? BuildingTypeClass::Array.Items[type]->ID : "?";
			Debug::Log("    %s, %d,%d, %s\n", id, entry.MapCoords.X, entry.MapCoords.Y, entry.Placed ? "placed" : "planned");
		}
	}
}

void Assume_Control()
{
	if (Gamma2::Debug_Key_Refused(u"AI Assume Control")) {
		return;
	}
	HouseClass * const player = HouseClass::CurrentPlayer;
	if (player == nullptr) {
		return;
	}
	// Modelled: a network game is left alone (the manual: "available in
	// multiplayer at present however this will most likely be changed";
	// a change made on one machine only would part the games).
	int const mode = static_cast<int>(SessionClass::Instance.GameMode);
	if (mode == static_cast<int>(GameMode::LAN) || mode == static_cast<int>(GameMode::Internet)) {
		return;
	}
	player->Become_Computer();
}

void Advanced_Surfaces(RectangleStruct const * hidden, RectangleStruct const * composite, RectangleStruct const * tile,
	RectangleStruct const * sidebar)
{
	if (!In_Series() || !AnySurfaceKey) {
		return;
	}
	struct Slot
	{
		Surface ** Where;
		RectangleStruct const * Rect;
		bool System;
		bool Video;
	};
	// gamemd's choices (Allocate_Surfaces), then the keys: Memory=System
	// or VRAM; Force3D a 3D-device surface, which "forces Memory into VRAM
	// mode".
	Slot slots[SurfaceCount] = {
		{&DSurface::Composite, composite, !Game::VideoBackBuffer, true},
		{&DSurface::Alternate, hidden, true, false},
		{&DSurface::Hidden, hidden, false, false},
		{&DSurface::Sidebar, sidebar, !GameOptionsClass::Instance.AllowVRAMSidebar, false},
		{&Game::TileSurface, tile, !Game::VideoBackBuffer, true},
	};
	for (int which = 0; which < SurfaceCount; ++which) {
		SurfaceKeys const & keys = Surfaces[which];
		Slot & slot = slots[which];
		if (!keys.HasMemory && !keys.HasForce3D) {
			continue;
		}
		if (slot.Rect == nullptr || slot.Rect->Width <= 0 || slot.Rect->Height <= 0) {
			continue;
		}
		bool system = keys.HasMemory ? keys.System : slot.System;
		bool video = keys.HasForce3D ? keys.Force3D : slot.Video;
		if (keys.HasForce3D && keys.Force3D) {
			system = false;
		}
		DSurface * const made = new (std::nothrow) DSurface(slot.Rect->Width, slot.Rect->Height, system, video);
		if (made == nullptr) {
			continue;
		}
		made->Fill(0);
		delete *slot.Where;
		*slot.Where = made;
	}
	// gamemd's rule kept: the composite and tile surfaces one in video
	// memory and the other not, both again in system memory.
	DSurface * const front = static_cast<DSurface *>(DSurface::Composite);
	DSurface * const tiles = static_cast<DSurface *>(Game::TileSurface);
	if (front != nullptr && tiles != nullptr && front->IsInVideoRam != tiles->IsInVideoRam) {
		DSurface * const newFront = new (std::nothrow) DSurface(front->GetWidth(), front->GetHeight(), true, true);
		DSurface * const newTiles = new (std::nothrow) DSurface(tiles->GetWidth(), tiles->GetHeight(), true, true);
		if (newFront != nullptr && newTiles != nullptr) {
			delete front;
			delete tiles;
			DSurface::Composite = newFront;
			Game::TileSurface = newTiles;
		} else {
			delete newFront;
			delete newTiles;
		}
	}
}

bool Strict_Switch()
{
	return Strict && Gamma_Series() >= 2;
}

void Reset_Tools()
{
	Close_Log();
	NoLogo = false;
	AIControl = false;
	Strict = false;
	FixedStamp = nullptr;
	for (SurfaceKeys & keys : Surfaces) {
		keys = SurfaceKeys{};
	}
	AnySurfaceKey = false;
	Platform::DirectDrawDriver = 0;
}

} // namespace Gamma1
} // namespace Library
