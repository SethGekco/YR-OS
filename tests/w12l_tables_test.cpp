// VERIFIES 0x40AFD0
// VERIFIES 0x4E3320
// VERIFIES 0x4E37D0
// VERIFIES 0x4E3830
// VERIFIES 0x4E41D0
// VERIFIES 0x4E4230
// VERIFIES 0x4E4E60
// VERIFIES 0x4E4EC0
// VERIFIES 0x4E5940
// VERIFIES 0x4E59A0
// Expected values by hand from the pseudocode: the vector destructor
// iterator's order and count, and the five control-id columns of the
// player rows with their reverse lookups (the ids read off the
// executable's if-chains).
#include "runtime/arrayconstruct.h"
#include "ui/gdlgsupp.h"

#include <cstdio>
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

std::vector<int> order;

void Destroy(void * object)
{
	order.push_back(*static_cast<int *>(object));
}

void TestDestroyArray()
{
	// Three-word objects (12 bytes), their first word naming them.
	int block[12] = {0, 0, 0, 1, 0, 0, 2, 0, 0, 3, 0, 0};
	Runtime::DestroyArray(block, 12, 4, Destroy);
	Check("destroy: last to first", order == std::vector<int>{3, 2, 1, 0});
	order.clear();
	Runtime::DestroyArray(block, 12, 0, Destroy);
	Runtime::DestroyArray(block, 12, -3, Destroy);
	Check("destroy: none for a count of 0 or less", order.empty());
	Runtime::DestroyArray(block + 3, 12, 1, Destroy);
	Check("destroy: one", order == std::vector<int>{1});
	order.clear();
}

struct Column
{
	char const * Name;
	int (*Id)(int);
	int (*Row)(int);
	int Ids[8];
};

void TestColumns()
{
	Column const columns[] = {
		{"A", GDlgSupp::ControlAId, GDlgSupp::RowOfControlA, {0x6A1, 0x510, 0x513, 0x51E, 0x514, 0x51F, 0x520, 0x521}},
		{"B", GDlgSupp::ControlBId, GDlgSupp::RowOfControlB, {0x6A2, 0x522, 0x523, 0x524, 0x525, 0x526, 0x527, 0x528}},
		{"C", GDlgSupp::ControlCId, GDlgSupp::RowOfControlC, {0x6A3, 0x6A4, 0x6A5, 0x6A6, 0x6A7, 0x6A8, 0x6AA, 0x6AB}},
		{"D", GDlgSupp::ControlDId, GDlgSupp::RowOfControlD, {0x76D, 0x76E, 0x76F, 0x770, 0x771, 0x772, 0x773, 0x774}},
		{"E", GDlgSupp::ControlEId, nullptr, {0x6DA, 0x6DB, 0x6DC, 0x6DD, 0x6DE, 0x6DF, 0x6E0, 0x6E1}},
	};
	for (Column const & column : columns) {
		char what[64];
		for (int row = 0; row < 8; ++row) {
			std::snprintf(what, sizeof what, "column %s row %d", column.Name, row);
			Check(what, column.Id(row) == column.Ids[row]);
			if (column.Row != nullptr) {
				std::snprintf(what, sizeof what, "column %s back from row %d", column.Name, row);
				Check(what, column.Row(column.Ids[row]) == row);
			}
		}
		std::snprintf(what, sizeof what, "column %s: -1 outside 0..7", column.Name);
		Check(what, column.Id(-1) == -1 && column.Id(8) == -1);
		if (column.Row != nullptr) {
			std::snprintf(what, sizeof what, "column %s: -1 for another id", column.Name);
			Check(what, column.Row(0) == -1 && column.Row(column.Ids[0] + 0x1000) == -1);
		}
	}
	Check("column C has no 0x6A9", GDlgSupp::RowOfControlC(0x6A9) == -1);
}

} // namespace

int main()
{
	TestDestroyArray();
	TestColumns();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
