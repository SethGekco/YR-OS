// VERIFIES 0x5B4430 (MixFileClass::Offset), VERIFIES 0x5B3FF0
// (MixFileClass::CacheInsert), VERIFIES 0x5B4080 (MixFileClass::CacheFree),
// VERIFIES 0x5B4310 (MixFileClass::DestroyCache), VERIFIES 0x5B43E0 and
// VERIFIES 0x5B43F0 (the two stubs). A synthetic pair of archives is built
// in memory; the directory ids are the game's CRC of the upper-cased names
// (runtime/crc.h), sorted by hand.
#include "mix/mixfileclass.h"

#include "runtime/crc.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Id(char const * upperName)
{
	CRCEngine crc;
	return static_cast<int>(crc(upperName, static_cast<int>(std::strlen(upperName))));
}

} // namespace

int main()
{
	// Archive one is held in memory, archive two is not.
	char body1[64] = "0123456789abcdefghijklmnopqrstuvwxyz";
	MixHeaderData headers1[3] = {
		{Id("RULESMD.INI"), 4, 10},
		{Id("ARTMD.INI"), 20, 5},
		{Id("CAMEO.MIX"), 0, 36},
	};
	std::sort(headers1, headers1 + 3, [](MixHeaderData const & l, MixHeaderData const & r) { return l.ID < r.ID; });
	MixFileClass one;
	one.FileName = "ONE.MIX";
	one.CountFiles = 3;
	one.Headers = headers1;
	one.Buffer = body1;
	one.FileStartOffset = 100;

	MixHeaderData headers2[2] = {
		{Id("ARTMD.INI"), 7, 99},   // shadowed by archive one
		{Id("SOUND.INI"), 300, 11},
	};
	std::sort(headers2, headers2 + 2, [](MixHeaderData const & l, MixHeaderData const & r) { return l.ID < r.ID; });
	MixFileClass two;
	two.FileName = "TWO.MIX";
	two.CountFiles = 2;
	two.Headers = headers2;
	two.Buffer = nullptr;
	two.FileStartOffset = 1000;

	MixFileClass::MIXes.AddTail(&one);
	MixFileClass::MIXes.AddTail(&two);

	void * data = reinterpret_cast<void *>(1);
	MixFileClass * mix = nullptr;
	int offset = -1;
	int length = -1;
	Check("found in memory", MixFileClass::Offset("rulesmd.ini", &data, &mix, &offset, &length));
	Check("archive", mix == &one);
	Check("length", length == 10);
	Check("offset stays relative when in memory", offset == 4);
	Check("data points into the body", data == body1 + 4);

	// Case does not matter; the first archive in the list wins.
	Check("shadowed member", MixFileClass::Offset("ArtMD.ini", &data, &mix, &offset, &length) && mix == &one && length == 5);

	// Not in memory: null data, offset made absolute.
	Check("found on disk", MixFileClass::Offset("SOUND.INI", &data, &mix, &offset, &length));
	Check("disk archive", mix == &two);
	Check("disk data is null", data == nullptr);
	Check("disk offset is absolute", offset == 1300);
	Check("disk length", length == 11);

	// Any output pointer may be null.
	Check("no outputs", MixFileClass::Offset("cameo.mix", nullptr, nullptr, nullptr, nullptr));
	Check("missing", !MixFileClass::Offset("nothere.shp", &data, &mix, &offset, &length));
	Check("null name", !MixFileClass::Offset(nullptr, &data, &mix, &offset, &length));

	// An empty list finds nothing.
	one.Unlink();
	two.Unlink();
	// The destructor (0x5B4630) frees the name, the directory and an
	// allocated body: these are the test's own.
	one.FileName = two.FileName = nullptr;
	one.Headers = two.Headers = nullptr;
	one.Buffer = two.Buffer = nullptr;
	Check("empty list", !MixFileClass::Offset("RULESMD.INI", &data, &mix, &offset, &length));

	// The cache tree: equal or smaller ids go left.
	using Node = MixFileClass::CacheNode;
	Node * root = static_cast<Node *>(::operator new(sizeof(Node)));
	root->Left = root->Right = nullptr;
	root->ID = 50;
	root->Data = nullptr;
	Node * low = static_cast<Node *>(::operator new(sizeof(Node)));
	low->ID = 20;
	low->Data = nullptr;
	Node * same = static_cast<Node *>(::operator new(sizeof(Node)));
	same->ID = 50;
	same->Data = nullptr;
	Node * high = static_cast<Node *>(::operator new(sizeof(Node)));
	high->ID = 70;
	high->Data = nullptr;
	Node * lower = static_cast<Node *>(::operator new(sizeof(Node)));
	lower->ID = 10;
	lower->Data = nullptr;
	MixFileClass::CacheInsert(low, &root);
	MixFileClass::CacheInsert(same, &root);
	MixFileClass::CacheInsert(high, &root);
	MixFileClass::CacheInsert(lower, &root);
	Check("insert left", root->Left == low);
	Check("insert right", root->Right == high);
	Check("equal id goes left of the root, right of the smaller", low->Right == same);
	Check("smaller still goes left", low->Left == lower);
	Check("new node has no branches", lower->Left == nullptr && lower->Right == nullptr && same->Left == nullptr);

	// Inserting into an empty tree.
	Node * alone = static_cast<Node *>(::operator new(sizeof(Node)));
	alone->ID = 1;
	alone->Data = nullptr;
	alone->Left = alone;
	Node * emptyRoot = nullptr;
	MixFileClass::CacheInsert(alone, &emptyRoot);
	Check("insert into empty tree", emptyRoot == alone && alone->Left == nullptr);
	MixFileClass::CacheFree(alone);

	MixFileClass::CacheRoot = root;
	MixFileClass::DestroyCache();
	Check("destroy clears the root", MixFileClass::CacheRoot == nullptr);
	MixFileClass::DestroyCache();

	Check("stub 5B43E0", MixFileClass::Stub_5B43E0());
	Check("stub 5B43F0", MixFileClass::Stub_5B43F0(0));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
