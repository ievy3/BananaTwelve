#include "ui/board.h"
#include "clock.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>
#include <cmath>

namespace app
{
	const char* kindName(int k)
	{
		static const char* const NAMES[] = {N_("Chief monkey"), N_("Pineapple"), N_("Coconut"), N_("Green banana"), N_("Honey banana"), N_("Banana peel")};
		return NAMES[k];
	}
	const char* kindWays(int k)
	{
		static const char* const WORDS[] = {N_("One cell any way"), N_("One cell straight"), N_("One cell diagonally"), N_("One cell ahead"), N_("All but diagonally back"), N_("Step on it and you slide")};
		return WORDS[k];
	}
	const char* levelName(int l)
	{
		static const char* const NAMES[] = {N_("Baby Monkey"), N_("Rascal Monkey"), N_("Forest Monkey"), N_("Clever Chimp"), N_("Dr. Banana")};
		return NAMES[std::clamp(l, 1, 5) - 1];
	}
	std::string sideName(const Setup& s, int side)
	{
		if (s.two) return side ? tr("Violet") : tr("Yellow");
		return side == s.mine ? tr("You") : tr(levelName(s.level));
	}
	std::string endReason(const Match& m)
	{
		switch (m.end())
		{
		case End::Caught: return tr("The chief was taken");
		case End::Camp: return tr("The chief held out in the other camp");
		case End::Stuck: return tr("There was no move left");
		case End::Repeated: return tr("The same position for the third time");
		case End::Long: return tr("100 moves each, and nobody has won");
		case End::Resigned: return tr("One side gave up");
		case End::Agreed: return tr("Ended as a draw");
		case End::Time: return tr("The time ran out");
		case End::None: break;
		}
		return "";
	}
	std::string clockText(int64_t ms)
	{
		const int s = (int)((std::max<int64_t>(0, ms) + 999) / 1000);
		return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
	}

	void drawPiece(Panel& p, int kind, int side, bool up, int x, int y, int size, int alpha, double turned)
	{
		const int r = size / 6, edge = std::max(2, size / 28);
		auto seen = [&](SDL_Color c) { return fade(c, c.a * alpha / 255); };
		if (size >= 60) p.shadow(x, y + size / 24, size, size, r, size / 10, seen({40, 22, 10, 130}));
		p.round(x, y, size, size, r, seen(board::PLATE[side]), seen(board::PLATE_LOW[side]));
		p.ring(x, y, size, size, r, edge, seen(board::EDGE[side]));
		// straight ways by a bar at the edge, slanting ones by a dot in the corner
		const SDL_Color mark = seen(board::EDGE[side]);
		const Ways& w = WAYS[kind];
		const int in = size / 11 + edge / 2, half = size / 2 - in, lengthy = size / 5, thick = std::max(3, size / 14);
		if (size >= 44)
			for (int i = 0; i < w.n; i++)
			{
				const int dx = w.way[i].dx * (up ? 1 : -1), dy = w.way[i].dy * (up ? -1 : 1), cx = x + size / 2 + dx * half, cy = y + size / 2 + dy * half;
				if (dx && dy) p.disc(cx, cy, std::max(2, size / 20), mark);
				else if (dx) p.round(cx - thick / 2, cy - lengthy / 2, thick, lengthy, thick / 2, mark);
				else p.round(cx - lengthy / 2, cy - thick / 2, lengthy, thick, thick / 2, mark);
			}
		const int s = size * (size >= 44 ? 70 : 88) / 100;
		p.piece(kind, x + (size - s) / 2, y + (size - s) / 2, s, alpha, turned);
	}

	void Motion::begin(const Position& b, const Move& m, bool carried, bool fast)
	{
		before = b;
		move = m;
		trace = b.trace(m);
		if (trace.path.size() == 1) trace.path.insert(trace.path.begin(), m.from);	// (out of the basket)
		step = fast ? 90 : 190;
		// (what a finger has carried is at the first cell already: only what it slips is left to see)
		from = carried ? 1 : 0;
		begun = bootMs();
		going = true;
	}
	float Motion::at() const
	{
		const float t = from + (bootMs() - begun) / (float)step, last = (float)(trace.path.size() - 1);
		if (t >= last) return last;
		// gently to a stop
		const float in = last - t;
		return in < 1 ? last - in * in * (from < last ? 1 : 0) : t;
	}
	bool Motion::active() const { return going && from + (bootMs() - begun) / (float)step < (float)(trace.path.size() - 1); }
	bool Motion::landed()
	{
		if (!going || active()) return false;
		going = false;
		return true;
	}

	namespace
	{
		using Box = BoardInput::Box;

		void drawGround(Panel& p, int x, int y, int cell, int below, const Trace* last, int won)
		{
			const int edge = cell / 14 + 2;
			p.shadow(x - edge, y - edge + 3, cell * COLS + 2 * edge, cell * ROWS + 2 * edge, edge + 6, 14, {0, 0, 0, 120});
			p.round(x - edge, y - edge, cell * COLS + 2 * edge, cell * ROWS + 2 * edge, edge + 6, board::WOOD, board::WOOD_LOW);
			for (int c = 0; c < CELLS; c++)
			{
				const int col = below ? COLS - 1 - c % COLS : c % COLS, row = below ? c / COLS : ROWS - 1 - c / COLS, g = std::max(1, cell / 58);
				const int cx = x + col * cell + g, cy = y + row * cell + g, s = cell - 2 * g, r = cell / 12;
				const int r0 = c / COLS;
				const SDL_Color top = r0 == 0 ? board::CAMP[0] : r0 == ROWS - 1 ? board::CAMP[1] : (c % 2 ? board::CELL : board::CELL_LOW);
				p.round(cx, cy, s, s, r, top, mix(top, {120, 84, 40, 255}, .10f));
				if (last && (last->end == c || (!last->path.empty() && last->path[0] == c))) p.round(cx, cy, s, s, r, board::LAST);
				if (won == c) p.round(cx, cy, s, s, r, fade(board::MARK, 120));
			}
		}

		void drawSlot(Panel& p, const Box& b, int kind, int side, bool up, int count, bool picked, bool cursor)
		{
			p.round(b.x, b.y, b.w, b.h, 12, fade(mix(theme.cardLow, theme.ink, .08f), 255));
			p.ring(b.x, b.y, b.w, b.h, 12, 1, theme.line);
			if (!count) p.piece(kind, b.x + 20, b.y + 20, b.w - 40, 60);
			else
			{
				if (count > 1) drawPiece(p, kind, side, up, b.x + 9, b.y + 5, b.w - 14);
				drawPiece(p, kind, side, up, b.x + 5, b.y + (count > 1 ? 9 : 7), b.w - 14);
				if (count > 1)
				{
					p.disc(b.x + b.w - 13, b.y + b.h - 13, 12, board::DARK);
					p.label(b.x + b.w - 25, b.y + b.h - 24, "2", 14, 24, board::PAPER, true, 0);
				}
			}
			if (picked) p.ring(b.x - 2, b.y - 2, b.w + 4, b.h + 4, 14, 5, board::MARK);
			if (cursor) { p.ring(b.x - 4, b.y - 4, b.w + 8, b.h + 8, 16, 4, theme.ink); }
		}
	}

	void drawMini(Panel& p, const Position& now, int below, int x, int y, int cell, const Trace* last)
	{
		drawGround(p, x, y, cell, below, last, -1);
		for (int c = 0; c < CELLS; c++)
		{
			const int col = below ? COLS - 1 - c % COLS : c % COLS, row = below ? c / COLS : ROWS - 1 - c / COLS, m = std::max(2, cell / 14);
			const int cx = x + col * cell, cy = y + row * cell;
			if (now.peelAt(c)) p.piece(PEEL, cx + cell / 6, cy + cell / 6, cell * 2 / 3);
			if (now.at[(size_t)c] != Position::EMPTY) drawPiece(p, Position::kind(now.at[(size_t)c]), Position::side(now.at[(size_t)c]), Position::side(now.at[(size_t)c]) == below, cx + m, cy + m, cell - 2 * m);
		}
	}

	void drawTable(Panel& p, const Position& now, const BoardInput& in, const Motion& motion, const BoardLook& look)
	{
		constexpr int C = BoardInput::CELL, M = 9;
		const int below = in.sideBelow();
		const bool moving = motion.active();
		const Position& b = moving ? motion.before : now;
		drawGround(p, BoardInput::X, BoardInput::Y, C, below, moving ? nullptr : look.last, moving ? -1 : look.won);
		const float way = moving ? motion.at() : 0;
		const Trace& tr = motion.trace;

		// what lies on the board
		for (int c = 0; c < CELLS; c++)
		{
			const Box at = in.cell(c);
			bool peel = b.peelAt(c);
			if (moving)
			{
				// trodden on: it flies off as soon as the piece is there. Left behind: it's there at once
				for (size_t i = 1; i < tr.path.size(); i++) if (tr.path[i] == c && way >= (float)i - .3f && std::find(tr.slips.begin(), tr.slips.end(), c) != tr.slips.end()) peel = false;
				if (motion.move.peel && c == motion.move.from) peel = true;
			}
			if (peel) p.piece(PEEL, at.x + 16, at.y + 18, C - 32);
			const int8_t x = b.at[(size_t)c];
			if (x == Position::EMPTY) continue;
			if (moving && !motion.move.drop() && c == motion.move.from) continue;
			if (moving && tr.taken >= 0 && c == tr.end && way > (float)(tr.path.size() - 1) - .35f) continue;
			if (in.dragging() && c == in.selected()) { if (in.peelReady()) p.piece(PEEL, at.x + 16, at.y + 18, C - 32, 150); continue; }
			const bool up = Position::side(x) == below;
			if (!moving && c == look.danger) p.round(at.x + 3, at.y + 3, C - 6, C - 6, 18, fade(board::TAKE, 190));
			if (!moving && c == in.selected()) p.round(at.x + 2, at.y + 2, C - 4, C - 4, 20, board::MARK);
			drawPiece(p, Position::kind(x), Position::side(x), up, at.x + M, at.y + M, C - 2 * M);
			// the peel that will stay there
			if (!moving && c == in.selected() && in.peelReady()) p.piece(PEEL, at.x + C - 52, at.y + C - 52, 50);
		}

		// the baskets: the top side's, the bottom side's
		for (const bool above : {true, false})
		{
			const int side = above ? !below : below;
			for (int h = 0; h < HELD; h++)
			{
				int n = b.held[side][h];
				const int place = CELLS + h + 1;
				if (moving && motion.move.drop() && side == b.turn && motion.move.from == place) n--;
				const bool mine = !moving && side == b.turn;
				if (mine && in.dragging() && in.selected() == place) n--;
				drawSlot(p, BoardInput::slot(above, h), h + 1, side, side == below, n, mine && in.selected() == place, mine && in.cursor() == place);
			}
		}

		if (moving)
		{
			auto middle = [&](int at) {
				const Box r = at >= CELLS ? BoardInput::slot(b.turn != below, at - CELLS - 1) : in.cell(at);
				return std::make_pair(r.x + r.w / 2, r.y + r.h / 2);
			};
			const size_t i = std::min((size_t)way, tr.path.size() - 2);
			const float t = way - (float)i;
			const auto [x0, y0] = middle(tr.path[i]);
			const auto [x1, y1] = middle(tr.path[i + 1]);
			const int x = x0 + (int)((x1 - x0) * t), y = y0 + (int)((y1 - y0) * t), s = C - 2 * M + 6;
			const int kind = motion.move.drop() ? motion.move.kind() : Position::kind(b.at[(size_t)motion.move.from]);
			drawPiece(p, kind, b.turn, b.turn == below, x - s / 2, y - s / 2, s, 255, i >= 1 ? t * 360.0 : 0);
			p.again = 1;
			return;
		}

		// where the picked one can go; over what it slips there
		for (auto& t : in.targets())
		{
			const Box at = in.cell(t.cell), to = in.cell(t.end);
			auto place = [&](const Box& c, bool takes) {
				if (takes) { p.ring(c.x + 4, c.y + 4, C - 8, C - 8, 18, 7, board::TAKE); return; }
				p.disc(c.x + C / 2, c.y + C / 2, 17, board::PAPER);
				p.disc(c.x + C / 2, c.y + C / 2, 13, board::MARK);
			};
			if (t.end != t.cell)
			{
				// dots from the peel to where it stops
				for (int k = 1; k <= 3; k++) p.disc(at.x + C / 2 + (to.x - at.x) * k / 5, at.y + C / 2 + (to.y - at.y) * k / 5, 6, t.takes ? board::TAKE : board::MARK);
				p.ring(at.x + 8, at.y + 8, C - 16, C - 16, 16, 4, t.takes ? board::TAKE : board::MARK);
			}
			place(to, t.takes);
		}
		if (look.hint)
		{
			const Box to = in.cell(look.hint.to);
			const Box from = look.hint.drop() ? BoardInput::slot(now.turn != below, look.hint.from - CELLS - 1) : in.cell(look.hint.from);
			for (const Box& c : {from, to}) p.ring(c.x, c.y, c.w, c.h, 20, 6, {250, 190, 30, 255});
			const int x0 = from.x + from.w / 2, y0 = from.y + from.h / 2, x1 = to.x + to.w / 2, y1 = to.y + to.h / 2;
			for (int k = 1; k <= 7; k++) p.disc(x0 + (x1 - x0) * k / 8, y0 + (y1 - y0) * k / 8, 4 + k / 2, {250, 190, 30, 255});
			if (look.hint.peel) p.piece(PEEL, from.x + from.w - 54, from.y + from.h - 54, 52);
		}
		if (in.cursor() >= 0 && in.cursor() < CELLS)
		{
			const Box c = in.cell(in.cursor());
			p.ring(c.x + 1, c.y + 1, C - 2, C - 2, 18, 5, board::DARK);
			p.ring(c.x + 6, c.y + 6, C - 12, C - 12, 14, 2, board::PAPER);
		}
		if (in.dragging())
		{
			// where it would go is by the finger, not by the piece: that's lifted out from under it
			if (const auto* t = in.over())
			{
				const Box c = in.cell(t->cell);
				p.ring(c.x - 2, c.y - 2, C + 4, C + 4, 20, 8, t->takes ? board::TAKE : board::MARK);
			}
			const int at = in.selected(), s = C + 4;
			const int kind = at >= CELLS ? at - CELLS : Position::kind(now.at[(size_t)at]);
			drawPiece(p, kind, now.turn, now.turn == below, in.dragX() - s / 2, std::max(2, in.dragY() - 44 - s / 2), s);
		}
	}

	void drawPlate(Panel& p, int y, const std::string& name, int side, int level, int peels, bool slippery, bool turn)
	{
		constexpr int X = BoardInput::SIDE, W0 = 256, H0 = 36;
		if (turn) p.round(X, y, W0, H0, 12, theme.accent, theme.accentLow);
		else drawCard(p, X, y, W0, H0, 12);
		const SDL_Color ink = turn ? theme.onAccent : theme.ink;
		if (level) p.monkey(level, X + 3, y + 2, 32);
		else { p.disc(X + 19, y + 18, 13, board::EDGE[side]); p.disc(X + 19, y + 18, 10, board::PLATE_LOW[side]); }
		const int room = slippery ? MOST_PEELS * 30 + 6 : 4;
		p.label(X + 40, y + 5, name, 17, W0 - 46 - room, ink, true);
		if (slippery && turn) p.round(X + W0 - 8 - 30 * MOST_PEELS, y + 3, 30 * MOST_PEELS + 4, 30, 10, fade(board::DARK, 110));
		if (slippery)
			for (int i = 0; i < MOST_PEELS; i++) p.piece(PEEL, X + W0 - 6 - 30 * (MOST_PEELS - i), y + 3, 30, i < peels ? 255 : 55);
	}

	void drawOdds(Panel& p, int x, int y, int w, float share, int below)
	{
		const int h = 16, mine = std::clamp((int)(w * share), h, w - h);
		if (theme.light) p.round(x - 1, y - 1, w + 2, h + 2, h / 2 + 1, theme.faint);	// (the yellow is pale on cream)
		p.round(x, y, w, h, h / 2, board::PLATE_LOW[!below]);
		p.clip(x, y, mine, h);
		p.round(x, y, w, h, h / 2, board::PLATE_LOW[below]);
		p.unclip();
		p.fill(x + mine - 1, y - 2, 3, h + 4, theme.ink);
	}
}
