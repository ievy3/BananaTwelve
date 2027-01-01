#include "ui/hand.h"
#include <cstdlib>

namespace app
{
	void BoardInput::show(const Position& p, bool can)
	{
		const bool same = p == pos;
		pos = p;
		canMove = can;
		made = {};
		if (ready && !canPeel()) ready = false;
		if (!same) ready = false;
		if (picked >= 0 && mine(picked) && same) pick(picked);
		else { pick(-1); letGo(); }
	}

	void BoardInput::cancel()
	{
		pick(-1);
		ready = false;
		letGo();
	}

	int BoardInput::cellAt(int px, int py) const
	{
		if (px < X || py < Y) return -1;
		const int c = (px - X) / CELL, r = (py - Y) / CELL;
		if (c >= COLS || r >= ROWS) return -1;
		return below ? r * COLS + COLS - 1 - c : (ROWS - 1 - r) * COLS + c;
	}

	int BoardInput::placeAt(int px, int py) const
	{
		if (const int c = cellAt(px, py); c >= 0) return c;
		for (int h = 0; h < HELD; h++) if (slot(pos.turn != below, h).has(px, py)) return CELLS + h + 1;
		return -1;
	}

	bool BoardInput::mine(int p) const
	{
		if (!canMove || p < 0) return false;
		if (p >= CELLS) return p > CELLS && p <= CELLS + HELD && pos.held[pos.turn][p - CELLS - 1] > 0;
		return pos.at[(size_t)p] != Position::EMPTY && Position::side(pos.at[(size_t)p]) == pos.turn;
	}

	const BoardInput::Target* BoardInput::target(int c) const
	{
		if (c < 0) return nullptr;
		for (auto& t : to) if (t.cell == c) return &t;
		// (where it ends after it has slipped means the same)
		for (auto& t : to) if (t.end == c) return &t;
		return nullptr;
	}

	void BoardInput::pick(int p)
	{
		picked = p;
		to.clear();
		if (p < 0) return;
		for (const Move& m : pos.moves())
			if (m.from == p && !m.peel) { const Trace t = pos.trace(m); to.push_back({m.to, t.end, t.taken >= 0}); }
	}

	void BoardInput::go(const Target& t)
	{
		made = {(int8_t)picked, (int8_t)t.cell, ready && picked < CELLS};
		cancel();
	}

	void BoardInput::tap(int p)
	{
		if (const Target* t = p < CELLS ? target(p) : nullptr) go(*t);
		else pick(mine(p) && p != picked ? p : -1);
	}

	bool BoardInput::pointer(Pointer::Kind k, int px, int py)
	{
		const int p = placeAt(px, py);
		if (k == Pointer::Down)
		{
			down = p;
			drag = false;
			downX = px;
			downY = py;
			const bool seen = cur >= 0;	// (the finger has taken over from the d-pad)
			cur = -1;
			return seen;
		}
		if (down < 0) return false;
		if (k == Pointer::Move)
		{
			x = px;
			y = py;
			if (!drag && mine(down) && (std::abs(px - downX) > 14 || std::abs(py - downY) > 14))
			{
				drag = true;
				if (picked != down) pick(down);
			}
			return drag;
		}
		const int from = down;
		const bool dragged = drag;
		letGo();
		if (k == Pointer::Cancel) return dragged;
		if (dragged)
		{
			if (const Target* t = target(cellAt(px, py))) { go(*t); drop = true; }
			return true;
		}
		if (p != from || !canMove) return false;
		tap(p);
		return true;
	}

	bool BoardInput::press(Button b)
	{
		const int dx = b == Button::Left ? -1 : b == Button::Right ? 1 : 0, dy = b == Button::Up ? -1 : b == Button::Down ? 1 : 0;
		if (drag) letGo();	// (a button ends what the finger had begun)
		if (dx || dy)
		{
			if (cur < 0)	// it comes into sight first: on what's picked, or on the chief of whoever moves
			{
				cur = picked >= 0 ? picked : pos.chief(pos.turn);
				if (cur < 0) cur = 0;
				return true;
			}
			// the basket of whoever moves is to the right of the board, at their own end
			const int home = pos.turn == below ? ROWS - 1 : 0;
			auto at = [&](int c, int r) { return below ? r * COLS + COLS - 1 - c : (ROWS - 1 - r) * COLS + c; };
			if (cur > CELLS)
			{
				const int h = cur - CELLS - 1 + dx;
				if (dy) cur = at(COLS - 1, home + (home ? -1 : 1));
				else if (h < 0) cur = at(COLS - 1, home);
				else if (h >= HELD) cur = at(0, home);
				else cur = CELLS + h + 1;
				return true;
			}
			const int c = column(cur) + dx, r = (row(cur) + dy + ROWS) % ROWS;
			if (c >= COLS) cur = CELLS + 1;
			else if (c < 0) cur = CELLS + HELD;
			else cur = at(c, r);
			return true;
		}
		if (b == Button::A && canMove)
		{
			if (cur < 0) return press(Button::Up);
			tap(cur);
			return true;
		}
		if (b == Button::B && (picked >= 0 || ready)) { cancel(); return true; }
		return false;
	}
}
