#pragma once

// Not a test: what the tests that reach the theater's tile loader
// (IsometricTileTypeClass::LoadTiles, 0x545150, real since wave 19b) need.
//
// - WorkDir makes the test's own directory (<test>.d) and works in it for
//   its life (ctest runs the tests side by side in one directory), then
//   goes back and removes it (when empty).
// - TheaterFile writes a file the loader reads into the working directory
//   for its life (the theater INI <ControlFileName>MD.INI, a tile file, a
//   palette, ...) and removes it after. Each test also uses a theater of
//   its own.
// - DeleteWatch hears the tile types' destructor (0x544A70, real since
//   wave 20a; the loader deletes each type left in Array through slot 8,
//   0x54A170): it listens on the invalid-type notification list, which
//   the destructor announces the type to first (removed), and notes each
//   tile type announced, in order (a type's next variant follows it: the
//   destructor deletes the chain). The noted pointers are only compared
//   (the types are freed). A test lends the loader types made with new;
//   the announcement reaches the rules, so RulesClass::Instance must be
//   set. The types the loader makes are left to the program's end.
// - Screen puts a stand-in primary surface in place for its life: the
//   loader resets the lights (LightConvertClass::ResetAll, 0x545000),
//   which makes the theater's plain light for the primary surface. The
//   light is left in LightConvertClass::Array; the cells' lights are
//   cleared by the reset.
// - NoCells gives a map without cells a cell table of nulls for its life,
//   so that the lights' reset walks no cell.

#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"

#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace TileLoader {

class WorkDir
{
public:
	explicit WorkDir(char const * directory) : Directory(directory)
	{
		mkdir(directory, 0755);
		Entered = chdir(directory) == 0;
	}

	~WorkDir()
	{
		if (Entered && chdir("..") == 0) {
			rmdir(Directory.c_str());
		}
	}

	WorkDir(WorkDir const &) = delete;
	WorkDir & operator=(WorkDir const &) = delete;

private:
	std::string Directory;
	bool Entered = false;
};

class TheaterFile
{
public:
	TheaterFile(char const * name, std::string const & contents) : Name(name)
	{
		std::FILE * const file = std::fopen(name, "wb");
		if (file != nullptr) {
			std::fwrite(contents.data(), 1, contents.size(), file);
			std::fclose(file);
		}
	}

	~TheaterFile() { std::remove(Name.c_str()); }

	TheaterFile(TheaterFile const &) = delete;
	TheaterFile & operator=(TheaterFile const &) = delete;

private:
	std::string Name;
};

class DeleteWatch
{
public:
	DeleteWatch() : Ear(this)
	{
		AbstractClass * const listener = &Ear;
		PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener);
	}

	~DeleteWatch()
	{
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
		AbstractClass * const listener = &Ear;
		int const index = listeners.FindItemIndex(listener);
		if (index != -1) {
			listeners.RemoveItem(index);
		}
	}

	DeleteWatch(DeleteWatch const &) = delete;
	DeleteWatch & operator=(DeleteWatch const &) = delete;

	// The tile types announced as removed, in order.
	std::vector<IsometricTileTypeClass *> Deleted;

private:
	class Listener : public AbstractClass
	{
	public:
		explicit Listener(DeleteWatch * watch) : Watch(watch) {}
		AbstractType WhatAmI() const override { return AbstractType::None; }
		// The announcement comes while the type is whole (the first thing
		// its destructor does), so its kind can be asked.
		void PointerExpired(AbstractClass * object, bool removed) override
		{
			if (removed && object != nullptr && object->WhatAmI() == AbstractType::IsotileType) {
				Watch->Deleted.push_back(static_cast<IsometricTileTypeClass *>(object));
			}
		}

	private:
		DeleteWatch * Watch;
	};

	Listener Ear;
};

// The order DeleteWatch notes `tiles` in when the loader deletes them:
// each, then its NextVariant chain.
inline std::vector<IsometricTileTypeClass *> DeletionOrder(std::vector<IsometricTileTypeClass *> const & tiles)
{
	std::vector<IsometricTileTypeClass *> order;
	for (IsometricTileTypeClass * tile : tiles) {
		for (IsometricTileTypeClass * link = tile; link != nullptr; link = link->NextVariant) {
			order.push_back(link);
		}
	}
	return order;
}

class Screen
{
public:
	Screen() : Saved(ScreenSurface::Primary) { ScreenSurface::Primary = &Stand; }
	~Screen() { ScreenSurface::Primary = Saved; }

	Screen(Screen const &) = delete;
	Screen & operator=(Screen const &) = delete;

private:
	class StandIn : public Surface
	{
	public:
		void * Lock(int, int) override { return nullptr; }
		bool Unlock() override { return true; }
		int GetBytesPerPixel() const override { return 2; }
	};

	StandIn Stand;
	Surface * Saved;
};

class NoCells
{
public:
	NoCells()
		: Nulls(0x400, nullptr), SavedItems(MapClass::Instance.Cells.Items), SavedRect(MapClass::Instance.MapRect)
	{
		// Width 1: the walk's first step reads entry 0x201, a null.
		MapClass::Instance.Cells.Items = Nulls.data();
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 1, 1};
	}

	~NoCells()
	{
		MapClass::Instance.Cells.Items = SavedItems;
		MapClass::Instance.MapRect = SavedRect;
	}

	NoCells(NoCells const &) = delete;
	NoCells & operator=(NoCells const &) = delete;

private:
	std::vector<CellClass *> Nulls;
	CellClass ** SavedItems;
	RectangleStruct SavedRect;
};

} // namespace TileLoader
