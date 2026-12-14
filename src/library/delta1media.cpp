// Library Delta 1 (Phobos 0.1 and 0.1.1): the window's icon (-icon),
// full-colour PCX pictures and PCX loading screens; delta1.h.

#include "library/delta1.h"

#include "graphics/surface.h"
#include "platform/mainwindowshims.h"
#include "platform/stricmp.h"
#include "ui/pcx.h"

#include <string>

namespace Library {
namespace Delta1 {

namespace {

std::string IconPath; // -icon <file>

bool Ends_With_PCX(char const * name)
{
	if (name == nullptr) {
		return false;
	}
	std::string const text(name);
	if (text.size() < 4) {
		return false;
	}
	std::string tail = text.substr(text.size() - 4);
	for (char & c : tail) {
		if (c >= 'A' && c <= 'Z') {
			c = static_cast<char>(c - 'A' + 'a');
		}
	}
	return tail == ".pcx";
}

// One axis of a centred picture: where it starts on the area, where in the
// picture, and how much of it shows.
struct Span
{
	int To;
	int From;
	int Length;
};

Span Centre(int area, int picture)
{
	if (picture > area) {
		return Span{0, (picture - area) / 2, area};
	}
	return Span{(area - picture) / 2, 0, picture};
}

} // namespace

void Start_Up(int argc, char const * const * argv)
{
	if (!In_Series() || argv == nullptr) {
		return;
	}
	for (int index = 1; index + 1 < argc; ++index) {
		if (argv[index] != nullptr && argv[index + 1] != nullptr && Platform_Stricmp(argv[index], "-icon") == 0) {
			IconPath = argv[index + 1];
		}
	}
}

void * Window_Icon(void * instance)
{
	if (In_Series() && !IconPath.empty()) {
		if (void * const icon = Platform::Load_Icon_File(IconPath.c_str())) {
			return icon;
		}
	}
	return Platform::Load_Icon(instance, 0x5D);
}

bool Full_Colour_Planes(int planes)
{
	return In_Series() && planes == 4;
}

bool Full_Colour_Surface(Surface const * surface)
{
	return In_Series() && surface != nullptr && surface->GetBytesPerPixel() == 2;
}

bool Is_PCX(char const * name)
{
	return In_Series() && Ends_With_PCX(name);
}

bool Draw_Load_Screen(Surface * surface, RectangleStruct const & area, char const * name)
{
	if (!Is_PCX(name) || surface == nullptr) {
		return false;
	}
	// Cached under its name in lower case as the PCX cache keeps names;
	// let go after drawing unless something had it cached before.
	std::string lower(name);
	for (char & c : lower) {
		if (c >= 'A' && c <= 'Z') {
			c = static_cast<char>(c - 'A' + 'a');
		}
	}
	BSurface * picture = PCX::Instance.GetSurface(lower.c_str(), nullptr);
	bool const ours = picture == nullptr;
	if (ours) {
		if (!PCX::Instance.ForceLoadFile(lower.c_str(), 2, 0)) {
			return false;
		}
		picture = PCX::Instance.GetSurface(lower.c_str(), nullptr);
	}
	if (picture == nullptr) {
		return false;
	}
	Span const across = Centre(area.Width, picture->GetWidth());
	Span const down = Centre(area.Height, picture->GetHeight());
	RectangleStruct const to{area.X + across.To, area.Y + down.To, across.Length, down.Length};
	RectangleStruct const from{across.From, down.From, across.Length, down.Length};
	surface->CopyFromPart(&to, picture, &from, false, false);
	if (ours) {
		PCX::Instance.UnloadFile(lower.c_str());
	}
	return true;
}

void Reset_Media()
{
	IconPath.clear();
}

} // namespace Delta1
} // namespace Library
