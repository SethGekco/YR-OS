// VERIFIES 0x512480 (HouseTypeClass::Save)
//
// Wave 14b, middle range. Expected values by hand from the disassembly:
// AbstractClass's part (four bytes of address, then the 0x1B0-byte image)
// and the three veteran lists, each a count and four bytes per entry.
#include "housetype/housetypeclass.h"
#include "w12a_typerules.h"

#include "platform/com.h"
#include "rules/rulesclass.h"
#include "trigger/triggerimage.h"

#include <cstdio>
#include <cstring>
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

long const Failed = static_cast<long>(0x80004005u);

struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return Failed; }
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		++Writes;
		if (Fail) {
			return Failed;
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t at) const
	{
		unsigned value = 0;
		std::memcpy(&value, Bytes.data() + at, 4);
		return value;
	}
	std::vector<unsigned char> Bytes;
	bool Fail = false;
	int Writes = 0;
};

void TestSave()
{
	HouseTypeClass country;
	// The entries are only written as ids: addresses that are never read.
	InfantryTypeClass * const soldier = reinterpret_cast<InfantryTypeClass *>(std::uintptr_t{0x1230});
	InfantryTypeClass * const medic = reinterpret_cast<InfantryTypeClass *>(std::uintptr_t{0x4560});
	AircraftTypeClass * const plane = reinterpret_cast<AircraftTypeClass *>(std::uintptr_t{0x7890});
	country.VeteranInfantry.AddItem(soldier);
	country.VeteranInfantry.AddItem(medic);
	country.VeteranAircraft.AddItem(plane);

	MemStream stream;
	long const result = country.Save(&stream, 1);
	std::size_t const lists = 4 + 0x1B0;
	Check("save: S_OK", result == 0);
	Check("save: the image, then six words", stream.Bytes.size() == lists + 6 * 4);
	Check("save: the infantry list", stream.Word(lists) == 2 && stream.Word(lists + 4) == TriggerImage::IdOf(soldier)
		&& stream.Word(lists + 8) == TriggerImage::IdOf(medic));
	Check("save: no units", stream.Word(lists + 12) == 0);
	Check("save: the aircraft list", stream.Word(lists + 16) == 1 && stream.Word(lists + 20) == TriggerImage::IdOf(plane));

	// AbstractClass's part failing: its answer, nothing more written.
	MemStream failing;
	failing.Fail = true;
	long const failed = country.Save(&failing, 1);
	Check("save: a failed first write is the answer", failed == Failed && failing.Writes == 1);

	country.VeteranInfantry.Clear();
	country.VeteranAircraft.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	RulesClass rules;
	RulesClass::Instance = &rules;
	TestSave();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
