#include "game/rules.h"
#include <cstdio>
#include <cstdlib>

namespace app
{
	const Ways WAYS[KINDS] = {
		{8, {{0, 1}, {-1, 1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}, {-1, -1}, {1, -1}}},
		{4, {{0, 1}, {-1, 0}, {1, 0}, {0, -1}}},
		{4, {{-1, 1}, {1, 1}, {-1, -1}, {1, -1}}},
		{1, {{0, 1}}},
		{6, {{0, 1}, {-1, 1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}}}};

	static constexpr bool on(int c, int r) { return c >= 0 && c < COLS && r >= 0 && r < ROWS; }

	Position::Position(bool peelRule) : slippery(peelRule)
	{
		at.fill(EMPTY);
		at[0] = piece(Coco, 0);
		at[1] = piece(Chief, 0);
		at[2] = piece(Pine, 0);
		at[4] = piece(Green, 0);
		// (the other side's are the same, seen from there)
		for (int i : {0, 1, 2, 4}) at[CELLS - 1 - i] = (int8_t)(at[i] + KINDS);
		if (!slippery) peels[0] = peels[1] = 0;
	}

	Position::Position(Rule r) : Position(r != Rule::Classic)
	{
		if (r == Rule::Fair) lain = 1 << 5;	// c2
	}

	void Position::moves(std::vector<Move>& out) const
	{
		out.clear();
		const bool peel = slippery && peels[turn] > 0;
		for (int i = 0; i < CELLS; i++)
		{
			const int8_t p = at[i];
			if (p == EMPTY || side(p) != turn) continue;
			const Ways& w = WAYS[kind(p)];
			for (int k = 0; k < w.n; k++)
			{
				const int c = i % COLS + w.way[k].dx, r = i / COLS + (turn ? -w.way[k].dy : w.way[k].dy);
				if (!on(c, r)) continue;
				const int8_t there = at[r * COLS + c];
				if (there != EMPTY && side(there) == turn) continue;
				out.push_back({(int8_t)i, (int8_t)(r * COLS + c), false});
				if (peel) out.push_back({(int8_t)i, (int8_t)(r * COLS + c), true});
			}
		}
		// out of the basket: on a free cell that isn't in the other side's camp and has no peel on it
		for (int h = 0; h < HELD; h++)
			if (held[turn][h])
				for (int i = 0; i < CELLS; i++)
					if (at[i] == EMPTY && !peelAt(i) && i / COLS != camp(!turn)) out.push_back({(int8_t)(CELLS + h + 1), (int8_t)i, false});
	}

	bool Position::legal(const Move& m) const
	{
		for (const Move& o : moves()) if (o == m) return true;
		return false;
	}

	namespace
	{
		// where a piece stops that is moved from one cell to the next: on a peel it slides on the same way, over every peel that
		// follows. It takes what it runs into; the edge or a piece of its own holds it where it is
		template<class Each> int slide(const Position& p, int from, int to, int turn, Each each)
		{
			const int dx = to % COLS - from % COLS, dy = to / COLS - from / COLS;
			while (p.peelAt(to) && p.at[to] == Position::EMPTY)
			{
				each(to);
				const int c = to % COLS + dx, r = to / COLS + dy;
				if (!on(c, r)) break;
				const int next = r * COLS + c;
				if (p.at[next] != Position::EMPTY && Position::side(p.at[next]) == turn) break;
				to = next;
			}
			return to;
		}
	}

	Trace Position::trace(const Move& m) const
	{
		Trace t;
		if (m.drop()) { t.path = {m.to}; t.end = m.to; return t; }
		t.path = {m.from};
		t.end = (int8_t)slide(*this, m.from, m.to, turn, [&](int c) { t.slips.push_back((int8_t)c); t.path.push_back((int8_t)c); });
		if (t.path.back() != t.end) t.path.push_back(t.end);
		if (at[t.end] != EMPTY && t.end != m.from) t.taken = kind(at[t.end]);
		t.ripened = kind(at[m.from]) == Green && t.end / COLS == camp(!turn);
		return t;
	}

	int8_t Position::play(const Move& m)
	{
		int8_t taken = -1;
		if (m.drop())
		{
			at[m.to] = piece(m.kind(), turn);
			held[turn][m.kind() - 1]--;
		}
		else
		{
			const int8_t p = at[m.from];
			uint16_t gone = 0;
			const int end = slide(*this, m.from, m.to, turn, [&](int c) { gone |= (uint16_t)(1 << c); });
			lain &= (uint16_t)~gone;
			at[m.from] = EMPTY;
			// (left behind first, then one may be won: so two can be in the hand again)
			if (m.peel) { lain |= (uint16_t)(1 << m.from); peels[turn]--; }
			if (at[end] != EMPTY)
			{
				taken = kind(at[end]);
				if (taken != Chief) held[turn][(taken == Honey ? (int)Green : (int)taken) - 1]++;
				// whoever eats a banana has its peel
				if (slippery && (taken == Green || taken == Honey) && peels[turn] < MOST_PEELS) peels[turn]++;
			}
			at[end] = kind(p) == Green && end / COLS == camp(!turn) ? piece(Honey, turn) : p;
		}
		turn = !turn;
		return taken;
	}

	int Position::chief(int s) const
	{
		for (int i = 0; i < CELLS; i++) if (at[i] == piece(Chief, s)) return i;
		return -1;
	}

	bool Position::attacked(int cell, int by) const
	{
		for (int i = 0; i < CELLS; i++)
		{
			if (i == cell || at[i] == EMPTY || side(at[i]) != by) continue;
			const Ways& w = WAYS[kind(at[i])];
			for (int k = 0; k < w.n; k++)
			{
				const int c = i % COLS + w.way[k].dx, r = i / COLS + (by ? -w.way[k].dy : w.way[k].dy);
				if (!on(c, r)) continue;
				const int to = r * COLS + c;
				if (to == cell) return true;
				if (at[to] != EMPTY || !peelAt(to)) continue;
				if (slide(*this, i, to, by, [](int) {}) == cell) return true;
			}
		}
		return false;
	}

	End Position::end() const
	{
		if (chief(turn) < 0) return End::Caught;
		// it has stood in the other side's camp for a whole turn of theirs
		if (chief(turn) / COLS == camp(!turn)) return End::Camp;
		return moves().empty() ? End::Stuck : End::None;
	}

	int Position::winner() const
	{
		switch (end())
		{
		case End::Caught: case End::Stuck: return !turn;
		case End::Camp: return turn;
		default: return -1;
		}
	}

	uint64_t Position::key() const
	{
		// (mixed from all there is: two different positions alike are as good as impossible)
		auto mix = [](uint64_t x) { x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull; x ^= x >> 27; x *= 0x94d049bb133111ebull; return x ^ x >> 31; };
		uint64_t a = 0, b = 0;
		for (int i = 0; i < CELLS; i++) a = a << 4 | (uint64_t)(at[i] + 1);	// 0..10
		for (int s = 0; s < 2; s++) { for (int h = 0; h < HELD; h++) b = b << 2 | (uint64_t)held[s][h]; b = b << 2 | (uint64_t)peels[s]; }
		b = ((b << 12 | lain) << 1 | (uint64_t)turn) << 1 | (uint64_t)slippery;	// (the same position with the other rule is another one)
		return mix(a + 0x9e3779b97f4a7c15ull) ^ mix(mix(b + 0x632be59bd9b4e019ull) + a);
	}

	static const char LETTERS[] = "KPCGHkpcgh";

	// the rows from side 0's own, the baskets, the peels in hand, those on the board, whose turn, the rule
	std::string Position::text() const
	{
		std::string s;
		for (int i = 0; i < CELLS; i++) { if (i && i % COLS == 0) s += '/'; s += at[i] == EMPTY ? '.' : LETTERS[(int)at[i]]; }
		char more[64];
		snprintf(more, sizeof more, " %d%d%d-%d%d%d %d%d %03x %d %d", held[0][0], held[0][1], held[0][2], held[1][0], held[1][1], held[1][2], peels[0], peels[1], lain, turn, slippery ? 1 : 0);
		return s + more;
	}

	bool Position::read(const std::string& s, Position& out)
	{
		char rows[17] = {}, hands[8] = {}, hold[3] = {};
		unsigned lain = 0;
		int turn = 0, slip = 0, whole = 0;
		if (sscanf(s.c_str(), "%15s %7s %2s %3x %1d %1d%n", rows, hands, hold, &lain, &turn, &slip, &whole) != 6 || (size_t)whole != s.size()) return false;
		Position p(slip != 0);
		p.at.fill(EMPTY);
		const std::string r = rows, h = hands;
		if (r.size() != 15 || h.size() != 7 || h[3] != '-' || lain >= 1u << CELLS || turn < 0 || turn > 1 || slip < 0 || slip > 1) return false;
		int count[KINDS] = {}, chiefs[2] = {};
		for (int i = 0; i < CELLS; i++)
		{
			const char c = r[i + i / COLS];
			if (i % COLS == 2 && i < CELLS - 1 && r[i + i / COLS + 1] != '/') return false;
			if (c == '.') continue;
			int k = 0;
			while (LETTERS[k] && LETTERS[k] != c) k++;
			if (!LETTERS[k]) return false;
			p.at[i] = (int8_t)k;
			count[k % KINDS]++;
			if (k % KINDS == Chief) chiefs[k / KINDS]++;
			if (k % KINDS == Green && i / COLS == camp(k < KINDS)) return false;	// (it would be ripe there)
		}
		for (int side = 0; side < 2; side++)
		{
			for (int i = 0; i < HELD; i++)
			{
				const int n = h[side * 4 + i] - '0';
				if (n < 0 || n > 2) return false;
				p.held[side][i] = (int8_t)n;
				count[i + 1] += n;
			}
			const int n = hold[side] - '0';
			if (n < 0 || n > MOST_PEELS || (!slip && n)) return false;
			p.peels[side] = (int8_t)n;
		}
		if (chiefs[0] > 1 || chiefs[1] > 1 || count[Chief] < 1 || count[Pine] != 2 || count[Coco] != 2 || count[Green] + count[Honey] != 2) return false;
		if (!slip && lain) return false;
		for (int i = 0; i < CELLS; i++) if ((lain >> i & 1) && p.at[i] != EMPTY) return false;
		p.lain = (uint16_t)lain;
		p.turn = (int8_t)turn;
		out = p;
		return true;
	}

	std::string cellName(int c) { return {(char)('a' + c % COLS), (char)('1' + c / COLS)}; }

	std::string moveText(const Move& m)
	{
		if (!m) return "-";
		if (m.drop()) return std::string(1, LETTERS[(int)m.kind()]) + cellName(m.to);
		return cellName(m.from) + cellName(m.to) + (m.peel ? "*" : "");
	}

	Move readMove(const std::string& s)
	{
		auto cell = [&](size_t i) { return i + 1 < s.size() && s[i] >= 'a' && s[i] < 'a' + COLS && s[i + 1] >= '1' && s[i + 1] < '1' + ROWS ? (s[i + 1] - '1') * COLS + s[i] - 'a' : -1; };
		if (s.size() == 3 && (s[0] == 'P' || s[0] == 'C' || s[0] == 'G') && cell(1) >= 0) return {(int8_t)(CELLS + (s[0] == 'P' ? Pine : s[0] == 'C' ? Coco : Green)), (int8_t)cell(1), false};
		if ((s.size() == 4 || (s.size() == 5 && s[4] == '*')) && cell(0) >= 0 && cell(2) >= 0) return {(int8_t)cell(0), (int8_t)cell(2), s.size() == 5};
		return {};
	}
}
