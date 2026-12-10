// Small slots of the upper range's classes (wave 19b): SmudgeTypeClass's
// INI reader and DrawIt, the Load slots of SmudgeClass, TemporalClass and
// ParasiteClass (each read back from its Save through the in-memory stream
// of tests/w15u_memstorage.h), TechnoTypeClass::GetSizeMax, RefCounted's
// slot 1 and deleting destructor, RawFileClass's deleting destructor and
// SuperClass's What_Am_I. Expected values by hand from the disassembly:
// the INI keys and the file name each reader asks for, the smudge part's
// offset (row 1, column 2 of a 3-wide smudge: 30 pixels left, 45 up), the
// swizzle requests in the order the Loads hand pointers over, the size sum
// (four bytes per list and per entry, the low dword only).
// VERIFIES 0x6B56D0
// VERIFIES 0x6B55F0
// VERIFIES 0x6B4EA0
// VERIFIES 0x71A660
// VERIFIES 0x6295B0
// VERIFIES 0x7170A0
// VERIFIES 0x65D690
// VERIFIES 0x65D6A0
// VERIFIES 0x65D3A0
// VERIFIES 0x6CE1F0
#include "w10a_world.h"
#include "w12u_shapespy.h"
#include "w15u_memstorage.h"

#include "anim/animclass.h"
#include "file/rawfileclass.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "runtime/refcountptr.h"
#include "smudge/smudgeclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "temporal/temporalclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

using W10a::Check;
using W10a::CheckIs;

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

struct Tape
{
	std::vector<unsigned char> Bytes;
	int Live = 0;
	int Commits = 0;
	W15uStorage::MemoryStream * Open() { return new W15uStorage::MemoryStream(Bytes, Live, Commits); }
};

template<class T>
long SaveTo(T & object, Tape & tape)
{
	W15uStorage::MemoryStream * const out = tape.Open();
	long const result = object.Save(out, 0);
	out->Release();
	return result;
}

template<class T>
long LoadFrom(T & object, Tape & tape)
{
	W15uStorage::MemoryStream * const in = tape.Open();
	long const result = object.Load(in);
	in->Release();
	return result;
}

// A stream whose every read fails.
struct Failing : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(0x80030003u); }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
};

long const ReadFault = static_cast<long>(0x80030003u);

// Where the last request will write the object found.
void * LastSlot()
{
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	return old.Count > 0 ? old.Items[old.Count - 1].Pointer : nullptr;
}

std::vector<unsigned> Requests()
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

void WriteFile(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		Check("cannot write a test file", false);
		return;
	}
	std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
}

bool Holds(void const * data, std::vector<unsigned char> const & bytes)
{
	return data != nullptr && std::memcmp(data, bytes.data(), bytes.size()) == 0;
}

void TestSmudgeTypeINI()
{
	ScenarioClass::Instance->Theater = 0; // temperate: "TEM"
	CCINIClass ini;
	ini.WriteString("W19USMG", "Crater", "yes");
	ini.WriteString("W19USMG", "Width", "3");
	ini.WriteString("W19USMG", "Height", "2");
	ini.WriteString("W19USMH", "Burn", "yes");
	CCINIClass::INI_Art.WriteString("W19USMG", "Theater", "yes");
	std::vector<unsigned char> const theaterBytes{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
	std::vector<unsigned char> const plainBytes{21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
	WriteFile("W19USMG.TEM", theaterBytes);
	WriteFile("W19USMH.SHP", plainBytes);

	// A theater type: the section's keys, the current values the defaults
	// (Burn kept), and "<ImageFile>.TEM" fetched whole.
	SmudgeTypeClass theater;
	std::strcpy(theater.ID, "W19USMG");
	std::strcpy(theater.ImageFile, "W19USMG");
	theater.Burn = true;
	theater.Width = 1;
	theater.Height = 1;
	Check("smudge ini: true", theater.LoadFromINI(&ini));
	Check("smudge ini: the keys", theater.Crater && theater.Burn && theater.Width == 3 && theater.Height == 2);
	Check("smudge ini: the theater flag from the art", theater.Theater);
	Check("smudge ini: <ImageFile>.TEM read whole into Image", Holds(theater.Image, theaterBytes));
	theater.Image = nullptr; // the cache keeps it

	// A plain type: "<ImageFile>.SHP".
	SmudgeTypeClass plain;
	std::strcpy(plain.ID, "W19USMH");
	std::strcpy(plain.ImageFile, "W19USMH");
	plain.Crater = true;
	Check("smudge ini (plain): true", plain.LoadFromINI(&ini));
	Check("smudge ini (plain): Burn read, Crater kept", plain.Burn && plain.Crater && !plain.Theater);
	// ObjectTypeClass's reader fetched the same name as a shape first; the
	// cache answers that node again.
	Check("smudge ini (plain): <ImageFile>.SHP", plain.Image != nullptr
		&& plain.Image == MixFileClass::Retrieve("W19USMH.SHP", false));
	plain.Image = nullptr;

	// No section: ObjectTypeClass's reader refuses, nothing more is read.
	SmudgeTypeClass missing;
	std::strcpy(missing.ID, "W19USMX");
	std::strcpy(missing.ImageFile, "W19USMG");
	missing.Width = 5;
	Check("smudge ini (no section): false, nothing read", !missing.LoadFromINI(&ini) && missing.Width == 5
		&& missing.Image == nullptr);

	std::remove("W19USMG.TEM");
	std::remove("W19USMH.SHP");
}

// DrawIt: frame 0 through the cell's palette, moved back to the smudge's
// first cell.
void TestSmudgeTypeDraw(W10a::World & world)
{
	world.Reset();
	ShapeSpy::Spy spy;
	ShapeSpy::Palette spyPalette;
	ShapeSpy::Sprite sprite(0, 0, 2);
	spy.Watch(sprite);
	LightConvertClass * const palette = spyPalette.Get();
	CellClass & cell = world.At(5, 6);
	cell.LightConvert = palette;
	cell.Intensity_Terrain = 0xFFF0; // read as a signed word: -16

	SmudgeTypeClass type;
	type.Width = 3;
	RectangleStruct const bounds{0, 0, 640, 400};
	CellStruct const where{5, 6};
	Point2D const point{100, 200};

	// No image: nothing drawn.
	type.Image = nullptr;
	type.DrawIt(&point, &bounds, 5, 0, &where);
	Check("smudge draw: no image, nothing drawn", spy.Count() == 0);

	SHPStruct * const picture = sprite.Get();
	type.Image = picture;
	type.DrawIt(&point, &bounds, 5, 0, &where);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws();
	Check("smudge draw: one call", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & draw = draws[0];
		// Part 5 of a 3-wide smudge: row 1, column 2; X += (1 - 2) * 60 / 2,
		// Y += (1 + 2) * -15.
		Check("smudge draw: frame 0 of the image through the cell's palette onto the temporary surface",
			draw.Target == DSurface::Temp && draw.Convert == palette && draw.Shape == picture && draw.Frame == 0);
		CheckIs("smudge draw: X moved back", draw.Where.X, 70);
		CheckIs("smudge draw: Y moved back", draw.Where.Y, 155);
		int const zAdjust = -1 - TacticalClass::AdjustForZ(0);
		Check("smudge draw: the rest of the call", draw.Entry == spyPalette.EntryFor(0xE00) && draw.Remap == nullptr
			&& draw.Depth == ShapeSpy::Spy::DepthAt(draw.Pixel.Y, zAdjust, 0) && draw.Brightness == -16
			&& draw.Tint == 0);
	}

	// Part 0: no offset; the height lowers the depth by its AdjustForZ.
	spy.Clear();
	type.DrawIt(&point, &bounds, 0, 104, &where);
	draws = spy.Draws();
	Check("smudge draw (part 0): one call", draws.size() == 1);
	if (draws.size() == 1) {
		Check("smudge draw (part 0): at the point", draws[0].Where.X == 100 && draws[0].Where.Y == 200);
		int const zAdjust = -1 - TacticalClass::AdjustForZ(104);
		Check("smudge draw (part 0): depth by the height",
			draws[0].Depth == ShapeSpy::Spy::DepthAt(draws[0].Pixel.Y, zAdjust, 0));
	}

	// A part one row down at column 0 (3 of 3 wide): 30 right, 15 up.
	spy.Clear();
	type.DrawIt(&point, &bounds, 3, 0, &where);
	draws = spy.Draws();
	Check("smudge draw (part 3): one call", draws.size() == 1);
	if (draws.size() == 1) {
		Check("smudge draw (part 3): moved", draws[0].Where.X == 130 && draws[0].Where.Y == 185);
	}
	type.Image = nullptr;
	cell.LightConvert = nullptr;
	cell.Intensity_Terrain = 0;
}

void TestSmudgeLoad()
{
	SmudgeClass source;
	source.Type = Fake<SmudgeTypeClass>(0x1234560u);
	Tape tape;
	Check("smudge save: 0", SaveTo(source, tape) == 0);
	ClearSwizzles();
	SmudgeClass loaded;
	Check("smudge load: 0", LoadFrom(loaded, tape) == 0);
	std::vector<unsigned> const ids = Requests();
	Check("smudge load: the type's id last to the swizzle manager", !ids.empty() && ids.back() == 0x1234560u);
	Check("smudge load: the type cleared until the swizzle manager writes it",
		loaded.Type == nullptr && LastSlot() == &loaded.Type);
	source.Type = nullptr;
	ClearSwizzles();

	Failing reader;
	SmudgeClass failed;
	Check("smudge load: a failed read answers its HRESULT", failed.Load(&reader) == ReadFault && Requests().empty());
	ClearSwizzles();
}

void TestTemporalLoad()
{
	TemporalClass source;
	source.Owner = Fake<TechnoClass>(0x1110u);
	source.Target = Fake<TechnoClass>(0x2220u);
	source.unknown_pointer_38 = Fake<void>(0x3330u);
	source.SourceSW = Fake<SuperClass>(0x4440u);
	source.NextTemporal = Fake<TemporalClass>(0x5550u);
	source.PrevTemporal = Fake<TemporalClass>(0x6660u);
	source.LifeTimer.StartTime = 77;
	source.LifeTimer.TimeLeft = 33;
	source.WarpRemaining = 900;
	source.WarpPerStep = 45;
	Tape tape;
	Check("temporal save: 0", SaveTo(source, tape) == 0);
	CheckIs("temporal save: the id and 0x50 bytes", static_cast<long long>(tape.Bytes.size()), 4 + 0x50);
	ClearSwizzles();
	TemporalClass loaded;
	Check("temporal load: 0", LoadFrom(loaded, tape) == 0);
	std::vector<unsigned> const expected{0x1110u, 0x2220u, 0x5550u, 0x6660u, 0x3330u, 0x4440u};
	Check("temporal load: Owner, Target, Next, Prev, +0x38, SourceSW to the swizzle manager", Requests() == expected);
	Check("temporal load: the timer and the warp", loaded.LifeTimer.StartTime == 77 && loaded.LifeTimer.TimeLeft == 33
		&& loaded.WarpRemaining == 900 && loaded.WarpPerStep == 45);
	Check("temporal load: the pointers cleared until the swizzle manager writes them", loaded.Owner == nullptr
		&& loaded.SourceSW == nullptr && loaded.PrevTemporal == nullptr && LastSlot() == &loaded.SourceSW);
	ClearSwizzles();
	TemporalClass * const objects[] = {&source, &loaded};
	for (TemporalClass * object : objects) {
		object->Owner = object->Target = nullptr;
		object->unknown_pointer_38 = nullptr;
		object->SourceSW = nullptr;
		object->NextTemporal = object->PrevTemporal = nullptr;
	}

	Failing reader;
	TemporalClass failed;
	Check("temporal load: a failed read answers its HRESULT", failed.Load(&reader) == ReadFault && Requests().empty());
	ClearSwizzles();
}

void TestParasiteLoad()
{
	int const parasites = ParasiteClass::Array.Count;
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	int const watching = watchers.Count;
	{
		ParasiteClass source(nullptr);
		source.Owner = Fake<FootClass>(0x1010u);
		source.Victim = Fake<FootClass>(0x2020u);
		source.GrappleAnim = Fake<AnimClass>(0x3030u);
		source.SuppressionTimer.TimeLeft = 9;
		source.DamageDeliveryTimer.TimeLeft = 8;
		source.GrappleState = 2;
		source.GrappleAnimFrame = 5;
		source.GrappleAnimDelay = 6;
		source.GrappleAnimGotInvalid = true;
		Tape tape;
		Check("parasite save: 0", SaveTo(source, tape) == 0);
		CheckIs("parasite save: the id and 0x58 bytes", static_cast<long long>(tape.Bytes.size()), 4 + 0x58);
		ClearSwizzles();
		Unsorted::CurrentFrame = 345;
		ParasiteClass loaded(nullptr);
		int const before = watchers.Count;
		Check("parasite load: 0", LoadFrom(loaded, tape) == 0);
		std::vector<unsigned> const expected{0x1010u, 0x2020u, 0x3030u};
		Check("parasite load: Owner, Victim, GrappleAnim to the swizzle manager", Requests() == expected);
		Check("parasite load: both timers started now with no time left",
			loaded.SuppressionTimer.StartTime == 345 && loaded.SuppressionTimer.TimeLeft == 0
			&& loaded.DamageDeliveryTimer.StartTime == 345 && loaded.DamageDeliveryTimer.TimeLeft == 0);
		Check("parasite load: the grapple fields", loaded.GrappleState == 2 && loaded.GrappleAnimFrame == 5
			&& loaded.GrappleAnimDelay == 6 && loaded.GrappleAnimGotInvalid);
		Check("parasite load: with a grapple animation it watches the animations",
			watchers.Count == before + 1 && watchers.Items[watchers.Count - 1] == &loaded);
		watchers.Count = before;
		ClearSwizzles();

		// No grapple animation: not added.
		source.GrappleAnim = nullptr;
		Tape plain;
		SaveTo(source, plain);
		ParasiteClass second(nullptr);
		Check("parasite load (no animation): 0, not watching", LoadFrom(second, plain) == 0 && watchers.Count == before);
		ClearSwizzles();

		Failing reader;
		ParasiteClass failed(nullptr);
		failed.SuppressionTimer.TimeLeft = 4;
		Check("parasite load: a failed read answers its HRESULT, nothing reset",
			failed.Load(&reader) == ReadFault && failed.SuppressionTimer.TimeLeft == 4 && Requests().empty());
		ClearSwizzles();
		ParasiteClass * const objects[] = {&source, &loaded, &second, &failed};
		for (ParasiteClass * object : objects) {
			object->Owner = object->Victim = nullptr;
			object->GrappleAnim = nullptr;
			object->GrappleAnimGotInvalid = false;
		}
	}
	Unsorted::CurrentFrame = 100;
	Check("parasite: the arrays as they were", ParasiteClass::Array.Count == parasites && watchers.Count == watching);
}

void TestTechnoTypeSizeMax()
{
	UnitTypeClass type;
	unsigned long long size = 0xDEADBEEF00000000ull;
	Check("size max: 0", type.GetSizeMax(&size) == 0);
	// AbstractClass's answer (the size and four bytes of id), then 18
	// lists of four bytes each.
	unsigned long long const empty = static_cast<unsigned>(type.Size()) + 4u + 18u * 4u;
	Check("size max: the image, the id and 18 empty lists", size == empty);

	type.VoiceSelect.Count = 3;
	type.DieSound.Count = 1;
	type.DestroyParticleSystems.Count = 2;
	type.Prerequisite.Count = 7; // not counted
	type.DebrisMaximums.Count = 0x3FFFFFFF; // its 4 + 4 * count wraps the low dword
	size = 0;
	Check("size max (lists): 0", type.GetSizeMax(&size) == 0);
	unsigned const low = static_cast<unsigned>(empty) + 3u * 4u + 4u + 2u * 4u + 0x3FFFFFFFu * 4u;
	Check("size max (lists): the entries counted, the low dword wrapped, the high half 0", size == low);
	type.VoiceSelect.Count = 0;
	type.DieSound.Count = 0;
	type.DestroyParticleSystems.Count = 0;
	type.Prerequisite.Count = 0;
	type.DebrisMaximums.Count = 0;

	Check("size max: no pointer, E_POINTER", type.GetSizeMax(nullptr) == static_cast<long>(0x80004003u));
}

int destroyed = 0;

class Counted final : public RefCounted
{
public:
	~Counted() override { ++destroyed; }
};

void TestRefCounted()
{
	Counted * const object = new Counted;
	Check("ref counted slot 1: false", !object->Unknown_04(1) && !object->Unknown_04(0));
	RefCounted * const base = object;
	delete base; // the deleting destructor through the base
	Check("ref counted: the deleting destructor reached the class's", destroyed == 1);
}

void TestRawFileDelete()
{
	WriteFile("w19u_raw.bin", {1, 2, 3});
	RawFileClass * const file = new RawFileClass("w19u_raw.bin");
	Check("raw file: opened", file->Open(FileAccessMode::Read));
	FileClass * const base = file;
	delete base; // closes the handle on the way
	Check("raw file: the file can go after the deleting destructor", std::remove("w19u_raw.bin") == 0);
}

void TestSuperWhatAmI()
{
	SuperClass super{};
	Check("super: What_Am_I 0x39", super.What_Am_I() == AbstractType::Super
		&& static_cast<int>(super.What_Am_I()) == 0x39);
}

} // namespace

int main()
{
	// The test's files in a directory of its own.
	mkdir("w19u_slots.d", 0755);
	if (chdir("w19u_slots.d") != 0) {
		std::printf("FAIL cannot enter w19u_slots.d\n");
		return 1;
	}
	static W10a::World world;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestSmudgeTypeINI();
	TestSmudgeTypeDraw(world);
	TestSmudgeLoad();
	TestTemporalLoad();
	TestParasiteLoad();
	TestTechnoTypeSizeMax();
	TestRefCounted();
	TestRawFileDelete();
	TestSuperWhatAmI();

	MixFileClass::DestroyCache();
	MixFileClass::CacheRoot = savedRoot;
	if (chdir("..") == 0) {
		rmdir("w19u_slots.d");
	}
	if (W10a::failures == 0) {
		std::printf("ok\n");
	}
	return W10a::failures == 0 ? 0 : 1;
}
