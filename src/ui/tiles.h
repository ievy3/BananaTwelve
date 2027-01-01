#pragma once
#include "gfx.h"
#include "input.h"
#include "touch.h"
#include <functional>
#include <string>
#include <vector>

namespace app
{
	struct Tile
	{
		SDL_Rect r;	// in units
		std::string title, sub;
		std::function<void()> act;
		int size = 24;
		bool on = false;	// what's in use now
		bool off = false;	// can't be used yet: faint. (Its act runs all the same, to say why)
		// how it looks. With a sign or a picture its words stand beside it; a small one has it above them
		Icon icon = Icon::None;
		std::function<void(Panel&, SDL_Rect)> picture = nullptr;	// instead of the sign; large in the corner of a large tinted one
		bool main = false;	// what the page is for: in the accent's colour
		bool small = false;	// one of many side by side
		int toggle = -1;	// 0, 1: a switch at its end, off or on
		SDL_Color tint = {0, 0, 0, 0};	// a large one's own colour

		Tile& with(Icon i) { icon = i; return *this; }
		Tile& with(std::function<void(Panel&, SDL_Rect)> p) { picture = std::move(p); return *this; }
		Tile& first() { main = true; return *this; }
	};
	// The buttons of a page: by finger, and with the d-pad and A. A tap counts where the finger came down, if it leaves there too.
	class Tiles
	{
	public:
		std::vector<Tile> all;
		int chosen = 0;
		void draw(Panel& p) const;
		bool press(Button b);	// true: it was for them
		void cancel() { under = -1; }	// a finger that's down presses nothing
		bool pointer(Pointer::Kind k, int x, int y);	// true: they look different now
		static unsigned ran;	// how many have been pressed, of all there are: each is heard

	private:
		int at(int x, int y) const;
		void run(int i);
		int under = -1;	// the one a finger is on
	};
	// A page's top. right: "B  Back", a button's name and what it does; or just a word. On the bottom panel B's can be tapped
	void drawHead(Panel& p, const std::string& title, const std::string& right);
	constexpr int HEAD_H = 56;
	void drawCard(Panel& p, int x, int y, int w, int h, int r = 14);
	// "Start  Menu": the button as a key, then what it does. In a box w wide; side as Panel::label's. Returns where it ends
	int drawHint(Panel& p, int x, int y, const std::string& s, int size, int w, int side = -1);
	int hintWidth(Panel& p, const std::string& s, int size);
}
