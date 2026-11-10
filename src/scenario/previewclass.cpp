#include "scenario/previewclass.h"

#include "graphics/surface.h"

// gamemd 0x6406E0 PreviewClass::PreviewClass()
PreviewClass::PreviewClass()
	: ImageSurface(nullptr)
{
}

// gamemd 0x6406F0 PreviewClass::~PreviewClass()
PreviewClass::~PreviewClass()
{
	if (ImageSurface != nullptr) {
		delete ImageSurface;
		ImageSurface = nullptr;
	}
}
