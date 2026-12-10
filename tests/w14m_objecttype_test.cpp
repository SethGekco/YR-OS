// VERIFIES 0x5F92D0
// VERIFIES 0x5F9720
// VERIFIES 0x5F9950
// VERIFIES 0x5F9970
// VERIFIES 0x5F7320
// VERIFIES 0x5F8110
// VERIFIES 0x5F7A90
// VERIFIES 0x5F7DB0
// VERIFIES 0x5F99E0
// VERIFIES 0x755C50
// VERIFIES 0x5F9B60
// VERIFIES 0x4753F0
// VERIFIES 0x5BD570
// VERIFIES 0x5BD5C0
// VERIFIES 0x5AE5E0
//
// (0x755C50, Game::DestroyVoxelCaches, is a jmp to 0x5F99E0: the same body,
// marked in wave 17a.)
// ObjectTypeClass's INI reader, stream slots, loading constructor and
// voxel loaders, MotLib's file reader and INIClass::ReadArmorType (wave
// 14b, middle range). Expected values by hand from the disassembly. The
// armor name lookup (ArmorType_FindIndex 0x772A50) and VoxLib's
// constructor (0x755CD0) are real since wave 14b: the .VXL files written
// here are real voxel files (one palette, the sections a spec gives, no
// voxels), each section header's second word a tag naming the file (the
// limb number is the section's tailer index, read), so a loaded
// body tells which file it came from; a failing one promises a section it
// does not hold. The .HVA files are real motion files.

#include "types/objecttypeclass.h"

#include "abstracttype/abstracttypeclass.h"
#include "audio/vocclass.h"
#include "file/ccfileclass.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>
#include <map>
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

// A concrete object type of a chosen kind, with the executable's size so
// the stream slots write an image.
class PlainType : public ObjectTypeClass
{
public:
	AbstractType Kind = AbstractType::BuildingType;
	AbstractType WhatAmI() const override { return Kind; }
	int Size() const override { return 0x294; }
};

// A unit type (TechnoTypeClass's Turret, TurretCount, IsGattling).
class FakeUnitType : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::UnitType; }
};

// The sections of a body file (the tailers' sizes and HVA multiplier), or
// its failure.
struct BodySpec
{
	bool Fail = false;
	float Multiplier = 1.0f;
	std::vector<std::vector<unsigned char>> Sizes; // x, y, z per section
};

// The tag (the sections' headers' unk1) of each body file written, by name.
std::map<std::string, int> Tags;

int TagFor(std::string const & name)
{
	auto const found = Tags.find(name);
	if (found != Tags.end()) {
		return found->second;
	}
	int const tag = 100 + static_cast<int>(Tags.size());
	Tags[name] = tag;
	return tag;
}

// The body `body` was read from the file `name`.
bool From(VoxLib const * body, char const * name)
{
	return body != nullptr && !body->Initialized && body->CountHeaders > 0 && body->HeaderData != nullptr
		&& body->HeaderData[0].unk1 == TagFor(name);
}

std::vector<std::string> Written;

void WriteBytes(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	if (!bytes.empty()) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
	}
	std::fclose(file);
	Written.push_back(name);
}

void Put32(std::vector<unsigned char> & bytes, unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
	}
}

void PutFloat(std::vector<unsigned char> & bytes, float value)
{
	unsigned bits = 0;
	std::memcpy(&bits, &value, sizeof bits);
	Put32(bytes, bits);
}

// A motion file: `frames` rows of `sections` transforms, each the
// identity rotation with the translation (t, 2t, 3t), t = 10 * frame +
// section + 1. `matrices` limits how many transforms are written (-1:
// all).
void WriteHva(char const * name, unsigned frames, unsigned sections, int matrices = -1)
{
	std::vector<unsigned char> bytes(16, 0);
	Put32(bytes, frames);
	Put32(bytes, sections);
	bytes.insert(bytes.end(), sections * 16, 0);
	int written = 0;
	for (unsigned frame = 0; frame < frames; ++frame) {
		for (unsigned section = 0; section < sections; ++section) {
			if (matrices >= 0 && written == matrices) {
				WriteBytes(name, bytes);
				return;
			}
			float const t = static_cast<float>(10 * frame + section + 1);
			float const values[12] = {1, 0, 0, t, 0, 1, 0, 2 * t, 0, 0, 1, 3 * t};
			for (float value : values) {
				PutFloat(bytes, value);
			}
			++written;
		}
	}
	WriteBytes(name, bytes);
}

// A voxel file: the 16-byte name, one palette (its two range bytes and
// 768 colour bytes 0x3F), the sections' headers (the limb number the
// section's index, the next word the file's tag), no voxel bytes, the tailers (the multiplier, the identity
// transform, a zero box, the sizes). A failing file stops after the 0x20
// header bytes, which promise a section: the first header cannot be read.
void WriteVxl(char const * name, BodySpec const & spec)
{
	std::vector<unsigned char> bytes;
	char const magic[16] = "Voxel Animation";
	bytes.insert(bytes.end(), magic, magic + 16);
	unsigned const count = spec.Fail ? 1u : static_cast<unsigned>(spec.Sizes.size());
	Put32(bytes, 1);     // palettes
	Put32(bytes, count); // headers
	Put32(bytes, count); // tailers
	Put32(bytes, 0);     // voxel bytes
	if (!spec.Fail) {
		bytes.push_back(0x10);
		bytes.push_back(0xEF);
		bytes.insert(bytes.end(), 768, 0x3F);
		int const tag = TagFor(name);
		for (unsigned i = 0; i < count; ++i) {
			bytes.insert(bytes.end(), 16, 0); // the section's name
			Put32(bytes, i);
			Put32(bytes, static_cast<unsigned>(tag));
			Put32(bytes, 0);
		}
		for (unsigned i = 0; i < count; ++i) {
			Put32(bytes, 0);
			Put32(bytes, 0);
			Put32(bytes, 0);
			PutFloat(bytes, spec.Multiplier);
			float const identity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
			for (float value : identity) {
				PutFloat(bytes, value);
			}
			bytes.insert(bytes.end(), 24, 0); // the box
			bytes.push_back(spec.Sizes[i][0]);
			bytes.push_back(spec.Sizes[i][1]);
			bytes.push_back(spec.Sizes[i][2]);
			bytes.push_back(2); // normals mode
		}
	}
	WriteBytes(name, bytes);
}

// A body file that fails to read.
void FailBody(char const * name)
{
	BodySpec spec;
	spec.Fail = true;
	WriteVxl(name, spec);
}

// A body file and its motion file.
void Part(std::string const & stem, float multiplier, std::vector<std::vector<unsigned char>> sizes,
	unsigned frames = 1, unsigned sections = 1)
{
	BodySpec spec;
	spec.Multiplier = multiplier;
	spec.Sizes = std::move(sizes);
	WriteVxl((stem + ".VXL").c_str(), spec);
	WriteHva((stem + ".HVA").c_str(), frames, sections);
}

// The translation x of transform (frame, layer).
float TranslationX(MotLib const * motion, unsigned frame, unsigned layer)
{
	return motion->Matrixes[motion->LayerCount * frame + layer].row[0][3];
}

// An in-memory stream; `Fail` answers every call with STG_E_READFAULT.
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Fail) {
			return static_cast<long>(static_cast<int>(0x8003001Eu));
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (Fail) {
			return static_cast<long>(static_cast<int>(0x8003001Eu));
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t offset) const
	{
		return static_cast<unsigned>(Bytes[offset]) | static_cast<unsigned>(Bytes[offset + 1]) << 8
			| static_cast<unsigned>(Bytes[offset + 2]) << 16 | static_cast<unsigned>(Bytes[offset + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	bool Fail = false;
};

void TestReadArmorType()
{
	// The lookup (0x772A50) compares without case: "Concrete" is the
	// ninth name.
	INIClass ini;
	ini.WriteString("Thing", "Armor", "Concrete");
	Check("armor: by name", ini.ReadArmorType("Thing", "Armor", 2) == 8);
	Check("armor: a missing key looks up the default's name", ini.ReadArmorType("Thing", "Other", 5) == 5);
	// The empty text names no armor: none.
	Check("armor: a default past the names looks up the empty text", ini.ReadArmorType("Thing", "Other", 11) == 0);
	ini.WriteString("Thing", "Bad", "titanium");
	Check("armor: an unknown name is none", ini.ReadArmorType("Thing", "Bad", 3) == 0);
}

void TestMotLib()
{
	WriteHva("W14MMOT.HVA", 2, 3);
	{
		CCFileClass file("W14MMOT.HVA");
		MotLib motion(&file);
		Check("hva: loaded", !motion.LoadedFailed && motion.FrameCount == 2 && motion.LayerCount == 3
			&& motion.Matrixes != nullptr);
		Check("hva: the transforms in frame rows", motion.Matrixes != nullptr && TranslationX(&motion, 0, 0) == 1.0f
			&& TranslationX(&motion, 0, 2) == 3.0f && TranslationX(&motion, 1, 1) == 12.0f
			&& motion.Matrixes[5].row[2][3] == 39.0f && motion.Matrixes[5].row[1][1] == 1.0f);
		Check("hva: closed", !file.HasHandle());
		// Read again over the same block.
		WriteHva("W14MMOT2.HVA", 1, 1);
		CCFileClass other("W14MMOT2.HVA");
		Check("hva: read again", motion.ReadFile(&other) && motion.FrameCount == 1 && motion.LayerCount == 1
			&& TranslationX(&motion, 0, 0) == 1.0f);
	}
	{
		// One transform of two: the read comes short.
		WriteHva("W14MSHORT.HVA", 1, 2, 1);
		CCFileClass file("W14MSHORT.HVA");
		MotLib motion(&file);
		Check("hva: short, failed", motion.LoadedFailed && motion.Matrixes == nullptr && motion.LayerCount == 2
			&& !file.HasHandle());
	}
	{
		std::remove("W14MNONE.HVA");
		CCFileClass file("W14MNONE.HVA");
		MotLib motion(&file);
		Check("hva: missing, failed", motion.LoadedFailed && motion.Matrixes == nullptr && motion.FrameCount == 0);
	}
	{
		// Counts whose block would pass 4 GB: refused like a failed
		// allocation (the original's product wraps).
		std::vector<unsigned char> bytes(16, 0);
		Put32(bytes, 0x10000);
		Put32(bytes, 0x10000);
		WriteBytes("W14MHUGE.HVA", bytes);
		CCFileClass file("W14MHUGE.HVA");
		MotLib motion(&file);
		Check("hva: too large", motion.LoadedFailed && motion.Matrixes == nullptr && motion.FrameCount == 0x10000);
	}
	{
		Matrix3D a{};
		Matrix3D b{};
		for (int i = 0; i < 12; ++i) {
			b.row[i / 4][i % 4] = static_cast<float>(i) * 1.5f;
		}
		Check("matrix: copied and answered", Matrix3D_OperatorAssign(&a, &b) == &a && a.row[2][3] == 16.5f
			&& a.row[0][1] == 1.5f);
	}
}

void TestLoadFromINI(ScenarioClass & scenario)
{
	scenario.Theater = 0;
	int const sounds = VocClass::Array.Count;
	new VocClass("W14MCrush"); // no description: goes by "Invalid Voc"
	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const keys[][2] = {
		{"Name", "Thing Name"}, {"Image", "W14MART"}, {"AlphaImage", "W14MALF"}, {"CrushSound", "invalid voc"},
		{"AmbientSound", "NoSuchSound"}, {"Crushable", "yes"}, {"Bombable", "no"}, {"NoSpawnAlt", "yes"},
		{"AlternateArcticArt", "yes"}, {"RadarInvisible", "yes"}, {"Selectable", "no"}, {"LegalTarget", "no"},
		{"Armor", "steel"}, {"Strength", "750"}, {"Immune", "yes"}, {"Insignificant", "yes"},
		{"HasRadialIndicator", "yes"}, {"RadialColor", "10,20,30"}, {"IgnoresFirestorm", "yes"},
		{"UseLineTrail", "yes"}, // not read here: an art key
	};
	for (auto const & key : keys) {
		ini.WriteString("W14MThing", key[0], key[1]);
	}
	art.WriteString("W14MART", "UseLineTrail", "yes");
	art.WriteString("W14MART", "LineTrailColor", "1,2,3");
	art.WriteString("W14MART", "LineTrailColorDecrement", "5");
	art.WriteString("W14MART", "Theater", "yes");
	art.WriteString("W14MART", "NewTheater", "yes");
	art.WriteString("W14MART", "Voxel", "yes");
	art.WriteString("W14MThing", "Voxel", "no"); // the ID's section is not the art's
	WriteBytes("W14MALF.SHP", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});

	PlainType type;
	std::strcpy(type.ID, "W14MThing");
	std::strcpy(type.ImageFile, "W14MThing");
	type.CrushSound = 7;
	type.AmbientSound = 9;
	type.Bombable = true;
	type.Selectable = true;
	type.LegalTarget = true;
	type.Armor = 3;
	type.LineTrailColorDecrement = 16;
	static SHPStruct picture{};
	type.Image = &picture;
	Check("ini: true", type.LoadFromINI(&ini));
	Check("ini: the names", std::strcmp(type.Name, "Thing Name") == 0 && std::strcmp(type.ImageFile, "W14MART") == 0
		&& std::strcmp(type.AlphaImageFile, "W14MALF") == 0);
	Check("ini: the sounds", type.CrushSound == sounds && type.AmbientSound == 9);
	Check("ini: the flags", type.Crushable && !type.Bombable && type.NoSpawnAlt && type.AlternateArcticArt
		&& type.RadarInvisible && !type.Selectable && !type.LegalTarget && type.Immune && type.Insignificant
		&& type.HasRadialIndicator && type.IgnoresFirestorm);
	Check("ini: armor and strength", type.Armor == 7 && type.Strength == 750);
	Check("ini: radial colour", type.RadialColor.R == 10 && type.RadialColor.G == 20 && type.RadialColor.B == 30);
	Check("ini: the art keys", type.UseLineTrail && type.LineTrailColor.R == 1 && type.LineTrailColor.G == 2
		&& type.LineTrailColor.B == 3 && type.LineTrailColorDecrement == 5 && type.Theater && type.NewTheater
		&& type.Voxel);
	Check("ini: a voxel type loads no shape", type.Image == &picture);
	Check("ini: the alpha image fetched", type.AlphaImage != nullptr);

	// A section that is not there: false, nothing read.
	PlainType missing;
	std::strcpy(missing.ID, "W14MNoSection");
	missing.Strength = 12;
	Check("ini: no section, false", !missing.LoadFromINI(&ini) && missing.Strength == 12 && missing.AlphaImage == nullptr);

	// Not a voxel: the shape is loaded (none on disk: Image cleared);
	// an animation type loads none here.
	ini.WriteString("W14MFlat", "Image", "W14MFLATART");
	ini.WriteString("W14MFlat", "Strength", "-4");
	PlainType flat;
	std::strcpy(flat.ID, "W14MFlat");
	flat.Image = &picture;
	flat.Armor = 4;
	Check("ini: flat", flat.LoadFromINI(&ini) && flat.Strength == -4 && !flat.Voxel);
	Check("ini: flat, the shape loaded (none)", flat.Image == nullptr && flat.MaxDimension == 0);
	Check("ini: flat, armor kept through its name", flat.Armor == 4);
	Check("ini: flat, no alpha image", flat.AlphaImage == nullptr);
	PlainType anim;
	anim.Kind = AbstractType::AnimType;
	std::strcpy(anim.ID, "W14MFlat");
	anim.Image = &picture;
	Check("ini: an animation type loads no shape", anim.LoadFromINI(&ini) && anim.Image == &picture);
	type.AlphaImage = nullptr;
	anim.Image = nullptr;
}

void TestLoadVoxel()
{
	// A building type: main body, turret, no barrel on disk. The voxel
	// palette is left alone (the bodies are read without it: the flag
	// false).
	VoxelDraw::Palette[0][0] = 0x21;
	Part("W14MA", 0.5f, {{3, 12, 5}, {20, 4, 9}}, 2, 2);
	Part("W14MATUR", 2.0f, {{1, 1, 1}});
	std::remove("W14MABARL.VXL");
	PlainType a;
	std::strcpy(a.ImageFile, "W14MA");
	a.VoxelMainCache.Add_Index(4, nullptr);
	a.VoxelShadowCache.Add_Index(5, nullptr);
	a.LoadVoxel();
	Check("voxel a: the files read", From(a.MainVoxel.VXL, "W14MA.VXL") && From(a.TurretVoxel.VXL, "W14MATUR.VXL"));
	Check("voxel a: the main voxel", a.MainVoxel.VXL != nullptr && a.MainVoxel.HVA != nullptr
		&& !a.MainVoxel.HVA->LoadedFailed && a.MainVoxel.HVA->FrameCount == 2);
	Check("voxel a: the main motion scaled by its first section", a.MainVoxel.HVA != nullptr
		&& TranslationX(a.MainVoxel.HVA, 1, 1) == 6.0f && a.MainVoxel.HVA->Matrixes[3].row[2][3] == 18.0f);
	Check("voxel a: the turret, scaled", a.TurretVoxel.HVA != nullptr && TranslationX(a.TurretVoxel.HVA, 0, 0) == 2.0f);
	Check("voxel a: no barrel", a.BarrelVoxel.VXL == nullptr && a.BarrelVoxel.HVA == nullptr);
	Check("voxel a: the largest size", a.MaxDimension == 20);
	Check("voxel a: the caches emptied", a.VoxelMainCache.IndexTable == nullptr && a.VoxelMainCache.IndexCount == 0
		&& a.VoxelShadowCache.IndexTable == nullptr && a.VoxelShadowCache.IndexCount == 0);
	Check("voxel a: the flag is false (the palette not read)", VoxelDraw::Palette[0][0] == 0x21);

	// Small sections: at least 8.
	Part("W14MS", 1.0f, {{2, 3, 4}});
	PlainType small;
	std::strcpy(small.ImageFile, "W14MS");
	small.LoadVoxel();
	Check("voxel small: 8", small.MaxDimension == 8 && small.MainVoxel.VXL != nullptr);

	// No main body: failed. The turret is loaded then deleted; the barrel
	// stays; MaxDimension and the caches are left.
	std::remove("W14MB.VXL");
	Part("W14MBTUR", 1.0f, {{1, 1, 1}});
	Part("W14MBBARL", 1.0f, {{1, 1, 1}});
	PlainType b;
	std::strcpy(b.ImageFile, "W14MB");
	b.MaxDimension = 33;
	b.VoxelMainCache.Add_Index(1, nullptr);
	b.LoadVoxel();
	Check("voxel b: the barrel read", From(b.BarrelVoxel.VXL, "W14MBBARL.VXL"));
	Check("voxel b: main and turret gone", b.MainVoxel.VXL == nullptr && b.MainVoxel.HVA == nullptr
		&& b.TurretVoxel.VXL == nullptr && b.TurretVoxel.HVA == nullptr);
	Check("voxel b: the barrel kept", b.BarrelVoxel.VXL != nullptr && b.BarrelVoxel.HVA != nullptr);
	Check("voxel b: the rest left", b.MaxDimension == 33 && b.VoxelMainCache.IndexCount == 1);

	// A body that fails: failed as well.
	Part("W14MF", 1.0f, {{1, 1, 1}});
	FailBody("W14MF.VXL");
	std::remove("W14MFTUR.VXL");
	std::remove("W14MFBARL.VXL");
	PlainType f;
	std::strcpy(f.ImageFile, "W14MF");
	f.MaxDimension = 2;
	f.LoadVoxel();
	Check("voxel f: failed body, all gone", f.MainVoxel.VXL == nullptr && f.MainVoxel.HVA == nullptr
		&& f.MaxDimension == 2);

	// The APC: a unit without Turret; "%sW", then "%sWO" for NoSpawnAlt
	// over it. No barrel for such a unit.
	Part("W14MC", 1.0f, {{2, 2, 2}});
	Part("W14MCW", 3.0f, {{1, 1, 1}});
	Part("W14MCWO", 4.0f, {{1, 1, 1}});
	Part("W14MCBARL", 1.0f, {{1, 1, 1}});
	FakeUnitType & apc = *new FakeUnitType;
	std::strcpy(apc.ID, "APC");
	std::strcpy(apc.ImageFile, "W14MC");
	apc.NoSpawnAlt = true;
	apc.LoadVoxel();
	Check("voxel apc: the files read (the W one replaced by the WO one)", From(apc.MainVoxel.VXL, "W14MC.VXL")
		&& From(apc.TurretVoxel.VXL, "W14MCWO.VXL"));
	Check("voxel apc: the WO voxel in the turret", apc.TurretVoxel.VXL != nullptr
		&& apc.TurretVoxel.VXL->TailerData[0].HVAMultiplier == 4.0f && apc.TurretVoxel.HVA != nullptr
		&& TranslationX(apc.TurretVoxel.HVA, 0, 0) == 4.0f);
	Check("voxel apc: no barrel", apc.BarrelVoxel.VXL == nullptr && apc.MaxDimension == 8);
	// "apc" is not "APC" (the compare has case), and without NoSpawnAlt
	// nothing but the main body.
	FakeUnitType & lower = *new FakeUnitType;
	std::strcpy(lower.ID, "apc");
	std::strcpy(lower.ImageFile, "W14MC");
	lower.LoadVoxel();
	Check("voxel apc lower case: main only", From(lower.MainVoxel.VXL, "W14MC.VXL") && lower.TurretVoxel.VXL == nullptr);

	// A charger unit: two turrets, the second barrel missing (no failure).
	Part("W14MD", 1.0f, {{9, 9, 9}});
	Part("W14MDTUR", 1.0f, {{1, 1, 1}});
	Part("W14MDTUR1", 1.0f, {{1, 1, 1}});
	Part("W14MDBARL", 1.0f, {{1, 1, 1}});
	std::remove("W14MDBARL1.VXL");
	FakeUnitType & charger = *new FakeUnitType;
	std::strcpy(charger.ImageFile, "W14MD");
	charger.Turret = true;
	charger.TurretCount = 2;
	charger.LoadVoxel();
	Check("voxel charger: the files read", From(charger.MainVoxel.VXL, "W14MD.VXL")
		&& From(charger.ChargerTurrets[0].VXL, "W14MDTUR.VXL") && From(charger.ChargerTurrets[1].VXL, "W14MDTUR1.VXL")
		&& From(charger.ChargerBarrels[0].VXL, "W14MDBARL.VXL"));
	Check("voxel charger: the charger voxels", charger.ChargerTurrets[0].VXL != nullptr
		&& charger.ChargerTurrets[1].HVA != nullptr && charger.ChargerBarrels[0].VXL != nullptr
		&& charger.ChargerBarrels[1].VXL == nullptr && charger.TurretVoxel.VXL == nullptr
		&& charger.BarrelVoxel.VXL == nullptr);
	Check("voxel charger: done", charger.MainVoxel.VXL != nullptr && charger.MaxDimension == 9);

	// A gattling with turrets takes the plain turret and barrel.
	FakeUnitType & gattling = *new FakeUnitType;
	std::strcpy(gattling.ImageFile, "W14MD");
	gattling.Turret = true;
	gattling.TurretCount = 2;
	gattling.IsGattling = true;
	Part("W14MDBARL", 1.0f, {{1, 1, 1}});
	gattling.LoadVoxel();
	Check("voxel gattling: plain parts", From(gattling.MainVoxel.VXL, "W14MD.VXL")
		&& From(gattling.TurretVoxel.VXL, "W14MDTUR.VXL") && From(gattling.BarrelVoxel.VXL, "W14MDBARL.VXL")
		&& gattling.ChargerTurrets[0].VXL == nullptr);

	// A charger turret missing: failed; the barrels are still loaded, then
	// every charger voxel goes with the main one.
	Part("W14ME", 1.0f, {{9, 9, 9}});
	Part("W14METUR", 1.0f, {{1, 1, 1}});
	std::remove("W14METUR1.VXL");
	Part("W14MEBARL", 1.0f, {{1, 1, 1}});
	FakeUnitType & broken = *new FakeUnitType;
	std::strcpy(broken.ImageFile, "W14ME");
	broken.Turret = true;
	broken.TurretCount = 2;
	broken.TurretVoxel.VXL = nullptr;
	broken.LoadVoxel();
	Check("voxel broken charger: all gone", broken.MainVoxel.VXL == nullptr && broken.ChargerTurrets[0].VXL == nullptr
		&& broken.ChargerBarrels[0].VXL == nullptr && broken.ChargerBarrels[0].HVA == nullptr);
	Check("voxel broken charger: no dimension", broken.MaxDimension == 0);
}

void TestChargerParts()
{
	PlainType type;
	// Turret 0: the body loads, the motion file is missing: false, both
	// gone.
	WriteVxl("W14MGTUR.VXL", BodySpec{false, 1.0f, {{1, 1, 1}}});
	std::remove("W14MGTUR.HVA");
	Check("turret 0: no motion, false", !type.LoadChargerTurret("W14MG", 0)
		&& type.ChargerTurrets[0].VXL == nullptr && type.ChargerTurrets[0].HVA == nullptr);
	// Turret 3: the body fails.
	Part("W14MGTUR3", 1.0f, {{1, 1, 1}});
	FailBody("W14MGTUR3.VXL");
	Check("turret 3: a failed body, false", !type.LoadChargerTurret("W14MG", 3)
		&& type.ChargerTurrets[3].VXL == nullptr && type.ChargerTurrets[3].HVA == nullptr);
	// Turret 4: no body file, false, nothing changes.
	std::remove("W14MGTUR4.VXL");
	static VoxLib keepBody{};
	static MotLib keepMotion;
	type.ChargerTurrets[4].VXL = &keepBody;
	type.ChargerTurrets[4].HVA = &keepMotion;
	Check("turret 4: no body file, false and kept", !type.LoadChargerTurret("W14MG", 4)
		&& type.ChargerTurrets[4].VXL == &keepBody && type.ChargerTurrets[4].HVA == &keepMotion);
	type.ChargerTurrets[4] = VoxelStruct{};
	// Turret 2 loads.
	Part("W14MGTUR2", 0.25f, {{1, 1, 1}});
	Check("turret 2: true, scaled", type.LoadChargerTurret("W14MG", 2) && From(type.ChargerTurrets[2].VXL, "W14MGTUR2.VXL")
		&& type.ChargerTurrets[2].HVA != nullptr && TranslationX(type.ChargerTurrets[2].HVA, 0, 0) == 0.25f);
	// Past the 18 entries: refused (the original writes over what follows).
	Check("turret 18: refused", !type.LoadChargerTurret("W14MG", 18));

	// Barrels: a missing body is true.
	std::remove("W14MGBARL.VXL");
	Check("barrel 0: no body file, true", type.LoadChargerBarrel("W14MG", 0)
		&& type.ChargerBarrels[0].VXL == nullptr);
	Part("W14MGBARL5", 1.0f, {{1, 1, 1}});
	FailBody("W14MGBARL5.VXL");
	Check("barrel 5: a failed body, false, cleared", !type.LoadChargerBarrel("W14MG", 5)
		&& type.ChargerBarrels[5].VXL == nullptr && type.ChargerBarrels[5].HVA == nullptr);
	Part("W14MGBARL", 8.0f, {{1, 1, 1}});
	Check("barrel 0: true, scaled", type.LoadChargerBarrel("W14MG", 0) && From(type.ChargerBarrels[0].VXL, "W14MGBARL.VXL")
		&& type.ChargerBarrels[0].HVA != nullptr && TranslationX(type.ChargerBarrels[0].HVA, 0, 0) == 8.0f);
}

void TestConstructNoInit()
{
	PlainType type;
	static SHPStruct picture{};
	static VoxLib body{};
	static MotLib motion;
	type.Image = &picture;
	type.ImageAllocated = true;
	type.MainVoxel.VXL = &body;
	type.BarrelVoxel.HVA = &motion;
	type.ChargerTurrets[17].VXL = &body;
	type.ChargerBarrels[0].HVA = &motion;
	VoxelCacheStruct * const none = nullptr;
	type.VoxelTurretBarrelCache.Add_Index(3, none);
	IndexClass<VoxelCacheStruct *>::NodeElement * const table = type.VoxelTurretBarrelCache.IndexTable;
	static WideChar const other[] = {'x', 0};
	type.UIName = other;
	type.ConstructNoInit();
	Check("noinit: the image cleared, the flag left", type.Image == nullptr && type.ImageAllocated);
	Check("noinit: the charger voxels cleared", type.ChargerTurrets[17].VXL == nullptr
		&& type.ChargerBarrels[0].HVA == nullptr);
	Check("noinit: the other voxels left", type.MainVoxel.VXL == &body && type.BarrelVoxel.HVA == &motion);
	Check("noinit: the caches forgotten", type.VoxelTurretBarrelCache.IndexTable == nullptr
		&& type.VoxelTurretBarrelCache.IndexCount == 0 && type.VoxelTurretBarrelCache.IndexSize == 0);
	Check("noinit: the UI name resolved again (empty label)", type.UIName != other && type.UIName != nullptr
		&& type.UIName[0] == 0);
	::operator delete(table);
	type.MainVoxel = VoxelStruct{};
	type.BarrelVoxel = VoxelStruct{};
	type.ImageAllocated = false;
}

void TestSaveLoad()
{
	PlainType saved;
	std::strcpy(saved.ImageFile, "W14MSAVED");
	std::strcpy(saved.AlphaImageFile, "W14MALF");
	saved.RadialColor = ColorStruct{7, 8, 9};
	saved.Armor = 6;
	saved.Strength = 400;
	saved.MaxDimension = 24;
	saved.CrushSound = 3;
	saved.AmbientSound = -1;
	saved.Crushable = true;
	saved.UseLineTrail = true;
	saved.LineTrailColor = ColorStruct{4, 5, 6};
	saved.LineTrailColorDecrement = 11;
	saved.Dirty = true;

	ByteStream stream;
	Check("save: 0", saved.Save(&stream, 1) == 0);
	Check("save: the id and the image", stream.Bytes.size() == 4 + 0x294 && stream.Bytes[4 + 0x98] == 7
		&& stream.Word(4 + 0x9C) == 6 && stream.Word(4 + 0xA0) == 400 && stream.Word(4 + 0x1EC) == 24
		&& std::strcmp(reinterpret_cast<char const *>(stream.Bytes.data() + 4 + 0x1F8), "W14MSAVED") == 0
		&& stream.Bytes[4 + 0x22D] == 1 && stream.Bytes[4 + 0x23A] == 1 && stream.Word(4 + 0x240) == 11);
	Check("save: dirty cleared", !saved.Dirty);
	ByteStream failing;
	failing.Fail = true;
	Check("save: a failed write is the answer", saved.Save(&failing, 0) == static_cast<long>(static_cast<int>(0x8003001Eu)));

	unsigned long long size = 0;
	Check("size: 0x298", saved.GetSizeMax(&size) == 0 && size == 0x298);
	// E_POINTER from AbstractClass, answered as it is (compared as the
	// 32-bit HRESULT).
	Check("size: null", static_cast<int>(saved.GetSizeMax(nullptr)) == static_cast<int>(0x80004003u));

	// Loading over a type with voxels and caches: all released first,
	// then the image read, the pointers cleared, the alpha image fetched.
	Part("W14MLD", 1.0f, {{1, 1, 1}});
	PlainType loaded;
	std::strcpy(loaded.ImageFile, "W14MLD");
	loaded.LoadVoxel();
	loaded.LoadChargerTurret("W14MLD", 0); // no such file: nothing
	Part("W14MLDTUR", 1.0f, {{1, 1, 1}});
	Check("load: a charger turret to release", loaded.LoadChargerTurret("W14MLD", 0));
	loaded.VoxelMainCache.Add_Index(2, nullptr);
	loaded.VoxelTurretWeaponCache.Add_Index(2, nullptr);
	Check("load: the voxels there", loaded.MainVoxel.VXL != nullptr && loaded.ChargerTurrets[0].VXL != nullptr);
	Check("load: 0", loaded.Load(&stream) == 0);
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	Check("load: the values", loaded.RadialColor.G == 8 && loaded.Armor == 6 && loaded.Strength == 400
		&& loaded.MaxDimension == 24 && loaded.CrushSound == 3 && loaded.AmbientSound == -1 && loaded.Crushable
		&& loaded.UseLineTrail && loaded.LineTrailColor.B == 6 && loaded.LineTrailColorDecrement == 11
		&& std::strcmp(loaded.ImageFile, "W14MSAVED") == 0);
	Check("load: the voxels released", loaded.MainVoxel.VXL == nullptr && loaded.MainVoxel.HVA == nullptr
		&& loaded.ChargerTurrets[0].VXL == nullptr);
	Check("load: the caches empty", loaded.VoxelMainCache.IndexTable == nullptr
		&& loaded.VoxelTurretWeaponCache.IndexTable == nullptr && loaded.VoxelTurretWeaponCache.IndexCount == 0);
	Check("load: the image cleared, the alpha image fetched", loaded.Image == nullptr && !loaded.ImageAllocated
		&& loaded.AlphaImage != nullptr);

	// A failed read: answered; what was released stays released, the
	// fields stay.
	Part("W14MLD", 1.0f, {{1, 1, 1}});
	loaded.LoadVoxel();
	loaded.Strength = 5;
	loaded.AlphaImage = nullptr;
	Check("load: failed read answered", loaded.Load(&failing) == static_cast<long>(static_cast<int>(0x8003001Eu)));
	Check("load: failed read, released, fields kept", loaded.MainVoxel.VXL == nullptr && loaded.Strength == 5
		&& loaded.AlphaImage == nullptr);
}

void TestDestroyVoxelCaches()
{
	PlainType first;
	PlainType second;
	first.VoxelMainCache.Add_Index(1, nullptr);
	first.VoxelTurretBarrelCache.Add_Index(1, nullptr);
	second.VoxelShadowCache.Add_Index(1, nullptr);
	second.VoxelShadowCache.Add_Index(2, nullptr);
	int const count = ObjectTypeClass::Array.Count;
	ObjectTypeClass::Array.AddItem(&first);
	ObjectTypeClass::Array.AddItem(&second);
	ObjectTypeClass::VoxelCacheBaseline = 3;
	ObjectTypeClass::VoxelCacheLevel = 77;
	ObjectTypeClass::DestroyVoxelCaches();
	Check("caches: all emptied", first.VoxelMainCache.IndexTable == nullptr && first.VoxelMainCache.IndexCount == 0
		&& first.VoxelTurretBarrelCache.IndexTable == nullptr && second.VoxelShadowCache.IndexCount == 0
		&& second.VoxelShadowCache.IndexSize == 0 && !second.VoxelShadowCache.IsSorted);
	Check("caches: the level back to the baseline", ObjectTypeClass::VoxelCacheLevel == 3);
	ObjectTypeClass::VoxelCacheBaseline = 0;
	ObjectTypeClass::VoxelCacheLevel = 0;
	while (ObjectTypeClass::Array.Count > count) {
		ObjectTypeClass::Array.RemoveItem(ObjectTypeClass::Array.Count - 1);
	}

	// 0x5F9B60 by itself.
	IndexClass<VoxelCacheStruct *> cache;
	cache.Add_Index(9, nullptr);
	cache.Is_Present(9);
	cache.Clear();
	Check("clear: everything forgotten", cache.IndexTable == nullptr && cache.IndexCount == 0 && cache.IndexSize == 0
		&& !cache.IsSorted && cache.Archive == nullptr);
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestReadArmorType();
	TestMotLib();
	TestLoadFromINI(scenario);
	TestLoadVoxel();
	TestChargerParts();
	TestConstructNoInit();
	TestSaveLoad();
	TestDestroyVoxelCaches();

	for (std::string const & name : Written) {
		std::remove(name.c_str());
	}
	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
