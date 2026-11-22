// VERIFIES 0x42E410
// VERIFIES 0x54A120
// VERIFIES 0x428E40
// VERIFIES 0x40D8A0
// VERIFIES 0x4F2810
// VERIFIES 0x40E4A0
//
// Wave 23a (foundation): the markers the wave 22b lower report left to
// other owners, on bodies that were already there: the two out-of-line
// copies of RectangleStruct's four-int constructor, ObjectTypeClass's
// GetOwners (every house), MSFont's palette initializer (all black before
// anything loads one) and the deleting copies of INIClass's and
// CCINIClass's destructors (the body, then the object freed: every block
// the INI took is given back). Expected values by hand.
#include "core/basicstructures.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "shell/msfont.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The blocks this program holds (single-threaded here).
long live = 0;

void * Take(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	++live;
	return block;
}

void Give(void * block)
{
	if (block != nullptr) {
		--live;
		std::free(block);
	}
}

} // namespace

void * operator new(std::size_t size) { return Take(size); }
void * operator new[](std::size_t size) { return Take(size); }
void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	live += block != nullptr;
	return block;
}
void * operator new[](std::size_t size, std::nothrow_t const & tag) noexcept { return operator new(size, tag); }
void operator delete(void * block) noexcept { Give(block); }
void operator delete[](void * block) noexcept { Give(block); }
void operator delete(void * block, std::size_t) noexcept { Give(block); }
void operator delete[](void * block, std::size_t) noexcept { Give(block); }
void operator delete(void * block, std::nothrow_t const &) noexcept { Give(block); }
void operator delete[](void * block, std::nothrow_t const &) noexcept { Give(block); }

namespace {

void Fill(INIClass & ini)
{
	ini.WriteString("General", "Name", "Standard");
	ini.WriteString("General", "Side", "Allies");
	ini.WriteInteger("Basic", "Money", 5000, 0);
}

} // namespace

int main()
{
	// The palette's initializer: 256 black entries before anything loads.
	bool black = true;
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&MSFont::Palette);
	for (std::size_t i = 0; i < sizeof(MSFont::Palette); ++i) {
		black = black && bytes[i] == 0;
	}
	Check("MSFont::Palette all black", black && sizeof(MSFont::Palette) == 0x300);

	RectangleStruct const rect(1, -2, 30, 40);
	Check("RectangleStruct(int, int, int, int) in order", rect.X == 1 && rect.Y == -2 && rect.Width == 30
		&& rect.Height == 40);

	// Never deleted: type destructors need the rules.
	auto * const overlay = new OverlayTypeClass;
	Check("ObjectTypeClass::GetOwners every house", overlay->ObjectTypeClass::GetOwners() == 0xFFFFFFFFu);

	// The deleting destructors through the base: everything given back.
	long const before = live;
	INIClass * plain = new INIClass;
	Fill(*plain);
	Check("INIClass: sections taken", live > before + 1 && plain->GetSection("General") != nullptr);
	delete plain;
	Check("INIClass deleting destructor: everything given back", live == before);

	INIClass * rules = new CCINIClass;
	Fill(*rules);
	Check("CCINIClass: sections taken", live > before + 1 && rules->GetSection("Basic") != nullptr);
	delete rules;
	Check("CCINIClass deleting destructor: everything given back", live == before);

	if (failures == 0) {
		std::printf("w23a_markers: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
