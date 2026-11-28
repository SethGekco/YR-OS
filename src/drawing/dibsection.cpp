#include "drawing/dibsection.h"

#include "graphics/surface.h"
#include "platform/gdi.h"

#include <new>

// gamemd 0x4A69F0 DIBSectionClass::~DIBSectionClass() (?)
DIBSectionClass::~DIBSectionClass()
{
	if (Info != nullptr) {          // +0x04
		::operator delete(Info);    // 0x7C8B3D
	}
	if (Bitmap != nullptr) {        // +0x08
		Platform::Delete_Object(Bitmap); // DeleteObject; its answer not looked at
	}
	if (View != nullptr) {          // +0x20
		delete View;                // slot 0 with 1, the deleting destructor
	}
}
