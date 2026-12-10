// An object read back from a saved game (wave 11b, middle range).
// VERIFIES 0x5F5E80 (ObjectClass::Load)
//
// Expected values by hand from the disassembly. AbstractClass's part
// (Internal_Load / Internal_Save) and the swizzle manager are separately
// verified; the image is written by ObjectClass's Pack_Image (not a game
// function) and checked here at the original offsets. Pointers travel as
// the four bytes a saved game holds; the stand-in addresses are small
// numbers the swizzle manager maps to real objects after the load.
#include "fakes.h"

#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"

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

long const E_FAIL_ = static_cast<long>(0x80004005u);
// An HRESULT by its 32 bits (the code keeps both sign forms of a long).
bool Is(long result, unsigned value)
{
	return static_cast<unsigned>(result) == value;
}

// A stream over a byte vector. Call number FailAt (reads and writes
// counted from 1) fails with E_FAIL and moves nothing.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Calls == FailAt) {
			return E_FAIL_;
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
		if (++Calls == FailAt) {
			return E_FAIL_;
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
	int Calls = 0;
	int FailAt = 0;
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

// An object of ObjectClass's own size, or of a smaller one.
struct Thing : FakeObject
{
	explicit Thing(int size = 0xAC) : Bytes(size) {}
	int Size() const override { return Bytes; }
	// The stand-in pointers are taken back before the destructor reaches
	// them.
	void Forget()
	{
		NextObject = nullptr;
		AttachedTag = nullptr;
		AttachedBomb = nullptr;
		Parachute = nullptr;
		LineTrailer = nullptr;
		IsInLogic = false;
		LastLayer = Layer::None;
	}
	int Bytes;
};

void Fill(Thing & thing)
{
	thing.UniqueID = 31;
	thing.unknown_24 = 0x24;
	thing.unknown_28 = 0x28;
	thing.FallRate = -3;
	thing.NextObject = Fake<ObjectClass>(0x1000);
	thing.AttachedTag = Fake<TagClass>(0x2000);
	thing.AttachedBomb = Fake<BombClass>(0x3000);
	thing.CustomSound = 7;
	thing.BombVisible = true;
	thing.Health = 123;
	thing.EstimatedHealth = 120;
	thing.IsOnMap = true;
	thing.unknown_78 = 5;
	thing.unknown_7C = 6;
	thing.NeedsRedraw = true;
	thing.InLimbo = false;
	thing.InOpenToppedTransport = true;
	thing.IsSelected = true;
	thing.HasParachute = true;
	thing.Parachute = Fake<AnimClass>(0x4000);
	thing.OnBridge = true;
	thing.IsFallingDown = true;
	thing.WasFallingDown = true;
	thing.IsABomb = true;
	thing.IsAlive = true;
	thing.LastLayer = Layer::Ground;
	thing.IsInLogic = true;
	thing.IsVisible = false;
	thing.Location = CoordStruct{1000, -2000, 300};
	thing.LineTrailer = Fake<LineTrail>(0x5000);
}

void TestLoad()
{
	static int objects[4];
	MemStream stream;
	{
		Thing saved;
		Fill(saved);
		Check("image: written", saved.Internal_Save(&stream, 0) == 0 && stream.Bytes.size() == 4 + 0xAC);
		saved.Forget();
	}
	// The image at the original offsets (after the four-byte id).
	Check("image: the words", stream.Word(4 + 0x10) == 31 && stream.Word(4 + 0x2C) == 0xFFFFFFFDu
		&& stream.Word(4 + 0x30) == 0x1000 && stream.Word(4 + 0x34) == 0x2000 && stream.Word(4 + 0x38) == 0x3000
		&& stream.Word(4 + 0x6C) == 123 && stream.Word(4 + 0x88) == 0x4000 && stream.Word(4 + 0x94) == 2
		&& stream.Word(4 + 0x9C) == 1000 && stream.Word(4 + 0xA0) == 0xFFFFF830u && stream.Word(4 + 0xA8) == 0x5000);
	Check("image: the flags", stream.Bytes[4 + 0x68] == 1 && stream.Bytes[4 + 0x74] == 1 && stream.Bytes[4 + 0x81] == 0
		&& stream.Bytes[4 + 0x84] == 1 && stream.Bytes[4 + 0x8F] == 1 && stream.Bytes[4 + 0x98] == 1);

	Thing loaded;
	loaded.AmbientSoundController.Stamp = 98;
	loaded.AmbientSoundController.AudioIndex = nullptr;
	loaded.CustomSoundController.Stamp = 99;
	loaded.CustomSoundController.Unused = 4;
	loaded.LineTrailer = nullptr;
	stream.Calls = 0;
	Check("load: 0, two reads", loaded.Load(&stream) == 0 && stream.Calls == 2);
	Check("load: the plain fields", loaded.UniqueID == 31 && loaded.unknown_24 == 0x24 && loaded.FallRate == -3
		&& loaded.CustomSound == 7 && loaded.BombVisible && loaded.Health == 123 && loaded.EstimatedHealth == 120
		&& loaded.IsOnMap && loaded.unknown_78 == 5 && loaded.unknown_7C == 6 && loaded.NeedsRedraw
		&& !loaded.InLimbo && loaded.InOpenToppedTransport && loaded.IsSelected && loaded.HasParachute
		&& loaded.OnBridge && loaded.IsFallingDown && loaded.WasFallingDown && loaded.IsABomb && loaded.IsAlive
		&& loaded.LastLayer == Layer::Ground && loaded.IsInLogic && !loaded.IsVisible
		&& loaded.Location.X == 1000 && loaded.Location.Y == -2000 && loaded.Location.Z == 300);
	Check("load: the pointers handed over (cleared until resolved)", loaded.NextObject == nullptr
		&& loaded.AttachedTag == nullptr && loaded.AttachedBomb == nullptr && loaded.Parachute == nullptr);
	Check("load: the line trail cleared", loaded.LineTrailer == nullptr);
	Check("load: both sound handles made anew", loaded.AmbientSoundController.Stamp == 0
		&& loaded.AmbientSoundController.Event == nullptr && loaded.AmbientSoundController.EventType == nullptr
		&& loaded.AmbientSoundController.AudioIndex == &AudioIDXData::Instance
		&& loaded.CustomSoundController.Stamp == 0
		&& loaded.CustomSoundController.AudioIndex == &AudioIDXData::Instance);
	Check("load: the constructor leaves Unused", loaded.CustomSoundController.Unused == 4);
	// abstractclass.h declares +0x18 an int, so it is not handed over yet.
	Check("load: +0x18 as read", loaded.Unknown18 == 0);

	SwizzleManagerClass::Instance.Here_I_Am(0x1000, &objects[0]);
	SwizzleManagerClass::Instance.Here_I_Am(0x2000, &objects[1]);
	SwizzleManagerClass::Instance.Here_I_Am(0x3000, &objects[2]);
	SwizzleManagerClass::Instance.Here_I_Am(0x4000, &objects[3]);
	SwizzleManagerClass::Instance.Reset();
	Check("load: resolved to the announced objects",
		loaded.NextObject == reinterpret_cast<ObjectClass *>(&objects[0])
		&& loaded.AttachedTag == reinterpret_cast<TagClass *>(&objects[1])
		&& loaded.AttachedBomb == reinterpret_cast<BombClass *>(&objects[2])
		&& loaded.Parachute == reinterpret_cast<AnimClass *>(&objects[3]));
	loaded.Forget();
}

void TestLoadFails()
{
	{
		// No stream: AbstractClass's E_POINTER, nothing touched.
		Thing thing;
		thing.LineTrailer = Fake<LineTrail>(0x5000);
		thing.CustomSoundController.Stamp = 9;
		Check("no stream: E_POINTER, untouched", Is(thing.Load(nullptr), 0x80004003u)
			&& Id(thing.LineTrailer) == 0x5000 && thing.CustomSoundController.Stamp == 9);
		thing.Forget();
	}
	{
		// A failed image read: the failure, nothing swizzled or remade.
		MemStream stream;
		{
			Thing saved;
			Fill(saved);
			saved.Internal_Save(&stream, 0);
			saved.Forget();
		}
		stream.Calls = 0;
		stream.FailAt = 2;
		Thing thing;
		thing.NextObject = Fake<ObjectClass>(0x7000);
		thing.LineTrailer = Fake<LineTrail>(0x5000);
		thing.CustomSoundController.Stamp = 9;
		Check("failed read: the failure", Is(thing.Load(&stream), 0x80004005u));
		Check("failed read: untouched", Id(thing.NextObject) == 0x7000 && Id(thing.LineTrailer) == 0x5000
			&& thing.CustomSoundController.Stamp == 9 && thing.Health != 123);
		thing.Forget();
		SwizzleManagerClass::Instance.Reset();
	}
	{
		// An image smaller than ObjectClass's carries AbstractClass's part
		// only.
		MemStream stream;
		Thing small(0x24);
		small.UniqueID = 8;
		small.Health = 50;
		Check("small: written", small.Internal_Save(&stream, 0) == 0 && stream.Bytes.size() == 4 + 0x24
			&& stream.Word(4 + 0x10) == 8);
		Thing back(0x24);
		back.Health = 7;
		Check("small: loaded, ObjectClass's fields kept", back.Load(&stream) == 0 && back.UniqueID == 8
			&& back.Health == 7);
		back.Forget();
		small.Forget();
		SwizzleManagerClass::Instance.Reset();
	}
}

} // namespace

int main()
{
	TestLoad();
	TestLoadFails();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
