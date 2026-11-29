// The depth and alpha buffers the game always has (wave 25a): made at
// startup (DisplayClass::Set_View_Dimensions), before any map is cleared,
// and filled unchecked by MapClass::Init_Clear (FIX MapClearNoBuffers
// guards a missing one). Included by a test, this lends a small pair (4 x
// 2) before main runs, in both builds, when none is set, so that both
// builds take the same path. The pair is made with new: the game deletes
// the buffers it replaces (Set_View_Dimensions), and so do some tests;
// W25fMap::Lend_Buffers() lends a new pair again after a test let its own
// go.
#pragma once

#include "core/basicstructures.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"

namespace W25fMap {

inline bool Lend_Buffers()
{
	if (ZBuffer::Instance == nullptr) {
		ZBuffer::Instance = new ZBuffer(RectangleStruct{0, 0, 4, 2});
	}
	if (ABuffer::Instance == nullptr) {
		ABuffer::Instance = new ABuffer(RectangleStruct{0, 0, 4, 2});
	}
	return true;
}

} // namespace W25fMap

// Internal linkage, so each test that includes this runs it before main (an
// inline variable nothing reads need not be initialized at all).
namespace {
[[maybe_unused]] bool const W25fMapBuffersLent = W25fMap::Lend_Buffers();
} // namespace
