// The exit routines (wave 25b, upper range): the destructor calls the CRT's
// atexit list runs for the statics of 0x600000..0x7C8361, each pinned by a
// test of the destructor the static's type has (the marker sits on the
// static's definition). Expected values by hand from the disassembly.
// The vectors' routines are the inline DynamicVectorClass destructor (the
// 88-byte ones behind a once-only guard bit, the 59-byte ones without): the
// vtable back to VectorClass's, the block freed when the vector owns it,
// IsAllocated and Capacity 0.
// VERIFIES 0x6291D0
// VERIFIES 0x6590D0
// VERIFIES 0x65B1A0
// VERIFIES 0x65F9F0
// VERIFIES 0x68C370
// VERIFIES 0x6B23F0
// VERIFIES 0x6D1AA0
// VERIFIES 0x6D1B50
// VERIFIES 0x6DCFC0
// VERIFIES 0x6E4DA0
// VERIFIES 0x6E5B20
// VERIFIES 0x71A410
// VERIFIES 0x71E660
// VERIFIES 0x721680
// VERIFIES 0x725310
// VERIFIES 0x725390
// VERIFIES 0x725410
// VERIFIES 0x725490
// VERIFIES 0x725510
// VERIFIES 0x725590
// VERIFIES 0x725610
// VERIFIES 0x725690
// VERIFIES 0x725710
// VERIFIES 0x725790
// VERIFIES 0x725810
// VERIFIES 0x725890
// VERIFIES 0x74C3C0
// VERIFIES 0x7635D0
// RTacticalClass::Instance's and SBGadgetClass::Instance's routines: a
// guard bit, then GadgetClass's destructor (0x4E1390) on the object;
// SelectClass::Buttons's the same on each of the 240.
// VERIFIES 0x6528A0
// VERIFIES 0x6A4C40
// VERIFIES 0x6A4E10
// ProgressScreenClass::Instance: the destructor in line (the shape freed
// when owned, then cleared).
// VERIFIES 0x6429A0
// OwnerTalkClass::Instance: the destructor in line (each record deleted,
// the first first, then the vector's destructor).
// VERIFIES 0x663850
// Game::KeptResultsQueue: Count zeroed and the block freed.
// VERIFIES 0x6C6B60
// SwizzleManagerClass::Instance: the destructor in line (ResolvePointers
// 0x6CF350, then both vectors' destructors).
// VERIFIES 0x6CF0F0
// TargetIndex: the IndexClass destructor in line (the table freed, every
// word and the sorted flag cleared).
// VERIFIES 0x6E6A80
// BSurface::VoxelSurface and VoxelDraw::DepthSurface: Buffer's destructor
// (0x43AE50) on +0x14, then the vtable back to Surface's.
// VERIFIES 0x753A30
// VERIFIES 0x753AB0
// OleStartup::Instance: the routine is the import thunk OLE32.DLL::
// OleUninitialize itself (`jmp [0x7E15D0]`).
// VERIFIES 0x77B8C0
// Lone rets (0x646DB0 Game::Network::FrameSyncStart, 0x6832B0
// Unsorted::Unknown_B05478, 0x6C6AF0 Game::GameStartTime) and routines that
// only set a guard bit (0x692270 ScrollClass::EdgeScrollTimer, 0x6F2AD0
// TechnoClass::Timer_B0EA80, 0x6F2B20 TechnoClass::TalkBubbleTimer): their
// statics have nothing to destroy.
// VERIFIES 0x646DB0
// VERIFIES 0x6832B0
// VERIFIES 0x6C6AF0
// VERIFIES 0x692270
// VERIFIES 0x6F2AD0
// VERIFIES 0x6F2B20
// More lone rets: 0x648340 NetQueue::CrcWait, 0x664380 the address
// OwnerTalkClass::Address_Of keeps, 0x690150 the timer
// LegacyScoreClass::Blink_Cursor keeps, 0x692F20 the guard
// ScrollClass::EdgeScroll sets and 0x6BA220 PCX::LastFound.
// VERIFIES 0x648340
// VERIFIES 0x664380
// VERIFIES 0x690150
// VERIFIES 0x692F20
// VERIFIES 0x6BA220
// The exit routines of the statics src/game/initialvalues.cpp defines (the
// generated statics: their markers go below the initializers' through
// tools/initializers.py, which this wave does not touch), pinned by the
// same destructor tests: the vectors (EventClass 0xAC4B48, the planning
// nodes 0xAC4C98, 0xAC4B30 and 0xAC4C18, TechnoClass 0xAC4C40, the
// planning tokens 0xAC4C78; 88 bytes, guarded), the slave and spawn
// managers, the COM class ids and the movie handles (59 bytes)...
// VERIFIES 0x633620
// VERIFIES 0x6336C0
// VERIFIES 0x633760
// VERIFIES 0x633800
// VERIFIES 0x6338A0
// VERIFIES 0x633940
// VERIFIES 0x6AF160
// VERIFIES 0x6B6C50
// VERIFIES 0x6BB2A0
// VERIFIES 0x7591C0
// ... the shape buttons (a guard bit, then ShapeButtonClass's destructor
// 0x69DDC0: ClearShape, then GadgetClass's) ...
// VERIFIES 0x6528F0
// VERIFIES 0x652940
// VERIFIES 0x6A4C80
// VERIFIES 0x6A4CC0
// VERIFIES 0x6A4D60
// VERIFIES 0x6A4DA0
// VERIFIES 0x6CFC20
// VERIFIES 0x6CFC60
// ... and the strings (`mov ecx, <static>` and a jump to Wstring's
// destructor 0x7B46F0, WideWstring's 0x7B6760 for 0x77D1C0).
// VERIFIES 0x778700
// VERIFIES 0x77B8F0
// VERIFIES 0x77CA20
// VERIFIES 0x77CA50
// VERIFIES 0x77CF30
// VERIFIES 0x77CF90
// VERIFIES 0x77CFC0
// VERIFIES 0x77CFF0
// VERIFIES 0x77D020
// VERIFIES 0x77D050
// VERIFIES 0x77D080
// VERIFIES 0x77D0B0
// VERIFIES 0x77D0E0
// VERIFIES 0x77D110
// VERIFIES 0x77D1C0
// VERIFIES 0x77DA10
// VERIFIES 0x77DA40
#include "drawing/drawing.h"
#include "event/netqueue.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/olestartup.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "radar/radarclass.h"
#include "runtime/indexclass.h"
#include "runtime/timer.h"
#include "runtime/uppervectors.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "session/ownertalkclass.h"
#include "sidebar/sidebarclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "ui/gadgetclass.h"
#include "ui/pcx.h"
#include "ui/progressscreenclass.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <type_traits>

// The element types of the vectors the exit routines take down; only
// pointers to them are kept.
class AbstractClass;
class ColorScheme;
class EventClass;
class MovieHandle;
class ParasiteClass;
class PlanningNodeClass;
class PlanningTokenClass;
class RadBeam;
class RadarEventClass;
class RadSiteClass;
class ShadowControlClass;
class SlaveManagerClass;
class SpawnManagerClass;
class TActionClass;
class TagClass;
class TagTypeClass;
class TEventClass;
class TemporalClass;
class TiberiumClass;
class VeinholeMonsterClass;
class WaypointPathClass;

namespace {

bool Watching = false;
void * Freed[64];
int FreedCount = 0;

bool WasFreed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == block) {
			return true;
		}
	}
	return false;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void * operator new[](std::size_t size)
{
	return operator new(size);
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

void operator delete[](void * block) noexcept
{
	operator delete(block);
}

void operator delete[](void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A vector of T made in storage, given storage by AddItem, then destroyed
// as the exit routine destroys the static: the storage freed (IsAllocated
// set), Items cleared, IsAllocated and Capacity 0.
template<class T>
void TestVector(char const * name)
{
	using Vector = DynamicVectorClass<T>;
	alignas(Vector) unsigned char storage[sizeof(Vector)];
	Vector * const vector = new (storage) Vector;
	vector->AddItem(T{});
	vector->AddItem(T{});
	void * const items = vector->Items;
	bool const filled = items != nullptr && vector->IsAllocated && vector->Count == 2;
	FreedCount = 0;
	Watching = true;
	vector->~Vector();
	Watching = false;
	char what[128];
	std::snprintf(what, sizeof(what), "%s: filled, then its storage freed", name);
	Check(what, filled && WasFreed(items));
	std::snprintf(what, sizeof(what), "%s: Items, IsAllocated and Capacity cleared", name);
	Check(what, vector->Items == nullptr && !vector->IsAllocated && vector->Capacity == 0);
}

void TestNotification(char const * name)
{
	alignas(PointerExpiredNotification) unsigned char storage[sizeof(PointerExpiredNotification)];
	PointerExpiredNotification * const list = new (storage) PointerExpiredNotification;
	list->Array.AddItem(nullptr);
	void * const items = list->Array.Items;
	FreedCount = 0;
	Watching = true;
	list->~PointerExpiredNotification();
	Watching = false;
	char what[128];
	std::snprintf(what, sizeof(what), "%s: its storage freed and cleared", name);
	Check(what, items != nullptr && WasFreed(items) && list->Array.Items == nullptr && list->Array.Capacity == 0
		&& !list->Array.IsAllocated);
}

void TestVectors()
{
	TestVector<ParasiteClass *>("ParasiteClass::Array (0x6291D0)");
	TestVector<RadBeam *>("RadBeam::Array (0x6590D0)");
	TestVector<RadSiteClass *>("RadSiteClass::Array (0x65B1A0)");
	TestVector<RadarEventClass *>("RadarEventClass::Array (0x65F9F0)");
	TestVector<ColorScheme *>("ColorScheme::Array (0x68C370)");
	TestVector<UndoInfoStruct>("RMG::CornerUndo (0x6B23F0)");
	TestVector<DirtyAreaStruct>("Drawing::DirtyAreas (0x6D1AA0)");
	TestVector<ShadowControlClass *>("ShadowControlClass::Array (0x6D1B50)");
	TestVector<TActionClass *>("TActionClass::Array (0x6DCFC0)");
	TestVector<TagClass *>("TagClass::Array (0x6E4DA0)");
	TestVector<TagTypeClass *>("TagTypeClass::Array (0x6E5B20)");
	TestVector<TemporalClass *>("TemporalClass::Array (0x71A410)");
	TestVector<TEventClass *>("TEventClass::Array (0x71E660)");
	TestVector<TiberiumClass *>("TiberiumClass::Array (0x721680)");
	TestVector<AbstractClass *>("DestroyedObjects (0x725890)");
	TestVector<VeinholeMonsterClass *>("VeinholeMonsterClass::Array (0x74C3C0)");
	TestVector<WaypointPathClass *>("WaypointPathClass::Array (0x7635D0)");
	TestVector<EventClass *>("0xAC4B48 (0x633620)");
	TestVector<PlanningNodeClass *>("the planning nodes (0x6336C0, 0x633800, 0x6338A0)");
	TestVector<TechnoClass *>("0xAC4C40 (0x633760)");
	TestVector<PlanningTokenClass *>("PlanningTokenClass::Array (0x633940)");
	TestVector<SlaveManagerClass *>("SlaveManagerClass::Array (0x6AF160)");
	TestVector<SpawnManagerClass *>("SpawnManagerClass::Array (0x6B6C50)");
	TestVector<unsigned long>("Game::COMClasses (0x6BB2A0)");
	TestVector<MovieHandle *>("0xB45B58 (0x7591C0)");

	TestNotification("NotifyInvalidObject (0x725310)");
	TestNotification("NotifyInvalidType (0x725390)");
	TestNotification("NotifyInvalidTag (0x725410)");
	TestNotification("NotifyInvalidTrigger (0x725490)");
	TestNotification("NotifyInvalidAnim (0x725510)");
	TestNotification("NotifyInvalidFactory (0x725590)");
	TestNotification("NotifyInvalidActionOrEvent (0x725610)");
	TestNotification("NotifyInvalidWaypoint (0x725690)");
	TestNotification("NotifyInvalidTeam (0x725710)");
	TestNotification("NotifyInvalidHouse (0x725790)");
	TestNotification("NotifyInvalidNeuron (0x725810)");
}

// GadgetClass's destructor: the focused, stuck and last-list gadgets that
// are this one cleared (the focused one losing its keyboard bit first).
template<class Gadget>
void TestGadget(char const * name)
{
	alignas(Gadget) unsigned char storage[sizeof(Gadget)];
	Gadget * gadget = new (storage) Gadget;
	int marker = 0;
	GadgetClass * const other = reinterpret_cast<GadgetClass *>(&marker); // never read
	GadgetClass::Focused = gadget;
	GadgetClass::StuckOn = gadget;
	GadgetClass::LastList = other;
	gadget->~Gadget();
	char what[128];
	std::snprintf(what, sizeof(what), "%s: the focused and stuck gadget cleared, another last list kept", name);
	Check(what, GadgetClass::Focused == nullptr && GadgetClass::StuckOn == nullptr && GadgetClass::LastList == other);
	GadgetClass::LastList = nullptr;

	gadget = new (storage) Gadget;
	GadgetClass::LastList = gadget;
	gadget->~Gadget();
	std::snprintf(what, sizeof(what), "%s: the last list cleared", name);
	Check(what, GadgetClass::LastList == nullptr);
}

void TestGadgets()
{
	TestGadget<RTacticalClass>("RTacticalClass::Instance (0x6528A0)");
	TestGadget<SBGadgetClass>("SBGadgetClass::Instance (0x6A4C40)");
	TestGadget<SelectClass>("SelectClass::Buttons (0x6A4E10)");
	TestGadget<ShapeButtonClass>("the shape buttons (0x69DDC0's GadgetClass part)");

	// ShapeButtonClass's: an owned shape freed (ClearShape) first.
	alignas(ShapeButtonClass) unsigned char storage[sizeof(ShapeButtonClass)];
	ShapeButtonClass * const button = new (storage) ShapeButtonClass;
	void * const shape = ::operator new(16);
	button->ShapeData = static_cast<SHPStruct *>(shape);
	button->IsShapeLoaded = true;
	FreedCount = 0;
	Watching = true;
	button->~ShapeButtonClass();
	Watching = false;
	Check("shape buttons (0x6528F0 ... 0x6CFC60): the owned shape freed", WasFreed(shape));

	// A shape it does not own stays.
	ShapeButtonClass * const lent = new (storage) ShapeButtonClass;
	unsigned char picture[16] = {};
	lent->ShapeData = reinterpret_cast<SHPStruct *>(picture);
	lent->IsShapeLoaded = false;
	FreedCount = 0;
	Watching = true;
	lent->~ShapeButtonClass();
	Watching = false;
	Check("shape buttons: a lent shape not freed", FreedCount == 0);
}

void TestProgressScreen()
{
	// 0x6429A0: the shape freed when owned (+0x58), the flag cleared, the
	// pointer (+0x54) cleared either way.
	alignas(ProgressScreenClass) unsigned char storage[sizeof(ProgressScreenClass)];
	ProgressScreenClass * const screen = new (storage) ProgressScreenClass;
	void * const shape = ::operator new(16);
	screen->someSHP = static_cast<SHPStruct *>(shape);
	screen->field_58 = true;
	FreedCount = 0;
	Watching = true;
	screen->~ProgressScreenClass();
	Watching = false;
	Check("progress screen: the owned shape freed, cleared", WasFreed(shape) && screen->someSHP == nullptr
		&& !screen->field_58);

	ProgressScreenClass * const lent = new (storage) ProgressScreenClass;
	unsigned char picture[16] = {};
	lent->someSHP = reinterpret_cast<SHPStruct *>(picture);
	FreedCount = 0;
	Watching = true;
	lent->~ProgressScreenClass();
	Watching = false;
	Check("progress screen: a lent shape not freed, the pointer cleared", FreedCount == 0 && lent->someSHP == nullptr);
}

void TestOwnerTalk()
{
	// 0x663850: the first record deleted and the rest moved down until
	// none is left, then the vector's storage freed.
	alignas(OwnerTalkClass) unsigned char storage[sizeof(OwnerTalkClass)];
	OwnerTalkClass * const talk = new (storage) OwnerTalkClass;
	auto * const first = new OwnerTalkClass::ConnectionListStruct;
	auto * const second = new OwnerTalkClass::ConnectionListStruct;
	talk->Connections.AddItem(first);
	talk->Connections.AddItem(second);
	void * const items = talk->Connections.Items;
	FreedCount = 0;
	Watching = true;
	talk->~OwnerTalkClass();
	Watching = false;
	Check("owner talk: both records deleted, the first first", FreedCount == 3 && Freed[0] == first
		&& Freed[1] == second && Freed[2] == items);
	Check("owner talk: the vector emptied and cleared", talk->Connections.Count == 0
		&& talk->Connections.Items == nullptr && talk->Connections.Capacity == 0 && !talk->Connections.IsAllocated);
}

void TestKeptResults()
{
	// 0x6C6B60: Count zeroed, the block freed; Capacity and Items keep
	// their words.
	alignas(Game::KeptResultsList) unsigned char storage[sizeof(Game::KeptResultsList)];
	Game::KeptResultsList * const list = new (storage) Game::KeptResultsList;
	void * const block = ::operator new(sizeof(Game::KeptResults));
	list->Items = static_cast<Game::KeptResults *>(block);
	list->Count = 1;
	list->Capacity = 1;
	FreedCount = 0;
	Watching = true;
	list->~KeptResultsList();
	Watching = false;
	Check("kept results: the block freed, Count 0, Capacity and Items kept", WasFreed(block) && list->Count == 0
		&& list->Capacity == 1 && list->Items == block);
}

void TestSwizzle()
{
	// 0x6CF0F0: a pending request resolved (ResolvePointers), then both
	// lists' storage freed.
	alignas(SwizzleManagerClass) unsigned char storage[sizeof(SwizzleManagerClass)];
	SwizzleManagerClass * const manager = new (storage) SwizzleManagerClass;
	int object = 0;
	void * slot = nullptr;
	manager->Swizzles_Old.AddItem(SwizzlePointerClass{7, &slot});
	manager->Swizzles_New.AddItem(SwizzlePointerClass{7, &object});
	void * const oldItems = manager->Swizzles_Old.Items;
	void * const newItems = manager->Swizzles_New.Items;
	FreedCount = 0;
	Watching = true;
	manager->~SwizzleManagerClass();
	Watching = false;
	Check("swizzle manager: the request resolved", slot == &object);
	Check("swizzle manager: both lists' storage freed", WasFreed(oldItems) && WasFreed(newItems));
	Check("swizzle manager: both lists cleared", manager->Swizzles_Old.Items == nullptr
		&& manager->Swizzles_New.Items == nullptr && manager->Swizzles_Old.Capacity == 0
		&& manager->Swizzles_New.Capacity == 0);
}

void TestTargetIndex()
{
	// 0x6E6A80: the table freed, every word and the sorted flag cleared.
	using Index = IndexClass<AbstractClass *>;
	alignas(Index) unsigned char storage[sizeof(Index)];
	Index * const index = new (storage) Index;
	index->Add_Index(5, nullptr);
	void * const table = index->IndexTable;
	FreedCount = 0;
	Watching = true;
	index->~Index();
	Watching = false;
	Check("target index: the table freed, the words cleared", table != nullptr && WasFreed(table)
		&& index->IndexTable == nullptr && index->IndexCount == 0 && index->IndexSize == 0 && !index->IsSorted
		&& index->Archive == nullptr);
}

void TestSurfaces()
{
	// 0x753A30 and 0x753AB0: the statics' buffers are lent (0xB2FF78,
	// 0xB1D5E0), so nothing is freed; the buffer is cleared.
	static unsigned char pixels[256 * 256];
	alignas(BSurface) unsigned char storage[sizeof(BSurface)];
	BSurface * const surface = new (storage) BSurface(256, 256, 1, pixels);
	bool const lent = surface->Buffer.Block == pixels && !surface->Buffer.IsAllocated;
	FreedCount = 0;
	Watching = true;
	surface->~BSurface();
	Watching = false;
	Check("voxel surfaces: a lent block not freed", lent && FreedCount == 0);
	Check("voxel surfaces: the buffer cleared", surface->Buffer.Block == nullptr && surface->Buffer.Size == 0
		&& !surface->Buffer.IsAllocated);

	// The destructor frees a block of the surface's own.
	BSurface * const own = new (storage) BSurface(4, 4, 1, nullptr);
	void * const block = own->Buffer.Block;
	FreedCount = 0;
	Watching = true;
	own->~BSurface();
	Watching = false;
	Check("voxel surfaces: an own block freed", block != nullptr && WasFreed(block));
}

void TestStrings()
{
	// 0x7B46F0 and 0x7B6760 behind the generated strings' routines: the
	// text freed, the pointer cleared.
	alignas(Wstring) unsigned char storage[sizeof(Wstring)];
	Wstring * const text = new (storage) Wstring("_Default_");
	void * const buffer = text->Buffer;
	FreedCount = 0;
	Watching = true;
	text->~Wstring();
	Watching = false;
	Check("strings: the text freed, cleared", buffer != nullptr && WasFreed(buffer) && text->Buffer == nullptr);

	alignas(WideWstring) unsigned char wideStorage[sizeof(WideWstring)];
	WideChar const wide[] = {'a', 'b', 0};
	WideWstring * const wideText = new (wideStorage) WideWstring(wide);
	void * const wideBuffer = wideText->Buffer;
	FreedCount = 0;
	Watching = true;
	wideText->~WideWstring();
	Watching = false;
	Check("strings: the wide text freed, cleared", wideBuffer != nullptr && WasFreed(wideBuffer)
		&& wideText->Buffer == nullptr);
}

void TestOle()
{
	// 0x77B8C0: OleUninitialize takes back the initialization the static's
	// constructor (0x77B8A0) made.
	int const before = Platform_OleInitializeCount();
	alignas(OleStartup) unsigned char storage[sizeof(OleStartup)];
	OleStartup * const ole = new (storage) OleStartup;
	bool const opened = Platform_OleInitializeCount() == before + 1;
	ole->~OleStartup();
	Check("OLE: the session opened, then closed", opened && Platform_OleInitializeCount() == before);
}

void TestNothingToDestroy()
{
	Check("timers: nothing to destroy", std::is_trivially_destructible_v<decltype(Unsorted::Unknown_B05478)>
		&& std::is_trivially_destructible_v<decltype(ScrollClass::EdgeScrollTimer)>
		&& std::is_trivially_destructible_v<decltype(TechnoClass::Timer_B0EA80)>
		&& std::is_trivially_destructible_v<decltype(TechnoClass::TalkBubbleTimer)>);
	Check("clock readings: nothing to destroy",
		std::is_trivially_destructible_v<decltype(Game::Network::FrameSyncStart)>
		&& std::is_trivially_destructible_v<decltype(Game::GameStartTime)>);
	Check("the later lone rets' statics: nothing to destroy",
		std::is_trivially_destructible_v<decltype(NetQueue::CrcWait)>
		&& std::is_trivially_destructible_v<IPXAddressClass>
		&& std::is_trivially_destructible_v<CDTimerClass>
		&& std::is_trivially_destructible_v<decltype(PCX::LastFound)>);
}

} // namespace

int main()
{
	TestVectors();
	TestGadgets();
	TestProgressScreen();
	TestOwnerTalk();
	TestKeptResults();
	TestSwizzle();
	TestTargetIndex();
	TestSurfaces();
	TestStrings();
	TestOle();
	TestNothingToDestroy();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w25u_exitroutines_test: all passed\n");
	return 0;
}
