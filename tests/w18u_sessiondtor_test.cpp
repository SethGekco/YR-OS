// SessionClass's destructor (wave 18b, upper range): the strings of the
// vector at +0x2914 are deleted (operator delete) from the front, first to
// last, then the wait texts freed (the runtime's free), then the members'
// own destructors free the vectors' storage. Expected by hand from the
// disassembly: the first two pointers operator delete sees are the two
// strings in their order, the vectors' storage follows, and the texts are
// back with malloc (the next blocks of their size are them again).
// VERIFIES 0x697840
#include "session/sessionclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

// The pointers handed to operator delete while recording (replacing the
// global operator delete is allowed; the memory goes back to malloc's
// pool, where libstdc++'s operator new took it).
namespace {
void * Deleted[64];
int DeletedCount = 0;
bool Recording = false;
} // namespace

void operator delete(void * memory) noexcept
{
	if (Recording && memory != nullptr && DeletedCount < 64) {
		Deleted[DeletedCount++] = memory;
	}
	std::free(memory);
}

void operator delete(void * memory, std::size_t) noexcept
{
	::operator delete(memory);
}

namespace {

int failures = 0;

#ifdef _WIN32
// Whether the runtime's heap walk (_heapwalk) shows `block` in use.
bool In_Use(void const * block)
{
	_HEAPINFO entry{};
	while (::_heapwalk(&entry) == _HEAPOK) {
		if (entry._pentry == block) {
			return entry._useflag == _USEDENTRY;
		}
	}
	return false;
}
#endif

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestTeardown()
{
	SessionClass * const session = new SessionClass();
	char * const first = static_cast<char *>(::operator new(16));
	char * const second = static_cast<char *>(::operator new(24));
	session->InitStrings.AddItem(first);
	session->InitStrings.AddItem(second);
	// The texts in a size class nothing else here uses.
	constexpr std::size_t TextBytes = 200;
	WideChar * texts[3];
	for (WideChar *& text : texts) {
		text = static_cast<WideChar *>(std::malloc(TextBytes));
		text[0] = 0;
		session->WaitTexts.AddItem(text);
	}
	bool const filled = session->InitStrings.Count == 2 && session->WaitTexts.Count == 3;
	void * const stringStorage = session->InitStrings.Items;
	void * const textStorage = session->WaitTexts.Items;

#ifdef _WIN32
	bool textsInUse = true;
	for (WideChar * text : texts) {
		textsInUse = textsInUse && In_Use(text);
	}
#endif
	DeletedCount = 0;
	Recording = true;
	delete session;
	Recording = false;

	Check("the session was filled", filled);
	Check("the strings deleted first, front to back", DeletedCount >= 2 && Deleted[0] == first
		&& Deleted[1] == second);
	bool stringsGone = false;
	bool textsGone = false;
	for (int i = 2; i < DeletedCount; ++i) {
		stringsGone = stringsGone || Deleted[i] == stringStorage;
		textsGone = textsGone || Deleted[i] == textStorage;
	}
	Check("the two vectors' storage freed after them", stringsGone && textsGone);
#ifdef _WIN32
	// Windows' heap hands freed blocks out again in no such order: its
	// walk shows the three texts in use before and free after.
	int found = 0;
	for (WideChar * text : texts) {
		found += In_Use(text) ? 0 : 1;
	}
	Check("the texts in use before", textsInUse);
	Check("the texts freed", found == 3);
#else
	// The texts went back with free: glibc hands a freed block of the same
	// size out again first (its per-thread cache), so the next three
	// blocks of that size are the three texts.
	void * again[3];
	for (void *& block : again) {
		block = std::malloc(TextBytes);
	}
	int found = 0;
	for (void * block : again) {
		for (WideChar * text : texts) {
			found += block == text ? 1 : 0;
		}
	}
	Check("the texts freed", found == 3);
	for (void * block : again) {
		std::free(block);
	}
#endif
}

void TestEmpty()
{
	// Nothing in the lists: none of their storage is deleted; the only
	// block operator delete sees is the session itself.
	SessionClass * const session = new SessionClass();
	void * const block = session;
	DeletedCount = 0;
	Recording = true;
	delete session;
	Recording = false;
	Check("empty: nothing of the lists deleted", DeletedCount == 1 && Deleted[0] == block);
}

} // namespace

int main()
{
	TestTeardown();
	TestEmpty();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
