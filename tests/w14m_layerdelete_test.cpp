// VERIFIES 0x4AEB50 (LayerClass::~LayerClass, deleting)
// VERIFIES 0x40CC20 (LogicClass::~LogicClass, deleting)
//
// Wave 14b, middle range: the two layers' deleting destructors, slot 0,
// called through the vector base as the game's `delete` does. Expected
// values by hand from the disassembly: the vector's own block is freed when
// the layer owns it (IsAllocated), then the object; a block the layer does
// not own is left alone. The test replaces the global operator new and
// delete to see which blocks are freed, in which order.
#include "layer/layerclass.h"
#include "layer/logicclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>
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

// The blocks freed while `watching` is set, in order (a fixed array: the
// record itself must not allocate).
bool watching = false;
void * freed[16];
int freedCount = 0;

void Note(void * block)
{
	if (watching && block != nullptr && freedCount < 16) {
		freed[freedCount++] = block;
	}
}

ObjectClass * Fake(int n)
{
	return reinterpret_cast<ObjectClass *>(static_cast<unsigned long>(0x1000 * n));
}

template<class Layer>
void TestOwned(char const * what)
{
	Layer * const layer = new Layer;
	layer->AddItem(Fake(1));
	layer->AddItem(Fake(2));
	ObjectClass ** const items = layer->Items;
	VectorClass<ObjectClass *> * const base = layer;
	freedCount = 0;
	watching = true;
	delete base; // slot 0
	watching = false;
	char text[96];
	std::snprintf(text, sizeof text, "%s: its block, then itself", what);
	Check(text, items != nullptr && freedCount == 2 && freed[0] == items && freed[1] == static_cast<void *>(layer));
}

template<class Layer>
void TestBorrowed(char const * what)
{
	ObjectClass * storage[4] = {Fake(3), Fake(4), nullptr, nullptr};
	Layer * const layer = new Layer;
	layer->Items = storage;
	layer->Capacity = 4;
	layer->Count = 2;
	layer->IsAllocated = false;
	VectorClass<ObjectClass *> * const base = layer;
	freedCount = 0;
	watching = true;
	delete base;
	watching = false;
	char text[96];
	std::snprintf(text, sizeof text, "%s: a block not its own stays", what);
	Check(text, freedCount == 1 && freed[0] == static_cast<void *>(layer) && storage[0] == Fake(3)
		&& storage[1] == Fake(4));
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	Note(block);
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	Note(block);
	std::free(block);
}

int main()
{
	TestOwned<LayerClass>("layer");
	TestOwned<LogicClass>("logic");
	TestBorrowed<LayerClass>("layer");
	TestBorrowed<LogicClass>("logic");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
