// PCX::UnloadFile (0x6BA230; wave 27, batch 20): a cached picture taken
// out. Expected values by hand from the disassembly: nothing while the
// dictionary is empty or the name (compared as given, capitals and all)
// is not there; otherwise the entry copied out, its node unlinked (head or
// later in its chain) and Count one less, the table halved through
// 0x6BAEF0 when the load before the removal, (Count - 1) / TableSize, is
// at most ShrinkThreshold (which halves it only above MinTableSize and
// without KeepSize), and the entry's surface deleted when there is one.
// VERIFIES 0x6BA230
#include "graphics/surface.h"
#include "runtime/wstring.h"
#include "ui/pcx.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int deleted = 0;
void const * lastDeleted = nullptr;

// A surface that says when it is deleted.
class Watched : public BSurface
{
public:
	Watched() : BSurface(2, 2) {}
	~Watched() override
	{
		++deleted;
		lastDeleted = this;
	}
};

void Add(PCX & cache, char const * name, BSurface * surface)
{
	PCX::Entry entry;
	entry.Surface = surface;
	cache.Pictures.Insert(Wstring(name), entry);
}

bool Has(PCX & cache, char const * name)
{
	return cache.Pictures.Find(Wstring(name)) != nullptr;
}

void TestUnload()
{
	// Empty: nothing.
	{
		PCX cache;
		deleted = 0;
		cache.UnloadFile("none.pcx");
		Check("empty: nothing", cache.Pictures.Count == 0 && deleted == 0);
	}

	PCX cache;
	Watched * const first = new Watched;
	Watched * const second = new Watched;
	Add(cache, "first.pcx", first);
	Add(cache, "second.pcx", second);
	Add(cache, "bare.pcx", nullptr);
	unsigned const size = cache.Pictures.TableSize;
	deleted = 0;

	// Not there, or there only in other letters: nothing.
	cache.UnloadFile("third.pcx");
	cache.UnloadFile("FIRST.PCX");
	Check("missing: nothing", cache.Pictures.Count == 3 && deleted == 0 && Has(cache, "first.pcx"));

	// Found: out of the dictionary, its surface deleted, the others kept.
	cache.UnloadFile("first.pcx");
	Check("found: removed", cache.Pictures.Count == 2 && !Has(cache, "first.pcx") && Has(cache, "second.pcx")
		&& Has(cache, "bare.pcx"));
	Check("found: its surface deleted", deleted == 1 && lastDeleted == first);
	// At the minimum size the table is not halved.
	Check("found: the table kept at its minimum", cache.Pictures.TableSize == size);

	// No surface: removed, nothing deleted.
	cache.UnloadFile("bare.pcx");
	Check("bare: removed, nothing deleted", cache.Pictures.Count == 1 && deleted == 1 && Has(cache, "second.pcx"));

	// Above the minimum size and lightly loaded: the table halved.
	cache.Pictures.MinTableSize = static_cast<int>(size / 4);
	Add(cache, "third.pcx", nullptr);
	cache.Pictures.KeepSize = true;
	cache.UnloadFile("third.pcx");
	Check("keep size: not halved", cache.Pictures.TableSize == size && cache.Pictures.Count == 1);
	cache.Pictures.KeepSize = false;
	cache.UnloadFile("second.pcx");
	Check("light: halved", cache.Pictures.TableSize == size / 2 && cache.Pictures.Count == 0);
	Check("light: its surface deleted", deleted == 2 && lastDeleted == second);
}

// Two names in one chain: the later one is unlinked behind the head.
void TestChain()
{
	PCX cache;
	// Fill with names until two share a bucket.
	char names[64][16];
	int a = -1;
	int b = -1;
	for (int i = 0; i < 64 && b < 0; ++i) {
		std::snprintf(names[i], sizeof(names[i]), "p%d.pcx", i);
		unsigned const bucket = cache.Pictures.KeyHash(Wstring(names[i]));
		for (int j = 0; j < i; ++j) {
			if (cache.Pictures.KeyHash(Wstring(names[j])) == bucket) {
				a = j;
				b = i;
				break;
			}
		}
	}
	if (b < 0) {
		Check("chain: two names in one bucket", false);
		return;
	}
	Watched * const head = new Watched;
	Watched * const behind = new Watched;
	Add(cache, names[a], behind); // the later insert is the head
	Add(cache, names[b], head);
	deleted = 0;
	cache.UnloadFile(names[a]);
	Check("chain: the one behind the head removed", cache.Pictures.Count == 1 && !Has(cache, names[a])
		&& Has(cache, names[b]) && deleted == 1 && lastDeleted == behind);
	cache.UnloadFile(names[b]);
	Check("chain: then the head", cache.Pictures.Count == 0 && deleted == 2 && lastDeleted == head);
}

} // namespace

int main()
{
	TestUnload();
	TestChain();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
