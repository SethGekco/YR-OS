// The particle type's INI section, its Save and Load, the colour list
// reader and the executable's vector functions for three-byte colours
// (wave 15a, rules agent). Expected values by hand from the pseudocode and
// the disassembly: the colour pieces cut as 0x476B20 cuts them (the first
// past its "(", the third without its last character), the zeroing of
// 0x478850, 0x478340 and 0x4784F0 (RGBClass's constructor inlined), the
// saved image at the class's offsets after the four address bytes.
// VERIFIES 0x476B20
// VERIFIES 0x478850
// VERIFIES 0x478340
// VERIFIES 0x4784F0
// VERIFIES 0x645A70
// VERIFIES 0x478220
// VERIFIES 0x4788E0
// VERIFIES 0x4786D0
// VERIFIES 0x645B10
// VERIFIES 0x477AC0
// VERIFIES 0x4782E0
// VERIFIES 0x478440
// VERIFIES 0x477900
// VERIFIES 0x478470
// VERIFIES 0x4785F0
// VERIFIES 0x4784C0
// VERIFIES 0x477930
// VERIFIES 0x477960
// VERIFIES 0x644F50
// VERIFIES 0x645660
// VERIFIES 0x6457A0
#include "ini/cciniclass.h"
#include "particle/particletypeclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/warheadtypeclass.h"
#include "w12a_typerules.h"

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

bool Is(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

// A stream that keeps what is written and reads it back in order; the
// read or write numbered `failAt` (from 1) and every later one fail.
struct Tape : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Reads >= FailReadAt && FailReadAt != 0) {
			return static_cast<long>(0x80004005u);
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
		if (++Writes >= FailWriteAt && FailWriteAt != 0) {
			return static_cast<long>(0x80004005u);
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
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Reads = 0;
	int Writes = 0;
	int FailReadAt = 0;
	int FailWriteAt = 0;
};

void TestVectors()
{
	// The constructor zeroes the caller's storage, and a new block.
	ColorStruct storage[3];
	std::memset(storage, 0x55, sizeof storage);
	{
		VectorClass<ColorStruct> given(3, storage);
		Check("ctor: the caller's storage zeroed", given.Items == storage && !given.IsAllocated && given.Capacity == 3
			&& Is(storage[0], 0, 0, 0) && Is(storage[2], 0, 0, 0));
		given.Items = nullptr; // not the vector's to free
	}
	VectorClass<ColorStruct> own(2);
	Check("ctor: a block of its own, zeroed", own.Items != nullptr && own.IsAllocated && own.Capacity == 2
		&& Is(own.Items[0], 0, 0, 0) && Is(own.Items[1], 0, 0, 0));

	// SetCapacity: the new block zeroed, the colours that fit copied.
	own.Items[0] = ColorStruct{1, 2, 3};
	own.Items[1] = ColorStruct{4, 5, 6};
	Check("SetCapacity: grown", own.SetCapacity(4) && own.Capacity == 4 && own.IsAllocated
		&& Is(own.Items[0], 1, 2, 3) && Is(own.Items[1], 4, 5, 6) && Is(own.Items[2], 0, 0, 0) && Is(own.Items[3], 0, 0, 0));
	ColorStruct outside[3];
	std::memset(outside, 0x77, sizeof outside);
	Check("SetCapacity: the caller's storage zeroed, then three copied", own.SetCapacity(3, outside)
		&& own.Items == outside && !own.IsAllocated && Is(outside[0], 1, 2, 3) && Is(outside[1], 4, 5, 6)
		&& Is(outside[2], 0, 0, 0));
	Check("SetCapacity: zero clears", own.SetCapacity(0) && own.Capacity == 0 && own.Items == outside);
	own.Items = nullptr;

	// The DynamicVectorClass: growth through its SetCapacity, Count held to
	// the capacity.
	DynamicVectorClass<ColorStruct> list(0, nullptr); // 0x645A70
	Check("dynamic ctor: empty, growth 10", list.Count == 0 && list.CapacityIncrement == 10 && list.Capacity == 0);
	list.AddItem(ColorStruct{9, 8, 7});
	list.AddItem(ColorStruct{6, 5, 4});
	list.AddItem(ColorStruct{3, 2, 1});
	Check("dynamic: grown by 10, the rest zero", list.Count == 3 && list.Capacity == 10 && Is(list.Items[3], 0, 0, 0)
		&& Is(list.Items[9], 0, 0, 0));
	Check("dynamic SetCapacity: Count held", list.SetCapacity(2) && list.Count == 2 && list.Capacity == 2
		&& Is(list.Items[1], 6, 5, 4));

	// Search and lookups.
	Check("FindItemIndex over the capacity", list.VectorClass<ColorStruct>::FindItemIndex(ColorStruct{6, 5, 4}) == 1);
	Check("dynamic FindItemIndex over Count", list.FindItemIndex(ColorStruct{6, 5, 4}) == 1
		&& list.FindItemIndex(ColorStruct{3, 2, 1}) == -1);
	Check("GetItemIndex", list.GetItemIndex(&list.Items[1]) == 1);
	Check("GetItem", Is(list.GetItem(0), 9, 8, 7));
	VectorClass<ColorStruct> uninitialized(1);
	uninitialized.IsInitialized = false;
	Check("FindItemIndex of a vector not initialized is 0",
		uninitialized.FindItemIndex(ColorStruct{1, 1, 1}) == 0 && uninitialized.GetItemIndex(uninitialized.Items) == 0);

	// Copies and comparison.
	VectorClass<ColorStruct> copy(list);
	Check("copy ctor", copy.Capacity == 2 && copy.Items != list.Items && copy.IsAllocated && Is(copy.Items[0], 9, 8, 7));
	Check("operator==", copy == list);
	copy.Items[1].B = 99;
	Check("operator== byte by byte", !(copy == list));
	VectorClass<ColorStruct> assigned;
	assigned = list;
	Check("operator=", assigned.Capacity == 2 && Is(assigned.Items[1], 6, 5, 4) && assigned.Items != list.Items);
	assigned.Clear();
	Check("Clear", assigned.Items == nullptr && assigned.Capacity == 0 && !assigned.IsAllocated);
	list.Clear();
	Check("dynamic Clear", list.Count == 0 && list.Items == nullptr && list.Capacity == 0);
	// The deleting destructors run here (copy, own, uninitialized) and
	// through a pointer.
	VectorClass<ColorStruct> * const made = new DynamicVectorClass<ColorStruct>(4, nullptr);
	delete made;
}

void TestReadColorList()
{
	CCINIClass ini;
	DynamicVectorClass<ColorStruct> defaults(0, nullptr);
	defaults.AddItem(ColorStruct{1, 2, 3});

	ini.WriteString("P", "Colors", "(255,128,0),(10,20,30)");
	DynamicVectorClass<ColorStruct> colors;
	ini.ReadColorList(&colors, "P", "Colors", defaults);
	Check("colours: two", colors.Count == 2 && Is(colors.Items[0], 255, 128, 0) && Is(colors.Items[1], 10, 20, 30)
		&& colors.CapacityIncrement == 10 && colors.Capacity == 10);

	ini.WriteString("P", "Colors", "(300,2,3),(4,5");
	DynamicVectorClass<ColorStruct> partial;
	ini.ReadColorList(&partial, "P", "Colors", defaults);
	Check("colours: low bytes, an unfinished colour dropped", partial.Count == 1 && Is(partial.Items[0], 44, 2, 3));

	ini.WriteString("P", "Colors", "(1,,3)");
	DynamicVectorClass<ColorStruct> skipped;
	ini.ReadColorList(&skipped, "P", "Colors", defaults);
	Check("colours: strtok skips the empty piece, two pieces make none", skipped.Count == 0);

	ini.WriteString("P", "Colors", "(7,8,9");
	DynamicVectorClass<ColorStruct> cut;
	ini.ReadColorList(&cut, "P", "Colors", defaults);
	Check("colours: the third's last character is cut whatever it is", cut.Count == 1 && Is(cut.Items[0], 7, 8, 0));

	DynamicVectorClass<ColorStruct> fallback;
	ini.ReadColorList(&fallback, "P", "None", defaults);
	Check("colours: a copy of the defaults", fallback.Count == 1 && Is(fallback.Items[0], 1, 2, 3)
		&& fallback.Items != defaults.Items && fallback.Capacity == defaults.Capacity);
}

void TestLoadFromINI()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	scenario.Theater = 0;
	ScenarioClass::Instance = &scenario;

	ParticleTypeClass * const type = ParticleTypeClass::FindOrMake("W15RPT");
	CCINIClass ini;
	ini.WriteString("W15RPT", "ColorList", "(255,0,0),(0,255,0)");
	ini.WriteString("W15RPT", "MaxDC", "3");
	ini.WriteString("W15RPT", "MaxEC", "7");
	ini.WriteString("W15RPT", "Damage", "12");
	ini.WriteString("W15RPT", "Warhead", "W15RPWH");
	ini.WriteString("W15RPT", "StartFrame", "2");
	ini.WriteString("W15RPT", "NumLoopFrames", "5");
	ini.WriteString("W15RPT", "Translucency", "25");
	ini.WriteString("W15RPT", "WindEffect", "1");
	ini.WriteString("W15RPT", "Velocity", "2.5");
	ini.WriteString("W15RPT", "Deacc", "0.25");
	ini.WriteString("W15RPT", "Radius", "40");
	ini.WriteString("W15RPT", "DeleteOnStateLimit", "yes");
	ini.WriteString("W15RPT", "EndStateAI", "-2");
	ini.WriteString("W15RPT", "StartStateAI", "1");
	ini.WriteString("W15RPT", "StateAIAdvance", "3");
	ini.WriteString("W15RPT", "Translucent50State", "6");
	ini.WriteString("W15RPT", "Translucent25State", "5");
	ini.WriteString("W15RPT", "Normalized", "yes");
	ini.WriteString("W15RPT", "ColorSpeed", "0.125");
	ini.WriteString("W15RPT", "XVelocity", "2");
	ini.WriteString("W15RPT", "YVelocity", "3");
	ini.WriteString("W15RPT", "MinZVelocity", "4");
	ini.WriteString("W15RPT", "ZVelocityRange", "5");
	ini.WriteString("W15RPT", "NextParticleOffset", "10,20,30");
	ini.WriteString("W15RPT", "StartColor1", "1,2,3");
	ini.WriteString("W15RPT", "StartColor2", "4,5,6");
	ini.WriteString("W15RPT", "NextParticle", "W15RPNEXT");
	ini.WriteString("W15RPT", "BehavesLike", "fire");
	Check("particle ini: true", type->LoadFromINI(&ini));
	Check("particle ini: colours", type->ColorList.Count == 2 && Is(type->ColorList.Items[0], 255, 0, 0)
		&& Is(type->ColorList.Items[1], 0, 255, 0));
	Check("particle ini: numbers", type->MaxDC == 3 && type->MaxEC == 7 && type->Damage == 12 && type->StartFrame == 2
		&& type->NumLoopFrames == 5 && type->Translucency == 25 && type->WindEffect == 1 && type->Radius == 40);
	Check("particle ini: the warhead made", type->Warhead != nullptr && std::strcmp(type->Warhead->ID, "W15RPWH") == 0);
	Check("particle ini: floats", type->Velocity == 2.5f && type->Deacc == 0.25f && type->ColorSpeed == 0.125);
	Check("particle ini: states", type->DeleteOnStateLimit && type->EndStateAI == 0xFE && type->StartStateAI == 1
		&& type->StateAIAdvance == 3 && type->Translucent50State == 6 && type->Translucent25State == 5 && type->Normalized);
	Check("particle ini: velocities", type->XVelocity == 2 && type->YVelocity == 3 && type->MinZVelocity == 4
		&& type->ZVelocityRange == 5);
	Check("particle ini: offset", type->NextParticleOffset.X == 10 && type->NextParticleOffset.Y == 20
		&& type->NextParticleOffset.Z == 30);
	Check("particle ini: start colours", Is(type->StartColor1, 1, 2, 3) && Is(type->StartColor2, 4, 5, 6));
	Check("particle ini: FinalDamageState defaults to EndStateAI", type->FinalDamageState == 0xFE);
	int const next = ParticleTypeClass::FindOrAllocate("W15RPNEXT");
	Check("particle ini: NextParticle made", next != -1 && type->NextParticle == next);
	Check("particle ini: BehavesLike (any case)", type->BehavesLike == 2);

	// A section without the keys: the colour list is emptied, BehavesLike
	// is -1, NextParticle and the warhead are kept, FinalDamageState
	// follows EndStateAI again.
	CCINIClass bare;
	bare.WriteString("W15RPT", "Damage", "13");
	type->FinalDamageState = 9;
	WarheadTypeClass * const warhead = type->Warhead;
	Check("particle ini bare: true", type->LoadFromINI(&bare));
	Check("particle ini bare: the colours gone", type->ColorList.Count == 0);
	Check("particle ini bare: the rest kept", type->Damage == 13 && type->MaxEC == 7 && type->Warhead == warhead
		&& type->NextParticle == next && type->Velocity == 2.5f && Is(type->StartColor2, 4, 5, 6));
	Check("particle ini bare: BehavesLike -1", type->BehavesLike == -1);
	Check("particle ini bare: FinalDamageState", type->FinalDamageState == 0xFE);

	CCINIClass none;
	Check("particle ini: no section, false", !type->LoadFromINI(&none));
	ScenarioClass::Instance = savedScenario;
}

void TestSaveLoad()
{
	WarheadTypeClass * const warhead = WarheadTypeClass::FindOrAllocate("W15RPSWH");
	ParticleTypeClass type("W15RPSAVE");
	type.ColorList.AddItem(ColorStruct{1, 2, 3});
	type.ColorList.AddItem(ColorStruct{4, 5, 6});
	type.MaxDC = 11;
	type.Warhead = warhead;
	type.Velocity = 1.5f;
	type.ColorSpeed = 0.75;
	type.EndStateAI = 0x81;
	type.StartColor2 = ColorStruct{7, 8, 9};
	type.NextParticle = 4;
	type.BehavesLike = 3;
	type.NextParticleOffset = CoordStruct{-1, 2, -3};
	Tape tape;
	Check("particle save: 0", type.Save(&tape, 0) == 0);
	std::size_t const at = 4 + 0x318;
	Check("particle save: the image, the count and two colours", tape.Bytes.size() == at + 4 + 6);
	if (tape.Bytes.size() == at + 10) {
		Check("particle save: image words", tape.Word(4 + 0x2DC) == 11 && tape.Word(4 + 0x310) == 4
			&& tape.Word(4 + 0x314) == 3 && tape.Bytes[4 + 0x309] == 0x81 && tape.Bytes[4 + 0x2D9] == 9
			&& tape.Word(4 + 0x29C) == static_cast<unsigned>(-3));
		Check("particle save: the colours", tape.Word(at) == 2 && tape.Bytes[at + 4] == 1 && tape.Bytes[at + 9] == 6);
	}

	ParticleTypeClass loaded;
	loaded.ColorList.AddItem(ColorStruct{50, 50, 50}); // replaced
	int const swizzles = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("particle load: 0", loaded.Load(&tape) == 0);
	Check("particle load: fields", loaded.MaxDC == 11 && loaded.Velocity == 1.5f && loaded.ColorSpeed == 0.75
		&& loaded.EndStateAI == 0x81 && Is(loaded.StartColor2, 7, 8, 9) && loaded.NextParticle == 4
		&& loaded.BehavesLike == 3 && loaded.NextParticleOffset.Z == -3);
	Check("particle load: colours", loaded.ColorList.Count == 2 && Is(loaded.ColorList.Items[0], 1, 2, 3)
		&& Is(loaded.ColorList.Items[1], 4, 5, 6) && loaded.ColorList.CapacityIncrement == 10
		&& loaded.ColorList.Capacity == 10);
	Check("particle load: the warhead to the swizzle manager", loaded.Warhead == nullptr
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == swizzles + 1);
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();

	// Errors: a failed count read or colour read is answered; a failed
	// count write is answered, a failed colour write ends the loop with 0.
	Tape again;
	Check("particle save again", type.Save(&again, 0) == 0);
	again.FailReadAt = 3; // the address, the image, then the count
	ParticleTypeClass countless;
	Check("particle load: the count's error", countless.Load(&again) == static_cast<long>(0x80004005u)
		&& countless.ColorList.Count == 0);
	again.Position = 0;
	again.Reads = 0;
	again.FailReadAt = 5; // the second colour
	ParticleTypeClass half;
	Check("particle load: a colour's error", half.Load(&again) == static_cast<long>(0x80004005u)
		&& half.ColorList.Count == 1);
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	Tape failCount;
	failCount.FailWriteAt = 3;
	Check("particle save: the count's error", type.Save(&failCount, 0) == static_cast<long>(0x80004005u));
	Tape failColor;
	failColor.FailWriteAt = 4;
	Check("particle save: a colour's error ends the loop", type.Save(&failColor, 0) == 0
		&& failColor.Bytes.size() == at + 4);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the particle types die announcing themselves to the rules
	TestVectors();
	TestReadColorList();
	TestLoadFromINI();
	TestSaveLoad();
	if (failures == 0) {
		std::printf("w15r_particletype: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
