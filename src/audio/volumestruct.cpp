#include "audio/volumestruct.h"

#include "game/game.h"

// gamemd 0x407100 VolumeStruct::Init(int) (?)
void VolumeStruct::Init(int level)
{
	// The level arrives in EDX.
	Flags = 0;
	LastTime = Game::AudioGetTime();
	Duration = 1000;
	Flags |= Immediate;
	Target = static_cast<int>(static_cast<unsigned>(level) << 16);
	Step = 0x10624D;
	Update(); // a tail jump
}

// gamemd 0x407150 VolumeStruct::Set(int) (?)
void VolumeStruct::Set(int level)
{
	Flags |= Immediate;
	Target = static_cast<int>(static_cast<unsigned>(level) << 16);
}

// gamemd 0x407170 VolumeStruct::Fade(int) (?)
void VolumeStruct::Fade(int level)
{
	Flags &= ~static_cast<unsigned>(Immediate);
	if (Target == Current) {
		LastTime = Game::AudioGetTime();
	}
	Target = static_cast<int>(static_cast<unsigned>(level) << 16);
}

// gamemd 0x407070 VolumeStruct::FadeOut() (?)
void VolumeStruct::FadeOut()
{
	Fade(0); // xor edx, edx and a jump
}

// gamemd 0x4071A0 VolumeStruct::SetRate(int, unsigned, unsigned) (?)
void VolumeStruct::SetRate(int range, unsigned duration, unsigned durationHigh)
{
	// The range arrives in EDX, the two halves of the duration on the
	// stack. An unsigned 32-bit division of the shifted range by the low
	// half. A zero low half is a division fault in the executable; here
	// the step is left as it was.
	if (duration != 0) {
		Step = static_cast<int>((static_cast<unsigned>(range) << 16) / duration);
	}
	Duration = (static_cast<unsigned long long>(durationHigh) << 32) | duration;
}

// gamemd 0x4071C0 VolumeStruct::Update() (?)
int VolumeStruct::Update()
{
	int const distance = static_cast<int>(static_cast<unsigned>(Target) - static_cast<unsigned>(Current));
	if (distance == 0) {
		return 0;
	}
	if ((Flags & Immediate) != 0) {
		Current = Target;
		Flags |= Changed;
		return 1;
	}
	unsigned long long const now = Game::AudioGetTime();
	unsigned long long const passed = now - LastTime;
	LastTime = now;
	// The low half of the ticks passed, or of Duration when more passed
	// than that (an unsigned 64-bit comparison).
	unsigned const ticks = passed > Duration ? static_cast<unsigned>(Duration) : static_cast<unsigned>(passed);
	// A signed 32-bit product that wraps.
	int const move = static_cast<int>(static_cast<unsigned>(Step) * ticks);
	unsigned current = static_cast<unsigned>(Current);
	if (distance < 0) {
		// neg of the distance wraps for INT_MIN, as in the executable.
		int const left = static_cast<int>(0u - static_cast<unsigned>(distance));
		if (move > left) {
			current += static_cast<unsigned>(distance);
		} else {
			current -= static_cast<unsigned>(move);
		}
	} else {
		if (move > distance) {
			current += static_cast<unsigned>(distance);
		} else {
			current += static_cast<unsigned>(move);
		}
	}
	Current = static_cast<int>(current);
	Flags |= Changed;
	return 1;
}

// gamemd 0x4072B0 VolumeStruct::GetTarget() const (?)
unsigned VolumeStruct::GetTarget() const
{
	return static_cast<unsigned>(Target) >> 16;
}

// gamemd 0x401000 AudioLevelsTag::Init() (?)
void AudioLevelsTag::Init()
{
	Volume.Init(0x4000);
	unknown_28.Init(100);
	Pan.Init(0x2000);
	unknown_28.SetRate(10, 1000, 0);
	Volume.SetRate(0x4000, 1000, 0);
	Pan.SetRate(0x4000, 1000, 0);
	Volume.Set(0x4000); // a tail jump
}

// gamemd 0x401080 AudioLevelsTag::Update() (?)
void AudioLevelsTag::Update()
{
	Volume.Update();
	unknown_28.Update();
	Pan.Update();
}

// gamemd 0x4010A0 AudioLevelsTag::AnyChanged() const (?)
bool AudioLevelsTag::AnyChanged() const
{
	return (Volume.Flags & VolumeStruct::Changed) != 0 || (unknown_28.Flags & VolumeStruct::Changed) != 0
		|| (Pan.Flags & VolumeStruct::Changed) != 0;
}

// gamemd 0x401170 AudioLevelsTag::ClearChanged() (?)
void AudioLevelsTag::ClearChanged()
{
	Volume.Flags &= ~static_cast<unsigned>(VolumeStruct::Changed);
	Pan.Flags &= ~static_cast<unsigned>(VolumeStruct::Changed);
	unknown_28.Flags &= ~static_cast<unsigned>(VolumeStruct::Changed);
}

// gamemd 0x401190 AudioLevelsTag::ScaleByMiddle(int) const (?)
int AudioLevelsTag::ScaleByMiddle(int percent) const
{
	// (Current >> 16, a logical shift) * percent as a wrapping product,
	// then a signed division by 100 toward zero.
	unsigned const whole = static_cast<unsigned>(unknown_28.Current) >> 16;
	int const product = static_cast<int>(whole * static_cast<unsigned>(percent));
	return product / 100;
}
