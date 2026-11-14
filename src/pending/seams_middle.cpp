#include "pending/seams_middle.h"

#include "runtime/pending.h"

// The middle range's forwarding seams (see the header).

namespace Seam {

// pending 0x6C99D0 MovieSubtitles::Load(const char *) (?)
MovieSubtitles * MovieSubtitles_Load(char const * name)
{
	return Pending::Call<MovieSubtitles *>(0x6C99D0, name);
}

// pending 0x6C9AE0 MovieSubtitles::Free() (?)
void MovieSubtitles_Free(MovieSubtitles * self)
{
	Pending::Call<void>(0x6C9AE0, self);
}

// pending 0x6C9C60 MovieSubtitles::Update(unsigned) (?)
bool MovieSubtitles_Update(MovieSubtitles * self, unsigned time)
{
	return Pending::Call<bool>(0x6C9C60, self, time);
}

// pending 0x6C9D20 MovieSubtitles::Rewind() (?)
void MovieSubtitles_Rewind(MovieSubtitles * self)
{
	Pending::Call<void>(0x6C9D20, self);
}

// pending 0x6C9D30 MovieSubtitles::SetCallback(void *) (?)
void MovieSubtitles_SetCallback(MovieSubtitles * self, void * callback)
{
	Pending::Call<void>(0x6C9D30, self, callback);
}

// pending 0x40A7A0 Audio::DirectSound() (?)
void * Audio_DirectSound()
{
	return Pending::Call<void *>(0x40A7A0);
}

// pending 0x40A7C0 Audio::SetPrimaryFormat(int, int, int) (?)
void Audio_SetPrimaryFormat(int rate, int bits, int channels)
{
	Pending::Call<void>(0x40A7C0, rate, bits, channels);
}

// pending 0x40A850 Audio::RestorePrimaryFormat() (?)
void Audio_RestorePrimaryFormat()
{
	Pending::Call<void>(0x40A850);
}

} // namespace Seam
