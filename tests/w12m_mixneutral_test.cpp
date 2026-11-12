// MixFileClass: the destructor, the unlink and the two neutral archives
// the movie code closes and opens again (wave 12b, middle range).
// VERIFIES 0x5B4630 (MixFileClass::~MixFileClass)
// VERIFIES 0x5B4590 (Node<MixFileClass>::Unlink)
// VERIFIES 0x534DE0 (MixFileClass::ReleaseNeutral (?))
// VERIFIES 0x534E50 (MixFileClass::LoadNeutral (?))
//
// Expected values by hand from the disassembly. The archive constructor
// (0x5B3C20) is a pending seam: its handler records the name and the key,
// names the archive (a _strdup copy, as the original) and links it into
// MIXes.
#include "mix/mixfileclass.h"
#include "runtime/pending.h"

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

int Listed()
{
	int count = 0;
	for (GenericNode * node = MixFileClass::MIXes.First(); IsLinked(node); node = node->Next()) {
		++count;
	}
	return count;
}

void TestDestructor()
{
	MixFileClass * const archive = new MixFileClass;
	archive->FileName = strdup("OWNED.MIX");
	archive->Headers = static_cast<MixHeaderData *>(::operator new(3 * sizeof(MixHeaderData)));
	archive->Buffer = ::operator new(64);
	archive->BufferAllocated = true;
	MixFileClass * const other = new MixFileClass;
	MixFileClass::MIXes.AddTail(archive);
	MixFileClass::MIXes.AddTail(other);
	Check("dtor: two listed", Listed() == 2);
	// Everything freed (a sanitizer or the heap would object otherwise);
	// the archive leaves the list.
	delete archive;
	Check("dtor: the archive leaves the list", Listed() == 1 && MixFileClass::MIXes.First() == other);

	// A body the archive did not allocate is not freed.
	char body[16] = {};
	MixFileClass borrowed;
	borrowed.Buffer = body;
	borrowed.BufferAllocated = false;
	MixFileClass::MIXes.AddTail(&borrowed);
	{
		// 0x5B4590: the unlink, twice is harmless.
		borrowed.Unlink();
		Check("unlink: out of the list, links cleared", Listed() == 1 && borrowed.NextNode == nullptr
			&& borrowed.PrevNode == nullptr);
		borrowed.Unlink();
		Check("unlink: again, nothing", Listed() == 1);
	}
	delete other;
	Check("dtor: the list empty", Listed() == 0);
}

struct Opened
{
	MixFileClass * Archive;
	std::string Name;
	void const * Key;
};

void TestNeutral()
{
	// Release: NEUTRAL.MIX first, then NTRLMD.MIX.
	MixFileClass::Neutral = new MixFileClass;
	MixFileClass::NeutralMD = new MixFileClass;
	MixFileClass::MIXes.AddTail(MixFileClass::Neutral);
	MixFileClass::MIXes.AddTail(MixFileClass::NeutralMD);
	Check("release: answers true", MixFileClass::ReleaseNeutral());
	Check("release: both closed", MixFileClass::Neutral == nullptr && MixFileClass::NeutralMD == nullptr && Listed() == 0);
	Check("release: none open, still true", MixFileClass::ReleaseNeutral());

	std::vector<Opened> opened;
	Pending::Handler open(0x5B3C20, [&opened](MixFileClass * self, char const * name, void const * key) {
		opened.push_back(Opened{self, name, key});
		self->FileName = strdup(name);
		MixFileClass::MIXes.AddTail(self);
	});
	// Load: the old ones go, NTRLMD.MIX then NEUTRAL.MIX are opened with
	// the public key.
	MixFileClass::NeutralMD = new MixFileClass;
	MixFileClass::MIXes.AddTail(MixFileClass::NeutralMD);
	Check("load: answers true", MixFileClass::LoadNeutral());
	Check("load: two opened in order, with the key", opened.size() == 2 && opened[0].Name == "NTRLMD.MIX"
		&& opened[1].Name == "NEUTRAL.MIX" && opened[0].Key == MixFileClass::ArchiveKey
		&& opened[1].Key == MixFileClass::ArchiveKey);
	Check("load: the pointers", MixFileClass::NeutralMD == opened[0].Archive && MixFileClass::Neutral == opened[1].Archive);
	Check("load: the old archive closed", Listed() == 2 && MixFileClass::MIXes.First() == opened[0].Archive);
	// Loaded again: both closed first, two new ones.
	Check("load again", MixFileClass::LoadNeutral() && opened.size() == 4 && Listed() == 2
		&& MixFileClass::NeutralMD == opened[2].Archive);
	MixFileClass::ReleaseNeutral();
	Check("released at the end", Listed() == 0);
}

} // namespace

int main()
{
	TestDestructor();
	TestNeutral();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
