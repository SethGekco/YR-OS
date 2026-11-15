// Two small functions of the wave 17a frontier pass: the disc the game
// wants (CDDriveManagerClass::SetRequiredCD) and VectorClass<char *>'s
// constructor (the template's (int, T *) body, claimed in
// runtime/vectorclass.cpp). Expected values by hand from the disassembly:
// without CDs -2 whatever is asked, else a negative number as given and any
// other 2; the vector takes the given storage, or allocates capacity * 4
// bytes and owns them, or for capacity 0 has none.
// VERIFIES 0x4790B0
// VERIFIES 0x5AD6F0
#include "cddrive/cddrivemanagerclass.h"
#include "game/globals.h"
#include "pending/seams_media.h"
#include "runtime/vectorclass.h"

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

int After(int cd)
{
	Game::RequiredCD = 1234;
	CDDriveManagerClass::SetRequiredCD(cd);
	return Game::RequiredCD;
}

} // namespace

int main()
{
	int const savedCD = Game::RequiredCD;
	bool const savedNoCD = Seam::Media_NoCD;

	Seam::Media_NoCD = false;
	Check("disc 0: 2", After(0) == 2);
	Check("disc 1: 2", After(1) == 2);
	Check("disc 2: 2", After(2) == 2);
	Check("disc 9: 2", After(9) == 2);
	Check("-1 kept", After(-1) == -1);
	Check("-7 kept", After(-7) == -7);

	Seam::Media_NoCD = true;
	Check("no CDs: -2 for a disc", After(2) == -2);
	Check("no CDs: -2 for none", After(-1) == -2);

	Seam::Media_NoCD = savedNoCD;
	Game::RequiredCD = savedCD;

	{
		VectorClass<char *> none(0, nullptr);
		Check("vector 0: no storage", none.Items == nullptr && none.Capacity == 0 && none.IsInitialized
			&& !none.IsAllocated);
		char * given[3] = {};
		VectorClass<char *> lent(3, given);
		Check("vector 3 with storage: the storage, not owned", lent.Items == given && lent.Capacity == 3
			&& lent.IsInitialized && !lent.IsAllocated);
		VectorClass<char *> made(4, nullptr);
		Check("vector 4: its own storage", made.Items != nullptr && made.Capacity == 4 && made.IsInitialized
			&& made.IsAllocated);
		VectorClass<char *> ignored(0, given);
		Check("vector 0 with storage: none taken", ignored.Items == nullptr && !ignored.IsAllocated);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
