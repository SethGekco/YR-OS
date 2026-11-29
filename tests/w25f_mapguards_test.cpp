// VERIFIES 0x547020 (IsometricTileTypeClass::LoadTileFile)
//
// The tile file's name (wave 25a): a name that fills the 16 bytes of
// FileName has no terminator of its own, and the executable reads it on
// into the fields behind it (AllowBurrowing, AllowTiberium). With both
// clear the name ends there and the file is read in both builds; with
// AllowBurrowing set the executable asks for another name (a byte 1
// appended), and FIX IsoTileNameUnterminated ends the name with the field.
// The file: one cell of 60 x 30 whose header starts at 0x14 (0x48 bytes),
// written into the test's own directory. Expected values by hand from the
// disassembly (CellsAcross and CellsDown the low bytes of the header's
// first two words, the size the file's).
#include "isotiletype/isometrictiletypeclass.h"

#include "drawing/drawing.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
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

void PutDword(std::vector<unsigned char> & bytes, std::size_t at, unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes[at + static_cast<std::size_t>(i)] = static_cast<unsigned char>(value >> (8 * i));
	}
}

// Sixteen characters, no terminator in the field.
char const FullName[] = "w25f_mapguard.tm";
static_assert(sizeof(FullName) == 17);

void WriteTileFile()
{
	std::vector<unsigned char> bytes(0x48, 0);
	PutDword(bytes, 0x00, 1);
	PutDword(bytes, 0x04, 1);
	PutDword(bytes, 0x08, 60);
	PutDword(bytes, 0x0C, 30);
	PutDword(bytes, 0x10, 0x14);
	std::FILE * const file = std::fopen(FullName, "wb");
	if (file == nullptr) {
		Check("the tile file is written", false);
		return;
	}
	std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
}

// A fresh type named FullName (made with new and never deleted: a type's
// destructor announces itself to the rules).
IsometricTileTypeClass & NamedType(bool burrowing)
{
	IsometricTileTypeClass & type = *new IsometricTileTypeClass;
	std::memcpy(type.FileName, FullName, sizeof(type.FileName));
	type.AllowBurrowing = burrowing;
	type.AllowTiberium = false;
	return type;
}

void TestName()
{
	WriteTileFile();
	{
		IsometricTileTypeClass & type = NamedType(false);
		// The fields behind the name as the executable has them.
		Check("the layout: AllowBurrowing right behind FileName",
			reinterpret_cast<char const *>(&type.AllowBurrowing) == type.FileName + sizeof(type.FileName)
				&& reinterpret_cast<char const *>(&type.AllowTiberium) == type.FileName + sizeof(type.FileName) + 1);
		Check("a full name ended by AllowBurrowing: the file's size", type.LoadTileFile() == 0x48);
		Check("a full name ended by AllowBurrowing: the image", type.Image != nullptr && type.ImageAllocated
			&& type.CellsAcross == 1 && type.CellsDown == 1);
	}
	// With AllowBurrowing set the executable asks for the name with a
	// byte 1 behind it (no such file: the header read past the empty
	// block, garbage); only the fixed build reads the file.
	if constexpr (Fixes::Enabled) {
		IsometricTileTypeClass & type = NamedType(true);
		Check("a full name, AllowBurrowing set: the file's size (fix)", type.LoadTileFile() == 0x48);
		Check("a full name, AllowBurrowing set: the image (fix)", type.Image != nullptr && type.CellsAcross == 1
			&& type.CellsDown == 1);
	}
	std::remove(FullName);
}

} // namespace

int main()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w25f_mapguards_test.d";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);

	TestName();

	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25f_mapguards: all passed\n");
	return 0;
}
