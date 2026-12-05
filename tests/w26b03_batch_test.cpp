// Wave 26, batch B03: the owner-drawn dialog's mark without a control
// (0x6240A0), the glint's offset and destructors (0x631F10, 0x631F30,
// 0x631F40), the preview's cell place (0x6410C0), the particle types'
// loading constructors and IDs by index (0x644220, 0x6446E0, 0x644DD0,
// 0x6454C0), the quarry's name (0x645BA0), the quaternion helpers
// (0x645C70 .. 0x646110), the sync log record (0x646C90, 0x646CE0 and the
// exit routine 0x646E60), the player timing record (0x646D00), the route
// on (0x646D50), the abort box's list scroll (0x64AAA0), the stall reset
// (0x64AE30) and the group comparator (0x652630). Expected values by hand
// from the disassembly (the preview's from TacticalClass::LeptonsToPixels'
// formula, worked by hand).
// VERIFIES 0x6240A0
// VERIFIES 0x631F10
// VERIFIES 0x631F30
// VERIFIES 0x631F40
// VERIFIES 0x6410C0
// VERIFIES 0x644220
// VERIFIES 0x6446E0
// VERIFIES 0x644DD0
// VERIFIES 0x6454C0
// VERIFIES 0x645BA0
// VERIFIES 0x645C70
// VERIFIES 0x645D10
// VERIFIES 0x645D60
// VERIFIES 0x646040
// VERIFIES 0x6460C0
// VERIFIES 0x646110
// VERIFIES 0x646C90
// VERIFIES 0x646CE0
// VERIFIES 0x646D00
// VERIFIES 0x646D50
// VERIFIES 0x646E60
// VERIFIES 0x64AAA0
// VERIFIES 0x64AE30
// VERIFIES 0x652630
#include "w17s_dialogworld.h"
#include "w26d01_unstage.h"

#include "event/netqueue.h"
#include "game/synclog.h"
#include "graphics/quaternion.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "object/objectclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "platform/window.h"
#include "runtime/indexclass.h"
#include "scenario/previewclass.h"
#include "session/sessionclass.h"
#include "tactical/pixelfxclass.h"
#include "tactical/tacticalclass.h"
#include "team/quarry.h"
#include "ui/dialogcontrolclass.h"
#include "ui/ownerdraw.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>
#include <vector>

static_assert(!std::is_trivially_destructible_v<SyncLogFrame>, "0x646E60 runs a destructor on each record");
static_assert(std::has_virtual_destructor_v<PixelFXClass>);

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Is(Quaternion const & q, float x, float y, float z, float w)
{
	return q.X == x && q.Y == y && q.Z == z && q.W == w;
}

void TestEndDialog()
{
	W17s::Reset();
	Unstage_Dialogs_At_Exit();
	OwnerDrawDialogElement & element = W17s::Enter(0);
	element.SetUnknown0D4(false);
	OwnerDraw::End_Dialog(W17s::Handle(0), 7);
	Check("end: the dialog's +0xD4 set", element.Unknown0D4());
	OwnerDraw::End_Dialog(W17s::Handle(1), 0); // not in Dialogs: nothing
	Check("end: another window, nothing", element.Unknown0D4());
}

void TestPixelFX()
{
	auto * const fx = new PixelFXClass(0);
	fx->SetOffset(-3, 12);
	Check("glint: the offset set", fx->OffsetX == -3 && fx->OffsetY == 12);
	delete fx; // the deleting destructor
}

void TestPreview()
{
	static TacticalClass * const tactical = new TacticalClass(); // never deleted
	TacticalClass::Instance = tactical;
	Point2D place{-1, -1};
	// Cell (10, 20): leptons (2688, 5248); pixels (15060, 465).
	Check("preview: answers its argument", PreviewClass::CellToPreviewCell(&place, CellStruct{10, 20}) == &place);
	Check("preview: column 251, row 15", place.X == 251 && place.Y == 15);
	// Cell (-5, 3): leptons (-1152, 896); pixels (15120, -15): the row
	// divides toward zero (0, not -1).
	PreviewClass::CellToPreviewCell(&place, CellStruct{-5, 3});
	Check("preview: column 252, row 0", place.X == 252 && place.Y == 0);
}

void TestParticleTypes()
{
	Check("system ids: an empty Array, <none>", std::strcmp(ParticleSystemTypeClass::IDOf(0), "<none>") == 0);
	Check("particle ids: an empty Array, null", ParticleTypeClass::IDOf(0) == nullptr);
	auto * const system = new ParticleSystemTypeClass("SmokeSys"); // never deleted
	auto * const particle = new ParticleTypeClass("SmokePart");
	Check("system ids: index 0", std::strcmp(ParticleSystemTypeClass::IDOf(0), "SmokeSys") == 0);
	Check("system ids: index 1, <none>", std::strcmp(ParticleSystemTypeClass::IDOf(1), "<none>") == 0);
	Check("system ids: -1 (unsigned), <none>", std::strcmp(ParticleSystemTypeClass::IDOf(-1), "<none>") == 0);
	Check("particle ids: index 0", std::strcmp(ParticleTypeClass::IDOf(0), "SmokePart") == 0);
	Check("particle ids: -1 (unsigned), null", ParticleTypeClass::IDOf(-1) == nullptr);

	system->ConstructNoInit();
	Check("system: still in Array after the loading constructor", ParticleSystemTypeClass::Array.Count == 1
		&& ParticleSystemTypeClass::Array.Items[0] == system);
	particle->ColorList.CapacityIncrement = 3;
	particle->ColorList.IsInitialized = false;
	particle->ConstructNoInit();
	Check("particle: the colour list empty, initialized, growth 10", particle->ColorList.Count == 0
		&& particle->ColorList.Items == nullptr && particle->ColorList.IsInitialized
		&& particle->ColorList.CapacityIncrement == 10);
}

void TestQuarry()
{
	Check("quarry: 0 N/A", std::strcmp(QuarryToName(0), "N/A") == 0);
	Check("quarry: 4 Infantry", std::strcmp(QuarryToName(4), "Infantry") == 0);
	Check("quarry: 11", std::strcmp(QuarryToName(11), "Tech Buildings Only") == 0);
}

void TestQuaternion()
{
	Quaternion q(1.0f, 1.0f, 1.0f, 1.0f);
	q.Normalize();
	Check("normalize: divided by the squared length 4", Is(q, 0.25f, 0.25f, 0.25f, 0.25f));
	q = Quaternion(2.0f, 0.0f, 0.0f, 0.0f);
	q.Normalize();
	Check("normalize: (2, 0, 0, 0) to (0.5, 0, 0, 0)", Is(q, 0.5f, 0.0f, 0.0f, 0.0f));
	q = Quaternion(0.0f, 0.0f, 0.0f, 0.0f);
	q.Normalize();
	Check("normalize: zero kept", Is(q, 0.0f, 0.0f, 0.0f, 0.0f));
	float const nan = std::numeric_limits<float>::quiet_NaN();
	q = Quaternion(nan, 1.0f, 2.0f, 3.0f);
	q.Normalize();
	Check("normalize: unordered kept", std::isnan(q.X) && q.Y == 1.0f && q.Z == 2.0f && q.W == 3.0f);

	Quaternion const parts(1.0f, 2.0f, 3.0f, 4.0f);
	Check("get: each part", parts.Get(0) == 1.0f && parts.Get(1) == 2.0f && parts.Get(2) == 3.0f
		&& parts.Get(3) == 4.0f);

	Quaternion out;
	Check("conjugate: answers result", Quaternion::Conjugate(&out, &parts) == &out);
	Check("conjugate: (-1, -2, -3, 4)", Is(out, -1.0f, -2.0f, -3.0f, 4.0f));
	Check("inverse: answers result", Quaternion::Inverse(&out, &parts) == &out);
	Check("inverse: (-1, -2, -3, 4)", Is(out, -1.0f, -2.0f, -3.0f, 4.0f));
	out = parts;
	Quaternion::Conjugate(&out, &out);
	Check("conjugate: in place", Is(out, -1.0f, -2.0f, -3.0f, 4.0f));

	// (0, 0, 0, 2) times (0, 0, 0, 1)'s conjugate: (0, 0, 0, 2) over its
	// squared length 4.
	Quaternion const two(0.0f, 0.0f, 0.0f, 2.0f);
	Quaternion const one(0.0f, 0.0f, 0.0f, 1.0f);
	Check("divide: answers result", Quaternion::Divide(&out, &two, &one) == &out);
	Check("divide: (0, 0, 0, 0.5)", Is(out, 0.0f, 0.0f, 0.0f, 0.5f));
	Quaternion const i(1.0f, 0.0f, 0.0f, 0.0f);
	Quaternion::Divide(&out, &i, &one);
	Check("divide: i by 1, i", Is(out, 1.0f, 0.0f, 0.0f, 0.0f));
	// i over i: i times -i is 1.
	Quaternion::Divide(&out, &i, &i);
	Check("divide: i by i, 1", Is(out, 0.0f, 0.0f, 0.0f, 1.0f));

	// The two products' lengths are the same (chopping is even in sign):
	// this is kept.
	q = Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
	Check("nearest: answers this", &q.Nearest(one) == &q);
	Check("nearest: equal lengths keep it", Is(q, 1.0f, 0.0f, 0.0f, 0.0f));
	q = Quaternion(0.5f, -2.0f, 1.0f, 3.0f);
	q.Nearest(Quaternion(1.0f, 2.0f, -1.0f, 0.25f));
	Check("nearest: another kept", Is(q, 0.5f, -2.0f, 1.0f, 3.0f));
	q = Quaternion(nan, 0.0f, 0.0f, 1.0f);
	q.Nearest(one);
	Check("nearest: unordered kept", std::isnan(q.X) && q.W == 1.0f);
}

void TestSyncLog()
{
	auto * const frame = new SyncLogFrame();
	Check("sync record: counts and pointers 0, 128 KB", frame->TechnoCount == 0 && frame->Technos == nullptr
		&& frame->LogicCount == 0 && frame->Logic == nullptr && frame->Buffer == nullptr
		&& frame->BufferSize == 0x20000u);
	bool zeroed = true;
	for (int n = 0; n < 5; ++n) {
		zeroed = zeroed && frame->LayerCounts[n] == 0 && frame->Layers[n] == nullptr;
	}
	Check("sync record: the five layers 0", zeroed);
	frame->Buffer = static_cast<unsigned char *>(::operator new(64));
	delete frame; // the buffer freed with it
	Check("sync log: 256 records of 128 KB", Game::SyncLog[255].BufferSize == 0x20000u
		&& Game::SyncLog[0].Buffer == nullptr);
}

void TestNetQueue()
{
	NetQueue::PlayerTiming timing;
	timing.unknown_00 = 5;
	timing.unknown_04 = 6;
	timing.unknown_08 = 7;
	timing.RoundTrip = 8;
	timing.Response = 9;
	timing.LastTime = 10;
	timing.Construct();
	Check("timing: -1 then five 0", timing.unknown_00 == -1 && timing.unknown_04 == 0 && timing.unknown_08 == 0
		&& timing.RoundTrip == 0 && timing.Response == 0 && timing.LastTime == 0);

	NetQueue::unknown_B04884 = 3;
	NetQueue::unknown_B04888 = 4;
	NetQueue::unknown_B0488C = true;
	NetQueue::unknown_B0488D = true;
	NetQueue::unknown_B04878 = true;
	NetQueue::Reset_Stalls();
	Check("stalls: all cleared", NetQueue::unknown_B04884 == 0 && NetQueue::unknown_B04888 == 0
		&& !NetQueue::unknown_B0488C && !NetQueue::unknown_B0488D && !NetQueue::unknown_B04878);

	// The route on only in an internet game; nothing without a channel.
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	IPXGlobalConnClass * const saved = ipx.GlobalChannel;
	// Only the flag is touched: raw storage stands in for the channel.
	alignas(IPXGlobalConnClass) static unsigned char storage[sizeof(IPXGlobalConnClass)] = {};
	auto * const channel = reinterpret_cast<IPXGlobalConnClass *>(storage);
	ipx.GlobalChannel = channel;
	channel->unknown_C8 = false;
	SessionClass::Instance.GameMode = 3;
	NetQueue::Route_On_Online();
	Check("route on: a LAN game, nothing", !channel->unknown_C8);
	SessionClass::Instance.GameMode = 4;
	NetQueue::Route_On_Online();
	Check("route on: an internet game, the channel's route on", channel->unknown_C8);
	ipx.GlobalChannel = nullptr;
	NetQueue::Route_On_Online(); // no channel: nothing
	ipx.GlobalChannel = saved;
	SessionClass::Instance.GameMode = 0;
}

int Lines = 0;
std::vector<unsigned> ListMessages;
std::vector<std::uintptr_t> ListParams;

std::intptr_t ListAnswer(void *, unsigned message, std::uintptr_t wParam, std::intptr_t)
{
	ListMessages.push_back(message);
	ListParams.push_back(wParam);
	return message == 0x18B ? Lines : 0;
}

void TestScrollList()
{
	auto const saved = Platform::SendMessageHandler;
	Platform::SendMessageHandler = &ListAnswer;
	char list = 0;
	Lines = 51;
	NetQueue::Scroll_List(&list);
	Check("scroll: 51 lines, the first deleted, top 49", ListMessages == std::vector<unsigned>{0x18B, 0x182, 0x197}
		&& ListParams[2] == 49);
	ListMessages.clear();
	ListParams.clear();
	Lines = 50;
	NetQueue::Scroll_List(&list);
	Check("scroll: 50 lines kept, top 49", ListMessages == std::vector<unsigned>{0x18B, 0x197} && ListParams[1] == 49);
	ListMessages.clear();
	ListParams.clear();
	Lines = 0;
	NetQueue::Scroll_List(&list);
	Check("scroll: an empty list, top -1", ListMessages.size() == 2
		&& ListParams[1] == static_cast<std::uintptr_t>(static_cast<std::intptr_t>(-1)));
	Platform::SendMessageHandler = saved;
}

void TestCompare()
{
	// Compare is reached through the sort (qsort with it as comparator).
	IndexClass<ObjectClass *> index;
	int const ids[5] = {9, -0x7FFFFFFF - 1, 5, 9, 0x7FFFFFFF};
	for (int id : ids) {
		index.Add_Index(id, nullptr);
	}
	index.Sort_Table();
	bool ordered = index.IndexCount == 5;
	int const sorted[5] = {-0x7FFFFFFF - 1, 5, 9, 9, 0x7FFFFFFF};
	for (int n = 0; ordered && n < 5; ++n) {
		ordered = index.IndexTable[n].ID == sorted[n];
	}
	Check("compare: sorted by signed id", ordered);
}

} // namespace

int main()
{
	TestEndDialog();
	TestPixelFX();
	TestPreview();
	TestParticleTypes();
	TestQuarry();
	TestQuaternion();
	TestSyncLog();
	TestNetQueue();
	TestScrollList();
	TestCompare();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
