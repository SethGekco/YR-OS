// OverlayClass's and OverlayTypeClass's stream slots and OverlayClass's
// destructor (wave 14b, middle range).
// VERIFIES 0x5FD8F0
// VERIFIES 0x5FD950
// VERIFIES 0x5FDF70
// VERIFIES 0x5FEAF0
// VERIFIES 0x5FEC10
// Expected values by hand from the disassembly. The images are written by
// the Pack_Image overrides (not game functions) and checked at the original
// offsets. The shapes OverlayTypeClass::Load fetches are put in
// MixFileClass::Retrieve's cache beforehand under the names worked out by
// hand (the theaters' extensions and letters from the table at 0x7E1BC6),
// so no file is read.
#include "fakes.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "layer/layerclass.h"
#include "mix/mixfileclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cctype>
#include <cstdint>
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
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Fail) {
			return Failed;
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
		return static_cast<unsigned>(Bytes[at]) | static_cast<unsigned>(Bytes[at + 1]) << 8
			| static_cast<unsigned>(Bytes[at + 2]) << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	bool Fail = false;
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

// A shape remembered by Retrieve under `name` (its upper-cased CRC).
void Remember(char const * name, void * data)
{
	char upper[260];
	std::strncpy(upper, name, sizeof upper - 1);
	upper[sizeof upper - 1] = '\0';
	for (char * p = upper; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
	CRCEngine crc;
	auto * const node = static_cast<MixFileClass::CacheNode *>(::operator new(sizeof(MixFileClass::CacheNode)));
	node->ID = static_cast<int>(crc(upper, static_cast<int>(std::strlen(upper))));
	node->Data = data;
	MixFileClass::CacheInsert(node, &MixFileClass::CacheRoot);
}

void TestOverlaySaveLoad()
{
	static int typeStandIn;
	MemStream stream;
	{
		OverlayClass saved;
		saved.UniqueID = 41;
		saved.Health = 77;
		saved.Type = Fake<OverlayTypeClass>(0x1234);
		Check("overlay save: AbstractClass's answer", saved.Save(&stream, 0) == 0);
		Check("overlay save: the id and 0xB0 bytes, Type at +0xAC", stream.Bytes.size() == 4 + 0xB0
			&& stream.Word(4 + 0x10) == 41 && stream.Word(4 + 0x6C) == 77 && stream.Word(4 + 0xAC) == 0x1234);
		saved.Type = nullptr;
	}
	MemStream failing;
	failing.Fail = true;
	{
		OverlayClass saved;
		Check("overlay save: a failed write is the answer", saved.Save(&failing, 0) == Failed);
	}

	OverlayClass loaded;
	loaded.Type = Fake<OverlayTypeClass>(0x9999);
	Check("overlay load: 0", loaded.Load(&stream) == 0);
	Check("overlay load: ObjectClass's fields", loaded.UniqueID == 41 && loaded.Health == 77);
	Check("overlay load: Type handed over", loaded.Type == nullptr);
	SwizzleManagerClass::Instance.Here_I_Am(0x1234, &typeStandIn);
	SwizzleManagerClass::Instance.Reset();
	Check("overlay load: Type resolved", loaded.Type == reinterpret_cast<OverlayTypeClass *>(&typeStandIn));
	loaded.Type = nullptr;

	// A failed read: the failure, Type not handed over.
	OverlayClass kept;
	kept.Type = Fake<OverlayTypeClass>(0x5555);
	Check("overlay load: failed read answered", kept.Load(&failing) == Failed);
	Check("overlay load: failed read keeps Type", kept.Type == Fake<OverlayTypeClass>(0x5555)
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	kept.Type = nullptr;
	ClearSwizzles();
}

bool Holds(LayerClass const & layer, void const * object)
{
	for (int i = 0; i < layer.Count; ++i) {
		if (layer.Items[i] == object) {
			return true;
		}
	}
	return false;
}

void TestOverlayDestructor()
{
	bool const savedActive = Game::IsActive;
	int const before = OverlayClass::Array.Count;
	LayerClass & ground = LayerArray[static_cast<int>(Layer::Ground)];
	int const groundBefore = ground.Count;

	// The game not running: out of Array, the map not asked (the layer
	// keeps its entry, compared only).
	Game::IsActive = false;
	OverlayClass * first = new OverlayClass;
	OverlayClass * second = new OverlayClass;
	OverlayClass::Array.AddItem(first);
	OverlayClass::Array.AddItem(second);
	first->InLimbo = false;
	first->LastLayer = Layer::Ground;
	ground.AddItem(first);
	void const * const firstAddress = first;
	delete first;
	Check("dtor: left Array, the other kept", OverlayClass::Array.Count == before + 1
		&& OverlayClass::Array.Items[before] == second);
	Check("dtor: no Limbo outside a game", Holds(ground, firstAddress));
	ground.Count = groundBefore;

	// The game running: ObjectClass::Limbo takes it out of its layer.
	Game::IsActive = true;
	second->InLimbo = false;
	second->LastLayer = Layer::Ground;
	ground.AddItem(second);
	void const * const secondAddress = second;
	delete second;
	Check("dtor: left Array", OverlayClass::Array.Count == before);
	Check("dtor: Limbo in a game (out of the layer)", !Holds(ground, secondAddress) && ground.Count == groundBefore);
	ground.Count = groundBefore;

	// Not in Array: nothing removed.
	OverlayClass * stray = new OverlayClass;
	OverlayClass * member = new OverlayClass;
	OverlayClass::Array.AddItem(member);
	delete stray;
	Check("dtor: a stray leaves Array alone", OverlayClass::Array.Count == before + 1
		&& OverlayClass::Array.Items[before] == member);
	Game::IsActive = false;
	delete member;
	Check("dtor: back to the start", OverlayClass::Array.Count == before);
	Game::IsActive = savedActive;
}

// Saves a type with the given image fields and loads it into `loaded`.
long SaveAndLoad(OverlayTypeClass & loaded, char const * imageFile, bool theaterFlag, bool newTheater,
	bool imageLoaded)
{
	OverlayTypeClass saved;
	std::strcpy(saved.ImageFile, imageFile);
	saved.Theater = theaterFlag;
	saved.NewTheater = newTheater;
	saved.ImageLoaded = imageLoaded;
	saved.AmbientSound = -1;
	MemStream stream;
	saved.Save(&stream, 0);
	long const result = loaded.Load(&stream);
	ClearSwizzles();
	return result;
}

void TestOverlayTypeSaveLoad(ScenarioClass & scenario)
{
	// Save: the image with the overlay's keys at their offsets.
	OverlayTypeClass saved;
	saved.ArrayIndex = 12;
	saved.Land = static_cast<LandType>(5);
	saved.CellAnim = Fake<AnimTypeClass>(0x4321);
	saved.DamageLevels = 3;
	saved.Strength = 250;
	saved.Wall = true;
	saved.IsVeins = true;
	saved.ImageLoaded = true;
	saved.IsARock = true;
	saved.RadarColor = ColorStruct{10, 20, 30};
	saved.AmbientSound = -1;
	std::strcpy(saved.ImageFile, "W14MNONE");
	MemStream stream;
	Check("type save: 0", saved.Save(&stream, 1) == 0);
	Check("type save: the id and 0x2BC bytes", stream.Bytes.size() == 4 + 0x2BC);
	Check("type save: the words", stream.Word(4 + 0x294) == 12 && stream.Word(4 + 0x298) == 5
		&& stream.Word(4 + 0x29C) == 0x4321 && stream.Word(4 + 0x2A0) == 3 && stream.Word(4 + 0x2A4) == 250);
	Check("type save: the flags", stream.Bytes[4 + 0x2A8] == 1 && stream.Bytes[4 + 0x2A9] == 0
		&& stream.Bytes[4 + 0x2AE] == 1 && stream.Bytes[4 + 0x2AF] == 1 && stream.Bytes[4 + 0x2B5] == 1
		&& stream.Bytes[4 + 0x2B6] == 10 && stream.Bytes[4 + 0x2B8] == 30);
	saved.CellAnim = nullptr;
	MemStream failing;
	failing.Fail = true;
	Check("type save: a failed write is the answer", saved.Save(&failing, 0) == Failed);

	// Load with ImageLoaded: the keys back, CellAnim handed over, no shape
	// fetched (the name "W14MNONE.SHP" is not remembered anyway).
	static int animStandIn;
	scenario.Theater = 0;
	OverlayTypeClass loaded;
	Check("type load: 0", loaded.Load(&stream) == 0);
	Check("type load: the keys", loaded.ArrayIndex == 12 && static_cast<int>(loaded.Land) == 5
		&& loaded.DamageLevels == 3 && loaded.Strength == 250 && loaded.Wall && !loaded.Tiberium && loaded.IsVeins
		&& loaded.ImageLoaded && loaded.IsARock && loaded.RadarColor.G == 20);
	Check("type load: CellAnim handed over", loaded.CellAnim == nullptr);
	SwizzleManagerClass::Instance.Here_I_Am(0x4321, &animStandIn);
	SwizzleManagerClass::Instance.Reset();
	Check("type load: CellAnim resolved", loaded.CellAnim == reinterpret_cast<AnimTypeClass *>(&animStandIn));
	loaded.CellAnim = nullptr;
	ClearSwizzles();
	Check("type load: a failed read answered", loaded.Load(&failing) == Failed);

	static SHPStruct urbanRock{};
	urbanRock.Width = 24;
	urbanRock.Height = 12;
	static SHPStruct snowWall{};
	snowWall.Width = 30;
	snowWall.Height = 15;
	static SHPStruct bareWall{};
	static SHPStruct plainRock{};
	plainRock.Width = 10;
	plainRock.Height = 10;
	Remember("GUROCK.SHP", &urbanRock);
	Remember("W14MWALL.SNO", &snowWall);
	Remember("W14MWALL", &bareWall);

	// Not ImageLoaded, no Theater flag, urban: LoadTheaterImage finds
	// neither "GAROCK.SHP" nor "GGROCK.SHP"; Load asks for ImageFile +
	// ".SHP" with the theater's letter (U) although NewTheater is clear.
	scenario.Theater = 2;
	{
		OverlayTypeClass type;
		Check("image: 0", SaveAndLoad(type, "GAROCK", false, false, false) == 0);
		Check("image: the theater letter, NewTheater or not", type.Image == &urbanRock && !type.ImageAllocated);
		type.Image = nullptr;
	}
	// ImageLoaded: nothing fetched by Load (the picture is demand-loaded).
	{
		OverlayTypeClass type;
		Check("image: ImageLoaded, 0", SaveAndLoad(type, "GAROCK", false, false, true) == 0);
		Check("image: ImageLoaded fetches nothing", type.Image == nullptr);
	}
	// A Theater type in the snow theater: ImageFile + ".SNO".
	scenario.Theater = 1;
	{
		OverlayTypeClass type;
		Check("image: Theater, 0", SaveAndLoad(type, "W14MWALL", true, false, false) == 0);
		Check("image: the theater's extension", type.Image == &snowWall);
		type.Image = nullptr;
	}
	// A theater outside the table: LoadTheaterImage keeps ".SHP" (nothing
	// remembered), Load's extension is foreign bytes in the executable,
	// the bare ImageFile with the fix.
	scenario.Theater = 9;
	if constexpr (Fixes::Enabled) {
		OverlayTypeClass type;
		Check("image: Theater outside the table, 0 (fix)", SaveAndLoad(type, "W14MWALL", true, false, false) == 0);
		Check("image: the bare ImageFile (fix)", type.Image == &bareWall);
		type.Image = nullptr;
	}
	// A shape LoadTheaterImage found is kept: Load fetches only for none.
	Remember("GAROCK.SHP", &plainRock);
	scenario.Theater = 2;
	{
		OverlayTypeClass type;
		Check("image: kept, 0", SaveAndLoad(type, "GAROCK", false, false, false) == 0);
		Check("image: LoadTheaterImage's shape kept", type.Image == &plainRock);
		type.Image = nullptr;
	}
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestOverlaySaveLoad();
	TestOverlayDestructor();
	TestOverlayTypeSaveLoad(scenario);

	MixFileClass::CacheFree(MixFileClass::CacheRoot);
	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = savedRules;
	if (failures == 0) {
		std::printf("w14m_overlay_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
