// The credits screen (wave 24a, foundation). See ego/credits.h.
#include "ego/credits.h"

#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "drawing/textprint.h"
#include "ego/egoclass.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fixes.h"
#include "shell/msengine.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"

#include <iterator>
#include <new>

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\Egos.CPP"; // 0x8207EC

// wcslen (0x7CA405).
int Length(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcscpy (0x7CA489).
void Copy(WideChar * to, WideChar const * from)
{
	while ((*to++ = *from++) != 0) {
	}
}

// One pixel of a darkened row: each channel of `pixel` (the 16-bit masks
// ColorShiftRed, ColorShiftGreen, ColorShiftBlue) times `inverse` / 256,
// the red and green results kept within their masks, the blue one not
// (as the executable computes it; only the low 16 bits are stored).
unsigned short Darkened(unsigned short pixel, unsigned inverse)
{
	unsigned const old = pixel;
	unsigned const green = ((OwnerDraw::ColorShiftGreen & old) * inverse >> 8) & OwnerDraw::ColorShiftGreen; // 0xAC48BA
	unsigned const red = ((OwnerDraw::ColorShiftRed & old) * inverse >> 8) & OwnerDraw::ColorShiftRed;     // 0xAC48B8
	unsigned const blue = (OwnerDraw::ColorShiftBlue & old) * inverse >> 8; // 0xAC48BC
	return static_cast<unsigned short>(green | red | blue);
}

// A line's block and the line (0x7C8B3D twice, the text first: the
// destructor 0x4C3CD0 in line).
void Delete_Ego(EgoClass * ego)
{
	if (ego != nullptr) {
		delete ego;
	}
}

// The executable's wait for the frame's time, in line after each frame:
// the tick stopwatch (0x887338, its reading in line) against `frame`
// frames of FrameDelay ticks since `start`; a key ends the wait early and
// is left queued.
void Wait_For_Frame(int start, int frame)
{
	while (TickStopwatch::Instance.Value() - start < EgoClass::FrameDelay * frame // 0x820770
		&& InputManagerClass::Instance->Check() == 0) { // 0x54F000 on 0x87F770
	}
}

} // namespace

// gamemd 0x4C3E30 Show_Who_Was_Responsible() (?)
void Show_Who_Was_Responsible()
{
	DSurface::Temp = DSurface::Alternate; // 0x887314, 0x887310
	CCFileClass file("CREDITSMD.TXT"); // 0x4739F0; 0x82084C
	if (!file.Exists(false)) { // 0x473C50
		return; // the file's destructor (0x43AE50, 0x431B80)
	}
	// Modelling: the block's last byte is never written by the executable;
	// only an empty file reads it (as its one byte, which makes no line
	// whatever it is). It is zero here.
	char * const text = new char[file.GetFileSize() + 1](); // 0x473C00; 0x7C8E17
	file.ReadBytes(text, file.GetFileSize()); // 0x473B10
	GadgetClass::ColorSchemeName = "Green"; // 0x822724; 0x82053C
	Point2D const corner{0, 0};
	ColorScheme * const gold = ColorScheme::Find("LightGold", 1); // 0x68CA50; 0x820840
	RectangleStruct bounds;
	RectangleStruct * const area = DSurface::Temp->GetRect(&bounds); // slot 30
	Point2D printed;
	Fancy_Text_Print_Wide(&printed, u" ", DSurface::Temp, area, &corner, gold, nullptr, 0x148); // 0x4A61C0; 0x82083C

	// The text cut into phrases (see the header).
	char * cursor = text;                    // ESI
	int remaining = file.GetFileSize();      // +0x24, asked a third time
	int line = 0;                            // +0x1C
	int column = 0;                          // +0x10
	int y = DSurface::Hidden->GetHeight() + 2; // +0x14; 0x88730C, slot 32
	int lastLine = -2;                       // +0x30 the line of the phrase before
	do {
		char const first = *cursor++;
		--remaining;
		switch (first) {
		case '\t':
			column = (column + 8) & ~7;
			break;
		case '\n':
			break;
		case '\r':
			++line;
			y += 0x10;
			column = 0;
			break;
		case ' ':
			++column;
			break;
		default: {
			char * const start = cursor - 1;             // +0x2C
			char const * const limit = cursor + remaining; // the text's end
			char * end = start;
			char previous = first;
			char stop = 0; // +0x1B the byte that ended the phrase
			bool done = false;
			do {
				stop = *end++;
				switch (stop) {
				case '\t':
				case '\n':
				case '\r':
					done = true;
					break;
				case ' ':
					if (previous == ' ') {
						done = true;
					}
					break;
				default:
					break;
				}
				if (end >= limit) {
					done = true;
				}
				previous = stop;
			} while (!done);
			if (end >= limit) {
				// Dropped: the scan goes on at the phrase's second byte.
				break;
			}
			if (end[-2] == ' ') {
				--end; // the space before the end is cut off; the end byte is read again
			}

			int flags = 0x48;
			if (column > 3 && column < 8) {
				flags = 0x148;
			} else if (column > 8) {
				flags = 0x248;
			}
			if (column > 3 && column < 8 && line - lastLine > 1) {
				flags |= 0x80;
			} else {
				flags |= 0x20;
			}
			lastLine = line;
			char const saved = end[-1]; // +0x2B
			end[-1] = 0;

			// The executable tests operator new's answer: a null line is
			// added to the vector as it is.
			EgoClass * const ego = new (std::nothrow) EgoClass; // 0x7C8E17(0x10)
			if (ego != nullptr) {
				WideChar * out = EgoClass::LineBuffer; // 0x8A0F5C
				WideChar * const bufferEnd = EgoClass::LineBuffer + std::size(EgoClass::LineBuffer) - 1;
				// One character into the line.
				auto const put = [&](WideChar character) {
					if constexpr (Fixes::Enabled) {
						// FIX CreditsLineBound: the executable writes a
						// phrase of any length into the 0x8A0F5C buffer
						// (past it into the lines' vector); here the line is
						// cut at the buffer's end.
						if (out >= bufferEnd) {
							return;
						}
					}
					*out++ = character;
				};
				EgoClass::LineBuffer[0] = 0;
				char const * in = start;
				while (*in != 0) {
					if (*in != '{') {
						put(static_cast<unsigned char>(*in));
						++in;
						continue;
					}
					++in;
					char const * const label = in;
					unsigned length = 0;
					while (*in != 0 && *in != '}') {
						++length;
						++in;
					}
					WideChar const * replacement = nullptr;
					if (length == 0) {
						replacement = u"{Missing Label}"; // 0x82081C; the brace (or end) at `in` is read next
					} else if (length > 0x1F) {
						replacement = u"{Bad Label}"; // 0x820804; the same
					} else {
						char key[0x20]; // spaces and tabs left out
						char * k = key;
						in = label;
						while (*in != 0 && *in != '}') {
							if (*in != ' ' && *in != '\t') {
								*k++ = *in;
							}
							++in;
						}
						*k = 0;
						if (*in == '}') {
							++in;
						}
						replacement = StringTable::LoadString(key, nullptr, SourceFile, 0x11C); // 0x734E60
					}
					if (replacement != nullptr) {
						if constexpr (Fixes::Enabled) {
							for (WideChar const * r = replacement; *r != 0; ++r) {
								put(*r);
							}
						} else {
							Copy(out, replacement);   // 0x7CA489
							out += Length(replacement); // 0x7CA405
						}
					}
				}
				*out = 0;
				ego->X = 0;     // +0x04
				ego->Y = y;     // +0x08
				ego->Flags = flags; // +0x0C
				ego->Text = new WideChar[Length(EgoClass::LineBuffer) + 1]; // +0x00; 0x7C8E17, unchecked
				Copy(ego->Text, EgoClass::LineBuffer);
			}
			EgoClass::Array.AddItem(ego); // in line; 0x8A3770, slot 2 to grow

			column += static_cast<int>(end - start);
			end[-1] = saved;
			remaining -= static_cast<int>(end - start) - 1;
			cursor = end;
			if (stop == '\r') {
				++line;
				y += 0x10;
				column = 0;
			} else if (stop == '\t') {
				column = (column + 7) & ~7;
			}
			break;
		}
		}
	} while (remaining > 0);

	ThemeClass::Instance.Stop(false); // 0x720EA0 on 0xA83D10
	DSurface::Hidden->Fill(0); // slot 6
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	// The executable tests operator new's answer and calls through the
	// null canvas then.
	EgoClass::Canvas = new DSurface(DSurface::WindowBounds.Width, DSurface::WindowBounds.Height, false, false); // 0x24 bytes; 0x4BA5A0; 0x886FB8, 0x886FBC
	EgoClass::Canvas->CopyFromWhole(DSurface::Hidden, false, true); // slot 1
	InputManagerClass::Instance->DoSomething(); // 0x54F720 on 0x87F770
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	float const volume = options.MovieVolume; // +0x40 (the score volume)
	DSurface::Temp = DSurface::Hidden;
	// The x87 compare against 0.0 (0x7E2800) counts NaN as equal.
	if (!(volume < 0.0f) && !(volume > 0.0f)) {
		options.SetScoreVolume(0.4f, false); // 0x5FA4A0; 0x3ECCCCCD
	}
	ThemeClass::Instance.Queue(ThemeClass::Instance.FindIndex("CREDITS")); // 0x721210, 0x720B20; 0x8207E4
	int const start = TickStopwatch::Instance.Value(); // +0x10; 0x887338 read in line
	int frame = 0;      // EBX
	int step = 0;       // +0x14
	int stepRounds = 0; // +0x24 (?) counted, never read
	bool redraw = false; // +0x1C (its low byte)
	WWMouseClass::Instance->HideCursor(); // slot 3

	if (EgoClass::Array.Count != 0) { // +0x10 of 0x8A3770
		do {
			++frame;
			if (MSEngine::RedrawPending) { // 0x8A00A0
				MSEngine::RedrawPending = false;
				redraw = true;
				if (!DSurface::WindowedMode) { // 0x89F978
					DSurface::Primary->Fill(0); // slot 6
					EgoClass::Canvas->Fill(0);
				}
				WWMouseClass::Instance->ShowCursor(); // slot 4
				WWMouseClass::Instance->HideCursor(); // slot 3
			}
			if (++step > 200 && stepRounds < 0x10) {
				++stepRounds;
				step = 0;
			}

			// Every line up 2 pixels, from the last, until one is above -20:
			// it goes, and the lines before it stay put this frame.
			for (int i = EgoClass::Array.Count - 1; i >= 0; --i) {
				EgoClass * const ego = EgoClass::Array.Items[i];
				ego->Y -= 2; // +0x08
				if (ego->Y < -20) {
					Delete_Ego(EgoClass::Array.Items[i]);
					EgoClass::Array.RemoveItem(i); // in line
					break;
				}
			}

			int const width = Drawing::RenderWidth;   // 0x8A00A4
			int const height = Drawing::RenderHeight; // 0x8A00A8
			RectangleStruct const top{0, 0, width, 0x22};                // +0x54
			RectangleStruct const bottom{0, height - 0x22, width, 0x22}; // +0x64
			RectangleStruct const middle{0, 0x22, width, height - 0x42}; // +0x7C
			RectangleStruct const raised{0, 0x20, width, height - 0x42}; // +0x8C
			EgoClass::Canvas->FillRect(top, 0); // slot 5
			EgoClass::Canvas->FillRect(bottom, 0);
			for (int i = EgoClass::Array.Count - 1; i >= 0; --i) { // the count read once
				EgoClass::Array.Items[i]->Render(redraw); // 0x4C3D00
			}

			// The bands darkened: row r of the top and the r-th row from the
			// bottom (r from 0 to 31) get the weight 256 - 8r (at most 255):
			// their channels times 255 - weight.
			auto * const pixels = static_cast<unsigned short *>(EgoClass::Canvas->Lock(0, 0)); // slot 23
			if (pixels != nullptr) {
				int const stride = EgoClass::Canvas->GetPitch() / 2; // slot 29; toward zero
				int row = 0;
				unsigned short * upper = pixels;
				for (int level = 0x100; level > 0; level -= 8) {
					unsigned const weight = static_cast<unsigned>(level < 0xFF ? level : 0xFF) & 0xFF;
					unsigned const inverse = 0xFF - weight;
					unsigned short * lower = pixels + (Drawing::RenderHeight - row - 1) * stride;
					for (int x = 0; x < Drawing::RenderWidth; ++x) {
						OwnerDraw::BlendAlpha = static_cast<int>(weight);    // 0xB78834
						OwnerDraw::BlendInverse = static_cast<int>(inverse); // 0xB78838
						upper[x] = Darkened(upper[x], inverse);
						OwnerDraw::BlendAlpha = static_cast<int>(weight);
						OwnerDraw::BlendInverse = static_cast<int>(inverse);
						lower[x] = Darkened(lower[x], inverse);
					}
					++row;
					upper += stride;
				}
				EgoClass::Canvas->Unlock(); // slot 24
			}

			if (DSurface::IsFocused) { // 0xA8ED80
				if (redraw) {
					DSurface::Primary->CopyFromWhole(EgoClass::Canvas, false, true); // slot 1
				} else {
					DSurface::Primary->CopyFromPart(&top, EgoClass::Canvas, &top, false, true); // slot 2
					DSurface::Primary->CopyFromPart(&raised, DSurface::Primary, &middle, false, true);
					DSurface::Primary->CopyFromPart(&bottom, EgoClass::Canvas, &bottom, false, true);
				}
			}
			redraw = false;
			Game::CallBack(); // 0x48D080
			Wait_For_Frame(start, frame);
		} while ((InputManagerClass::Instance->Check() == 0 || InputManagerClass::Instance->Get() != 0x1B) // 0x54F050
			&& EgoClass::Array.Count != 0);
	}

	// The tail frames (without lines the executable jumps here with the
	// count at 0, where the first test cannot fail).
	if (step <= 0xBB) {
		int count = step;
		do {
			if (count < 0x96 && count > 0x2F) {
				count = 0x96;
			}
			++frame;
			++count;
			Game::CallBack();
			Wait_For_Frame(start, frame);
		} while (count <= 0xBB);
	}

	DSurface::Hidden->Fill(0);
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr);
	WWMouseClass::Instance->ShowCursor(); // slot 4
	GadgetClass::ColorSchemeName = "Blue"; // 0x8207DC
	ThemeClass::Instance.Stop(false);
	options.SetScoreVolume(volume, false);
	if (EgoClass::Canvas != nullptr) {
		delete EgoClass::Canvas; // slot 0; the pointer is left as it is
	}
	delete[] text; // 0x7C8B3D
	while (EgoClass::Array.Count > 0) {
		Delete_Ego(EgoClass::Array.Items[0]);
		EgoClass::Array.RemoveItem(0); // in line
	}
	EgoClass::Array.Clear(); // in line
	(void)stepRounds;
} // the file's destructor (0x43AE50, 0x431B80)
