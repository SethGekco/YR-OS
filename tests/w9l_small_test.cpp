// Small members of the lower range's classes (wave 9b).
// VERIFIES 0x487C70 (CellClass::SetRadSite)
// VERIFIES 0x487C80 (CellClass::GetRadSite)
// VERIFIES 0x4870F0 (CellClass::DisguiseSensors_InclHouse)
// VERIFIES 0x487DF0 (CellClass::IsTiberiumLand)
// VERIFIES 0x483460 (CellClass::RemoveFlag)
// VERIFIES 0x410A40 (AbstractTypeClass::IsNamed)
// VERIFIES 0x4C9470 (FacingClass::GetDesired)
// VERIFIES 0x434110 (BitFont::SetField20)
// VERIFIES 0x433C90 (BitFont::SetField41)
// VERIFIES 0x41C350 (Math::Length, two doubles)
// VERIFIES 0x41C430 (Math::Length, two doubles, the second copy)
// VERIFIES 0x41C3C0 (Math::Length, three doubles)
// VERIFIES 0x43A130 (Math::Length, three floats)
// VERIFIES 0x41C460 (Math::MakeNonZero, two doubles)
// VERIFIES 0x41C3F0 (Math::MakeNonZero, three doubles)
// VERIFIES 0x43A0D0 (Math::Scale)
// VERIFIES 0x43A100 (Math::Add)
// VERIFIES 0x401080 (AudioLevelsTag::Update)
// VERIFIES 0x4010A0 (AudioLevelsTag::AnyChanged)
// VERIFIES 0x401170 (AudioLevelsTag::ClearChanged)
// VERIFIES 0x401190 (AudioLevelsTag::ScaleByMiddle)
// VERIFIES 0x4E6150 (Game::IdentifyProcessor)
//
// Expected values by hand. The game's square root is a table lookup, so
// the lengths are compared with that root of the hand-computed sum of
// squares.
#include "audio/volumestruct.h"
#include "bitfont/bitfont.h"
#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "game/game.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/cpu.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/math.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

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

// Two made-up processors for the tests of platform/cpu.h: a 386 (neither
// flag can be flipped) and a family 6 one with MMX and CMOV.
unsigned NoFlags(unsigned) { return 0; }
unsigned AllFlags(unsigned mask) { return mask; }
void Family6(unsigned leaf, Platform::CpuidRegisters * out)
{
	if (leaf == 0) {
		out->eax = 1;
		std::memcpy(&out->ebx, "Genu", 4);
		std::memcpy(&out->edx, "ineI", 4);
		std::memcpy(&out->ecx, "ntel", 4);
	} else {
		out->eax = 0x634; // family 6, model 3
		out->ebx = 0;
		out->ecx = 0;
		out->edx = (1u << 23) | (1u << 15);
	}
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;

	// CellClass.
	{
		static CellClass cell;
		RadSiteClass * const site = reinterpret_cast<RadSiteClass *>(static_cast<std::uintptr_t>(0x4440));
		Check("GetRadSite: none at first", cell.GetRadSite() == nullptr);
		cell.SetRadSite(site);
		Check("SetRadSite / GetRadSite", cell.RadSite == site && cell.GetRadSite() == site);
		cell.SetRadSite(nullptr);

		cell.DisguiseSensorsOfHouses[5] = 2;
		cell.DisguiseSensorsOfHouses[6] = 0;
		cell.DisguiseSensorsOfHouses[7] = 0x8000; // a negative word
		Check("DisguiseSensors_InclHouse: a counter above 0", cell.DisguiseSensors_InclHouse(5));
		Check("DisguiseSensors_InclHouse: a counter of 0", !cell.DisguiseSensors_InclHouse(6));
		Check("DisguiseSensors_InclHouse: the counter is a signed word", !cell.DisguiseSensors_InclHouse(7));
		if constexpr (Fixes::Enabled) {
			// FIX CellDisguiseInclBound (the executable reads the next field).
			Check("DisguiseSensors_InclHouse: past the 24 counters", !cell.DisguiseSensors_InclHouse(24));
		}

		cell.Land = LandType::Tiberium;
		Check("IsTiberiumLand: ore", cell.IsTiberiumLand());
		cell.Land = LandType::Clear;
		Check("IsTiberiumLand: clear ground", !cell.IsTiberiumLand());

		cell.Flags = 0x100;
		cell.WallOwnerIndex = 3;
		Check("RemoveFlag: no flag here", !cell.RemoveFlag() && cell.WallOwnerIndex == 3 && cell.Flags == 0x100);
		cell.Flags = 0x110;
		Check("RemoveFlag: the flag goes, with its house", cell.RemoveFlag() && cell.WallOwnerIndex == -1 && cell.Flags == 0x100);
	}

	// AbstractTypeClass.
	{
		static OverlayTypeClass type;
		std::strcpy(type.ID, "GAWALL");
		Check("IsNamed: without case", type.IsNamed("gawall") && type.IsNamed("GAWALL"));
		Check("IsNamed: another name", !type.IsNamed("GAWAL") && !type.IsNamed("GAWALLS") && !type.IsNamed(""));
	}

	// FacingClass.
	{
		FacingClass facing;
		facing.DesiredFacing.Raw = 0x1234;
		DirStruct result{};
		Check("GetDesired: the result pointer", facing.GetDesired(&result) == &result);
		Check("GetDesired: the direction asked for", result.Raw == 0x1234);
	}

	// BitFont.
	{
		BitFont font;
		font.SetField20(77);
		Check("SetField20", font.field_20 == 77);
		Check("SetField41: answers the old value", !font.SetField41(true) && font.field_41);
		Check("SetField41: and again", font.SetField41(false) && !font.field_41);
	}

	// Math.
	{
		Vector2D<double> flat{3.0, 4.0};
		Check("Length: (3, 4)", Math::Length(flat) == Math::sqrt(25.0));
		Vector2D<double> none{0.0, 0.0};
		Check("Length: nothing", Math::Length(none) == Math::sqrt(0.0));
		Vector3D<double> solid{2.0, 3.0, 6.0};
		Check("Length: (2, 3, 6)", Math::Length(solid) == Math::sqrt(49.0));
		Vector3D<float> small{1.5f, 2.0f, -6.0f};
		Check("Length: floats (1.5, 2, -6)", Math::Length(small) == Math::sqrt(42.25));

		Math::MakeNonZero(none);
		Check("MakeNonZero: a zero vector gets X 100", none.X == 100.0 && none.Y == 0.0);
		Vector2D<double> some{0.0, -1.0};
		Math::MakeNonZero(some);
		Check("MakeNonZero: any other is left", some.X == 0.0 && some.Y == -1.0);
		Vector3D<double> zero3{0.0, 0.0, 0.0};
		Math::MakeNonZero(zero3);
		Check("MakeNonZero: three zeroes", zero3.X == 100.0 && zero3.Y == 0.0 && zero3.Z == 0.0);
		Vector3D<double> deep{0.0, 0.0, 0.5};
		Math::MakeNonZero(deep);
		Check("MakeNonZero: Z counts", deep.X == 0.0 && deep.Z == 0.5);

		Vector3D<float> v{1.5f, -2.0f, 4.0f};
		Math::Scale(v, 2.0f);
		Check("Scale", v.X == 3.0f && v.Y == -4.0f && v.Z == 8.0f);
		Vector3D<float> const w{0.25f, 4.0f, -8.0f};
		Math::Add(v, w);
		Check("Add", v.X == 3.25f && v.Y == 0.0f && v.Z == 0.0f);
	}

	// AudioLevelsTag.
	{
		AudioLevelsTag levels;
		levels.Volume.Flags = VolumeStruct::Immediate;
		levels.Volume.Target = 5 << 16;
		levels.unknown_28.Flags = VolumeStruct::Immediate;
		levels.unknown_28.Target = 6 << 16;
		levels.Pan.Flags = 0;
		levels.Pan.Target = 0;
		Check("AnyChanged: nothing yet", !levels.AnyChanged());
		levels.Update();
		Check("Update: the first two reach their targets", levels.Volume.Current == (5 << 16)
			&& levels.unknown_28.Current == (6 << 16) && levels.Pan.Current == 0);
		Check("Update: they are flagged Changed", (levels.Volume.Flags & VolumeStruct::Changed) != 0
			&& (levels.unknown_28.Flags & VolumeStruct::Changed) != 0 && (levels.Pan.Flags & VolumeStruct::Changed) == 0);
		Check("AnyChanged: yes", levels.AnyChanged());
		levels.ClearChanged();
		Check("ClearChanged: only the Changed flags go", !levels.AnyChanged()
			&& (levels.Volume.Flags & VolumeStruct::Immediate) != 0);
		levels.Pan.Flags = VolumeStruct::Changed;
		Check("AnyChanged: the panning alone", levels.AnyChanged());
		levels.Pan.Flags = 0;
		levels.unknown_28.Flags = VolumeStruct::Changed;
		Check("AnyChanged: the middle level alone", levels.AnyChanged());

		levels.unknown_28.Current = 100 << 16;
		Check("ScaleByMiddle: half of 100", levels.ScaleByMiddle(50) == 50);
		levels.unknown_28.Current = (7 << 16) | 0xFFFF; // the fraction is dropped
		Check("ScaleByMiddle: 7 * 50 / 100 truncates", levels.ScaleByMiddle(50) == 3);
		Check("ScaleByMiddle: toward zero for a negative share", levels.ScaleByMiddle(-50) == -3);
		Check("ScaleByMiddle: nothing", levels.ScaleByMiddle(0) == 0);
	}

	// Game::IdentifyProcessor.
	{
		Platform::ProcessorShim const saved = Platform::Processor;
		Platform::Processor.FlippableFlags = NoFlags;
		int family = -1;
		bool mmx = true;
		char vendor[16];
		std::memset(vendor, 'x', sizeof vendor);
		Game::IdentifyProcessor(&family, &mmx, vendor, 16);
		Check("IdentifyProcessor: a 386 has no MMX", family == 3 && !mmx);
		Check("IdentifyProcessor: the vendor text, zero-filled", std::strcmp(vendor, CPU::Vendor) == 0 && vendor[15] == '\0');
		Platform::Processor.FlippableFlags = AllFlags;
		Platform::Processor.Cpuid = Family6;
		family = -1;
		mmx = false;
		Game::IdentifyProcessor(&family, &mmx, nullptr, 0);
		Check("IdentifyProcessor: family 6 with MMX, no text wanted", family == 6 && mmx);
		Check("IdentifyProcessor: the second test ran too", CPU::HasCMOV);
		char cut[5] = {'x', 'x', 'x', 'x', 'x'};
		Game::IdentifyProcessor(&family, &mmx, cut, 4);
		Check("IdentifyProcessor: a short buffer takes that many characters, unterminated",
			std::memcmp(cut, "Genu", 4) == 0 && cut[4] == 'x');
		Platform::Processor = saved;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
