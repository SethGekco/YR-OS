#include "sidebar/sidebarclass.h"

#include "game/globals.h"
#include "runtime/arrayconstruct.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"

#include <new>

// The loading constructor's SidebarClass part (sidebar/sidebarclass.h).

namespace {

// A vector member made anew in place by its (0, null) constructor: no
// storage, no items, a step of 10. The executable runs the constructor
// over the words the saved image left (a pointer of the saving process),
// so the storage the vector had before the read is never freed (a leak);
// here the image keeps the live pointer, which the constructor drops the
// same way.
template<class T>
void RemakeEmpty(DynamicVectorClass<T> & vector)
{
	if constexpr (Fixes::Enabled) {
		// FIX SidebarLoadVectorLeak: the executable never frees the storage
		// the vector had before the saved game was read (a leak); this
		// frees it first (Clear, slot 3).
		vector.Clear();
	}
	new (&vector) DynamicVectorClass<T>(0, nullptr);
}

} // namespace

// gamemd 0x4F1B00 CDTimerClass::CDTimerClass(int) (?)
void ConstructSystemTimer(CDTimerClass & timer, int timeLeft)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x00; 0x6C8C40 on +0x04
	timer.TimeLeft = timeLeft;                                  // +0x08
}

// gamemd 0x6A4FF0 SidebarClass::SetCameoTextShown(bool) (?)
void SidebarClass::SetCameoTextShown(bool shown)
{
	(void)shown;
}

// gamemd 0x6A4F20 SidebarClass::SidebarClass(NoInitClass const &) (?)
void SidebarClass::ConstructNoInit()
{
	DisplayClass::ConstructNoInit(); // 0x6AC840
	// RadarClass's part, in line.
	RemakeEmpty(unknown_cells_1224);  // +0x1224; 0x42F670
	RemakeEmpty(unknown_points_125C); // +0x125C; 0x6AC8D0
	for (DynamicVectorClass<Point2D> & pixels : FoundationTypePixels) { // +0x1278, 22 of 0x18 bytes
		RemakeEmpty(pixels); // 0x6AC8D0
	}
	ConstructSystemTimer(unknown_timer_1500, 0); // 0x4F1B00 on +0x1500
	// The vtable 0x7F0344 (RadarClass's) is the language's part.
	// AudioController's constructor (0x405BE0 on +0x14C0) does not write
	// the last word; the C++ constructor would, so it is kept.
	unsigned const unused = unknown_14C0.Unused; // +0x14D0
	new (&unknown_14C0) AudioController();
	unknown_14C0.Unused = unused;
	// PowerClass's part, in line: the bar's step timer.
	unknown_timer_1520.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x1520; 0x6C8C40 on +0x1524
	unknown_timer_1520.TimeLeft = 0; // +0x1528
	// The vtable 0x7EFF54 (PowerClass's), then SidebarClass's part.
	for (StripClass & strip : Tabs) { // +0x1544, 4 of 0xF94 bytes
		strip.Progress.Value = 0;                                // +0x00
		strip.Progress.HasChanged = false;                       // +0x04
		strip.Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x08; 0xA8ED84
		strip.Progress.Timer.TimeLeft = 0;                       // +0x10
		strip.Progress.Rate = 0;                                 // +0x14
		strip.Progress.Step = 1;                                 // +0x18
		// 0x4068F0 (`eh vector constructor iterator`) runs 0x6AC7C0 over
		// the 75 cameos of 0x34 bytes at +0x58.
		Runtime::ConstructArray(strip.Cameos, sizeof(BuildType), 75, [](void * cameo) {
			static_cast<BuildType *>(cameo)->Construct();
		});
	}
	// The vtable 0x7F3058 (SidebarClass's) is the language's part.
}
