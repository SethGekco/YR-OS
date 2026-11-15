#include "scenario/previewclass.h"

#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "graphics/readpcx.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "platform/window.h"
#include "runtime/buffer.h"
#include "runtime/bufferstraw.h"
#include "runtime/lzopipe.h"
#include "runtime/straw.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace {

// The display's shifts as the CPU applies them (the count masked to 5
// bits).
unsigned Shift(int count)
{
	return static_cast<unsigned>(count) & 31u;
}

// One component of `pixel` (its low 16 bits) unpacked to 8 bits: shifted
// down by `left` as a word, then up by `right` as a byte.
unsigned Unpack(unsigned pixel, int left, int right)
{
	unsigned const word = (pixel & 0xFFFFu) >> Shift(left);
	return (word << Shift(right)) & 0xFFu;
}

// An 8-bit component packed into place.
unsigned Pack(unsigned component, int right, int left)
{
	return (component >> Shift(right)) << Shift(left);
}

// STARTBUT.SHP, loaded on the first drawing of the start points (0xAC4E80;
// its guard bit 0 of 0xAC4E90).
void * StartButtonShape = nullptr;
bool StartButtonLoaded = false;

} // namespace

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

// gamemd 0x640710 PreviewClass::DrawStartPoints(HWND)
void PreviewClass::DrawStartPoints(void * dialog)
{
	Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
	if (ImageSurface == nullptr) {
		return;
	}
	// Deliberate: the rectangle starts as zeros; the executable leaves it
	// as the stack had it when the control has no window rectangle.
	LTRBStruct box{};
	UI::GetDisplayRect(Platform::Get_Dialog_Item(dialog, 0x468), &box); // 0x7E14A8, 0x775690
	RectangleStruct const area{box.Left, box.Top, box.Right - box.Left, box.Bottom - box.Top};
	RectangleStruct whole;
	RectangleStruct const picture = *ImageSurface->GetRect(&whole); // slot 30
	if (picture.Width == 0 || picture.Height == 0) {
		// Deliberate guard: the executable divides by the picture's size
		// (a divide fault for an empty picture).
		return;
	}
	int const tall = area.Height * 1000 / picture.Height;
	int const wide = area.Width * 1000 / picture.Width;
	int const scale = tall < wide ? tall : wide;
	int const scaledWidth = picture.Width * scale;
	int const scaledHeight = picture.Height * scale;
	RectangleStruct const to{
		area.Width / 2 - scaledWidth / 2000 + area.X,
		area.Height / 2 - scaledHeight / 2000 + area.Y,
		scaledWidth / 1000,
		scaledHeight / 1000,
	};
	DSurface::Alternate->FillRect(area, 0); // slot 5; 0x887310
	RectangleStruct from;
	DSurface::Alternate->CopyFromPart(&to, ImageSurface, ImageSurface->GetRect(&from), false, false); // slot 2

	if (!StartButtonLoaded) {
		StartButtonLoaded = true;
		bool allocated = false; // not read
		StartButtonShape = FileSystem::LoadWholeFileEx("STARTBUT.SHP", allocated); // 0x4A38D0; 0x836DE4
	}
	ConvertClass * const drawer = OwnerDraw::GetShellConvert(); // 0x72E280
	ColorScheme * const yellow = ColorScheme::Find("Yellow", 1); // 0x68CA50; 0x820524

	int const count = ScenarioClass::Instance->NumberStartingPoints; // 0xA8B230, +0x113C
	if (count <= 0 || count > 8) {
		return;
	}
	// The count is read again (from the scenario) after each point.
	for (int i = 0; i < ScenarioClass::Instance->NumberStartingPoints; ++i) {
		ScenarioClass const & scenario = *ScenarioClass::Instance;
		if (scenario.Width == 0 || scenario.Height == 0) {
			// Deliberate guard: the executable divides by the map's size.
			return;
		}
		Point2D const & start = scenario.StartingPoints[i]; // +0x1140
		int const x = (start.X - scenario.StartX) * 1000 / scenario.Width * to.Width / 1000 + to.X; // +0x112C, +0x1134
		int const y = (start.Y - scenario.StartY) * 1000 / scenario.Height * to.Height / 1000 + to.Y; // +0x1130, +0x1138
		if (StartButtonShape != nullptr) {
			Point2D const at{x - 9, y - 6};
			RectangleStruct bounds;
			CC_Draw_Shape(DSurface::Alternate, drawer, static_cast<SHPStruct *>(StartButtonShape), 0, &at,
				DSurface::Alternate->GetRect(&bounds), 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
		}
		if (yellow == nullptr) {
			// Deliberate guard: without a "Yellow" scheme the executable
			// reads the colour through a null pointer; no number here.
			continue;
		}
		Point2D const textAt{x - 2, y - 6};
		Point2D printed;
		RectangleStruct bounds;
		// The executable passes 8 as the back colour scheme, which is not
		// read; null here.
		Fancy_Text_Print_Wide(&printed, u"%d", DSurface::Alternate, DSurface::Alternate->GetRect(&bounds), &textAt,
			yellow, nullptr, 0x19, i + 1); // 0x4A61C0; 0x81B3D0
	}
}

// The column (pixels / 60) and row (pixels / 30) of a cell's centre on the
// tactical view (the cell's leptons times 256 plus 128; z 0).
namespace {

void Cell_Column_Row(CellStruct const & cell, int & column, int & row)
{
	CoordStruct const centre{cell.X * 256 + 128, cell.Y * 256 + 128, 0}; // 0x41C230
	int x = 0;
	int y = 0;
	TacticalClass::Instance->LeptonsToPixels(centre.X, centre.Y, &x, &y); // 0x887324, 0x6D62E0
	column = x / 60;
	row = y / 30;
}

} // namespace

// gamemd 0x640A40 PreviewClass::DrawMap(DSurface&)
void PreviewClass::DrawMap(DSurface & surface)
{
	if (ImageSurface == nullptr) {
		return;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	// The smallest column and row of the usable cells (10000 for none);
	// the executable also keeps the largest, which nothing reads.
	int left = 10000;
	int top = 10000;
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (!map.IsWithinUsableArea(cell->MapCoords, false)) { // +0x24; 0x578460
			continue;
		}
		int column = 0;
		int row = 0;
		Cell_Column_Row(cell->MapCoords, column, row);
		if (column < left) {
			left = column;
		}
		if (row < top) {
			top = row;
		}
	}

	// Quirk kept: the defined waypoints among the first eight are counted,
	// then the waypoints from 0 to one less than that count are walked: a
	// gap among the first eight leaves the last of them out. (The
	// executable also asks that the index be 0 or at most 8, always so.)
	int defined = 0;
	for (int i = 0; i < 8; ++i) {
		if (ScenarioClass::Instance->IsDefinedWaypoint(i)) { // 0xA8B230, 0x68BD80
			++defined;
		}
	}
	// Each start a black square of 4 by 4 on the picture: two picture
	// columns a cell column, one row a cell row.
	for (int i = 0; i < defined; ++i) {
		if (!ScenarioClass::Instance->IsDefinedWaypoint(i)) {
			continue;
		}
		CellStruct cell;
		ScenarioClass::Instance->GetWaypointCoords(&cell, i); // 0x68BCC0
		int column = 0;
		int row = 0;
		Cell_Column_Row(cell, column, row);
		RectangleStruct const spot{(column - left) * 2 - 1, row - top - 1, 4, 4};
		RectangleStruct whole;
		// The colour is black packed with the display's shifts: 0.
		ImageSurface->FillRectEx(*ImageSurface->GetRect(&whole), spot, 0); // slots 30, 4
	}

	// The preview's place on the screen, by the display's width (the
	// constants at 0x7F5BE4 and 0x7F5BE8).
	RectangleStruct target;
	if (Drawing::RenderWidth == 800) { // 0x8A00A4
		target = RectangleStruct{499, 379, 216, 166};
	} else if (Drawing::RenderWidth == 1024) {
		target = RectangleStruct{570, 424, 300, 260};
	} else {
		target = RectangleStruct{385, 270, 200, 200};
	}
	RectangleStruct whole;
	RectangleStruct const picture = *ImageSurface->GetRect(&whole);
	if (picture.Width == 0 || picture.Height == 0) {
		// Deliberate guard: the executable divides by the picture's size
		// (a divide fault for an empty picture).
		return;
	}
	int const tall = target.Height * 1000 / picture.Height;
	int const wide = target.Width * 1000 / picture.Width;
	int const scale = tall < wide ? tall : wide;
	// The picture scaled into the middle of a surface of the target's size.
	int const marginX = (target.Width - picture.Width * scale / 1000) / 2;
	int const marginY = (target.Height - picture.Height * scale / 1000) / 2;
	RectangleStruct const inner{marginX, marginY, target.Width - marginX * 2, target.Height - marginY * 2};
	DSurface * const work = new DSurface(target.Width, target.Height, true, false); // 0x7C8E17, 0x4BA5A0
	RectangleStruct from;
	work->CopyFromPart(&inner, ImageSurface, ImageSurface->GetRect(&from), false, false); // slot 2

	// Quirk kept: the marker shape is read on every call and never freed
	// (whether the block is the loader's own is not read).
	bool allocated = false;
	auto * const marker = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("mmpb.shp", allocated)); // 0x4A38D0; 0x836DF4
	// Each start with a house gets the marker in the house's colours, at
	// its cell's place on the map (the column and row from the smallest
	// ones, over the map's width and height, in millionths).
	for (int i = 0; i < defined; ++i) {
		if (!ScenarioClass::Instance->IsDefinedWaypoint(i)) {
			continue;
		}
		ScenarioClass const & scenario = *ScenarioClass::Instance;
		CellStruct cell;
		scenario.GetWaypointCoords(&cell, i);
		int column = 0;
		int row = 0;
		Cell_Column_Row(cell, column, row);
		int const house = scenario.HouseIndices[i]; // +0x1180
		if (house == -1) {
			continue;
		}
		LightConvertClass * const colors
			= ColorScheme::Array.Items[HouseClass::ArrayItems[house]->ColorSchemeIndex]->LightConvert; // 0xA8022C, +0x16054; 0xB054D4, +0x30C
		if (marker == nullptr || colors == nullptr) {
			continue;
		}
		if (scenario.Width == 0 || scenario.Height == 0) {
			// Deliberate guard: the executable divides by the map's size;
			// the rest of the starts are left out.
			break;
		}
		Point2D const at{
			(column - left) * 1000000 / scenario.Width * inner.Width / 1000000 - 3 + inner.X, // +0x1134
			(row - top) * 1000000 / scenario.Height * inner.Height / 1000000 - 2 + inner.Y,   // +0x1138
		};
		RectangleStruct bounds;
		CC_Draw_Shape(work, colors, marker, 0, &at, work->GetRect(&bounds), 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0,
			0, 0); // 0x4AED70
	}

	surface.FillRect(target, 0); // slot 5
	RectangleStruct all;
	surface.CopyFromPart(&target, work, work->GetRect(&all), false, false); // slot 2
	delete work; // slot 0 with 1
}

// gamemd 0x641B00 PreviewClass::ReadPreviewPack(INIClass&)
bool PreviewClass::ReadPreviewPack(INIClass & ini)
{
	ini.Reset(); // 0x526B00
	if (ImageSurface != nullptr) {
		delete ImageSurface; // slot 0 with 1
		ImageSurface = nullptr;
	}
	int size[4];
	ini.Read4Integers(size, "Preview", "Size", &MapClass::Instance.VisibleRect.X); // 0x527CC0; 0x7F0048, 0x820178, 0x87F8E4
	ImageSurface = new DSurface(size[2], size[3], true, false); // 0x4BA5A0
	ImageSurface->Fill(0); // slot 6

	int const room = DSurface::Alternate->GetHeight() * DSurface::Alternate->GetWidth()
		* DSurface::Alternate->GetBytesPerPixel(); // slots 32, 31, 28
	void * const pixels = DSurface::Alternate->Lock(0, 0); // slot 23
	if (pixels == nullptr) {
		return true;
	}
	int const read = ini.ReadUUBlock("PreviewPack", pixels, room); // 0x526FB0; 0x7F004C
	if (read > 0) {
		// The block is read again through a second lock of the Alternate.
		BufferStraw packed(DSurface::Alternate->Lock(0, 0), read);
		LZOStraw unpacked(1, 0x2000); // 0x55C720
		unpacked.Straw::Get_From(&packed); // 0x6C9890, a direct call
		unsigned char rgb[3] = {0, 0, 0};
		ImageSurface->Lock(0, 0); // its answer not read
		for (int y = 0; y < ImageSurface->GetHeight(); ++y) {
			for (int x = 0; x < ImageSurface->GetWidth(); ++x) {
				if (unpacked.Get(rgb, 3) != 3) { // 0x55C7C0, a direct call
					ImageSurface->Unlock(); // slot 24
					DSurface::Alternate->Unlock();
					DSurface::Alternate->Unlock();
					return false; // the straws go after the unlocks
				}
				unsigned const color = Pack(rgb[2], Drawing::BlueShiftRight, Drawing::BlueShiftLeft)
					| Pack(rgb[1], Drawing::GreenShiftRight, Drawing::GreenShiftLeft)
					| Pack(rgb[0], Drawing::RedShiftRight, Drawing::RedShiftLeft);
				Point2D const point{x, y};
				ImageSurface->SetPixel(&point, color); // slot 9
			}
		}
		ImageSurface->Unlock();
		DSurface::Alternate->Unlock();
		// The LZOStraw goes (0x55C780), then the BufferStraw's Buffer and
		// Straw parts (0x43AE50, 0x6C9850).
	}
	DSurface::Alternate->Unlock();
	return true;
}

// gamemd 0x641DB0 PreviewClass::ReadPCXPreview(const char*)
bool PreviewClass::ReadPCXPreview(char const * fileName)
{
	CCFileClass file(fileName); // 0x4739F0
	if (!file.Exists(false)) { // 0x473C50, a direct call
		return false;
	}
	if (ImageSurface != nullptr) {
		delete ImageSurface; // slot 0 with 1
		ImageSurface = nullptr;
	}
	Surface * const pcx = Read_PCX_File(&file, nullptr, nullptr, 0); // 0x630310
	if (pcx == nullptr || pcx->GetWidth() == 0 || pcx->GetHeight() == 0) { // slots 31, 32
		// Quirk kept: an empty picture is not freed.
		return false;
	}
	int const height = pcx->GetHeight(); // asked first
	int const width = pcx->GetWidth();
	ImageSurface = new DSurface(width, height, true, false); // 0x4BA5A0
	ImageSurface->Fill(0); // slot 6
	ImageSurface->CopyFromWhole(pcx, false, true); // slot 1
	delete pcx; // slot 0 with 1
	return true;
	// The file's Buffer and the file go with the local (0x43AE50, 0x431B80).
}

// gamemd 0x642130 PreviewClass::CreatePalettedPreview(int, int&)
void * PreviewClass::CreatePalettedPreview(int colors, int & bytes)
{
	if (ImageSurface == nullptr) {
		return nullptr;
	}
	// Deliberate guard: a negative count (the executable allocates and
	// copies by it) is taken as 0.
	if (colors < 0) {
		colors = 0;
	}
	int const halfHeight = ImageSurface->GetHeight() / 2; // slot 32, asked first
	int const halfWidth = ImageSurface->GetWidth() / 2;
	DSurface half(halfWidth, halfHeight, false, false); // 0x4BA5A0
	RectangleStruct const toRect{0, 0, half.Width, half.Height};
	RectangleStruct whole;
	half.DSurface::CopyFromPart(&toRect, ImageSurface, ImageSurface->GetRect(&whole), false, false); // 0x4BB080

	// Every pixel cut to 4 bits a channel and counted by its 12-bit colour
	// 0x0RGB. (The executable also counts the distinct colours; the count is
	// not read.)
	int * const counts = new int[0x1000](); // 0x4000 bytes, zeroed
	half.DSurface::Lock(0, 0); // 0x4BAD80; its answer not read
	for (int y = 0; y < half.Height; ++y) {
		for (int x = 0; x < half.Width; ++x) {
			Point2D const at{x, y};
			unsigned const pixel = half.XSurface::GetPixel(&at); // 0x7BAE60
			unsigned const red = Unpack(pixel, Drawing::RedShiftLeft, Drawing::RedShiftRight) & 0xF0u;
			unsigned const green = Unpack(pixel, Drawing::GreenShiftLeft, Drawing::GreenShiftRight) & 0xF0u;
			unsigned const blue = Unpack(pixel, Drawing::BlueShiftLeft, Drawing::BlueShiftRight) & 0xF0u;
			unsigned const cut = Pack(red, Drawing::RedShiftRight, Drawing::RedShiftLeft)
				| Pack(green, Drawing::GreenShiftRight, Drawing::GreenShiftLeft)
				| Pack(blue, Drawing::BlueShiftRight, Drawing::BlueShiftLeft);
			half.XSurface::SetPixel(&at, cut); // 0x7BAEB0
			++counts[(red << 4) | green | (blue >> 4)];
		}
	}
	half.DSurface::Unlock(); // 0x4BAF40

	// The most frequent colours in turn (the first on a tie), until none is
	// left. Deliberate: the entries past the last colour are 0; the
	// executable leaves them as the heap had them.
	unsigned short * const palette = new unsigned short[static_cast<std::size_t>(colors)]();
	for (int i = 0; i < colors; ++i) {
		int best = -1;
		int most = 0;
		for (int j = 0; j < 0x1000; ++j) {
			if (counts[j] > most) {
				most = counts[j];
				best = j;
			}
		}
		if (best == -1) {
			break;
		}
		counts[best] = 0;
		palette[i] = static_cast<unsigned short>(best);
	}

	// Each pixel the colour nearest to it: the first exact one, else the
	// first of the smallest sum of the channels' differences; 0 for none
	// or for one past 0xFF.
	std::size_t const area = static_cast<std::size_t>(half.Width) * static_cast<std::size_t>(half.Height);
	unsigned char * const indices = new unsigned char[area];
	unsigned char * write = indices;
	half.DSurface::Lock(0, 0);
	for (int y = 0; y < half.Height; ++y) {
		for (int x = 0; x < half.Width; ++x) {
			Point2D const at{x, y};
			unsigned const pixel = half.XSurface::GetPixel(&at);
			int const red = static_cast<int>(Unpack(pixel, Drawing::RedShiftLeft, Drawing::RedShiftRight));
			int const green = static_cast<int>(Unpack(pixel, Drawing::GreenShiftLeft, Drawing::GreenShiftRight));
			int const blue = static_cast<int>(Unpack(pixel, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
			int found = -1;
			int nearest = 0xFFFF;
			for (int j = 0; j < colors; ++j) {
				int const entry = palette[j];
				int const distance = std::abs(((entry >> 4) & 0xF0) - red) + std::abs(((entry & 0xF) << 4) - blue)
					+ std::abs((entry & 0xF0) - green);
				if (distance == 0) {
					found = j;
					break;
				}
				if (distance < nearest) {
					nearest = distance;
					found = j;
				}
			}
			*write++ = static_cast<unsigned char>(found == -1 || found >= 0x100 ? 0 : found);
		}
	}
	half.DSurface::Unlock();

	int const head = colors * 2 + 0xC;
	int const total = static_cast<int>(area) + head;
	unsigned char * const block = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(total))); // 0x7C8E17
	int const sizes[3] = {half.Width, half.Height, colors};
	std::memcpy(block, sizes, sizeof sizes);
	std::memcpy(block + 0xC, palette, static_cast<std::size_t>(colors) * 2);
	std::memcpy(block + head, indices, area);
	delete[] palette;
	delete[] indices;
	delete[] counts;
	bytes = total;
	// (A debug print of the size, 0x4068E0 with 0x836E64, is dropped.)
	return block;
	// The half-size surface goes here (0x4BA6B0).
}

// gamemd 0x6425F0 PreviewClass::CreatePreviewSurface(void*)
void PreviewClass::CreatePreviewSurface(void * data)
{
	unsigned char const * const block = static_cast<unsigned char const *>(data);
	int sizes[3];
	std::memcpy(sizes, block, sizeof sizes);
	int const width = sizes[0];
	int const height = sizes[1];
	int const colors = sizes[2];
	if (ImageSurface != nullptr) {
		delete ImageSurface; // slot 0 with 1; the pointer is replaced below
	}
	ImageSurface = new DSurface(width, height, true, false); // 0x4BA5A0
	ImageSurface->Fill(0); // slot 6
	unsigned char const * pixel = block + 0xC + colors * 2;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			int const index = *pixel++;
			unsigned color = 0;
			if (index < colors) {
				unsigned short entry;
				std::memcpy(&entry, block + 0xC + index * 2, sizeof entry);
				color = entry;
			}
			// Deliberate guard: an index at or past the colours (only a
			// damaged block) is colour 0; the executable reads the bytes
			// after the colours, past the block for a large index.
			unsigned const packed = Pack((color >> 4) & 0xF0u, Drawing::RedShiftRight, Drawing::RedShiftLeft)
				| Pack(color & 0xF0u, Drawing::GreenShiftRight, Drawing::GreenShiftLeft)
				| Pack((color & 0xFu) << 4, Drawing::BlueShiftRight, Drawing::BlueShiftLeft);
			Point2D const point{x, y};
			RectangleStruct clip;
			ImageSurface->PutPixelClip(point, static_cast<unsigned short>(packed), *ImageSurface->GetRect(&clip)); // slots 34, 30
		}
	}
}
