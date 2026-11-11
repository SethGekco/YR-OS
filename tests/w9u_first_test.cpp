// VERIFIES 0x7C5F3D (CPU::DetectMMX)
// VERIFIES 0x7C5FFF (CPU::DetectCMOV)
// VERIFIES 0x7C6064 (CPU::ReadTimeStamp)
// VERIFIES 0x5F9070 (ObjectTypeClass::LoadTheaterImage)
// The processor tests run against an injected processor; the image loader
// against small shape files the test writes into its working directory and
// removes again. Expected values are worked out by hand from the
// disassembly.
#include "graphics/paletteblitters.h"
#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"
#include "platform/cpu.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "types/objecttypeclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// The injected processor.
unsigned Flippable = 0;
Platform::CpuidRegisters Leaf0{};
Platform::CpuidRegisters Leaf1{};
int Leaf0Asked = 0;
int Leaf1Asked = 0;
int OtherLeafAsked = 0;
unsigned long long Stamp = 0;

unsigned FakeFlags(unsigned mask)
{
	return mask & Flippable;
}

void FakeCpuid(unsigned leaf, Platform::CpuidRegisters * out)
{
	if (leaf == 0) {
		++Leaf0Asked;
		*out = Leaf0;
	} else if (leaf == 1) {
		++Leaf1Asked;
		*out = Leaf1;
	} else {
		++OtherLeafAsked;
		*out = Platform::CpuidRegisters{0, 0, 0, 0};
	}
}

unsigned long long FakeStamp()
{
	return Stamp;
}

void Reset()
{
	Leaf0Asked = 0;
	Leaf1Asked = 0;
	CPU::Family = 99;
	CPU::Model = 99;
	CPU::HasCMOV = true;
	PaletteBlit::HasMMX = true;
	PaletteBlit::HasFastCMOV = true;
}

void TestProcessor()
{
	Platform::ProcessorShim const saved = Platform::Processor;
	Check("the default processor is complete", saved.FlippableFlags != nullptr && saved.Cpuid != nullptr
		&& saved.TimeStamp != nullptr);
	Check("the vendor text starts as the executable's", std::strcmp(CPU::Vendor, "Not available") == 0);
	Platform::Processor = Platform::ProcessorShim{FakeFlags, FakeCpuid, FakeStamp};
	// "Genu" "ineI" "ntel" arrive in EBX, EDX, ECX.
	std::memcpy(&Leaf0.ebx, "Genu", 4);
	std::memcpy(&Leaf0.edx, "ineI", 4);
	std::memcpy(&Leaf0.ecx, "ntel", 4);

	// A 386: the AC flag does not flip. No CPUID.
	Reset();
	Flippable = 0;
	Check("386: no MMX", !CPU::DetectMMX());
	CheckIs("386: family", CPU::Family, 3);
	CheckIs("386: model", CPU::Model, 0);
	Check("386: flag cleared", !PaletteBlit::HasMMX);
	Check("386: CPUID is not run", Leaf0Asked == 0 && Leaf1Asked == 0);
	Check("386: the vendor text is left", std::strcmp(CPU::Vendor, "Not available") == 0);
	Check("386: no CMOV", !CPU::DetectCMOV() && !CPU::HasCMOV && !PaletteBlit::HasFastCMOV && Leaf1Asked == 0);

	// A 486 without CPUID: AC flips, ID does not.
	Reset();
	Flippable = 0x40000;
	Check("486: no MMX", !CPU::DetectMMX() && !PaletteBlit::HasMMX);
	CheckIs("486: family", CPU::Family, 4);
	Check("486: CPUID is not run", Leaf0Asked == 0 && Leaf1Asked == 0);
	// Only the ID flag (never so on a real processor): still a 386, the
	// AC test comes first.
	Reset();
	Flippable = 0x200000;
	Check("ID without AC: no MMX", !CPU::DetectMMX());
	CheckIs("ID without AC: family 3", CPU::Family, 3);

	// CPUID with no leaf 1: the vendor is read, the family stays 4.
	Reset();
	Flippable = 0x240000;
	Leaf0.eax = 0;
	Leaf1 = Platform::CpuidRegisters{0x652, 0, 0, 0x808000};
	Check("no leaf 1: no MMX", !CPU::DetectMMX() && !PaletteBlit::HasMMX);
	CheckIs("no leaf 1: family", CPU::Family, 4);
	CheckIs("no leaf 1: model", CPU::Model, 0);
	Check("no leaf 1: leaf 0 once, leaf 1 never", Leaf0Asked == 1 && Leaf1Asked == 0);
	Check("the vendor text: twelve characters and a space", std::strcmp(CPU::Vendor, "GenuineIntel ") == 0);
	Check("the three bytes behind the space are cleared", CPU::Vendor[13] == 0 && CPU::Vendor[14] == 0
		&& CPU::Vendor[15] == 0);
	// The highest leaf is compared signed: 0x80000001 is "below 1".
	Reset();
	Leaf0.eax = 0x80000001u;
	Check("a negative leaf count: no MMX", !CPU::DetectMMX());
	Check("a negative leaf count: leaf 1 is not asked", CPU::Family == 4 && Leaf1Asked == 0);

	// Family 6, model 5, MMX and CMOV: leaf 1 is asked twice by the first
	// test and once by the second.
	Reset();
	Leaf0.eax = 2;
	Leaf1 = Platform::CpuidRegisters{0x652, 0, 0, 0x808000};
	Check("family 6: MMX", CPU::DetectMMX() && PaletteBlit::HasMMX);
	CheckIs("family 6: family", CPU::Family, 6);
	CheckIs("family 6: model", CPU::Model, 5);
	Check("family 6: leaf 1 twice", Leaf0Asked == 1 && Leaf1Asked == 2);
	Check("family 6: CMOV, fast", CPU::DetectCMOV() && CPU::HasCMOV && PaletteBlit::HasFastCMOV && Leaf1Asked == 3);

	// Family 5 with both bits: MMX, CMOV but not the fast kind.
	Reset();
	Leaf1 = Platform::CpuidRegisters{0x543, 0, 0, 0x808000};
	Check("family 5: MMX", CPU::DetectMMX() && PaletteBlit::HasMMX);
	CheckIs("family 5: family", CPU::Family, 5);
	CheckIs("family 5: model", CPU::Model, 4);
	Check("family 5: CMOV, not fast", CPU::DetectCMOV() && CPU::HasCMOV && !PaletteBlit::HasFastCMOV);
	// Family 5 without the bits.
	Reset();
	Leaf1 = Platform::CpuidRegisters{0x543, 0, 0, 0x7F7FFF};
	Check("family 5 without MMX", !CPU::DetectMMX() && !PaletteBlit::HasMMX && Leaf1Asked == 2);
	Check("family 5 without CMOV", !CPU::DetectCMOV() && !CPU::HasCMOV && !PaletteBlit::HasFastCMOV);
	// Family 4 with CPUID: the feature bits are not looked at.
	Reset();
	Leaf1 = Platform::CpuidRegisters{0x480, 0, 0, 0x808000};
	Check("family 4 with CPUID: no MMX", !CPU::DetectMMX() && !PaletteBlit::HasMMX && Leaf1Asked == 1);
	CheckIs("family 4 with CPUID: model", CPU::Model, 8);
	Check("family 4 with CPUID: no CMOV", !CPU::DetectCMOV() && !CPU::HasCMOV && Leaf1Asked == 1);
	// An extended family reads as 15 (only the low family nibble counts).
	Reset();
	Leaf1 = Platform::CpuidRegisters{0x00A20F12, 0, 0, 0x808000};
	Check("family 15: MMX", CPU::DetectMMX());
	CheckIs("family 15: family", CPU::Family, 15);
	CheckIs("family 15: model", CPU::Model, 1);
	Check("family 15: CMOV, fast", CPU::DetectCMOV() && PaletteBlit::HasFastCMOV);
	Check("no other leaf was ever asked", OtherLeafAsked == 0);

	// The time stamp: low half answered, high half stored.
	Stamp = 0x1234567889ABCDEFull;
	unsigned high = 0;
	CheckIs("time stamp: the low half", CPU::ReadTimeStamp(&high), 0x89ABCDEFu);
	CheckIs("time stamp: the high half", high, 0x12345678u);

	Platform::Processor = saved;
	// The host's own processor answers something consistent.
	Reset();
	bool const mmx = CPU::DetectMMX();
	Check("host: the flag is the answer", PaletteBlit::HasMMX == mmx);
	Check("host: MMX needs family 5", !mmx || CPU::Family >= 5);
	bool const cmov = CPU::DetectCMOV();
	Check("host: the CMOV flag is the answer", CPU::HasCMOV == cmov && (!PaletteBlit::HasFastCMOV || cmov));
	PaletteBlit::HasMMX = false;
	PaletteBlit::HasFastCMOV = false;
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

class PlainType : public ObjectTypeClass
{
public:
	PlainType() = default;
	AbstractType WhatAmI() const override
	{
		++Asked;
		return Kind;
	}
	AbstractType Kind = AbstractType::UnitType;
	mutable int Asked = 0;
};

void WriteShape(char const * name, short width, short height, short frames)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	short const header[4] = {0, width, height, frames};
	std::fwrite(header, 1, sizeof header, file);
	std::fclose(file);
}

void TestLoadTheaterImage()
{
	static World world;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	char const * const files[] = {"w9u_big.SHP", "w9u_low.SHP", "wGu_gen.SHP", "w9u_thr.TEM", "w9u_ani.SNO",
		"w9u_smu.SHP", "w9u_ter.SHP", "gUw9u.SHP", "w9u_arcA.SHP", "w9u_ovl.SHP", "w9u_ownA.SHP",
		"w9u_0123456789abcdefghiA.SHP", "w9u_0123456789abcdefghij.SHP"};
	for (char const * name : files) {
		std::remove(name);
	}
	WriteShape("w9u_big.SHP", 12, 30, 2);
	WriteShape("w9u_low.SHP", 3, 5, 1);
	WriteShape("wGu_gen.SHP", 40, 9, 1);
	WriteShape("w9u_thr.TEM", 21, 20, 1);
	WriteShape("w9u_ani.SNO", 17, 18, 1);
	WriteShape("w9u_smu.SHP", 50, 50, 1);
	WriteShape("w9u_ter.SHP", 50, 50, 1);
	WriteShape("gUw9u.SHP", 60, 2, 1);
	WriteShape("w9u_arcA.SHP", 11, 13, 1);
	WriteShape("w9u_ovl.SHP", 8, 9, 1);
	WriteShape("w9u_ownA.SHP", 8, 9, 1);
	WriteShape("w9u_0123456789abcdefghij.SHP", 31, 33, 1);

	world.Scenario.Theater = 0;

	// A plain kind: ImageFile + ".SHP"; a name with ".SHP" in it gives a
	// reference that carries the file's header.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "w9u_big");
		type.MaxDimension = 1;
		type.LoadTheaterImage();
		SHPReference * const picture = static_cast<SHPReference *>(type.Image);
		Check("plain: a reference to the .SHP file", picture != nullptr && picture->Type == -1
			&& picture->Filename != nullptr && std::strcmp(picture->Filename, "w9u_big.SHP") == 0);
		CheckIs("plain: the larger of width and height", type.MaxDimension, 30);
		Check("plain: the image is not the type's own", !type.ImageAllocated && !type.ArcticArtInUse);
		Check("plain: the name is left alone", std::strcmp(type.ImageFile, "w9u_big") == 0);
		Check("plain: the kind is asked four times", type.Asked == 4);
	}
	// A small shape: the dimension is at least 8.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "w9u_low");
		type.MaxDimension = 99;
		type.LoadTheaterImage();
		Check("small: found", type.Image != nullptr);
		CheckIs("small: at least 8", type.MaxDimension, 8);
	}
	// No file of the name: the second letter becomes 'G' for another try.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "w9u_gen");
		type.LoadTheaterImage();
		SHPReference * const picture = static_cast<SHPReference *>(type.Image);
		Check("generic: the 'G' file is found", picture != nullptr && picture->Filename != nullptr
			&& std::strcmp(picture->Filename, "wGu_gen.SHP") == 0);
		CheckIs("generic: width wins", type.MaxDimension, 40);
	}
	// Neither file: no image, the dimension is left alone.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "w9u_nil");
		type.MaxDimension = 77;
		type.LoadTheaterImage();
		Check("missing: no image", type.Image == nullptr && !type.ImageAllocated);
		CheckIs("missing: the dimension is left", type.MaxDimension, 77);
	}
	// A Theater type: ImageFile + "." + the theater's extension; that is
	// no ".SHP" name, so a plain kind gets the file's bytes.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "w9u_thr");
		type.Theater = true;
		type.NewTheater = true; // not looked at once Theater is set
		type.LoadTheaterImage();
		Check("theater: the file's bytes", type.Image != nullptr && type.Image->Type == 0 && type.Image->Width == 21
			&& type.Image->Height == 20);
		CheckIs("theater: the dimension", type.MaxDimension, 21);
		Check("theater: still not the type's own", !type.ImageAllocated);
	}
	// An AnimType always gets a reference, here in the snow theater.
	{
		static PlainType type;
		type.Kind = AbstractType::AnimType;
		std::strcpy(type.ImageFile, "w9u_ani");
		type.Theater = true;
		world.Scenario.Theater = 1;
		type.LoadTheaterImage();
		SHPReference * const picture = static_cast<SHPReference *>(type.Image);
		Check("anim: a reference to the theater file", picture != nullptr && picture->Type == -1
			&& picture->Filename != nullptr && std::strcmp(picture->Filename, "w9u_ani.SNO") == 0);
		CheckIs("anim: the dimension", type.MaxDimension, 18);
		Check("anim: the kind is asked twice", type.Asked == 2);
		world.Scenario.Theater = 0;
	}
	// So does an OverlayType (asked for twice: the second test).
	{
		static PlainType type;
		type.Kind = AbstractType::OverlayType;
		std::strcpy(type.ImageFile, "w9u_ovl");
		type.LoadTheaterImage();
		Check("overlay: a reference", type.Image != nullptr && type.Image->Type == -1);
		CheckIs("overlay: the dimension", type.MaxDimension, 9);
		Check("overlay: the kind is asked once", type.Asked == 1);
	}
	// SmudgeType and TerrainType fetch nothing; an image they had is
	// dropped (and freed when it was their own).
	{
		static PlainType smudge, terrain;
		smudge.Kind = AbstractType::SmudgeType;
		std::strcpy(smudge.ImageFile, "w9u_smu");
		smudge.Image = static_cast<SHPStruct *>(::operator new(16));
		smudge.ImageAllocated = true;
		smudge.MaxDimension = 5;
		smudge.LoadTheaterImage();
		Check("smudge: nothing fetched, the own image freed", smudge.Image == nullptr && !smudge.ImageAllocated);
		CheckIs("smudge: the dimension is left", smudge.MaxDimension, 5);
		Check("smudge: the kind is asked three times", smudge.Asked == 3);
		terrain.Kind = AbstractType::TerrainType;
		std::strcpy(terrain.ImageFile, "w9u_ter");
		static SHPStruct borrowed{};
		terrain.Image = &borrowed; // not its own: only forgotten
		terrain.LoadTheaterImage();
		Check("terrain: nothing fetched", terrain.Image == nullptr && !terrain.ImageAllocated);
		Check("terrain: the kind is asked four times", terrain.Asked == 4);
	}
	// NewTheater: a name starting g/n/c/y then a/t takes the theater's
	// letter (urban: 'U'); other names are left.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "gaw9u");
		type.NewTheater = true;
		world.Scenario.Theater = 2;
		type.LoadTheaterImage();
		SHPReference * const picture = static_cast<SHPReference *>(type.Image);
		Check("new theater: the letter is set", picture != nullptr && picture->Filename != nullptr
			&& std::strcmp(picture->Filename, "gUw9u.SHP") == 0);
		CheckIs("new theater: the dimension", type.MaxDimension, 60);
		// Theater -1 leaves the name; "gaw9u.SHP" is not there and its
		// generic form "gGw9u.SHP" neither.
		static PlainType none;
		std::strcpy(none.ImageFile, "gaw9u");
		none.NewTheater = true;
		world.Scenario.Theater = -1;
		none.LoadTheaterImage();
		Check("new theater: theater -1 sets no letter", none.Image == nullptr);
		world.Scenario.Theater = 0;
	}
	// Arctic art: in the snow theater the name gains an "A", once.
	{
		static PlainType type;
		std::strcpy(type.ImageFile, "w9u_arc");
		type.AlternateArcticArt = true;
		world.Scenario.Theater = 1;
		type.LoadTheaterImage();
		Check("arctic: the name gains an A", std::strcmp(type.ImageFile, "w9u_arcA") == 0 && type.ArcticArtInUse);
		SHPReference * const picture = static_cast<SHPReference *>(type.Image);
		Check("arctic: the A file is fetched", picture != nullptr && picture->Filename != nullptr
			&& std::strcmp(picture->Filename, "w9u_arcA.SHP") == 0);
		CheckIs("arctic: the dimension", type.MaxDimension, 13);
		type.LoadTheaterImage();
		Check("arctic: only once", std::strcmp(type.ImageFile, "w9u_arcA") == 0 && type.ArcticArtInUse
			&& type.Image == picture);
		// Another theater: the flag is cleared, the name keeps its A.
		world.Scenario.Theater = 0;
		type.LoadTheaterImage();
		Check("arctic: flag cleared elsewhere, the A stays", !type.ArcticArtInUse
			&& std::strcmp(type.ImageFile, "w9u_arcA") == 0 && type.Image == picture);
		// Back in the snow a second A is appended: "w9u_arcAA.SHP" does
		// not exist, nor "wGu_arcAA.SHP".
		world.Scenario.Theater = 1;
		type.LoadTheaterImage();
		Check("arctic: a second A after the flag was cleared", std::strcmp(type.ImageFile, "w9u_arcAA") == 0
			&& type.ArcticArtInUse && type.Image == nullptr);
		// A type whose image is its own keeps its name (and the flag is
		// cleared); the image is freed and fetched again.
		static PlainType own;
		std::strcpy(own.ImageFile, "w9u_own");
		own.AlternateArcticArt = true;
		own.ArcticArtInUse = true;
		own.Image = static_cast<SHPStruct *>(::operator new(16));
		own.ImageAllocated = true;
		own.LoadTheaterImage();
		Check("arctic: an own image keeps the name", std::strcmp(own.ImageFile, "w9u_own") == 0 && !own.ArcticArtInUse);
		Check("arctic: nothing of that name", own.Image == nullptr && !own.ImageAllocated);
		// A 24-character name has no room for the A: it is cut off.
		static PlainType full;
		std::strcpy(full.ImageFile, "w9u_0123456789abcdefghij");
		full.AlternateArcticArt = true;
		full.LoadTheaterImage();
		Check("arctic: the result is cut to 24 characters", std::strcmp(full.ImageFile, "w9u_0123456789abcdefghij") == 0
			&& full.ArcticArtInUse);
		CheckIs("arctic: and that file is fetched", full.MaxDimension, 33);
		world.Scenario.Theater = 0;
	}

	for (char const * name : files) {
		std::remove(name);
	}
	MixFileClass::CacheRoot = savedRoot;
}

} // namespace

int main()
{
	TestProcessor();
	TestLoadTheaterImage();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
