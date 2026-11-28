// Wave 23b (middle range): helpers the executable holds out of line and
// also inline in their callers (nothing calls the out-of-line copies).
// NetShare::ShowAcceptMarks (0x5EA2A0): each of the eight rows' accept
// controls (0x6D2 to 0x6D9, asked for in order) shows wolhost.pcx for a
// player's node named Game::NetworkText, wolacpt.pcx for a computer row or
// a node marked 1 at +0x77 (a placeholder's mark too), else no picture;
// the host's name wins over the mark, a placeholder's name is not
// compared; an empty row (null node) has its mark read through null in
// the executable (with FIX NetShareRowSettledNull it shows none).
// LoadOptionsClass::ClearEntries (0x559670): the entries deleted in order,
// then the list emptied; an empty list frees nothing.
// ObjectClass::ClearLineTrail (0x5F3D90): with a trail, its owner (any
// object) and the trail unlinked and LineTrailer cleared; the trail is not
// freed and stays listed; without a trail nothing happens.
// Game::Load_Recording_Values (0x531960): seven reads through the file's
// slot 9, in order: Unsorted::TechLevel 4, Seed 4, the scenario's
// TechLevel 4 and FileName 0x104, Unknown_A8EC90 4, EventClass::
// SpecialFlags 4, GameOptionsClass::Instance 0xB8; true. The file is a
// CCFileClass whose ReadBytes fills each read with its number (the name
// read with "REC.MAP").
// MixFileClass::~MixFileClass, the destructor proper (0x5B3F50): the body
// deleted (the archive's own) before the directory, the archive out of
// MIXes with its neighbours joined; a borrowed body is not deleted.
// MixFileClass::FreeBody (0x5B4400): an own body deleted; Buffer null and
// BufferAllocated cleared in every case (also with no body).
// Expected values by hand from the disassembly. The dialog's controls are
// stand-ins: GetDlgItem answers 0x10000 + the id; the deletes are seen
// through this test's operator delete.
// VERIFIES 0x5EA2A0
// VERIFIES 0x559670
// VERIFIES 0x5F3D90
// VERIFIES 0x531960
// VERIFIES 0x5B3F50
// VERIFIES 0x5B4400
#include "fakes.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/init.h"
#include "mix/mixfileclass.h"
#include "scenario/scenarioclass.h"
#include "wol/options.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "linetrail/linetrail.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/fileentryclass.h"
#include "ui/loadoptionsclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>
#include <vector>

namespace {

bool Recording = false;
std::vector<void *> * Freed = nullptr;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}
void * operator new[](std::size_t size) { return ::operator new(size); }
void * operator new(std::size_t size, std::nothrow_t const &) noexcept { return std::malloc(size == 0 ? 1 : size); }
void * operator new[](std::size_t size, std::nothrow_t const &) noexcept { return std::malloc(size == 0 ? 1 : size); }
void operator delete(void * pointer) noexcept
{
	if (Recording && pointer != nullptr && Freed != nullptr) {
		Recording = false; // the vector's own growth is not recorded
		Freed->push_back(pointer);
		Recording = true;
	}
	std::free(pointer);
}
void operator delete[](void * pointer) noexcept { ::operator delete(pointer); }
void operator delete(void * pointer, std::size_t) noexcept { ::operator delete(pointer); }
void operator delete[](void * pointer, std::size_t) noexcept { ::operator delete(pointer); }

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++Failures;
	}
}

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x4242));
std::vector<int> Asked;
bool OtherDialog = false;

void Name(NodeNameType & node, char16_t const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = static_cast<WideChar>(name[i]);
	}
	node.Name[i] = 0;
}

void TestAcceptMarks()
{
	NodeNameType openSlot{}, closedSlot{}, easySlot{}, normalSlot{}, hardSlot{}, waitingSlot{}, observerSlot{};
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	Name(openSlot, u"Host"); // a placeholder named as this computer: not compared
	Name(waitingSlot, u"w");
	waitingSlot.unknown_int_77 = 1; // a placeholder's mark counts
	NodeNameType host{}, guest{}, other{}, marked{};
	Name(host, u"Host");
	Name(guest, u"Guest");
	guest.unknown_int_77 = 1;
	Name(other, u"Other");
	Name(marked, u"Host");
	marked.unknown_int_77 = 1; // the name wins over the mark
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");

	// Row 5 an unmarked player's node without a name (an empty row's null
	// node is read through in the executable; checked with the fix below).
	NodeNameType unmarked{};
	NodeNameType * const rows[8] = {&host, &easySlot, &guest, &other, &openSlot, &unmarked, &marked, &waitingSlot};
	for (int row = 0; row < 8; ++row) {
		SessionClass::Instance.PlayerRowNodes[row] = rows[row];
	}

	std::vector<BSurface *> surfaces;
	BSurface * hostPicture = nullptr;
	BSurface * acceptPicture = nullptr;
	for (char const * name : {"wolhost.pcx", "wolacpt.pcx"}) {
		PCX::Entry entry;
		entry.Surface = new BSurface(2, 2);
		PCX::Instance.Pictures.Insert(Wstring(name), entry);
		surfaces.push_back(entry.Surface);
	}
	hostPicture = surfaces[0];
	acceptPicture = surfaces[1];
	BSurface marker(1, 1);
	for (int row = 0; row < 8; ++row) {
		OwnerDrawDialogElement element{};
		element.ControlImage = &marker;
		OwnerDraw::Dialogs.Insert(WindowOf(0x6D2 + row), element);
	}
	Platform::DialogItemHandler = [](void * dialog, int id) {
		OtherDialog = OtherDialog || dialog != Dialog;
		Asked.push_back(id);
		return WindowOf(id);
	};

	NetShare::ShowAcceptMarks(Dialog);

	Check("accept marks: the eight controls asked for in order, of the dialog",
		Asked == std::vector<int>{0x6D2, 0x6D3, 0x6D4, 0x6D5, 0x6D6, 0x6D7, 0x6D8, 0x6D9} && !OtherDialog);
	Surface * const expected[8] = {hostPicture, acceptPicture, acceptPicture, nullptr, nullptr, nullptr, hostPicture,
		acceptPicture};
	for (int row = 0; row < 8; ++row) {
		OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(WindowOf(0x6D2 + row));
		char what[64];
		std::snprintf(what, sizeof what, "accept marks: row %d's picture", row);
		Check(what, element != nullptr && element->ControlImage == expected[row] && element->StaticDrawMode == 2);
	}
	if constexpr (Fixes::Enabled) {
		SessionClass::Instance.PlayerRowNodes[5] = nullptr;
		OwnerDraw::Dialogs.Find(WindowOf(0x6D7))->ControlImage = &marker;
		NetShare::ShowAcceptMarks(Dialog);
		Check("accept marks: an empty row shows none (fix)", OwnerDraw::Dialogs.Find(WindowOf(0x6D7))->ControlImage == nullptr);
	}

	Platform::DialogItemHandler = nullptr;
	for (int row = 0; row < 8; ++row) {
		OwnerDrawDialogElement element;
		OwnerDraw::Dialogs.Remove(WindowOf(0x6D2 + row), &element);
	}
	for (char const * name : {"wolhost.pcx", "wolacpt.pcx"}) {
		PCX::Entry entry;
		PCX::Instance.Pictures.Remove(Wstring(name), &entry);
	}
	for (BSurface * surface : surfaces) {
		delete surface;
	}
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
	NetShare::OpenSlot = NetShare::ClosedSlot = NetShare::EasyAISlot = nullptr;
	NetShare::NormalAISlot = NetShare::HardAISlot = NetShare::WaitingSlot = nullptr;
	NodeNameType::OpenObserverSlot = nullptr;
}

void TestClearEntries()
{
	std::vector<void *> freed;
	freed.reserve(16);
	LoadOptionsClass options;
	FileEntryClass * const entries[3] = {new FileEntryClass, new FileEntryClass, new FileEntryClass};
	for (FileEntryClass * entry : entries) {
		options.FileEntries.AddItem(entry);
	}
	Check("entries: three listed", options.FileEntries.Count == 3);
	Freed = &freed;
	Recording = true;
	options.ClearEntries();
	Recording = false;
	Check("entries: the three deleted first, in order", freed.size() >= 3 && freed[0] == entries[0]
		&& freed[1] == entries[1] && freed[2] == entries[2]);
	Check("entries: the list emptied", options.FileEntries.Count == 0);

	freed.clear();
	Recording = true;
	options.ClearEntries();
	Recording = false;
	Freed = nullptr;
	Check("entries: an empty list frees nothing", freed.empty() && options.FileEntries.Count == 0);
}

void TestClearLineTrail()
{
	LineTrail::Array.Clear();
	{
		// Its own trail.
		FakeObject object;
		LineTrail trail;
		trail.Owner = &object;
		object.LineTrailer = &trail;
		object.ClearLineTrail();
		Check("trail: own trail unlinked both ways", object.LineTrailer == nullptr && trail.Owner == nullptr);
		Check("trail: still listed", LineTrail::Array.Count == 1 && LineTrail::Array.Items[0] == &trail);
		LineTrail::Array.Clear();
	}
	{
		// A trail another object owns: that owner is the one unlinked.
		FakeObject object;
		FakeObject owner;
		LineTrail trail;
		trail.Owner = &owner;
		owner.LineTrailer = &trail;
		object.LineTrailer = &trail;
		object.ClearLineTrail();
		Check("trail: another owner's trail", owner.LineTrailer == nullptr && trail.Owner == nullptr
			&& object.LineTrailer == nullptr);
		LineTrail::Array.Clear();
	}
	{
		// A trail without an owner.
		FakeObject object;
		LineTrail trail;
		object.LineTrailer = &trail;
		object.ClearLineTrail();
		Check("trail: no owner", object.LineTrailer == nullptr && trail.Owner == nullptr);
		LineTrail::Array.Clear();
	}
	{
		// No trail: nothing.
		FakeObject object;
		object.ClearLineTrail();
		Check("trail: none", object.LineTrailer == nullptr && LineTrail::Array.Count == 0);
	}
}

struct FeedFile : CCFileClass
{
	int ReadBytes(void * buffer, int count) override
	{
		Reads.push_back({buffer, count});
		unsigned char const fill = static_cast<unsigned char>(Reads.size());
		std::memset(buffer, fill, static_cast<std::size_t>(count));
		if (count == 0x104) {
			std::strcpy(static_cast<char *>(buffer), "REC.MAP");
		}
		return count;
	}
	std::vector<std::pair<void *, int>> Reads;
};

void TestRecordingValues()
{
	ScenarioClass & scenario = *new ScenarioClass;
	ScenarioClass::Instance = &scenario;
	unsigned char savedOptions[0xB8];
	std::memcpy(savedOptions, &GameOptionsClass::Instance, sizeof savedOptions);
	int const savedTechLevel = Unsorted::TechLevel;
	int const savedSeed = Unsorted::Seed;

	FeedFile file;
	bool const answer = Game::Load_Recording_Values(file);
	Check("recording: true", answer);
	std::vector<std::pair<void *, int>> const expected = {{&Unsorted::TechLevel, 4}, {&Unsorted::Seed, 4},
		{&scenario.TechLevel, 4}, {scenario.FileName, 0x104}, {&Game::Unknown_A8EC90, 4},
		{&EventClass::SpecialFlags, 4}, {&GameOptionsClass::Instance, 0xB8}};
	Check("recording: the seven reads in order", file.Reads == expected);
	Check("recording: the values", Unsorted::TechLevel == 0x01010101 && Unsorted::Seed == 0x02020202
		&& scenario.TechLevel == 0x03030303 && std::strcmp(scenario.FileName, "REC.MAP") == 0
		&& Game::Unknown_A8EC90 == 0x05050505 && EventClass::SpecialFlags == 0x06060606u);
	unsigned char options[0xB8];
	std::memcpy(options, &GameOptionsClass::Instance, sizeof options);
	bool allSeven = true;
	for (unsigned char byte : options) {
		allSeven = allSeven && byte == 7;
	}
	Check("recording: the options' 0xB8 bytes", allSeven);

	std::memcpy(&GameOptionsClass::Instance, savedOptions, sizeof savedOptions);
	Unsorted::TechLevel = savedTechLevel;
	Unsorted::Seed = savedSeed;
	Game::Unknown_A8EC90 = 0;
	EventClass::SpecialFlags = 0;
	ScenarioClass::Instance = nullptr;
}

void TestMixHelpers()
{
	std::vector<void *> freed;
	freed.reserve(16);
	{
		// The destructor proper, on an archive between two others.
		MixFileClass before;
		MixFileClass after;
		alignas(MixFileClass) unsigned char storage[sizeof(MixFileClass)];
		MixFileClass * const mix = new (storage) MixFileClass;
		char * const name = static_cast<char *>(std::malloc(8));
		std::strcpy(name, "A.MIX");
		void * const body = ::operator new(16);
		MixHeaderData * const headers = static_cast<MixHeaderData *>(::operator new(12));
		mix->FileName = name;
		mix->Buffer = body;
		mix->BufferAllocated = true;
		mix->Headers = headers;
		MixFileClass::MIXes.AddTail(&before);
		MixFileClass::MIXes.AddTail(mix);
		MixFileClass::MIXes.AddTail(&after);
		Freed = &freed;
		Recording = true;
		mix->MixFileClass::~MixFileClass();
		Recording = false;
		Freed = nullptr;
		Check("mix dtor: the body, then the directory", freed == std::vector<void *>{body, headers});
		Check("mix dtor: out of the list, the neighbours joined",
			MixFileClass::MIXes.First() == &before && before.Next() == &after && after.Prev() == &before);

		// A borrowed body stays.
		freed.clear();
		unsigned char borrowed[16];
		MixFileClass * const other = new (storage) MixFileClass;
		other->Buffer = borrowed;
		other->BufferAllocated = false;
		Freed = &freed;
		Recording = true;
		other->MixFileClass::~MixFileClass();
		Recording = false;
		Freed = nullptr;
		Check("mix dtor: a borrowed body is not deleted", freed.empty());
	}
	Check("mix dtor: the list empty again", !IsLinked(MixFileClass::MIXes.FirstLink()));

	// FreeBody.
	MixFileClass mix;
	void * const body = ::operator new(16);
	mix.Buffer = body;
	mix.BufferAllocated = true;
	freed.clear();
	Freed = &freed;
	Recording = true;
	mix.FreeBody();
	Recording = false;
	Check("free body: an own body deleted", freed == std::vector<void *>{body} && mix.Buffer == nullptr
		&& !mix.BufferAllocated);
	unsigned char borrowed[16];
	mix.Buffer = borrowed;
	mix.BufferAllocated = false;
	freed.clear();
	Recording = true;
	mix.FreeBody();
	Recording = false;
	Check("free body: a borrowed body forgotten", freed.empty() && mix.Buffer == nullptr && !mix.BufferAllocated);
	mix.BufferAllocated = true; // no body: the flag still cleared
	Recording = true;
	mix.FreeBody();
	Recording = false;
	Freed = nullptr;
	Check("free body: no body, the flag cleared", freed.empty() && mix.Buffer == nullptr && !mix.BufferAllocated);
}

} // namespace

int main()
{
	TestAcceptMarks();
	TestClearEntries();
	TestClearLineTrail();
	TestRecordingValues();
	TestMixHelpers();
	if (Failures == 0) {
		std::printf("w23m_smallhelpers: all passed\n");
	}
	return Failures == 0 ? 0 : 1;
}
