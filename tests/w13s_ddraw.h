#pragma once

// Test doubles of the DirectDraw interfaces of platform/ddraw.h for the
// DSurface tests of the surface pass (wave 13a): a surface backed by host
// memory that records its calls, a DirectDraw object that hands it out and
// a clipper that counts its releases.

#include "platform/ddraw.h"

#include <cstring>
#include <vector>

// A DirectDraw surface of Width x Height pixels of BitCount bits, rows of
// Pitch bytes (a padded pitch by default, to tell the pitch from the width).
struct FakeDDSurface : Platform::IDirectDrawSurface
{
	FakeDDSurface(int width, int height, int pitch = 0, unsigned bitCount = 16, unsigned caps = 0)
		: Width(width), Height(height), Pitch(pitch != 0 ? pitch : width * 2 + 8), BitCount(bitCount), Caps(caps),
		  Memory(static_cast<std::size_t>(Pitch) * static_cast<std::size_t>(height), 0)
	{
	}

	unsigned Release() override
	{
		++Releases;
		return 0;
	}

	int Blt(Platform::DDRect * destRect, Platform::IDirectDrawSurface * source, Platform::DDRect * sourceRect,
		unsigned flags, Platform::DDBltFX * fx) override
	{
		++Blts;
		LastFlags = flags;
		LastSource = source;
		HadFX = fx != nullptr;
		if (destRect != nullptr) {
			LastDest = *destRect;
		}
		if (sourceRect != nullptr) {
			LastSourceRect = *sourceRect;
		}
		if (fx != nullptr) {
			LastFXSize = fx->Size;
			LastFill = fx->FillColor;
		}
		if (BltAnswer != Platform::DD_OK || destRect == nullptr) {
			return BltAnswer;
		}
		// The effect, so the tests can see it: a colour fill, or a copy of
		// the same size from another fake.
		if ((flags & Platform::DDBLT_COLORFILL) != 0 && fx != nullptr) {
			for (int y = destRect->Top; y < destRect->Bottom; ++y) {
				for (int x = destRect->Left; x < destRect->Right; ++x) {
					Word(x, y) = static_cast<unsigned short>(fx->FillColor);
				}
			}
		} else if (source != nullptr && sourceRect != nullptr
			&& destRect->Right - destRect->Left == sourceRect->Right - sourceRect->Left
			&& destRect->Bottom - destRect->Top == sourceRect->Bottom - sourceRect->Top) {
			auto * const from = static_cast<FakeDDSurface *>(source);
			for (int y = 0; y < destRect->Bottom - destRect->Top; ++y) {
				for (int x = 0; x < destRect->Right - destRect->Left; ++x) {
					Word(destRect->Left + x, destRect->Top + y) = from->Word(sourceRect->Left + x, sourceRect->Top + y);
				}
			}
		}
		return Platform::DD_OK;
	}

	int GetBltStatus(unsigned flags) override
	{
		++BltStatusCalls;
		LastStatusFlags = flags;
		return BltStatusAnswer;
	}

	int GetSurfaceDesc(Platform::DDSurfaceDesc * desc) override
	{
		++DescCalls;
		if (DescAnswer != Platform::DD_OK) {
			return DescAnswer;
		}
		Describe(*desc);
		return Platform::DD_OK;
	}

	int IsLost() override
	{
		++LostCalls;
		return Lost ? Platform::DDERR_SURFACELOST : Platform::DD_OK;
	}

	int Lock(Platform::DDRect * rect, Platform::DDSurfaceDesc * desc, unsigned flags, void * event) override
	{
		(void)rect;
		(void)event;
		++Locks;
		LastLockFlags = flags;
		if (LockAnswer != Platform::DD_OK) {
			return LockAnswer;
		}
		Describe(*desc);
		desc->Surface = Memory.data();
		return Platform::DD_OK;
	}

	int Restore() override
	{
		++Restores;
		if (!RestoreWorks) {
			return Platform::DDERR_SURFACELOST;
		}
		Lost = false;
		return Platform::DD_OK;
	}

	int SetClipper(Platform::IDirectDrawClipper * clipper) override
	{
		++SetClippers;
		LastClipper = clipper;
		return Platform::DD_OK;
	}

	int Unlock(void * pixels) override
	{
		++Unlocks;
		LastUnlocked = pixels;
		return Platform::DD_OK;
	}

	void Describe(Platform::DDSurfaceDesc & desc) const
	{
		desc.Width = static_cast<unsigned>(Width);
		desc.Height = static_cast<unsigned>(Height);
		desc.Pitch = Pitch;
		desc.PixelFormat.RGBBitCount = BitCount;
		desc.PixelFormat.RBitMask = RedMask;
		desc.PixelFormat.GBitMask = GreenMask;
		desc.PixelFormat.BBitMask = BlueMask;
		desc.Caps = Caps;
	}

	unsigned short & Word(int x, int y)
	{
		return *reinterpret_cast<unsigned short *>(&Memory[static_cast<std::size_t>(y * Pitch + x * 2)]);
	}

	void FillWords(unsigned short value)
	{
		for (int y = 0; y < Height; ++y) {
			for (int x = 0; x < Width; ++x) {
				Word(x, y) = value;
			}
		}
	}

	int Width;
	int Height;
	int Pitch;
	unsigned BitCount;
	unsigned Caps;
	std::vector<unsigned char> Memory;
	// The pixel format's masks (none unless a test sets them).
	unsigned RedMask = 0;
	unsigned GreenMask = 0;
	unsigned BlueMask = 0;

	// Answers.
	bool Lost = false;
	bool RestoreWorks = true;
	int LockAnswer = Platform::DD_OK;
	int DescAnswer = Platform::DD_OK;
	int BltStatusAnswer = Platform::DD_OK;
	int BltAnswer = Platform::DD_OK;

	// Records.
	int Releases = 0;
	int Blts = 0;
	int BltStatusCalls = 0;
	int DescCalls = 0;
	int LostCalls = 0;
	int Locks = 0;
	int Restores = 0;
	int SetClippers = 0;
	int Unlocks = 0;
	unsigned LastFlags = 0;
	unsigned LastStatusFlags = 0;
	unsigned LastLockFlags = 0xFFFFFFFFu;
	unsigned LastFXSize = 0;
	unsigned LastFill = 0;
	bool HadFX = false;
	Platform::IDirectDrawSurface * LastSource = nullptr;
	Platform::IDirectDrawClipper * LastClipper = reinterpret_cast<Platform::IDirectDrawClipper *>(1);
	void * LastUnlocked = nullptr;
	Platform::DDRect LastDest;
	Platform::DDRect LastSourceRect;
};

// Hands out `Next` (which may be null) and keeps the description asked for.
struct FakeDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		(void)outer;
		++Creates;
		Asked = *desc;
		*surface = Next;
		return Next != nullptr ? Platform::DD_OK : Platform::DDERR_SURFACELOST;
	}

	Platform::IDirectDrawSurface * Next = nullptr;
	Platform::DDSurfaceDesc Asked;
	int Creates = 0;
};

struct FakeClipper : Platform::IDirectDrawClipper
{
	unsigned Release() override
	{
		++Releases;
		return 0;
	}
	int Releases = 0;
};
