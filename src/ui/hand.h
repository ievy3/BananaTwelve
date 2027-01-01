#pragma once
#include "game/rules.h"
#include "input.h"
#include "touch.h"
#include <vector>

namespace app
{
	// A finger or the d-pad on the board and the baskets of the bottom panel, turned into a move. Knows nothing of whose game it
	// is or what becomes of the move. A tap picks a piece up and puts it down, or it's dragged; a peel is got ready first and is
	// left behind by the move that follows.
	class BoardInput
	{
	public:
		// where everything is, in units
		static constexpr int X = 10, Y = 8, CELL = 116;
		static constexpr int SIDE = 372, SLOT = 80, GAP = 8, TOP = 8, BOTTOM = 392;	// the baskets beside the board: three slots and the peels below
		struct Box { int x, y, w, h; bool has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; } };
		static Box slot(bool above, int h) { return {SIDE + h * (SLOT + GAP), above ? TOP : BOTTOM, SLOT, SLOT}; }
		Box cell(int c) const { return {X + column(c) * CELL, Y + row(c) * CELL, CELL, CELL}; }
		int column(int c) const { return below ? COLS - 1 - c % COLS : c % COLS; }
		int row(int c) const { return below ? c / COLS : ROWS - 1 - c / COLS; }

		// a place a picked piece can go to. cell: the one it's aimed at; end: where it stops, another one when it slips
		struct Target { int cell, end; bool takes; };

		void show(const Position& p, bool canMove);	// the position now; canMove: the side to move is to be moved here
		void turn(int sideBelow) { if (sideBelow != below) { below = sideBelow; letGo(); } }
		void cancel();	// lets go of everything, and the peel stays in the hand
		void rest() { cancel(); cur = -1; }	// and the d-pad's mark goes too
		bool pointer(Pointer::Kind k, int x, int y);	// true: the board looks different
		bool press(Button b);	// the d-pad, A and B; true: it was for the board
		bool peelReady() const { return ready; }
		bool canPeel() const { return canMove && pos.slippery && pos.peels[pos.turn] > 0; }
		void peel() { ready = !ready && canPeel(); }
		Move take() { const Move m = made; made = {}; return m; }	// a legal one that was made here, once
		bool dropped() { const bool d = drop; drop = false; return d; }	// it was carried there by a finger, told once

		int sideBelow() const { return below; }
		int selected() const { return picked; }	// a cell, CELLS + kind for one in the basket, -1
		const std::vector<Target>& targets() const { return to; }
		int cursor() const { return cur; }	// as selected(); -1: the d-pad isn't being used
		bool dragging() const { return drag; }
		int dragX() const { return x; }
		int dragY() const { return y; }
		const Target* over() const { return drag ? target(cellAt(x, y)) : nullptr; }
		const Target* target(int cell) const;

	private:
		int cellAt(int px, int py) const;
		int placeAt(int px, int py) const;	// a cell, or what's in the basket of whoever moves
		bool mine(int place) const;
		void pick(int place);
		void tap(int place);
		void go(const Target& t);
		void letGo() { drag = false; down = -1; }
		Position pos;
		bool canMove = false, drag = false, drop = false, ready = false;
		int below = 0, picked = -1, cur = -1, down = -1, downX = 0, downY = 0, x = 0, y = 0;
		std::vector<Target> to;
		Move made;
	};
}
