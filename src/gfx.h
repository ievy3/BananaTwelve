#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include "ui/atlas.h"
#include "ui/icons.h"
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace app
{
	// Everything is laid out in 640x480 units on both panels; each panel's real size (640x480 on the RG DS, 1024x768 on
	// the RG DS Plus, 4:3 both) is only a scale. Text is drawn at the real size, so it stays sharp on both.
	constexpr int W = 640, H = 480;

	// The characters of a UTF-8 text, one at a time; a broken byte gives U+FFFD and goes on.
	uint32_t nextChar(const std::string& s, size_t& i);
	// The same by what's drawn as one sign: a flag is two characters, some emoji are several joined ones. Gives the first.
	uint32_t nextSign(const std::string& s, size_t& i);

	// The bundled fonts, tried in order for each character: BananaOS has none, and SDL_ttf never falls back by itself.
	class Fonts
	{
	public:
		void init(const std::string& dir);
		void shapesFor(const std::string& language);	// the same Chinese character is drawn a little differently in each country
		~Fonts();
		struct Run { int face; std::string text; bool rtl = false, number = false; };
		std::vector<Run> runs(const std::string& text, bool bold = false);	// in the order they're drawn: Arabic and Hebrew right to left, what's between their words too
		static void direct(TTF_Font* f, bool rtl);	// before anything is drawn or measured with it
		static bool rightToLeft(uint32_t c);	// a letter of Arabic or Hebrew
		static bool endsRightToLeft(const std::string& s);	// the last letter that has a direction is one of those
		static bool mostlyRightToLeft(const std::string& s);	// more of its letters are than aren't
		static size_t stretchEnd(const std::string& s, size_t at);	// where the right-to-left stretch ends that holds the byte at
		TTF_Font* get(int face, int px);	// px: the real size; nullptr where the file is missing
		int advance(uint32_t c, int px, bool bold = false);	// a character's width, remembered
		bool color(int face) const { return faces[face].color; }
		bool isBold(int face) const { return face == BOLD; }	// its letters are bold by themselves

	private:
		enum { SIGNS = 1, BOLD = 2 };	// (0: the one for everything)
		int faceFor(uint32_t c, bool bold);
		std::string dir;
		struct Face { std::string file; int index = 0; bool color = false; };
		std::vector<Face> faces;
		std::map<std::pair<int, int>, TTF_Font*> open;
		std::unordered_map<uint32_t, int8_t> chosen[2];	// the second for bold text
		std::unordered_map<uint64_t, short> widths;
	};

	class Panel
	{
	public:
		SDL_Window* window = nullptr;
		SDL_Renderer* ren = nullptr;
		float scale = 1;	// real pixels per unit
		bool dirty = true;
		int again = 0;	// something in it moves: ms till it has to be drawn again. 0: nothing does
		SDL_Rect back = {0, 0, 0, 0};	// the way back that's offered in what was drawn last: a tap there is a press of B
		int flows = 0;	// a text flows in what was drawn last: ms till it has to be drawn again. 0: none does
		Uint32 shownAt = 0;	// when that was
		std::string shot;	// a file name: the next drawing is saved there (tests)

		bool init(SDL_Window* w, Fonts* f, int index, bool software);
		bool loadIcons(const std::string& dir, const std::string& logos);
		void logo(int x, int y, int size);
		// the coloured ones. assets/pieces: 3 to a row, the kinds of rules.h, then a peel; assets/faces: 5 to a row, the computer's levels
		bool loadPictures(const std::string& pieces, const std::string& faces);
		void piece(int which, int x, int y, int size, int alpha = 255, double turned = 0);
		void monkey(int level, int x, int y, int size, int alpha = 255);	// 1..5
		void close();
		void shapesFor(const std::string& language);	// (every text drawn anew)
		void begin(SDL_Color top, SDL_Color bottom);
		void present();

		void fill(int x, int y, int w, int h, SDL_Color c);
		void round(int x, int y, int w, int h, int r, SDL_Color c) { round(x, y, w, h, r, c, c); }
		void round(int x, int y, int w, int h, int r, SDL_Color top, SDL_Color bottom);	// from one colour to the other
		void ring(int x, int y, int w, int h, int r, int t, SDL_Color c);	// its edge alone, t wide
		void shadow(int x, int y, int w, int h, int r, int soft, SDL_Color c);	// under something round, going out softly
		void icon(Icon i, int x, int y, int size, SDL_Color c);
		void frame(int x, int y, int w, int h, int t, SDL_Color c);
		// one line; y is its top. Returns where it ends. bold is drawn, not a second font
		int text(int x, int y, const std::string& s, int size, SDL_Color c, bool bold = false);
		int width(const std::string& s, int size, bool bold = false);
		// one line in a box w wide from x: smaller where it's too long (another language's words), cut only when that isn't
		// enough. side: -1 at the left, 0 in the middle, 1 at the right. Returns where it ends
		int label(int x, int y, const std::string& s, int size, int w, SDL_Color c, bool bold = false, int side = -1);
		int sized(const std::string& s, int size, int w, bool bold = false);	// the size it takes
		std::string fit(const std::string& s, int size, int w, bool bold = false);	// cut with … to fit
		// one line, cut with … to fit; where it was cut it flows by, ms after it was chosen. Returns where the cut one ends
		int flow(int x, int y, const std::string& s, int size, int w, SDL_Color c, Uint32 ms, bool bold = false);
		std::string tail(const std::string& s, int size, int w);	// its end, as much as fits
		std::vector<std::string> wrap(const std::string& s, int size, int w, int maxLines, bool bold = false);
		int lineHeight(int size) { return size * 3 / 2; }
		void disc(int cx, int cy, int r, SDL_Color c) { round(cx - r, cy - r, 2 * r, 2 * r, r, c); }
		void clip(int x, int y, int w, int h);
		void unclip();
		SDL_Rect px(int x, int y, int w, int h) const;

	private:
		struct Piece { SDL_Texture* tex = nullptr; int w = 0, h = 0, dy = 0; bool color = false; };
		struct Line { std::vector<Piece> pieces; int w = 0; unsigned used = 0; int start = -1; };	// start: where flow() begins, measured once
		Line& line(const std::string& s, int size, bool bold);
		void put(const Line& l, int x, int y, SDL_Color c);	// (real pixels)
		static std::string key(const std::string& s, int size, bool bold) { return std::to_string(size) + (bold ? "b|" : "|") + s; }
		// round shapes: a picture of the corners, made once for each size, with its middle drawn out
		enum Shape { Full, Edge, Soft };
		struct Corners { SDL_Texture* tex = nullptr; int px = 0; };
		const Corners& corners(Shape s, int r, int t);
		void stretch(const Corners& c, const SDL_Rect& to, SDL_Color top, SDL_Color bottom, bool hollow);
		std::map<int, Corners> shapes;
		Atlas icons, mark, pieces, faces;
		Fonts* fonts = nullptr;
		std::unordered_map<std::string, Line> lines;
		std::vector<std::string> flowing;	// the keys of the whole texts that flow: they're wide, and go once they don't
		unsigned draws = 0;
	};
}
