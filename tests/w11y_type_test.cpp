// BuildingTypeClass (wave 11a, BuildingClass work).
// VERIFIES 0x465570 (BuildingTypeClass::GetImageBounds (?))
// VERIFIES 0x464A70 (BuildingTypeClass slot 27)
// VERIFIES 0x465B30 (BuildingTypeClass::FreeBibShape (?))
// VERIFIES 0x465B70 (BuildingTypeClass::FreeDeployingAnim (?))
// VERIFIES 0x465BB0 (BuildingTypeClass::FreeUnderDoorAnim (?))
// VERIFIES 0x465BF0 (BuildingTypeClass::FreeRubble (?))
// VERIFIES 0x465C30 (BuildingTypeClass::FreeRoofDeployingAnim (?))
// VERIFIES 0x465C70 (BuildingTypeClass::FreeUnderRoofDoorAnim (?))
// VERIFIES 0x465D70 (BuildingTypeClass::GetDeployFacing (?))
// VERIFIES 0x45EBD0 (BuildingTypeClass slot 30)
// VERIFIES 0x45ECE0 (BuildingTypeClass slot 29, GetPipMax)
// VERIFIES 0x45E760 (BuildingTypeClass::FindIndexByName (?))
// VERIFIES 0x45E8F0 (BuildingTypeClass::LoadBuildingZShape (?))
// VERIFIES 0x45F1D0 (BuildingTypeClass::GetDamagedRubbleImage (?))
//
// Expected values by hand from the pseudocode and the disassembly. The
// unions follow Drawing::Union (separately verified) step by step, with its
// extra pixel; the ground height is asked of MapClass::GetZPos.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"

#include <cstdio>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

void Test_GetImageBounds()
{
	// Three frames, no build-up, a bib.
	Shape image(61, 45, 3);
	image.Frame(0, 10, 20, 30, 40);
	image.Frame(1, 5, 25, 10, 10);
	image.Frame(2, 30, 50, 20, 20);
	Shape bib(10, 10, 1);
	bib.Frame(0, 0, 60, 10, 15);
	static BuildingTypeClass type;
	type.Image = image.Get();
	type.BibShape = bib.Get();
	RectangleStruct result{9, 9, 9, 9};
	// By hand: frame 0 (10,20,30,40); with frame 1 (5,20,35,40); with
	// frame 2 the width is 30 - 5 + 1 + 20 = 46 and the height 70 - 20 + 1
	// = 51; with the bib (0,20,51,56); less half of 61 and 45 (30, 22).
	Check("bounds: answers the result", type.GetImageBounds(&result) == &result);
	Check("bounds: the union of the frames and the bib about the middle", Same(result, RectangleStruct{-30, -2, 51, 56}));
	Check("bounds: kept in the type", Same(type.ImageBounds, RectangleStruct{-30, -2, 51, 56}));
	// The kept answer is given again whatever the shapes say now.
	image.Frame(0, 0, 0, 200, 200);
	RectangleStruct again{0, 0, 0, 0};
	type.GetImageBounds(&again);
	Check("bounds: the kept answer is given again", Same(again, RectangleStruct{-30, -2, 51, 56}));
	type.Image = nullptr;
	type.BibShape = nullptr;

	// The build-up shape's frames join in; one already in memory stays.
	Shape small(10, 10, 1);
	small.Frame(0, 0, 0, 10, 10);
	Shape buildup(10, 10, 2);
	buildup.Frame(0, 0, 0, 5, 5);
	buildup.Frame(1, 20, 0, 5, 5);
	static BuildingTypeClass built;
	built.Image = small.Get();
	built.Buildup = buildup.Get();
	built.FreeBuildup = true;
	RectangleStruct withBuildup{0, 0, 0, 0};
	built.GetImageBounds(&withBuildup);
	// (0,0,10,10), then the second build-up frame: width 20 - 0 + 1 + 5.
	Check("bounds: the build-up frames join in", Same(withBuildup, RectangleStruct{-5, -5, 26, 10}));
	Check("bounds: a build-up shape that was in memory stays", built.Buildup == buildup.Get());
	built.Image = nullptr;
	built.Buildup = nullptr;

	// No image: the zero rectangle, and nothing kept.
	static BuildingTypeClass bare;
	RectangleStruct none{7, 7, 7, 7};
	bare.GetImageBounds(&none);
	Check("bounds: no image, the zero rectangle", Same(none, RectangleStruct{0, 0, 0, 0})
		&& Same(bare.ImageBounds, RectangleStruct{0, 0, 0, 0}));
}

void Test_Slot27()
{
	world.Reset();
	world.At(5, 5).Level = 2;
	static BuildingTypeClass type;
	ObjectTypeClass const & slot = type;
	CoordStruct source{5 * 256 + 100, 5 * 256 + 60, 999};
	CoordStruct dest{1, 2, 3};
	int const ground = MapClass::Instance.GetZPos(source);
	Check("slot 27: the ground there is not zero", ground != 0);
	Check("slot 27: answers dest", slot.vt_entry_6C(&dest, &source) == &dest);
	Check("slot 27: X and Y as given, Z the ground's", dest.X == source.X && dest.Y == source.Y && dest.Z == ground);
	Check("slot 27: the source is left alone", Same(source, CoordStruct{5 * 256 + 100, 5 * 256 + 60, 999}));
	world.Reset();
}

// One of the six shape pairs: the shape goes only with its flag set.
template<class Free>
void CheckFree(char const * what, BuildingTypeClass & type, SHPStruct * BuildingTypeClass::* shape, bool BuildingTypeClass::* loaded,
	Free release)
{
	Shape borrowed(4, 4, 1);
	type.*shape = borrowed.Get();
	type.*loaded = false;
	release(type);
	Check(what, type.*shape == borrowed.Get() && !(type.*loaded));
	type.*shape = nullptr;
	type.*loaded = true;
	release(type);
	Check(what, type.*shape == nullptr && type.*loaded);
	type.*shape = static_cast<SHPStruct *>(::operator new(64));
	type.*loaded = true;
	release(type);
	Check(what, type.*shape == nullptr && !(type.*loaded));
}

void Test_Frees()
{
	static BuildingTypeClass type;
	CheckFree("free: bib", type, &BuildingTypeClass::BibShape, &BuildingTypeClass::BibShapeLoaded,
		[](BuildingTypeClass & t) { t.FreeBibShape(); });
	CheckFree("free: deploying", type, &BuildingTypeClass::DeployingAnim, &BuildingTypeClass::DeployingAnimLoaded,
		[](BuildingTypeClass & t) { t.FreeDeployingAnim(); });
	CheckFree("free: under door", type, &BuildingTypeClass::UnderDoorAnim, &BuildingTypeClass::UnderDoorAnimLoaded,
		[](BuildingTypeClass & t) { t.FreeUnderDoorAnim(); });
	CheckFree("free: rubble", type, &BuildingTypeClass::Rubble, &BuildingTypeClass::RubbleLoaded,
		[](BuildingTypeClass & t) { t.FreeRubble(); });
	CheckFree("free: roof deploying", type, &BuildingTypeClass::RoofDeployingAnim, &BuildingTypeClass::RoofDeployingAnimLoaded,
		[](BuildingTypeClass & t) { t.FreeRoofDeployingAnim(); });
	CheckFree("free: under roof door", type, &BuildingTypeClass::UnderRoofDoorAnim, &BuildingTypeClass::UnderRoofDoorAnimLoaded,
		[](BuildingTypeClass & t) { t.FreeUnderRoofDoorAnim(); });
}

void Test_Small()
{
	static BuildingTypeClass type;
	type.DeployFacing = 0x5A;
	Check("deploy facing: the field", type.GetDeployFacing() == 0x5A);

	// Slot 30: the first frame's width twice and its height.
	Shape image(80, 60, 2);
	image.Frame(0, 3, 4, 30, 40);
	image.Frame(1, 0, 0, 70, 50);
	type.Image = image.Get();
	ObjectTypeClass const & slot = type;
	CoordStruct extent{1, 2, 3};
	Check("slot 30: answers the result", slot.vt_entry_78(&extent) == &extent);
	Check("slot 30: width, width, height of the first frame", Same(extent, CoordStruct{30, 30, 40}));
	type.Image = nullptr;
	CoordStruct empty{1, 2, 3};
	slot.vt_entry_78(&empty);
	Check("slot 30: no image, all zero", Same(empty, CoordStruct{0, 0, 0}));

	// Slot 29: a 3x3 building has room for 3 * 60 / 8 = 22 pips.
	type.Shape = Foundation::_3x3;
	type.PipScale = 2;
	type.Weeder = false;
	type.Storage = 10;
	CheckIs("pips: ore, the storage when it fits", slot.GetPipMax(), 10);
	type.Storage = 40;
	CheckIs("pips: ore, held to the room", slot.GetPipMax(), 22);
	type.Storage = 22;
	CheckIs("pips: ore, exactly the room", slot.GetPipMax(), 22);
	type.Storage = -1;
	CheckIs("pips: ore, a negative storage shows none", slot.GetPipMax(), 0);
	type.Weeder = true;
	type.Storage = 3;
	world.Rules.WeedCapacity = 15;
	CheckIs("pips: a weeder shows the weed capacity", slot.GetPipMax(), 15);
	world.Rules.WeedCapacity = 50;
	CheckIs("pips: a weeder, held to the room", slot.GetPipMax(), 22);
	world.Rules.WeedCapacity = -5;
	CheckIs("pips: a weeder, a negative capacity shows none", slot.GetPipMax(), 0);
	type.PipScale = 4;
	CheckIs("pips: power, the whole row", slot.GetPipMax(), 22);
	type.Shape = Foundation::_1x1;
	CheckIs("pips: a one-cell row is 60 / 8", slot.GetPipMax(), 7);
	type.PipScale = 0;
	CheckIs("pips: anything else, TechnoTypeClass's answer", slot.GetPipMax(), type.TechnoTypeClass::GetPipMax());
}

void Test_FindIndexByName()
{
	static BuildingTypeClass alpha;
	static BuildingTypeClass bravo;
	std::strcpy(alpha.Name, "Alpha Works");
	std::strcpy(bravo.Name, "Bravo Yard");
	std::strcpy(alpha.ID, "BRAVO YARD"); // the ID is not what is compared
	BuildingTypeClass * items[2] = {&alpha, &bravo};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, items, 2);
	CheckIs("find by name: without case", BuildingTypeClass::FindIndexByName("bravo yard"), 1);
	CheckIs("find by name: the first", BuildingTypeClass::FindIndexByName("ALPHA WORKS"), 0);
	CheckIs("find by name: unknown", BuildingTypeClass::FindIndexByName("Charlie"), -1);
	CheckIs("find by name: null", BuildingTypeClass::FindIndexByName(nullptr), -1);
}

void Test_LoadBuildingZShape()
{
	// A one-frame shape file of 4 x 2 pixels in the working directory.
	unsigned char file[8 + 0x18 + 8] = {};
	SHPStruct * const header = reinterpret_cast<SHPStruct *>(file);
	header->Type = 0;
	header->Width = 4;
	header->Height = 2;
	header->Frames = 1;
	SHPFrame * const frame = reinterpret_cast<SHPFrame *>(file + 8);
	frame->Width = 4;
	frame->Height = 2;
	frame->Offset = 8 + 0x18;
	unsigned char const pixels[8] = {0x00, 0x41, 0x42, 0x80, 0xFF, 0x00, 0x40, 0x01};
	std::memcpy(file + 8 + 0x18, pixels, 8);
	std::FILE * const out = std::fopen("BUILDNGZ.SHA", "wb");
	Check("z shape: the test file could be written", out != nullptr);
	if (out == nullptr) {
		return;
	}
	std::fwrite(file, 1, sizeof(file), out);
	std::fclose(out);

	SHPStruct * const saved = BuildingClass::BuildingZShape;
	BuildingClass::BuildingZShape = nullptr;
	BuildingTypeClass::LoadBuildingZShape();
	SHPStruct * const loaded = BuildingClass::BuildingZShape;
	Check("z shape: read", loaded != nullptr);
	if (loaded != nullptr) {
		unsigned char const * const got = reinterpret_cast<unsigned char const *>(loaded) + 8 + 0x18;
		// Every pixel but 0 goes down by 0x41 (as a byte).
		unsigned char const expected[8] = {0x00, 0x00, 0x01, 0x3F, 0xBE, 0x00, 0xFF, 0xC0};
		Check("z shape: 0x41 off every pixel that is not 0", std::memcmp(got, expected, 8) == 0);
		// Once only.
		BuildingTypeClass::LoadBuildingZShape();
		Check("z shape: not read or adjusted twice", BuildingClass::BuildingZShape == loaded
			&& std::memcmp(got, expected, 8) == 0);
	}
	BuildingClass::BuildingZShape = saved;
	std::remove("BUILDNGZ.SHA");
}

void Test_DamagedRubble()
{
	static BuildingTypeClass type;
	Shape image(10, 10, 12);
	Shape rubble(10, 10, 7);
	SHPStruct * got = nullptr;
	int frame = -1;
	type.Image = image.Get();
	type.LeaveRubble = false;
	Check("rubble: a type that leaves none", !type.GetDamagedRubbleImage(&got, &frame) && got == nullptr && frame == -1);
	type.LeaveRubble = true;
	Check("rubble: no place for the image", !type.GetDamagedRubbleImage(nullptr, &frame) && frame == -1);
	// The type's own shape: half the frames (6) is more than 3, frame 9.
	Check("rubble: the own shape past its middle", type.GetDamagedRubbleImage(&got, &frame) && got == image.Get() && frame == 9);
	// Half the frames at most 3: the image is written, the frame is not.
	Shape few(10, 10, 7);
	type.Image = few.Get();
	got = nullptr;
	frame = -1;
	Check("rubble: too few frames", !type.GetDamagedRubbleImage(&got, &frame) && got == few.Get() && frame == -1);
	// A Rubble shape: written with its middle frame, and still false.
	type.Rubble = rubble.Get();
	got = nullptr;
	frame = -1;
	Check("rubble: the Rubble shape is written but the answer is false (quirk)",
		!type.GetDamagedRubbleImage(&got, &frame) && got == rubble.Get() && frame == 3);
	type.Rubble = nullptr;
	type.Image = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_GetImageBounds();
	Test_Slot27();
	Test_Frees();
	Test_Small();
	Test_FindIndexByName();
	Test_LoadBuildingZShape();
	Test_DamagedRubble();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
