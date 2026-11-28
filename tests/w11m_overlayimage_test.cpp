// An overlay type's checksum and its picture loaded on demand (wave 11b,
// middle range).
// VERIFIES 0x5FEA50 (OverlayTypeClass::ComputeCRC)
// VERIFIES 0x5FEDE0 (OverlayTypeClass::GetImage)
//
// Expected values by hand from the disassembly. The picture files are small
// files written to the working directory and removed again; CCFileClass,
// ReadWholeFile, ImageName_SetTheaterLetter and AbstractTypeClass's
// checksum are separately verified.
#include "fakes.h"

#include "graphics/shpstruct.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "cell/cellclass.h"
#include "w12a_typerules.h"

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

void WriteFile(char const * name, unsigned char const * bytes, int count)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(bytes, 1, static_cast<unsigned>(count), file);
	std::fclose(file);
}

unsigned Sum(OverlayTypeClass const & type)
{
	CRCEngine crc;
	type.ComputeCRC(crc);
	return crc();
}

void TestChecksum()
{
	OverlayTypeClass type;
	std::strcpy(type.ID, "W11MCRC");
	type.ArrayIndex = 9;
	type.Land = static_cast<LandType>(3);
	type.DamageLevels = 4;
	type.Strength = 250;
	type.Wall = true;
	type.Tiberium = false;
	type.Crate = true;
	type.CrateTrigger = false;
	type.Explodes = true;

	// The base's part, then four ints and five bools in this order.
	CRCEngine want;
	type.AbstractTypeClass::ComputeCRC(want);
	want(9);
	want(3);
	want(4);
	want(250);
	want(true);
	want(false);
	want(true);
	want(false);
	want(true);
	unsigned const sum = Sum(type);
	Check("crc: the base, four ints, five bools", sum == want());

	// Each of the nine moves the sum.
	auto moves = [&](char const * what, auto change) {
		OverlayTypeClass copy;
		std::memcpy(copy.ID, type.ID, sizeof type.ID);
		copy.ArrayIndex = type.ArrayIndex;
		copy.Land = type.Land;
		copy.DamageLevels = type.DamageLevels;
		copy.Strength = type.Strength;
		copy.Wall = type.Wall;
		copy.Tiberium = type.Tiberium;
		copy.Crate = type.Crate;
		copy.CrateTrigger = type.CrateTrigger;
		copy.Explodes = type.Explodes;
		Check(what, Sum(copy) == sum);
		change(copy);
		return Sum(copy) != sum;
	};
	Check("crc: the index", moves("crc: copy (index)", [](OverlayTypeClass & t) { t.ArrayIndex = 10; }));
	Check("crc: the land", moves("crc: copy (land)", [](OverlayTypeClass & t) { t.Land = static_cast<LandType>(4); }));
	Check("crc: the damage levels", moves("crc: copy (levels)", [](OverlayTypeClass & t) { t.DamageLevels = 1; }));
	Check("crc: the strength", moves("crc: copy (strength)", [](OverlayTypeClass & t) { t.Strength = 1; }));
	Check("crc: wall", moves("crc: copy (wall)", [](OverlayTypeClass & t) { t.Wall = false; }));
	Check("crc: tiberium", moves("crc: copy (tiberium)", [](OverlayTypeClass & t) { t.Tiberium = true; }));
	Check("crc: crate", moves("crc: copy (crate)", [](OverlayTypeClass & t) { t.Crate = false; }));
	Check("crc: crate trigger", moves("crc: copy (trigger)", [](OverlayTypeClass & t) { t.CrateTrigger = true; }));
	Check("crc: explodes", moves("crc: copy (explodes)", [](OverlayTypeClass & t) { t.Explodes = false; }));
	// What the checksum leaves out.
	Check("crc: not the cell anim, veins, rubble or ImageLoaded",
		!moves("crc: copy (left out)", [](OverlayTypeClass & t) {
			t.CellAnim = reinterpret_cast<AnimTypeClass *>(&t);
			t.IsVeins = true;
			t.IsRubble = true;
			t.ImageLoaded = true;
			t.NoUseTileLandType = true;
			t.ChainReaction = true;
		}));
}

void TestImage()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	unsigned char const snow[12] = {0, 0, 5, 0, 6, 0, 1, 0, 0xA1, 0xA2, 0xA3, 0xA4};
	unsigned char const lettered[10] = {0, 0, 7, 0, 8, 0, 2, 0, 0xB1, 0xB2};
	std::remove("w11mov.SNO");
	std::remove("gAw11m.SHP");
	std::remove("gaw11m.SHP");

	OverlayTypeClass type;
	std::strcpy(type.ImageFile, "w11mov");
	type.Theater = true;
	scenario.Theater = 1; // snow
	WriteFile("w11mov.SNO", snow, 12);

	type.ImageLoaded = false;
	Check("image: not asked for, none", type.GetImage() == nullptr && !type.ImageAllocated);

	type.ImageLoaded = true;
	SHPStruct * const first = type.GetImage();
	Check("image: the theater's file", first != nullptr && type.Image == first && std::memcmp(first, snow, 12) == 0
		&& type.ImageAllocated);
	std::remove("w11mov.SNO");
	Check("image: once had, not read again", type.GetImage() == first);
	::operator delete(first);
	type.Image = nullptr;
	type.ImageAllocated = false;
	Check("image: no file, none", type.GetImage() == nullptr && !type.ImageAllocated);

	// Another theater's extension.
	scenario.Theater = 2;
	WriteFile("w11mov.URB", snow, 12);
	SHPStruct * const urban = type.GetImage();
	Check("image: urban", urban != nullptr && type.ImageAllocated);
	::operator delete(urban);
	type.Image = nullptr;
	type.ImageAllocated = false;
	std::remove("w11mov.URB");

	// A theater outside the table: the executable reads foreign bytes as
	// the extension; with the fix the bare name.
	if constexpr (Fixes::Enabled) {
		scenario.Theater = 9;
		WriteFile("w11mov", lettered, 10);
		SHPStruct * const bare = type.GetImage();
		Check("image: an unknown theater reads the bare name (fix)", bare != nullptr && std::memcmp(bare, lettered, 10) == 0);
		::operator delete(bare);
		type.Image = nullptr;
		type.ImageAllocated = false;
		std::remove("w11mov");
	}

	// NewTheater: ".SHP" and the theater's letter second ('A' for snow).
	type.Theater = false;
	type.NewTheater = true;
	std::strcpy(type.ImageFile, "gaw11m");
	scenario.Theater = 1;
	WriteFile("gAw11m.SHP", lettered, 10);
	SHPStruct * const newTheater = type.GetImage();
	Check("image: new theater, the letter changed", newTheater != nullptr
		&& std::memcmp(newTheater, lettered, 10) == 0 && type.ImageAllocated);
	Check("image: the type's own name left alone", std::strcmp(type.ImageFile, "gaw11m") == 0);
	::operator delete(newTheater);
	type.Image = nullptr;
	type.ImageAllocated = false;
	// No retry with the generic letter, unlike BuildingTypeClass's.
	std::remove("gAw11m.SHP");
	WriteFile("gGw11m.SHP", lettered, 10);
	Check("image: no generic retry", type.GetImage() == nullptr && !type.ImageAllocated);
	std::remove("gGw11m.SHP");
	// Theater -1 leaves the name as it is.
	scenario.Theater = -1;
	WriteFile("gaw11m.SHP", lettered, 10);
	SHPStruct * const plain = type.GetImage();
	Check("image: theater -1, the name unchanged", plain != nullptr);
	::operator delete(plain);
	type.Image = nullptr;
	type.ImageAllocated = false;
	std::remove("gaw11m.SHP");

	// Neither flag: the executable's name is whatever its stack held; with
	// the fix no name, nothing read.
	type.NewTheater = false;
	if constexpr (Fixes::Enabled) {
		Check("image: neither flag, none (fix)", type.GetImage() == nullptr && !type.ImageAllocated);
	}

	// Through slot 39.
	static SHPStruct ready{};
	type.Image = &ready;
	ObjectTypeClass const * const base = &type;
	Check("image: slot 39 is this function", base->GetImage() == &ready);
	type.Image = nullptr;
	type.ImageLoaded = false;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	TestChecksum();
	TestImage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
