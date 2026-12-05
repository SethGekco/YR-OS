// The upper range's dictionary and counted array exit routines (batch
// D01 of wave 26): the Dictionary destructor (inline in each), the
// CountedArray destructor and PCX's destructor, each run on a filled object
// built in storage of its own, then the globals left filled for the real
// routines at exit.
// VERIFIES 0x600750
// VERIFIES 0x600920
// VERIFIES 0x600AF0
// VERIFIES 0x612910
// VERIFIES 0x612930
// VERIFIES 0x600550
// VERIFIES 0x6B9530
//
// Expected values by hand from the disassembly. The program's operator new
// and delete are replaced to count the blocks alive (as w12u_rulesdtor_test
// does): each destructor must free every block its object owns.
#include "graphics/surface.h"
#include "runtime/dictionary.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <type_traits>

namespace {

long blocksAlive = 0;
int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

using OwnerDraw::CountedArray;
using OwnerDraw::MessageKey;
using OwnerDraw::WindowProcDict;
using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
using GuardDict = Dictionary<MessageKey, bool>;

// Each exit routine destroys an object whose type has a destructor.
static_assert(!std::is_trivially_destructible_v<WindowProcDict>);
static_assert(!std::is_trivially_destructible_v<DialogDict>);
static_assert(!std::is_trivially_destructible_v<GuardDict>);
static_assert(!std::is_trivially_destructible_v<CountedArray<void *>>);
static_assert(!std::is_trivially_destructible_v<PCX>);

alignas(16) char Windows[512];

void * Window(int index)
{
	return &Windows[index];
}

int surfacesDeleted = 0;

// A picture whose deletion is counted.
struct CountedSurface final : BSurface
{
	CountedSurface() : BSurface(2, 2) {}
	~CountedSurface() override { ++surfacesDeleted; }
};

// ---- 0x600750 and 0x600920: the window procedure dictionaries.

void TestWindowProcs()
{
	alignas(WindowProcDict) unsigned char storage[sizeof(WindowProcDict)];
	long const before = blocksAlive;
	WindowProcDict * const procs = ::new (storage) WindowProcDict(0x80, &OwnerDraw::HashWindow);
	// 200 nodes: grown once at 103 (103 / 128 reaches 0.8), 200 / 256 is
	// below it.
	for (int i = 0; i < 200; ++i) {
		procs->Insert(Window(i), static_cast<std::uintptr_t>(0x600000 + i));
	}
	Check("procs: filled, 256 buckets", procs->Count == 200 && procs->TableSize == 256 && blocksAlive == before + 201);
	std::destroy_at(procs);
	Check("procs: every block freed", blocksAlive == before);
	Check("procs: Count 0, halved back to MinTableSize", procs->Count == 0 && procs->TableSize == 0x80
		&& procs->TableBits == 7);

	// KeepSize: emptied and freed, the size kept.
	::new (storage) WindowProcDict(0x80, &OwnerDraw::HashWindow);
	for (int i = 0; i < 110; ++i) {
		procs->Insert(Window(i), 1);
	}
	procs->KeepSize = true;
	std::destroy_at(procs);
	Check("procs KeepSize: every block freed", blocksAlive == before);
	Check("procs KeepSize: not halved", procs->Count == 0 && procs->TableSize == 256 && procs->TableBits == 8);

	// A lower MinTableSize: halved down to it, the last table freed.
	::new (storage) WindowProcDict(0x80, &OwnerDraw::HashWindow);
	procs->Insert(Window(1), 1);
	procs->Insert(Window(2), 2);
	procs->MinTableSize = 4;
	std::destroy_at(procs);
	Check("procs MinTableSize 4: every block freed", blocksAlive == before);
	Check("procs MinTableSize 4: halved to 4", procs->TableSize == 4 && procs->TableBits == 2);

	// No table (every field zero): nothing read, nothing freed.
	::new (storage) WindowProcDict();
	std::destroy_at(procs);
	Check("procs: an empty dictionary frees nothing", blocksAlive == before && procs->Table == nullptr);
}

// ---- 0x600AF0: the dialogs' dictionary, the element's destructor inline.

void TestDialogs()
{
	alignas(DialogDict) unsigned char storage[sizeof(DialogDict)];
	long const before = blocksAlive;
	DialogDict * const dialogs = ::new (storage) DialogDict(0x80, &OwnerDraw::HashWindow);
	{
		WideChar first[] = u"first";
		WideChar second[] = u"second";
		OwnerDrawDialogElement::ListNode tail{nullptr, 2, second, 0};
		OwnerDrawDialogElement::ListNode head{&tail, 1, first, 0};
		OwnerDrawDialogElement element;
		element.SetTextBuffer(u"Caption");
		element.CopyList(&head);
		for (int i = 0; i < 5; ++i) {
			element.DialogID = 0x100 + i;
			dialogs->Insert(Window(i * 16), element);
		}
	}
	Check("dialogs: five, each with its text, list and edit text", dialogs->Count == 5
		&& dialogs->Find(Window(64)) != nullptr && dialogs->Find(Window(64))->TextBuffer != nullptr
		&& dialogs->Find(Window(64))->List != nullptr && dialogs->Find(Window(64))->List->Next != nullptr
		&& dialogs->Find(Window(64))->NewEditText != nullptr);
	std::destroy_at(dialogs);
	Check("dialogs: every node, text, list node, edit text and the table freed", blocksAlive == before);
	Check("dialogs: Count 0, 128 buckets", dialogs->Count == 0 && dialogs->TableSize == 0x80);
}

// ---- 0x612910: DefaultHandler's window stack.

void TestStack()
{
	alignas(CountedArray<void *>) unsigned char storage[sizeof(CountedArray<void *>)];
	long const before = blocksAlive;
	auto * const stack = ::new (storage) CountedArray<void *>{0, 0, nullptr};
	stack->Grow();
	stack->Items[0] = Window(1);
	stack->Items[1] = Window(2);
	stack->Count = 2;
	void * const items = stack->Items;
	std::destroy_at(stack);
	Check("stack: the block freed", blocksAlive == before);
	Check("stack: Count 0, Capacity and Items left", stack->Count == 0 && stack->Capacity == 10 && stack->Items == items);

	::new (storage) CountedArray<void *>{0, 0, nullptr};
	std::destroy_at(stack);
	Check("stack: no block, nothing freed", blocksAlive == before && stack->Count == 0);
}

// ---- 0x612930: DefaultHandler's message table.

void TestGuard()
{
	alignas(GuardDict) unsigned char storage[sizeof(GuardDict)];
	long const before = blocksAlive;
	GuardDict * const guard = ::new (storage) GuardDict(0x80, &OwnerDraw::Hash_Message_Key);
	for (unsigned message = 0x200; message < 0x20A; ++message) {
		guard->Insert(MessageKey{message, Window(3)}, true);
	}
	Check("guard: ten", guard->Count == 10 && guard->TableSize == 0x80);
	guard->MinTableSize = 1;
	std::destroy_at(guard);
	Check("guard: every block freed", blocksAlive == before);
	Check("guard: halved down to one bucket", guard->Count == 0 && guard->TableSize == 1 && guard->TableBits == 0);
}

// ---- 0x600550, 0x6B9530: PCX's destructor.

void AddPicture(PCX & pcx, int index)
{
	char name[16];
	std::snprintf(name, sizeof(name), "p%d.pcx", index);
	PCX::Entry entry;
	entry.Surface = new CountedSurface;
	pcx.Pictures.Insert(Wstring(name), entry);
}

void TestPCX()
{
	alignas(PCX) unsigned char storage[sizeof(PCX)];
	long const before = blocksAlive;
	PCX * const pcx = ::new (storage) PCX();
	// 110 pictures: 256 buckets. Taken out one at a time, the table is
	// halved when the load before a removal is at most 0.2 ((52 - 1) / 256)
	// and stays at MinTableSize 128 after that.
	surfacesDeleted = 0;
	for (int i = 0; i < 110; ++i) {
		AddPicture(*pcx, i);
	}
	Check("pcx: 110 pictures in 256 buckets", pcx->Pictures.Count == 110 && pcx->Pictures.TableSize == 256);
	std::destroy_at(pcx);
	Check("pcx: every surface deleted", surfacesDeleted == 110);
	Check("pcx: every block freed", blocksAlive == before);
	Check("pcx: Count 0, halved to 128", pcx->Pictures.Count == 0 && pcx->Pictures.TableSize == 0x80
		&& pcx->Pictures.TableBits == 7);

	// KeepSize: no halving in the loop or after it.
	::new (storage) PCX();
	surfacesDeleted = 0;
	for (int i = 0; i < 110; ++i) {
		AddPicture(*pcx, i);
	}
	pcx->Pictures.KeepSize = true;
	std::destroy_at(pcx);
	Check("pcx KeepSize: every surface deleted, every block freed", surfacesDeleted == 110 && blocksAlive == before);
	Check("pcx KeepSize: 256 kept", pcx->Pictures.TableSize == 256);

	// MinTableSize 1, four pictures: each removal halves (loads 3/128,
	// 2/64, 1/32, 0/16), then the dictionary's destructor halves 8 down
	// to 1.
	::new (storage) PCX();
	surfacesDeleted = 0;
	for (int i = 0; i < 4; ++i) {
		AddPicture(*pcx, i);
	}
	pcx->Pictures.MinTableSize = 1;
	std::destroy_at(pcx);
	Check("pcx MinTableSize 1: every surface deleted, every block freed", surfacesDeleted == 4 && blocksAlive == before);
	Check("pcx MinTableSize 1: one bucket", pcx->Pictures.TableSize == 1 && pcx->Pictures.TableBits == 0);

	// An entry without a surface: nothing deleted for it.
	::new (storage) PCX();
	surfacesDeleted = 0;
	pcx->Pictures.Insert(Wstring("none.pcx"), PCX::Entry{});
	AddPicture(*pcx, 7);
	std::destroy_at(pcx);
	Check("pcx: a null surface skipped", surfacesDeleted == 1 && blocksAlive == before);
}

} // namespace

int main()
{
	TestWindowProcs();
	TestDialogs();
	TestStack();
	TestGuard();
	TestPCX();

	// The globals left filled: the exit routines run on them at exit.
	OwnerDraw::DialogProcs.Insert(Window(1), 0x600001);
	OwnerDraw::SubclassProcs.Insert(Window(2), 0x600002);
	{
		OwnerDrawDialogElement element;
		element.SetTextBuffer(u"Exit");
		OwnerDraw::Dialogs.Insert(Window(3), element);
	}
	AddPicture(PCX::Instance, 1);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26d01_exitroutines: all checks passed\n");
	return 0;
}
