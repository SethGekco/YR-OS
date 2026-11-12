// VERIFIES 0x427B50 (AnimTypeClass::Load2DArt)
// VERIFIES 0x428C30 (AnimTypeClass::GetImage)
//
// AnimTypeClass's two picture slots, on shape files the test writes into
// its working directory (an 8-byte header: type, width, height, frames,
// then a few bytes). Expected values by hand from the disassembly: the
// names asked for, the frame bookkeeping (End, LoopEnd, the middle frame)
// and which image is the type's own.
#include "animtype/animtypeclass.h"

#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

char const * const Files[] = {"gAw11l.SHP", "w11lsha.SHP", "w11lend.SHP", "nGwgen.SHP", "w11lown.SHP", "w11lthr.SNO",
	"w11ldem.SHP", "w11ltid.SNO", "cAw11l.SHP", "yGw11lg.SHP", "w11lout.SHP", "w11lother.SNO"};

void WriteShape(char const * name, short width, short height, short frames)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	short const header[6] = {0, width, height, frames, 0x1111, 0x2222};
	std::fwrite(header, 1, sizeof header, file);
	std::fclose(file);
}

// Records the theater slot 40 is called with, then does what it does.
class Recording final : public AnimTypeClass
{
public:
	void Load2DArt(int theater) override
	{
		++Calls;
		Theater2D = theater;
		AnimTypeClass::Load2DArt(theater);
	}
	int Calls = 0;
	int Theater2D = -99;
};

bool IsReference(SHPStruct const * image, char const * file, short frames)
{
	SHPReference const * const reference = static_cast<SHPReference const *>(image);
	return image != nullptr && image->Type == -1 && image->Frames == frames && reference->Filename != nullptr
		&& std::strcmp(reference->Filename, file) == 0;
}

void TestLoad2DArt(ScenarioClass & scenario)
{
	scenario.Theater = 1; // snow: letter 'A', extension "SNO"
	// ImageFile "gaw11l": the ".SHP" name gets the snow letter in second
	// place ("gAw11l.SHP"), fetched from the mixes as a shape (a reference
	// carrying the file's header). End and LoopEnd take its 10 frames, the
	// middle frame is 5 and unmeasured.
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "gaw11l");
		type.MiddleFrameWidth = 3;
		type.MiddleFrameHeight = 4;
		type.Load2DArt(1);
		Check("letter: gAw11l.SHP as a reference", IsReference(type.Image, "gAw11l.SHP", 10));
		Check("letter: not the type's own", !type.ImageAllocated);
		Check("letter: End and LoopEnd are the frame count", type.End == 10 && type.LoopEnd == 10);
		Check("letter: the middle frame, unmeasured", type.MiddleFrameIndex == 5 && type.MiddleFrameWidth == -1
			&& type.MiddleFrameHeight == -1);
		Check("letter: the flag at +0x2A4", type.unknown_2A4 == 1);
	}
	// The theater comes from the argument, not the scenario: theater 0 is
	// 'T', and there is no "gTw11l.SHP" (nor "gGw11l.SHP").
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "gaw11l");
		type.Load2DArt(0);
		Check("argument: gTw11l.SHP is not there", type.Image == nullptr && type.End == 0 && type.unknown_2A4 == 0);
	}
	// No ImageFile: the ID. A Shadow type has half its 9 frames (4); a
	// LoopEnd of its own is kept; the middle is 9 / 2 = 4.
	{
		static AnimTypeClass type;
		std::strcpy(type.ID, "w11lsha");
		type.Shadow = true;
		type.LoopEnd = 7;
		type.Load2DArt(1);
		Check("shadow: the ID's file", IsReference(type.Image, "w11lsha.SHP", 9));
		Check("shadow: half the frames, LoopEnd kept", type.End == 4 && type.LoopEnd == 7);
		Check("shadow: the middle of all the frames", type.MiddleFrameIndex == 4);
	}
	// An End of its own is kept and LoopEnd becomes it.
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "w11lend");
		type.End = 3;
		type.Load2DArt(1);
		Check("End kept: LoopEnd follows it", IsReference(type.Image, "w11lend.SHP", 8) && type.End == 3 && type.LoopEnd == 3
			&& type.MiddleFrameIndex == 4);
	}
	// "nAwgen.SHP" is not there: the generic letter, "nGwgen.SHP".
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "nawgen");
		type.Load2DArt(1);
		Check("generic: nGwgen.SHP", IsReference(type.Image, "nGwgen.SHP", 4) && type.MiddleFrameIndex == 2);
	}
	// An image of the type's own is given back first.
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "w11lown");
		type.Image = static_cast<SHPStruct *>(::operator new(16));
		type.ImageAllocated = true;
		type.Load2DArt(1);
		Check("own image: replaced by the reference", IsReference(type.Image, "w11lown.SHP", 2) && !type.ImageAllocated);
	}
	// Nothing to be had: no picture, nothing measured.
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "w11lnone");
		type.MiddleFrameIndex = 77;
		type.Load2DArt(1);
		Check("none: no picture, nothing changed", type.Image == nullptr && type.End == 0 && type.LoopEnd == 0
			&& type.MiddleFrameIndex == 77 && type.unknown_2A4 == 0);
	}
	// DemandLoad: nothing is loaded, a picture already there is measured.
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "gaw11l");
		type.DemandLoad = true;
		type.Load2DArt(1);
		Check("demand, no picture: nothing loaded", type.Image == nullptr && type.End == 0);
		static SHPStruct picture{};
		picture.Frames = 6;
		type.Image = &picture;
		type.Load2DArt(1);
		Check("demand, a picture: measured", type.Image == &picture && type.End == 6 && type.LoopEnd == 6
			&& type.MiddleFrameIndex == 3 && type.unknown_2A4 == 1);
	}
	// A Theater type goes through ObjectTypeClass::LoadTheaterImage, which
	// reads the scenario's theater (snow), whatever the argument:
	// "w11lthr.SNO".
	{
		static AnimTypeClass type;
		std::strcpy(type.ImageFile, "w11lthr");
		type.Theater = true;
		type.Load2DArt(0);
		Check("theater: w11lthr.SNO", IsReference(type.Image, "w11lthr.SNO", 12) && type.End == 12
			&& type.MiddleFrameIndex == 6);
	}
}

void TestGetImage(ScenarioClass & scenario)
{
	scenario.Theater = 1;
	// A picture already there, or no DemandLoad: the picture as it is.
	{
		static Recording type;
		static SHPStruct picture{};
		type.DemandLoad = true;
		type.Image = &picture;
		Check("there: answered", type.GetImage() == &picture && type.Calls == 0);
	}
	{
		static Recording type;
		std::strcpy(type.ImageFile, "w11ldem");
		Check("no DemandLoad: null, nothing read", type.GetImage() == nullptr && type.Calls == 0);
	}
	// DemandLoad: "w11ldem.SHP" read whole, the type's own; slot 40 is
	// called with the scenario's theater and measures its 14 frames.
	{
		static Recording type;
		std::strcpy(type.ImageFile, "w11ldem");
		type.DemandLoad = true;
		SHPStruct * const image = type.GetImage();
		Check("demand: the file read whole", image != nullptr && image == type.Image && image->Type == 0
			&& image->Width == 7 && image->Height == 8 && image->Frames == 14
			&& reinterpret_cast<short const *>(image)[5] == 0x2222);
		Check("demand: the type's own", type.ImageAllocated);
		Check("demand: slot 40 with the scenario's theater", type.Calls == 1 && type.Theater2D == 1);
		Check("demand: measured", type.End == 14 && type.LoopEnd == 14 && type.MiddleFrameIndex == 7
			&& type.unknown_2A4 == 1);
		Check("demand: asked again, the same picture", type.GetImage() == image && type.Calls == 1);
	}
	// A Theater type: the ID (not ImageFile) with the theater's extension.
	{
		static Recording type;
		std::strcpy(type.ID, "w11ltid");
		std::strcpy(type.ImageFile, "w11lother");
		type.Theater = true;
		type.DemandLoad = true;
		SHPStruct * const image = type.GetImage();
		Check("theater: the ID's .SNO file", image != nullptr && image->Frames == 2 && type.ImageAllocated
			&& type.MiddleFrameIndex == 1);
	}
	// A NewTheater type: the snow letter in second place, "cAw11l.SHP".
	{
		static Recording type;
		std::strcpy(type.ImageFile, "caw11l");
		type.NewTheater = true;
		type.DemandLoad = true;
		SHPStruct * const image = type.GetImage();
		Check("new theater: cAw11l.SHP", image != nullptr && image->Frames == 6 && type.ImageAllocated);
	}
	// "yAw11lg.SHP" is not there: the generic "yGw11lg.SHP".
	{
		static Recording type;
		std::strcpy(type.ImageFile, "yaw11lg");
		type.NewTheater = true;
		type.DemandLoad = true;
		SHPStruct * const image = type.GetImage();
		Check("generic: yGw11lg.SHP", image != nullptr && image->Frames == 20 && type.ImageAllocated
			&& type.End == 20 && type.Calls == 1);
	}
	// Nothing found: null, not the type's own; slot 40 is still called.
	{
		static Recording type;
		std::strcpy(type.ImageFile, "w11lmiss");
		type.DemandLoad = true;
		Check("missing: null", type.GetImage() == nullptr && !type.ImageAllocated && type.Calls == 1
			&& type.unknown_2A4 == 0);
	}
	// A theater outside the six: the ".SHP" name is kept (the original reads
	// foreign bytes as the extension).
	{
		scenario.Theater = 7;
		static Recording type;
		std::strcpy(type.ImageFile, "w11lout");
		type.Theater = true;
		type.DemandLoad = true;
		SHPStruct * const image = type.GetImage();
		Check("outside the theaters: w11lout.SHP", image != nullptr && image->Frames == 5 && type.Theater2D == 7);
		scenario.Theater = 1;
	}
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	for (char const * name : Files) {
		std::remove(name);
	}
	WriteShape("gAw11l.SHP", 5, 6, 10);
	WriteShape("w11lsha.SHP", 5, 6, 9);
	WriteShape("w11lend.SHP", 5, 6, 8);
	WriteShape("nGwgen.SHP", 5, 6, 4);
	WriteShape("w11lown.SHP", 5, 6, 2);
	WriteShape("w11lthr.SNO", 5, 6, 12);
	WriteShape("w11ldem.SHP", 7, 8, 14);
	WriteShape("w11ltid.SNO", 5, 6, 2);
	WriteShape("cAw11l.SHP", 5, 6, 6);
	WriteShape("yGw11lg.SHP", 5, 6, 20);
	WriteShape("w11lout.SHP", 5, 6, 5);
	WriteShape("w11lother.SNO", 5, 6, 30);

	TestLoad2DArt(scenario);
	TestGetImage(scenario);

	for (char const * name : Files) {
		std::remove(name);
	}
	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = savedRules;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
