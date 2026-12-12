// Two copies of IndexClass's members (wave 22a foundation): the voxel
// shadow cache's Increase_Table_Size (0x710750) and sorted search
// (0x710890), the template's bodies (run here on IndexClass<int>); and
// InfantryTypeClass's no-init constructor (0x523980): TechnoTypeClass's
// (0x711840) and nothing of its own (the lists keep what they hold).
// Expected values by hand from the disassembly.
// VERIFIES 0x710750
// VERIFIES 0x710890
// VERIFIES 0x523980
#include "infantrytype/infantrytypeclass.h"
#include "runtime/indexclass.h"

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

void TestIndex()
{
	IndexClass<int> index;
	// The first growth is 10, the next by the size (Add_Index); then a
	// direct growth by 5.
	for (int id = 0; id < 12; ++id) {
		index.Add_Index(id * 3, id * 100);
	}
	Check("grown twice", index.Count() == 12 && index.IndexSize == 20);
	Check("grow by 5", index.Increase_Table_Size(5) && index.IndexSize == 25 && index.Count() == 12
		&& index.Archive == nullptr);
	Check("grow by -1: false", !index.Increase_Table_Size(-1) && index.IndexSize == 25);
	Check("grow by 0", index.Increase_Table_Size(0) && index.IndexSize == 25);
	// The sorted search: present ids found, absent ones not.
	Check("found 9", index.Is_Present(9) && index[9] == 300);
	Check("found 33", index.Is_Present(33) && index[33] == 1100);
	Check("found 0", index.Is_Present(0) && index[0] == 0);
	Check("not 10, not -3, not 34", !index.Is_Present(10) && !index.Is_Present(-3) && !index.Is_Present(34));
}

void TestNoInit()
{
	InfantryTypeClass & type = *new InfantryTypeClass();
	type.CameoFile[0] = 'X';
	type.AltCameoFile[0] = 'Y';
	type.TurretAnimData.unknown_10 = true;
	type.VoiceComment.AddItem(7);
	type.ConstructNoInit();
	Check("no-init: TechnoTypeClass's", type.CameoFile[0] == '\0' && type.AltCameoFile[0] == '\0'
		&& !type.TurretAnimData.unknown_10);
	Check("no-init: the lists kept", type.VoiceComment.Count == 1 && type.VoiceComment.Items[0] == 7);
}

} // namespace

int main()
{
	TestIndex();
	TestNoInit();
	if (failures == 0) {
		std::printf("w22a indexnoinit: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
