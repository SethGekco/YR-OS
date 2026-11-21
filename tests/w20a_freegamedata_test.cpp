// Game::FreeGameData and the frees converted with it (wave 20a, foundation
// pass): DirectDrawWrap::DisposeOfStuff (the six surfaces deleted in their
// order, Restore, the flag; nothing a second time), SessionClass::
// Free_Lists (the maps, init strings and phone book freed and the three
// vectors cleared), DebugPages::Destroy (the pages freed; with a window
// its font deleted, then the window destroyed), FileSystem::
// Free_Pip_Shapes (a shape freed only by its flag, the flags cleared, the
// pointers kept) and the empty FreeDataStub. FreeGameData runs once on the
// empty state of a fresh process (its callees tolerate it: the flags it
// sets, nothing freed, closed or revoked), once with recording objects in a
// selection of its globals (archives, surfaces, a command, the mouse; each
// deleted in the executable's order, every pointer cleared; the archive
// vectors emptied from the front past a null slot, their storage kept; the
// other vectors cleared; the INIs emptied; the COM classes and the second
// automation registration revoked, the resource module freed and kept, the
// two mutexes closed and cleared) and once more on what is left. Expected
// values by hand from the disassembly.
// VERIFIES 0x6BE1C0
// VERIFIES 0x6BB8E0
// VERIFIES 0x69A1F0
// VERIFIES 0x5BC300
// VERIFIES 0x5F77F0
// VERIFIES 0x60D440
#include "command/commandclass.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "drawing/videomodeset.h"
#include "file/filesystem.h"
#include "game/debugpages.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "building/buildingclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "platform/com.h"
#include "platform/gdi.h"
#include "platform/module.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/buffer.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <new>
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

// Every recorder's deletion, and the handles and windows let go, in order.
std::string Log;

void Note(char const * name)
{
	Log += name;
	Log += ';';
}

class Archive : public MixFileClass
{
public:
	explicit Archive(char const * name) : Name(name) {}
	~Archive() override { Note(Name); }
	char const * Name;
};

class Screen : public Surface
{
public:
	explicit Screen(char const * name) : Name(name) {}
	~Screen() override { Note(Name); }
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	char const * Name;
};

class Command : public CommandClass
{
public:
	~Command() override { Note("command"); }
};

class Mouse : public WWMouseClass
{
public:
	~Mouse() override { Note("mouse"); }
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void ReleaseMouse() override {}
};

// Stand-ins for the handles, the window and the module the frees name.
int autoPlayMutex = 0;
int appMutex = 0;
int window = 0;
int font = 0;
int module = 0;

void CloseHandle(void * handle)
{
	Note(handle == &autoPlayMutex ? "autoplay" : handle == &appMutex ? "app" : "handle?");
}

int DeleteObject(void * object)
{
	Note(object == &font ? "font" : "object?");
	return 1;
}

int DestroyWindow(void * which)
{
	Note(which == &window ? "window" : "window?");
	return 1;
}

int FreeLibrary(void * which)
{
	Note(which == &module ? "module" : "module?");
	return 1;
}

ClassID const NoId{0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};

void Install_Handlers()
{
	Platform::CloseHandleHandler = CloseHandle;
	Platform::DeleteObjectHandler = DeleteObject;
	Platform::DestroyWindowHandler = DestroyWindow;
	Platform::FreeLibraryHandler = FreeLibrary;
}

void Remove_Handlers()
{
	Platform::CloseHandleHandler = nullptr;
	Platform::DeleteObjectHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::FreeLibraryHandler = nullptr;
}

template<class T>
bool Cleared(DynamicVectorClass<T> const & vector)
{
	return vector.Count == 0 && vector.Items == nullptr && vector.Capacity == 0 && !vector.IsAllocated;
}

// The fresh process: nothing to free. The game is marked inactive and the
// surfaces disposed of; nothing is logged (no handle, window or module);
// the unchecked revocation of registration 0 changes nothing.
void TestEmpty()
{
	Install_Handlers();
	Log.clear();
	Platform_RevokedClassObjects().clear();
	Game::IsActive = true;
	Game::FreeGameData();
	Check("empty: inactive", !Game::IsActive);
	Check("empty: surfaces disposed of", DirectDrawWrap::Disposed);
	Check("empty: nothing let go", Log.empty());
	Check("empty: no class object revoked", Platform_RevokedClassObjects().empty());
	Remove_Handlers();
}

void TestObjects()
{
	Install_Handlers();
	Log.clear();
	Platform_RevokedClassObjects().clear();
	DirectDrawWrap::Disposed = false;
	Game::IsActive = true;

	FileSystem::GRFXTXT_SHP = new SHPStruct{};
	FileSystem::GRFXTXT_PAL = static_cast<BytePalette *>(::operator new(768));
	(void)new ColorScheme; // joins ColorScheme::Array
	(void)new ColorScheme;
	MovieInfo::Array.AddItem(strdup("ALLEND1"));
	MovieInfo::Array.AddItem(strdup("ALLEND2"));
	CommandClass::Array.AddItem(new Command);
	CommandClass::Array.AddItem(nullptr);
	CCINIClass::INI_Rules = new CCINIClass;
	CCINIClass::INI_AI.WriteString("AI", "Key", "1");
	CCINIClass::INI_Unused.WriteString("Unused", "Key", "1");
	CCINIClass::INI_RA2MD.WriteString("Options", "Key", "1");
	WWMouseClass::Instance = new Mouse;
	DSurface::Primary = new Screen("primary");
	DSurface::Composite = new Screen("composite");
	DSurface::Sidebar = new Screen("sidebar");
	Game::TileSurface = new Screen("tile");
	DSurface::Alternate = new Screen("alternate");
	DSurface::Hidden = new Screen("hidden");
	BuildingClass::BuildingZShape = static_cast<SHPStruct *>(::operator new(16));
	MixFileClass::THEATER_TEMPERAT = new Archive("temperat");
	MixFileClass::GENERIC = new Archive("generic");
	MixFileClass::ISOGENMD = new Archive("isogenmd");
	IsometricTileTypeClass::ShadowShape = static_cast<SHPStruct *>(::operator new(16));
	IsometricTileTypeClass::SlopeDepthShapes[1] = static_cast<SHPStruct *>(::operator new(16));
	Game::UnusedSurface = new Screen("unused");
	MixFileClass::CONQMD = new Archive("conqmd");
	MixFileClass::CONQUER = new Archive("conquer");
	MixFileClass::CAMEOMD = new Archive("cameomd");
	MixFileClass::CAMEO = new Archive("cameo");
	MixFileClass::Array.AddItem(new Archive("a0"));
	MixFileClass::Array.AddItem(new Archive("a1"));
	MixFileClass::CACHE = new Archive("cache");
	MixFileClass::UNKNOWN_3 = new Archive("unknown3");
	MixFileClass::Array_Alt.AddItem(new Archive("alt0"));
	MixFileClass::Array_Alt.AddItem(nullptr);
	MixFileClass::Array_Alt.AddItem(new Archive("alt2"));
	MixFileClass::MULTIMD = new Archive("multimd");
	MixFileClass::MULTI = new Archive("multi");
	MixFileClass::RA2MD = new Archive("ra2md");
	MixFileClass::LANGUAGE = new Archive("language");
	MixFileClass::LANGMD = new Archive("langmd");
	DebugPages::Pages[2] = static_cast<DebugPage *>(::operator new(sizeof(DebugPage)));
	DebugPages::Window = &window;
	DebugPages::Font = &font;
	InputManagerClass::Instance = new InputManagerClass;
	Game::UnusedBuffer = new Buffer(16);
	ScenarioClass::Instance = new ScenarioClass;
	ScenarioClass::Instance->AllowableUnitMaximums.AddItem(3);
	Game::COMClasses.AddItem(5);
	Game::COMClasses.AddItem(7);
	unsigned long registration = 0;
	Platform_RegisterActiveObject(&Game::Application, NoId, 1, &registration);
	Game::ApplicationRegistration = registration;
	UI::ResourceModule = &module;
	Game::AutoPlayMutex = &autoPlayMutex;
	Game::AppMutex = &appMutex;

	Game::FreeGameData();

	Check("objects: the order", Log == "command;mouse;hidden;alternate;tile;sidebar;composite;primary;"
		"temperat;generic;isogenmd;unused;conquer;conqmd;cameo;cameomd;a0;a1;cache;unknown3;alt0;alt2;"
		"multi;multimd;ra2md;language;langmd;font;window;module;autoplay;app;");
	if (Log.rfind("command;", 0) != 0 || Log.size() < 40) {
		std::printf("log: %s\n", Log.c_str());
	}
	Check("objects: inactive", !Game::IsActive);
	Check("objects: GRFXTXT shape and palette cleared", FileSystem::GRFXTXT_SHP == nullptr
		&& FileSystem::GRFXTXT_PAL == nullptr);
	Check("objects: the colour schemes gone, the vector cleared", Cleared(ColorScheme::Array));
	Check("objects: the movies freed, the vector cleared", Cleared(MovieInfo::Array));
	Check("objects: the commands deleted, the vector cleared", Cleared(CommandClass::Array));
	Check("objects: the rules INI deleted", CCINIClass::INI_Rules == nullptr);
	Check("objects: the INIs emptied", CCINIClass::INI_AI.GetKeyCount("AI") == 0
		&& CCINIClass::INI_Unused.GetKeyCount("Unused") == 0 && CCINIClass::INI_RA2MD.GetKeyCount("Options") == 0);
	Check("objects: the mouse cleared", WWMouseClass::Instance == nullptr);
	Check("objects: the surfaces cleared", DSurface::Primary == nullptr && DSurface::Composite == nullptr
		&& DSurface::Sidebar == nullptr && Game::TileSurface == nullptr && DSurface::Alternate == nullptr
		&& DSurface::Hidden == nullptr && Game::UnusedSurface == nullptr && DirectDrawWrap::Disposed);
	Check("objects: the shapes cleared", BuildingClass::BuildingZShape == nullptr
		&& IsometricTileTypeClass::ShadowShape == nullptr && IsometricTileTypeClass::SlopeDepthShapes[1] == nullptr);
	Check("objects: the archives cleared", MixFileClass::THEATER_TEMPERAT == nullptr && MixFileClass::GENERIC == nullptr
		&& MixFileClass::ISOGENMD == nullptr && MixFileClass::CONQMD == nullptr && MixFileClass::CONQUER == nullptr
		&& MixFileClass::CAMEOMD == nullptr && MixFileClass::CAMEO == nullptr && MixFileClass::CACHE == nullptr
		&& MixFileClass::UNKNOWN_3 == nullptr && MixFileClass::MULTIMD == nullptr && MixFileClass::MULTI == nullptr
		&& MixFileClass::RA2MD == nullptr && MixFileClass::LANGUAGE == nullptr && MixFileClass::LANGMD == nullptr);
	Check("objects: the archive vectors emptied, their storage kept", MixFileClass::Array.Count == 0
		&& MixFileClass::Array.Items != nullptr && MixFileClass::Array.Capacity == 10
		&& MixFileClass::Array_Alt.Count == 0 && MixFileClass::Array_Alt.Items != nullptr
		&& MixFileClass::Array_Alt.Capacity == 10);
	Check("objects: the debug pages freed, window and font forgotten", DebugPages::Pages[2] == nullptr
		&& DebugPages::Window == nullptr && DebugPages::Font == nullptr);
	Check("objects: input manager, buffer and scenario cleared", InputManagerClass::Instance == nullptr
		&& Game::UnusedBuffer == nullptr && ScenarioClass::Instance == nullptr);
	Check("objects: the class objects revoked in order, the vector cleared",
		Platform_RevokedClassObjects() == std::vector<unsigned long>{5, 7} && Cleared(Game::COMClasses));
	Check("objects: the second registration revoked", !Platform_IsActiveObjectRegistered(registration));
	Check("objects: the module pointer kept", UI::ResourceModule == &module);
	Check("objects: the mutexes cleared", Game::AutoPlayMutex == nullptr && Game::AppMutex == nullptr);

	// Again on what is left: only the module is freed again (its pointer
	// was kept).
	Log.clear();
	Platform_RevokedClassObjects().clear();
	Game::FreeGameData();
	Check("again: only the module", Log == "module;");
	UI::ResourceModule = nullptr;
	MixFileClass::Array.Clear();
	MixFileClass::Array_Alt.Clear();
	Remove_Handlers();
}

// Disposed already: nothing deleted, nothing cleared.
void TestDisposeOnce()
{
	Log.clear();
	DirectDrawWrap::Disposed = true;
	Screen kept("kept");
	DSurface::Hidden = &kept;
	DirectDrawWrap::DisposeOfStuff();
	Check("dispose: once only", DSurface::Hidden == &kept && Log.empty() && DirectDrawWrap::Disposed);
	DSurface::Hidden = nullptr;
	Log.clear(); // `kept` notes itself at the end of the scope
}

void TestFreeLists()
{
	SessionClass & session = SessionClass::Instance;
	auto * const mission = new MultiMission;
	mission->Players.AddItem(2);
	mission->Players.AddItem(-1);
	session.MultiMission.AddItem(mission);
	session.MultiMission.AddItem(nullptr);
	session.InitStrings.AddItem(static_cast<char *>(::operator new(8)));
	session.InitStrings.AddItem(nullptr); // freed unchecked: harmless
	session.PhoneBook.AddItem(new PhoneEntryType);
	session.PhoneBook.AddItem(nullptr);
	session.Free_Lists();
	Check("lists: the maps freed, the vector cleared", Cleared(session.MultiMission));
	Check("lists: the init strings freed, the vector cleared", Cleared(session.InitStrings));
	Check("lists: the phone book freed, the vector cleared", Cleared(session.PhoneBook));
	session.Free_Lists();
	Check("lists: again on empty vectors", Cleared(session.MultiMission) && Cleared(session.InitStrings)
		&& Cleared(session.PhoneBook));
}

void TestDebugPages()
{
	Install_Handlers();
	Log.clear();
	// No window: the pages are freed, the font is not touched.
	DebugPages::Pages[0] = static_cast<DebugPage *>(::operator new(sizeof(DebugPage)));
	DebugPages::Pages[7] = static_cast<DebugPage *>(::operator new(sizeof(DebugPage)));
	DebugPages::Font = &font;
	DebugPages::Destroy();
	Check("pages: freed without a window", DebugPages::Pages[0] == nullptr && DebugPages::Pages[7] == nullptr
		&& DebugPages::Font == &font && Log.empty());
	// A window: the font deleted, then the window destroyed; both cleared.
	DebugPages::Window = &window;
	DebugPages::Destroy();
	Check("pages: font, then window", Log == "font;window;" && DebugPages::Window == nullptr
		&& DebugPages::Font == nullptr);
	Remove_Handlers();
}

void TestPipShapes()
{
	using namespace FileSystem;
	SHPStruct * const bracket = static_cast<SHPStruct *>(::operator new(16));
	SHPStruct local{};
	PIPBRD_SHP = bracket;
	PIPBRD_SHP_Allocated = true;
	PIPS_SHP = nullptr;
	PIPS_SHP_Allocated = false;
	PIPS2_SHP = &local; // found in an archive: not freed
	PIPS2_SHP_Allocated = false;
	TALKBUBL_SHP = nullptr;
	TALKBUBL_SHP_Allocated = true; // the flag without a shape
	Free_Pip_Shapes();
	Check("pips: the flags cleared", !PIPBRD_SHP_Allocated && !PIPS_SHP_Allocated && !PIPS2_SHP_Allocated
		&& !TALKBUBL_SHP_Allocated);
	Check("pips: the pointers kept", PIPBRD_SHP == bracket && PIPS2_SHP == &local && TALKBUBL_SHP == nullptr);
	PIPBRD_SHP = nullptr;
	PIPS2_SHP = nullptr;
}

void TestStub()
{
	Log.clear();
	Game::FreeDataStub();
	Check("stub: nothing", Log.empty());
}

} // namespace

int main()
{
	TestEmpty();
	TestObjects();
	TestDisposeOnce();
	TestFreeLists();
	TestDebugPages();
	TestPipShapes();
	TestStub();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
