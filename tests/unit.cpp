// The rules, the match, the records, the settings and the computer, against a second set of rules written here from the
// words of the game alone: simple, slow, and with nothing of the engine's in it.
#include "ai/brain.h"
#include "check.h"
#include "game/match.h"
#include "game/puzzles.h"
#include "game/records.h"
#include "game/rules.h"
#include "store.h"
#include <bitset>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>

using namespace app;

#if defined(__SANITIZE_ADDRESS__)
static constexpr int SLOW = 6;	// what takes long is done less often
#else
static constexpr int SLOW = 1;
#endif

// A check with the position it's about. Only the first few of each place are printed: one bug fails thousands of times
#define CHECKP(x, ...) do { checks++; if (!(x)) { failed++; static int said = 0; if (said++ < 5) { printf("FAILED %s:%d: %s\n    ", __FILE__, __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static uint64_t dice = 20270101;
static uint32_t roll(uint32_t n)
{
	dice ^= dice << 13;
	dice ^= dice >> 7;
	dice ^= dice << 17;
	return (uint32_t)((dice >> 20) % n);
}

// ---- the second set of rules

namespace ref
{
	// 'K' chief, 'P' pineapple, 'C' coconut, 'G' green banana, 'H' honey banana; small letters are side 1's; '.' is free
	struct Pos
	{
		char at[12];
		bool wet[12];	// a peel lies there
		int8_t basket[2][3];	// P, C, G
		int8_t hand[2];	// peels
		int8_t turn;
		bool rule;
	};
	struct Done { Pos after; int8_t path[8]; int8_t steps; int8_t slips; char taken; bool ripened; int8_t end; };
	enum Over { None, Caught, Camp, Stuck };

	// a move as a number: from (12 + 1..3 out of the basket), to, a peel left
	constexpr int CODES = 16 * 12 * 2;
	static int code(int from, int to, bool peel) { return (from * 12 + to) * 2 + peel; }
	using Set = std::bitset<CODES>;

	// whether two peels in hand, one left behind and a banana taken make two again (left first) or one (taken first): the
	// rules as they're told don't say. Asked of the engine once, then it has to stay with it
	static bool leftFirst = false;

	static char big(char c) { return c >= 'a' ? (char)(c - 32) : c; }
	static bool owns(const Pos& p, int cell, int side) { const char c = p.at[cell]; return c != '.' && (c >= 'a') == (side == 1); }
	static int lastRow(int side) { return side == 0 ? 3 : 0; }	// the other side's own row

	// ahead: rows towards the other side, aside: columns
	static bool goes(char kind, int ahead, int aside)
	{
		const int a = abs(ahead), b = abs(aside);
		if (a > 1 || b > 1 || a + b == 0) return false;
		switch (kind)
		{
		case 'K': return true;
		case 'P': return a + b == 1;
		case 'C': return a + b == 2;
		case 'G': return ahead == 1 && aside == 0;
		case 'H': return !(ahead == -1 && b == 1);
		}
		return false;
	}

	static int moves(const Pos& p, int* out)
	{
		int n = 0;
		for (int from = 0; from < 12; from++)
		{
			if (!owns(p, from, p.turn)) continue;
			for (int to = 0; to < 12; to++)
			{
				const int up = to / 3 - from / 3;
				if (!goes(big(p.at[from]), p.turn == 0 ? up : -up, to % 3 - from % 3) || owns(p, to, p.turn)) continue;
				out[n++] = code(from, to, false);
				if (p.rule && p.hand[p.turn] > 0) out[n++] = code(from, to, true);
			}
		}
		for (int h = 0; h < 3; h++)
			for (int to = 0; to < 12; to++)
				if (p.basket[p.turn][h] > 0 && p.at[to] == '.' && !p.wet[to] && to / 3 != lastRow(p.turn)) out[n++] = code(12 + h + 1, to, false);
		return n;
	}

	static Done play(const Pos& p, int c)
	{
		Done d{};
		d.after = p;
		d.taken = '.';
		Pos& q = d.after;
		const int me = p.turn, from = c / 2 / 12, to = c / 2 % 12;
		const bool peel = c & 1;
		q.turn = (int8_t)(1 - me);
		if (from >= 12)
		{
			const int h = from - 13;
			q.at[to] = (char)("PCG"[h] + (me ? 32 : 0));
			q.basket[me][h]--;
			d.path[d.steps++] = (int8_t)to;
			d.end = (int8_t)to;
			return d;
		}
		char piece = p.at[from];
		q.at[from] = '.';
		const int dc = to % 3 - from % 3, dr = to / 3 - from / 3;
		int here = to;
		d.path[d.steps++] = (int8_t)from;
		d.path[d.steps++] = (int8_t)to;
		while (q.at[here] == '.' && q.wet[here])
		{
			q.wet[here] = false;
			d.slips++;
			const int nc = here % 3 + dc, nr = here / 3 + dr;
			if (nc < 0 || nc > 2 || nr < 0 || nr > 3 || owns(q, nr * 3 + nc, me)) break;
			here = nr * 3 + nc;
			d.path[d.steps++] = (int8_t)here;
		}
		d.end = (int8_t)here;
		auto leave = [&] { if (peel) { q.wet[from] = true; q.hand[me]--; } };
		if (leftFirst) leave();
		const char taken = q.at[here];
		if (taken != '.')
		{
			d.taken = big(taken);
			if (d.taken == 'P') q.basket[me][0]++;
			if (d.taken == 'C') q.basket[me][1]++;
			if (d.taken == 'G' || d.taken == 'H')
			{
				q.basket[me][2]++;
				if (p.rule && q.hand[me] < 2) q.hand[me]++;
			}
		}
		if (!leftFirst) leave();
		if (big(piece) == 'G' && here / 3 == lastRow(me)) { piece = (char)(piece - 'G' + 'H'); d.ripened = true; }
		q.at[here] = piece;
		return d;
	}

	static int chief(const Pos& p, int side)
	{
		for (int i = 0; i < 12; i++) if (p.at[i] == (side ? 'k' : 'K')) return i;
		return -1;
	}

	static Over over(const Pos& p, int& winner)
	{
		winner = -1;
		const int k = chief(p, p.turn);
		if (k < 0) { winner = 1 - p.turn; return Caught; }
		if (k / 3 == lastRow(p.turn)) { winner = p.turn; return Camp; }
		int all[CODES];
		if (!moves(p, all)) { winner = 1 - p.turn; return Stuck; }
		return None;
	}

	// that side, if it were to move, could take what's on the cell
	static bool attacked(Pos p, int cell, int by)
	{
		p.turn = (int8_t)by;
		int all[CODES];
		const int n = moves(p, all);
		for (int i = 0; i < n; i++)
			if (all[i] / 24 < 12) { const Done d = play(p, all[i]); if (d.taken != '.' && d.end == cell) return true; }
		return false;
	}

	// whoever moves has won, or wins by force, within n half-moves
	static bool loses(const Pos& p, int n);
	static bool wins(const Pos& p, int n)
	{
		int w;
		if (over(p, w) != None) return w == p.turn;
		if (n == 0) return false;
		int all[CODES];
		const int m = moves(p, all);
		for (int i = 0; i < m; i++) if (loses(play(p, all[i]).after, n - 1)) return true;
		return false;
	}
	static bool loses(const Pos& p, int n)
	{
		int w;
		if (over(p, w) != None) return w != p.turn;
		if (n == 0) return false;
		int all[CODES];
		const int m = moves(p, all);
		for (int i = 0; i < m; i++) if (!wins(play(p, all[i]).after, n - 1)) return false;
		return true;
	}

	static std::string text(const Pos& p)
	{
		std::string s;
		int lain = 0;
		for (int i = 0; i < 12; i++) { s += p.at[i]; if (i % 3 == 2 && i < 11) s += '/'; if (p.wet[i]) lain |= 1 << i; }
		char more[64];
		snprintf(more, sizeof more, " %d%d%d-%d%d%d %d%d %03x %d %d", p.basket[0][0], p.basket[0][1], p.basket[0][2], p.basket[1][0], p.basket[1][1], p.basket[1][2], p.hand[0], p.hand[1], lain, p.turn, p.rule);
		return s + more;
	}

	static Pos start(bool rule)
	{
		Pos p{};
		memcpy(p.at, "CKP.G..g.pkc", 12);
		p.rule = rule;
		// (how many peels each has may still change: the engine says it)
		const Position e(rule);
		p.hand[0] = e.peels[0];
		p.hand[1] = e.peels[1];
		return p;
	}

	static bool same(const Pos& p, const Position& e)
	{
		for (int i = 0; i < 12; i++)
		{
			const char c = e.at[i] == Position::EMPTY ? '.' : (char)("KPCGH"[Position::kind(e.at[i])] + (Position::side(e.at[i]) ? 32 : 0));
			if (c != p.at[i] || e.peelAt(i) != p.wet[i]) return false;
		}
		for (int s = 0; s < 2; s++)
		{
			for (int h = 0; h < 3; h++) if (e.held[s][h] != p.basket[s][h]) return false;
			if (e.peels[s] != p.hand[s]) return false;
		}
		return e.turn == p.turn && e.slippery == p.rule && !(e.lain >> 12);
	}

	static Pos from(const Position& e)
	{
		Pos p{};
		for (int i = 0; i < 12; i++)
		{
			p.at[i] = e.at[i] == Position::EMPTY ? '.' : (char)("KPCGH"[Position::kind(e.at[i])] + (Position::side(e.at[i]) ? 32 : 0));
			p.wet[i] = e.peelAt(i);
		}
		for (int s = 0; s < 2; s++) { for (int h = 0; h < 3; h++) p.basket[s][h] = e.held[s][h]; p.hand[s] = e.peels[s]; }
		p.turn = e.turn;
		p.rule = e.slippery;
		return p;
	}
}

static int codeOf(const Move& m) { return ref::code(m.from, m.to, m.peel); }
static Move moveOf(int c) { return {(int8_t)(c / 24), (int8_t)(c / 2 % 12), (c & 1) != 0}; }
static End endOf(ref::Over o) { return o == ref::Caught ? End::Caught : o == ref::Camp ? End::Camp : o == ref::Stuck ? End::Stuck : End::None; }

static bool lawful(const ref::Pos& r, const Move& m)
{
	int all[ref::CODES];
	const int n = ref::moves(r, all);
	for (int i = 0; m && i < n; i++) if (all[i] == codeOf(m)) return true;
	return false;
}

// One more move by chance; mostly one that doesn't end it at once, so that the games get somewhere. -1: there's none
static int pick(const ref::Pos& p, bool careful)
{
	int all[ref::CODES];
	const int n = ref::moves(p, all);
	if (!n) return -1;
	int c = all[roll((uint32_t)n)];
	for (int i = 0; careful && i < 12; i++)
	{
		const ref::Done d = ref::play(p, c);
		const int k = ref::chief(d.after, p.turn);
		if (d.taken != 'K' && !ref::attacked(d.after, k, d.after.turn)) break;
		c = all[roll((uint32_t)n)];
	}
	return c;
}

// ---- the rules

static void startAndHand()
{
	for (bool rule : {false, true})
	{
		const Position e(rule);
		CHECK(ref::same(ref::start(rule), e));
		CHECK(e.turn == 0 && e.end() == End::None && e.winner() == -1 && e.lain == 0);
		CHECK(rule || (!e.peels[0] && !e.peels[1]));
		CHECK(e.peels[0] >= 0 && e.peels[0] <= 2 && e.peels[1] >= 0 && e.peels[1] <= 2);
	}
	CHECK(Position(false).text() == "CKP/.G./.g./pkc 000-000 00 000 0 0");
	CHECK(Position(Rule::Classic) == Position(false) && Position(Rule::Open) == Position(true));
	CHECK(Position(Rule::Fair).text() == "CKP/.G./.g./pkc 000-000 00 020 0 1");
	{
		// the pineapple's first step slides over the peel to c3, and the peel is gone
		Position p(Rule::Fair);
		CHECK(p.legal(readMove("c1c2")) && p.end() == End::None);
		p.play(readMove("c1c2"));
		CHECK(p.text() == "CK./.G./.gP/pkc 000-000 00 000 1 1");
	}
	CHECK(cellName(0) == "a1" && cellName(2) == "c1" && cellName(9) == "a4" && cellName(11) == "c4");

	// some by hand, so that both sets of rules are held against what's written down here
	struct Case { const char* before; const char* move; const char* after; int taken; } cases[] = {
		// a green banana takes a green banana, and gets its peel
		{"CKP/.G./.g./pkc 000-000 11 000 0 1", "b2b3", "CKP/.../.G./pkc 001-000 21 000 1 1", Green},
		{"CKP/.G./.g./pkc 000-000 00 000 0 0", "b2b3", "CKP/.../.G./pkc 001-000 00 000 1 0", Green},
		// a peel is left
		{"CKP/.G./.g./pkc 000-000 11 000 0 1", "c1c2*", "CK./.GP/.g./pkc 000-000 01 004 1 1", -1},
		// slides into an enemy piece and takes it
		{"CKP/.../..g/pkc 001-000 11 020 0 1", "c1c2", "CK./.../..P/pkc 002-000 21 000 1 1", Green},
		// over two peels
		{"CKP/.../.../pk. 011-001 00 120 0 1", "c1c2", "CK./.../.../pkP 011-001 00 000 1 1", -1},
		// an own piece behind the peel: it stays there, and the peel is gone
		{"CKP/.../..G/pk. 010-001 10 020 0 1", "c1c2", "CK./..P/..G/pk. 010-001 10 000 1 1", -1},
		// the edge behind it
		{"CKP/.G./.g./pkc 000-000 01 020 0 1", "b1c2", "C.P/.GK/.g./pkc 000-000 01 000 1 1", -1},
		// slides into the camp and is ripe there
		{"CKP/.G./..k/p.. 010-001 10 080 0 1", "b2b3", "CKP/.../..k/pH. 010-001 10 000 1 1", -1},
		// a honey banana that's taken is green again; side 1 goes the other way
		{"CKP/.../.k./pHc 000-001 11 000 1 1", "b3b4", "CKP/.../.../pkc 000-002 12 000 0 1", Honey},
		// out of the basket
		{"CKP/.../..k/... 110-002 10 080 0 1", "Pb2", "CKP/.P./..k/... 010-002 10 080 1 1", -1},
	};
	for (const Case& c : cases)
	{
		Position p;
		CHECKP(Position::read(c.before, p), "%s", c.before);
		const Move m = readMove(c.move);
		CHECKP(p.legal(m), "%s %s", c.before, c.move);
		const ref::Pos r = ref::from(p);
		CHECKP(ref::text(ref::play(r, codeOf(m)).after) == c.after, "%s %s: %s", c.before, c.move, ref::text(ref::play(r, codeOf(m)).after).c_str());
		if (!p.legal(m)) continue;
		const int taken = p.play(m);
		CHECKP(p.text() == c.after && taken == c.taken, "%s %s: %s, expected %s", c.before, c.move, p.text().c_str(), c.after);
	}
}

struct Seen { long positions = 0, slips = 0, twice = 0, slideTook = 0, held = 0, ripe = 0, slideRipe = 0, taken = 0, honey = 0, caught = 0, camp = 0, stuck = 0, left = 0, full = 0; };

static void compare(const ref::Pos& r, const Position& e, Seen& seen, bool all)
{
	seen.positions++;
	const std::string t = ref::text(r);
	CHECKP(ref::same(r, e), "%s, engine %s", t.c_str(), e.text().c_str());
	CHECKP(e.text() == t, "%s, engine %s", t.c_str(), e.text().c_str());
	{
		Position back(!r.rule);
		const bool ok = Position::read(t, back);
		CHECKP(ok && back == e && back.slippery == e.slippery && back.text() == t && back.key() == e.key(), "%s can't be read back", t.c_str());
	}

	int winner;
	const ref::Over o = ref::over(r, winner);
	CHECKP(e.end() == endOf(o) && e.winner() == winner, "%s: end %d winner %d, engine %d %d", t.c_str(), (int)endOf(o), winner, (int)e.end(), e.winner());
	seen.caught += o == ref::Caught;
	seen.camp += o == ref::Camp;
	seen.stuck += o == ref::Stuck;

	for (int s = 0; s < 2; s++)
	{
		const int k = ref::chief(r, s);
		CHECKP(e.chief(s) == k, "%s", t.c_str());
		if (k >= 0) CHECKP(e.attacked(k, !s) == ref::attacked(r, k, !s), "%s: chief on %s attacked: %d, engine %d", t.c_str(), cellName(k).c_str(), ref::attacked(r, k, !s), e.attacked(k, !s));
		if (!all) continue;
		// any other cell too: a free one as if a piece were there
		for (int i = 0; i < 12; i++)
		{
			if (ref::owns(r, i, s) || r.wet[i]) continue;
			ref::Pos there = r;
			if (there.at[i] == '.') there.at[i] = s ? 'P' : 'p';
			CHECKP(e.attacked(i, s) == ref::attacked(there, i, s), "%s: %s attacked by %d: %d, engine %d", t.c_str(), cellName(i).c_str(), s, ref::attacked(there, i, s), e.attacked(i, s));
		}
	}
	if (r.turn == 0 ? ref::chief(r, 0) < 0 : ref::chief(r, 1) < 0) return;

	int mine[ref::CODES];
	const int n = ref::moves(r, mine);
	ref::Set want, have;
	for (int i = 0; i < n; i++) want.set((size_t)mine[i]);
	static std::vector<Move> theirs;
	e.moves(theirs);
	for (const Move& m : theirs)
	{
		const int c = codeOf(m);
		const bool fits = m.from >= 0 && m.from < 16 && m.to >= 0 && m.to < 12 && c < ref::CODES;
		CHECKP(fits && !have[(size_t)c], "%s: %s is there twice or isn't a move", t.c_str(), moveText(m).c_str());
		if (fits) have.set((size_t)c);
		CHECKP(readMove(moveText(m)) == m, "%s", moveText(m).c_str());
	}
	if (want != have)
		for (int c = 0; c < ref::CODES; c++) CHECKP(want[(size_t)c] == have[(size_t)c], "%s: %s: %s", t.c_str(), moveText(moveOf(c)).c_str(), want[(size_t)c] ? "missing" : "isn't legal");
	else checks++;
	if (all) for (int c = 0; c < ref::CODES; c++) CHECKP(e.legal(moveOf(c)) == want[(size_t)c], "%s: legal(%s)", t.c_str(), moveText(moveOf(c)).c_str());

	for (int i = 0; i < n; i++)
	{
		if (!have[(size_t)mine[i]]) continue;
		const Move m = moveOf(mine[i]);
		const ref::Done d = ref::play(r, mine[i]);
		Position q = e;
		const int taken = q.play(m);
		const int kind = d.taken == '.' ? -1 : (int)(strchr("KPCGH", d.taken) - "KPCGH");
		CHECKP(ref::same(d.after, q) && taken == kind, "%s %s: %s takes %d, engine %s takes %d", t.c_str(), moveText(m).c_str(), ref::text(d.after).c_str(), kind, q.text().c_str(), taken);
		if (all || d.slips)
		{
			const Trace x = e.trace(m);
			bool fine = (int)x.path.size() == d.steps && (int)x.slips.size() == d.slips && x.end == d.end && x.taken == kind && x.ripened == d.ripened;
			for (int k = 0; fine && k < d.steps; k++) fine = x.path[(size_t)k] == d.path[k];
			for (int k = 0; fine && k < d.slips; k++) fine = x.slips[(size_t)k] == d.path[k + 1];
			CHECKP(fine, "%s %s: trace ends on %d takes %d slips %zu", t.c_str(), moveText(m).c_str(), x.end, x.taken, x.slips.size());
		}
		seen.slips += d.slips > 0;
		seen.twice += d.slips > 1;
		seen.slideTook += d.slips && d.taken != '.';
		seen.held += d.slips && d.steps == d.slips + 1;
		seen.ripe += d.ripened;
		seen.slideRipe += d.ripened && d.slips;
		seen.taken += d.taken != '.';
		seen.honey += d.taken == 'H';
		seen.left += m.peel;
		seen.full += (d.taken == 'G' || d.taken == 'H') && r.hand[r.turn] == 2;
	}
}

static std::vector<std::string> samples;	// some of the positions, as text

static void againstTheEngine(bool rule, long many)
{
	Seen seen;
	// two positions alike have one key, two that differ two
	std::unordered_map<uint64_t, std::string> keys;
	while (seen.positions < many)
	{
		ref::Pos r = ref::start(rule);
		Position e(rule);
		const bool careful = roll(4) > 0;
		for (int ply = 0; ply < 120; ply++)
		{
			compare(r, e, seen, seen.positions % 40 == 0);
			if (seen.positions % 4 == 0)
			{
				const std::string t = ref::text(r);
				const auto at = keys.emplace(e.key(), t);
				CHECKP(at.first->second == t, "one key for %s and %s", t.c_str(), at.first->second.c_str());
			}
			if (seen.positions % 97 == 0) samples.push_back(ref::text(r));
			int w;
			if (ref::over(r, w) != ref::None) break;
			const int c = pick(r, careful);
			r = ref::play(r, c).after;
			e.play(moveOf(c));
			if (!ref::same(r, e)) break;	// (it has been said)
		}
	}
	printf("peels %s: %ld positions, %ld slips (%ld over more than one, %ld took, %ld held), %ld taken (%ld honey, %ld with full hands), %ld ripened (%ld slid), %ld left, ends %ld caught %ld camp %ld stuck\n",
		rule ? "on" : "off", seen.positions, seen.slips, seen.twice, seen.slideTook, seen.held, seen.taken, seen.honey, seen.full, seen.ripe, seen.slideRipe, seen.left, seen.caught, seen.camp, seen.stuck);
	// (or the play by chance has missed something)
	CHECK(seen.taken && seen.honey && seen.ripe && seen.caught && seen.camp);
	if (rule) CHECK(seen.slips && seen.twice && seen.slideTook && seen.held && seen.slideRipe && seen.left && seen.full);
	else CHECK(!seen.slips && !seen.left);
}

// Nothing to move: play by chance doesn't come to it. These two are all there are with the pieces alone on the board
// (both found by trying every one); the other side has its chief left, on any free cell, and is seen from both sides
static void stuck()
{
	Seen seen;
	Brain b(12);
	int n = 0, one = 0;
	for (const char* board : {"....GGCPK.CP", "...GG.KPCPC."})
		for (int k = 0; k < 12; k++)
			for (int turned = 0; turned < 2; turned++)
				for (int turn = 0; turn < 2; turn++)
				{
					if (board[k] != '.') continue;
					ref::Pos r{};
					for (int i = 0; i < 12; i++)
					{
						const char c = i == k ? 'k' : board[i];
						r.at[turned ? 11 - i : i] = c == '.' || !turned ? c : c >= 'a' ? (char)(c - 32) : (char)(c + 32);
					}
					r.rule = true;
					r.turn = (int8_t)turn;
					Position e;
					const std::string t = ref::text(r);
					CHECKP(Position::read(t, e), "%s", t.c_str());
					compare(r, e, seen, true);
					int w;
					if (turn == turned) { n++; CHECKP(ref::over(r, w) == ref::Stuck && e.end() == End::Stuck && e.winner() == !turn && e.moves().empty() && !b.think(e, {}, {3, 0}).move, "%s", t.c_str()); }
					else if (ref::over(r, w) == ref::None && ref::wins(r, 1))
					{
						// (the computer may say one more: a chief in the camp has won for it at the start of its own next turn)
						one++;
						const Thought x = b.think(e, {}, {2, 0});
						CHECKP(lawful(r, x.move) && x.score >= WIN - 2 && x.score <= WIN - 1, "%s: wins at once, depth 2 gives %d with %s", t.c_str(), x.score, moveText(x.move).c_str());
					}
				}
	CHECK(n == 20 && seen.stuck == n && one);
}

// ---- text

static bool sound(const Position& p)
{
	int of[5] = {}, chiefs[2] = {};
	for (int i = 0; i < 12; i++)
	{
		if (p.at[i] == Position::EMPTY) continue;
		if (p.at[i] < 0 || p.at[i] >= 2 * KINDS || p.peelAt(i)) return false;
		of[Position::kind(p.at[i])]++;
		if (Position::kind(p.at[i]) == Chief) chiefs[Position::side(p.at[i])]++;
	}
	for (int s = 0; s < 2; s++)
	{
		for (int h = 0; h < 3; h++) { if (p.held[s][h] < 0 || p.held[s][h] > 2) return false; of[h + 1] += p.held[s][h]; }
		if (p.peels[s] < 0 || p.peels[s] > 2 || (!p.slippery && p.peels[s])) return false;
	}
	return chiefs[0] < 2 && chiefs[1] < 2 && chiefs[0] + chiefs[1] > 0 && of[Pine] == 2 && of[Coco] == 2 && of[Green] + of[Honey] == 2 && (p.turn == 0 || p.turn == 1) && !(p.lain >> 12) && (p.slippery || !p.lain);
}

static std::string damaged(std::string s, const char* letters)
{
	const uint32_t n = (uint32_t)strlen(letters);
	for (uint32_t i = 1 + roll(3); i > 0; i--)
	{
		const size_t at = s.empty() ? 0 : roll((uint32_t)s.size());
		switch (roll(5))
		{
		case 0: s = s.substr(0, at); break;
		case 1: s.insert(at, 1, letters[roll(n)]); break;
		case 2: if (!s.empty()) s.erase(at, 1 + roll(3)); break;
		case 3: if (!s.empty()) s[at] = (char)roll(256); break;
		default: if (!s.empty()) s[at] = letters[roll(n)];
		}
	}
	return s;
}

static void brokenText()
{
	const Position start;
	for (const char* s : {"", " ", "x", "CKP/.G./.g./pkc", "CKP/.G./.g./pkc 000-000", "CKP/.G./.g./pkc 000-000 11 000 0", "CKP/.G./.g./pk 000-000 11 000 0 1",
		"CKP/.G./.g.pkc/ 000-000 11 000 0 1", "CKP.G..g.pkc 000-000 11 000 0 1", "CKPP/.G./.g./pk 000-000 11 000 0 1",
		"CKP/.G./.g./pkx 000-000 11 000 0 1",	// no such piece
		"CKP/KG./.g./pkc 000-000 11 000 0 1", "CKP/.G./kg./pkc 000-000 11 000 0 1", "C.P/.G./.g./p.c 000-000 11 000 0 1",	// too many chiefs, or none
		"CKP/.G./.g./pkc 100-000 11 000 0 1", "CK./.G./.g./pkc 000-000 11 000 0 1", "CKP/.G./.g./pkc 003-000 11 000 0 1",	// the pieces don't add up
		"CKP/.G./.g./pkc 000000 11 000 0 1", "CKP/.G./.g./pkc 000-00 11 000 0 1", "CKP/.G./.g./pkc 00a-000 11 000 0 1",
		"CKP/.G./.g./pkc 000-000 31 000 0 1", "CKP/.G./.g./pkc 000-000 1 000 0 1", "CKP/.G./.g./pkc 000-000 1x 000 0 1",	// peels in hand
		"CKP/.G./.g./pkc 000-000 11 001 0 1", "CKP/.G./.g./pkc 000-000 11 010 0 1", "CKP/.G./.g./pkc 000-000 11 zzz 0 1",	// a peel under a piece
		"CKP/.G./.g./pkc 000-000 11 000 2 1", "CKP/.G./.g./pkc 000-000 11 000 0 2", "CKP/.G./.g./pkc 000-000 11 000 x 1",
		"CKP/.G./.g./pkc 000-000 11 000 0 0", "CKP/.G./.g./pkc 000-000 00 008 0 0",	// peels without the rule
		"CKP/.../.g./Gkc 010-000 11 000 0 1", "CKP/.../.../pGc 001-000 11 000 0 1"})
	{
		Position p = start;
		CHECKP(!Position::read(s, p), "read: \"%s\"", s);
		CHECKP(p == start, "changed though it can't be read: \"%s\"", s);
	}
	int taken = 0;
	for (int i = 0; i < 60000; i++)
	{
		const std::string s = damaged(samples[roll((uint32_t)samples.size())], "KPCGHkpcgh./-0123456789abcdef *");
		Position p;
		if (!Position::read(s, p)) continue;
		taken++;
		Position q;
		CHECKP(sound(p) && Position::read(p.text(), q) && q == p, "\"%s\" read as %s", s.c_str(), p.text().c_str());
		p.moves();
		p.end();
	}
	CHECK(taken < 30000);

	for (const char* s : {"", "a", "a1", "a1b", "a1b1+", "a1b1**", "d1a1", "a5a4", "a0a1", "Ka1", "Ha1", "pa1", "Pa5", "Pd1", "P", "Pa", "Pa1*", "-", " a1b1", "a1b1 "}) CHECKP(!readMove(s), "read as a move: \"%s\"", s);
	for (int i = 0; i < 60000; i++)
	{
		const std::string s = damaged(roll(2) ? "a1b2*" : "Pb2", "abcd12345PCGKH*-");
		if (const Move m = readMove(s)) CHECKP(moveText(m) == s && m.to < 12 && m.from >= 0 && m.from < 16, "\"%s\"", s.c_str());
	}
	CHECK(moveText(Move{}) == "-" && moveText({1, 4, false}) == "b1b2" && moveText({1, 4, true}) == "b1b2*" && moveText({CELLS + Coco, 4, false}) == "Cb2");
}

// ---- the match

static bool alike(const Match& a, const Match& b)
{
	if (a.moves() != b.moves() || a.end() != b.end() || a.winner() != b.winner() || a.hints != b.hints || a.undone != b.undone) return false;
	for (int i = 0; i <= a.plies(); i++) if (!(a.position(i) == b.position(i)) || a.worth(i) != b.worth(i)) return false;
	const Setup &s = a.setup, &t = b.setup;
	return s.two == t.two && s.level == t.level && s.rule == t.rule && s.mine == t.mine && s.clock == t.clock && s.won[0] == t.won[0] && s.won[1] == t.won[1] && s.drawn == t.drawn && a.now().slippery == b.now().slippery;
}

static void playAll(Match& m, std::initializer_list<const char*> l) { for (const char* s : l) CHECKP(m.play(readMove(s)), "%s after %s", s, m.now().text().c_str()); }

static void matches()
{
	// games by chance with what has been there counted here; some go to and fro to come to the same again, some go on for long
	int ends[10] = {};
	for (int g = 0; g < 400; g++)
	{
		Setup s;
		s.two = true;
		s.rule = (Rule)(g / 8 % 3);
		Match m(s);
		ref::Pos r = ref::start(s.rule != Rule::Classic);
		if (s.rule == Rule::Fair) r.wet[5] = true;	// c2
		std::map<std::string, int> been;
		been[ref::text(r)] = 1;
		const bool fro = g % 4 < 2, on = g % 8 > 5;
		int last[3] = {-1, -1, -1};
		for (int ply = 1;; ply++)
		{
			int c = pick(r, true), all[ref::CODES];
			const int n = ref::moves(r, all);
			if (fro && last[1] >= 0 && last[1] / 24 < 12 && roll(8))
			{
				const int back = ref::code(last[1] / 2 % 12, last[1] / 24, false);
				for (int i = 0; i < n; i++) if (all[i] == back) c = back;
			}
			for (int i = 0; on && i < 200; i++)
			{
				const ref::Done d = ref::play(r, c);
				int w;
				if (ref::over(d.after, w) == ref::None && d.after.at[ref::chief(d.after, r.turn)] && ref::chief(d.after, r.turn) / 3 != ref::lastRow(r.turn) && been[ref::text(d.after)] < 2 && !ref::attacked(d.after, ref::chief(d.after, r.turn), d.after.turn)) break;
				c = all[roll((uint32_t)n)];
			}
			CHECK(m.play(moveOf(c)));
			r = ref::play(r, c).after;
			const int times = ++been[ref::text(r)];
			last[1] = last[0];
			last[0] = c;
			int w;
			End want = endOf(ref::over(r, w));
			if (want == End::None) want = times >= 3 ? End::Repeated : ply >= 200 ? End::Long : End::None;
			CHECKP(m.end() == want && m.winner() == w && m.over() == (want != End::None), "%s: end %d, engine %d", ref::text(r).c_str(), (int)want, (int)m.end());
			CHECKP(ref::same(r, m.now()) && m.plies() == ply && m.times() == times, "%s", ref::text(r).c_str());
			if (m.end() != want || want != End::None) { ends[(int)m.end()]++; break; }
		}
		CHECK(m.seen().size() == (size_t)m.plies() + 1 && m.seen().back() == m.now().key() && m.seen()[0] == Position(s.rule).key());
		if (m.over())
		{
			const int n = m.plies();
			for (const Move& x : m.now().moves()) CHECK(!m.play(x));
			CHECK(m.plies() == n && !m.canTakeBack() && !m.takeBack());
		}
		for (int i = 0; i <= m.plies(); i += 3) m.worth(i, (int)roll(60001) - 30000);
		m.hints = g % 3;
		Match back;
		CHECKP(Match::read(m.text(), back) && alike(m, back), "%s", m.text().c_str());
	}
	printf("matches: %d caught, %d camp, %d repeated, %d long\n", ends[(int)End::Caught], ends[(int)End::Camp], ends[(int)End::Repeated], ends[(int)End::Long]);
	CHECK(ends[(int)End::Caught] && ends[(int)End::Camp] && ends[(int)End::Repeated] && ends[(int)End::Long]);

	// the third time, exactly
	for (bool rule : {false, true})
	{
		Setup s;
		s.two = true;
		s.rule = rule ? Rule::Open : Rule::Classic;
		Match m(s);
		playAll(m, {"c1c2", "a4a3", "c2c1", "a3a4"});
		CHECK(m.times() == 2 && !m.over());
		playAll(m, {"c1c2", "a4a3", "c2c1"});
		CHECK(!m.over());
		playAll(m, {"a3a4"});
		CHECK(m.end() == End::Repeated && m.winner() == -1 && m.times() == 3);
		const Setup n = m.again();
		CHECK(n.drawn == 1 && !n.won[0] && !n.won[1]);
	}

	// taken back: two people one move, against the computer two, and never the computer's first
	{
		Setup s;
		s.two = true;
		Match m(s);
		CHECK(!m.canTakeBack() && !m.takeBack() && m.person());
		playAll(m, {"b2b3"});
		CHECK(m.person() && m.canTakeBack() && m.takeBack() && m.plies() == 0 && m.now() == Position() && m.undone == 1);
		playAll(m, {"b2b3", "b4b3"});
		const Position two = m.now();
		playAll(m, {"c1c2"});
		CHECK(m.takeBack() && m.now() == two && m.plies() == 2 && m.seen().size() == 3);
		s.two = false;
		Match c(s);
		playAll(c, {"c1c2"});
		CHECK(!c.person() && !c.canTakeBack() && !c.takeBack());
		playAll(c, {"a4a3"});
		CHECK(c.person() && c.takeBack() && c.plies() == 0 && !c.takeBack());
		s.mine = 1;
		Match d(s);
		CHECK(!d.person() && !d.takeBack());
		playAll(d, {"c1c2"});
		CHECK(d.person() && !d.canTakeBack() && !d.takeBack() && d.plies() == 1);
		playAll(d, {"a4a3", "c2c1"});
		CHECK(d.takeBack() && d.plies() == 1 && d.undone == 1 && d.person());
		CHECK(!d.play(readMove("c2c1")) && !d.play(Move{}) && d.plies() == 1);
	}

	// what 0.1.0 kept means what it did: 0 without peels, 1 with them and a bare board; a number nobody knows is no game
	{
		const std::string rest = "two=1\nmine=0\nmoves=b2b3 b4b3\n";
		Match m;
		CHECK(Match::read("peels=1\n" + rest, m) && m.setup.rule == Rule::Open && !m.position(0).lain && m.now().slippery);
		CHECK(Match::read("peels=0\n" + rest, m) && m.setup.rule == Rule::Classic && !m.now().slippery);
		CHECK(Match::read("peels=2\n" + rest, m) && m.setup.rule == Rule::Fair && m.position(0).peelAt(5) && m.again().rule == Rule::Fair);
		CHECK(!Match::read("peels=3\n" + rest, m) && !Match::read("peels=-1\n" + rest, m));
	}

	// one after another: the sides change, and what was won is counted for the person, not for the side
	{
		Setup s;
		s.level = 4;
		s.clock = 30;
		Match a(s);
		a.stop(End::Resigned, 0);
		CHECK(a.over() && a.end() == End::Resigned && a.winner() == 0);
		a.stop(End::Time, 1);
		CHECK(a.end() == End::Resigned && a.winner() == 0);
		Setup n = a.again();
		CHECK(n.mine == 1 && n.won[0] == 1 && n.won[1] == 0 && n.drawn == 0 && n.level == 4 && n.clock == 30 && n.rule == s.rule && !n.two);
		Match b(n);
		b.stop(End::Time, 0);	// side 0 is the computer now
		n = b.again();
		CHECK(n.mine == 0 && n.won[0] == 1 && n.won[1] == 1 && n.drawn == 0);
		Match c(n);
		c.stop(End::Agreed, -1);
		n = c.again();
		CHECK(n.mine == 1 && n.won[0] == 1 && n.won[1] == 1 && n.drawn == 1);
		Match d(n);
		n = d.again();	// not over: nothing to count
		CHECK(n.mine == 0 && n.won[0] == 1 && n.won[1] == 1 && n.drawn == 1);
	}

	// its text, damaged
	{
		Setup s;
		s.two = true;
		s.won[0] = 3;
		s.won[1] = 12;
		s.drawn = 1;
		s.clock = 90;
		s.mine = 1;
		Match m(s);
		playAll(m, {"b2b3", "b4b3", "c1c2*", "a4a3"});
		m.worth(2, -345);
		const std::string t = m.text();
		Match back;
		CHECK(Match::read(t, back) && alike(m, back) && back.worth(2) == -345 && back.worth(1) == Match::UNKNOWN);
		std::string crlf;
		for (char c : t) { if (c == '\n') crlf += '\r'; crlf += c; }
		Match other;
		CHECK(Match::read(crlf, other) && alike(m, other));
		for (const char* bad : {"", "\n\n", "moves", "two=1\nlevel=3\n", "level=9\nmoves=\n", "level=0\nmoves=\n", "moves=b2b4\n", "moves=b2b3 xx\n", "moves=b2b3 b2b3\n", "row=1 x\nmoves=\n", "used=\nmoves=\n"}) { Match x; CHECKP(!Match::read(bad, x), "%s", bad); }
		for (int i = 0; i < 4000; i++)
		{
			Match x;
			if (Match::read(damaged(t, "0123456789=\n abc*PCG-"), x)) { Match y; CHECKP(x.setup.level >= 1 && x.setup.level <= 5 && Match::read(x.text(), y) && alike(x, y), "%s", x.text().c_str()); }
		}
	}
}

// ---- what's kept in files

static bool there(const std::string& p) { struct stat s; return stat(p.c_str(), &s) == 0; }
static std::string fresh(const std::string& in, const char* name) { const std::string d = in + "/" + name; mkdir(d.c_str(), 0755); return d; }
static void put(const std::string& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }
static std::string whole(const std::string& p) { std::ifstream i(p, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }

static void files(const std::string& tmp)
{
	// the match
	{
		const std::string d = fresh(tmp, "match");
		Match none;
		CHECK(!keptMatch(d, none));
		Setup s;
		s.level = 2;
		s.mine = 1;
		Match m(s);
		CHECK(keepMatch(d, m) && !keptMatch(d, none));	// not begun: not kept
		playAll(m, {"b2b3", "b4b3", "c1c2"});
		m.hints = 2;
		m.worth(1, 77);
		Match back;
		CHECK(keepMatch(d, m) && keptMatch(d, back) && alike(m, back));
		CHECK(keptMatch(d, back));	// reading it doesn't take it away
		const std::string f = d + "/match.save", good = whole(f);
		for (const std::string& bad : {std::string("rubbish"), std::string(), good.substr(0, 20), std::string("\0\xff\x01moves=b2b3", 13) + "zz", std::string(100000, 'a'), good + "moves=b2b2\n"})
		{
			put(f, bad);
			Match x;
			CHECKP(!keptMatch(d, x), "%zu bytes", bad.size());
			CHECK(!there(f) && there(f + ".bad"));	// put aside: it isn't tried again
			CHECK(!keptMatch(d, x));
		}
		for (int i = 0; i < 40; i++) { put(f, damaged(good, "0123456789=\n abc*PCG-")); Match x; if (keptMatch(d, x)) CHECK(!x.over()); }
		keepMatch(d, m);
		CHECK(there(f));
		m.stop(End::Resigned, 0);
		CHECK(keepMatch(d, m) && !there(f));	// it's over: taken away
		CHECK(keepMatch(d, m));
		CHECK(!keepMatch(tmp + "/nowhere", [] { Match x; x.play(readMove("b2b3")); return x; }()));
	}
	// the records
	{
		const std::string d = fresh(tmp, "records");
		Records r;
		r.load(d);
		auto game = [&](int level, int mine, int winner, int hints = 0, int undone = 0, bool two = false) { Setup s; s.level = level; s.mine = mine; s.two = two; Match m(s); m.hints = hints; m.undone = undone; m.stop(winner < 0 ? End::Agreed : End::Resigned, winner); r.count(m); };
		game(1, 0, 0);
		game(1, 1, 1, 1);
		game(1, 1, 1, 0, 1);
		CHECK(r.level[0].won == 3 && r.clean[0] == 1 && r.row == 3 && r.longest == 3 && !r.level[0].lost);
		game(3, 0, -1);
		CHECK(r.level[2].drawn == 1 && !r.level[2].won && !r.level[2].lost && r.longest == 3);
		game(5, 0, 1);
		CHECK(r.level[4].lost == 1 && r.row == 0 && r.longest == 3);
		game(5, 1, 1);
		CHECK(r.level[4].won == 1 && r.clean[4] == 1 && r.row == 1 && r.longest == 3);
		game(5, 1, 1, 0, 0, true);	// two people
		r.count(Match());	// not over
		CHECK(r.level[4].won == 1 && r.row == 1 && !r.level[2].won && !r.level[2].lost && r.level[2].drawn == 1);
		r.solved = {1, 7, 30};
		CHECK(r.save());
		Records b;
		b.load(d);
		bool same = b.row == r.row && b.longest == r.longest && b.solved == r.solved;
		for (int i = 0; i < 5; i++) same = same && b.level[i].won == r.level[i].won && b.level[i].lost == r.level[i].lost && b.level[i].drawn == r.level[i].drawn && b.clean[i] == r.clean[i];
		CHECK(same);
		const std::string good = whole(d + "/records.conf");
		for (int i = 0; i < 300; i++)
		{
			put(d + "/records.conf", damaged(good, "0123456789=\n -level"));
			Records x;
			x.load(d);
			for (int k = 0; k < 5; k++) CHECK(x.level[k].won >= 0 && x.level[k].lost >= 0 && x.level[k].drawn >= 0 && x.clean[k] >= 0 && x.clean[k] <= x.level[k].won);
			CHECK(x.row >= 0 && x.longest >= x.row && (x.solved.empty() || *x.solved.begin() > 0));
		}
		Records x;
		x.load(tmp + "/nowhere");
		CHECK(!x.row && !x.longest && x.solved.empty() && !x.save());
	}
	// the puzzles were others before 0.3.0: what was solved of those doesn't count, the games do
	{
		const std::string d = fresh(tmp, "before3");
		put(d + "/records.conf", "level2=3 1 0 2\nrow=1 2\nsolved=1 2 3 \n");
		Records x;
		x.load(d);
		CHECK(x.solved.empty() && x.level[1].won == 3 && x.longest == 2);
		x.solved.insert(5);
		x.save();
		Records y;
		y.load(d);
		CHECK(y.solved == std::set<int>{5} && y.level[1].won == 3);
	}
	// the settings
	{
		const std::string d = fresh(tmp, "store");
		auto same = [](const Settings& a, const Settings& b) { return a.sounds == b.sounds && a.updates == b.updates && a.text == b.text && a.light == b.light && a.odds == b.odds && a.warn == b.warn && a.fast == b.fast && a.level == b.level && a.rule == b.rule && a.first == b.first && a.clock == b.clock; };
		Store s;
		s.load(d);
		CHECK(same(s.set, Settings()) && s.folder() == d);
		s.save();
		Store t;
		t.load(d);
		CHECK(same(t.set, Settings()));
		// 0.1.0's switch: only who had turned it off has chosen something
		for (const char* was : {"off", "on"})
		{
			put(d + "/settings.conf", std::string("level=4\npeels=") + was + "\nfirst=2\n");
			Store o;
			o.load(d);
			CHECK(o.set.rule == (std::string(was) == "off" ? 0 : 2) && o.set.level == 4 && o.set.first == 2);
		}
		for (int i = 0; i < 200; i++)
		{
			Settings& x = s.set;
			x.sounds = std::vector<std::string>{"", "on", "quiet", "off"}[roll(4)];
			x.text = std::vector<std::string>{"", "ko", "en", "ja"}[roll(4)];
			x.updates = roll(2), x.light = roll(2), x.odds = roll(2), x.warn = roll(2), x.fast = roll(2), x.rule = (int)roll(3);
			x.level = 1 + (int)roll(5), x.first = (int)roll(3), x.clock = (int)roll(3);
			s.save();
			Store u;
			u.load(d);
			CHECKP(same(u.set, x), "%s", whole(d + "/settings.conf").c_str());
		}
		const std::string good = whole(d + "/settings.conf");
		for (int i = 0; i < 300; i++)
		{
			put(d + "/settings.conf", damaged(good, "0123456789=\n -onfight"));
			Store x;
			x.load(d);
			CHECKP(x.set.level >= 1 && x.set.level <= 5 && x.set.first >= 0 && x.set.first <= 2 && x.set.clock >= 0 && x.set.clock <= 2 && x.set.rule >= 0 && x.set.rule <= 2, "%s", whole(d + "/settings.conf").c_str());
		}
		CHECK(writeWhole(d + "/a", "one") && writeWhole(d + "/a", "two") && whole(d + "/a") == "two" && !there(d + "/a.new"));
		CHECK(removeWhole(d + "/a") && !there(d + "/a") && removeWhole(d + "/a"));
	}
}

// ---- the computer

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// a position some moves into a game, that isn't over
static void somewhere(ref::Pos& r, Position& e, std::vector<uint64_t>* seen = nullptr)
{
	for (;;)
	{
		const bool rule = roll(3) > 0;
		r = ref::start(rule);
		e = Position(rule);
		if (seen) seen->assign(1, e.key());
		bool fine = true;
		for (int n = (int)roll(50); n > 0 && fine; n--)
		{
			const int c = pick(r, roll(10) > 0);
			r = ref::play(r, c).after;
			e.play(moveOf(c));
			if (seen) seen->push_back(e.key());
			int w;
			fine = ref::over(r, w) == ref::None;
		}
		if (fine && ref::same(r, e)) return;
	}
}

static void brains()
{
	// what's won or lost by force within 4 half-moves, by trying everything
	static const int FAR = 4;
	Brain kept(16);	// one that remembers what it has seen of the positions before, as in the app
	Brain clean(12);	// one that doesn't
	int won[FAR + 1] = {}, lost[FAR + 1] = {};
	const double began = now();
	double brute = 0;
	for (int i = 0; i < 3600 / SLOW; i++)
	{
		ref::Pos r;
		Position e;
		somewhere(r, e);
		const std::string t = ref::text(r);
		int w = 0, l = 0;
		const double a = now();
		for (int n = 1; n <= FAR && !w && !l; n++) { if (ref::wins(r, n)) w = n; else if (ref::loses(r, n)) l = n; }
		brute += now() - a;
		won[w]++;
		lost[l]++;
		for (Brain* b : {&kept, &clean})
		{
			if (!w && !l && (b == &kept) == (i & 1)) continue;	// (most of them: one of the two will do)
			clean.forget();
			const int depth = w ? w + 1 : l ? l + 1 : FAR;
			const Thought x = b->think(e, {}, {depth, 0});
			const char* who = b == &kept ? "kept" : "clean";
			CHECKP(lawful(r, x.move), "%s: %s isn't legal", t.c_str(), moveText(x.move).c_str());
			if (w) CHECKP(x.score == WIN - w, "%s: wins in %d, depth %d gives %d with %s (%s)", t.c_str(), w, depth, x.score, moveText(x.move).c_str(), who);
			if (l) CHECKP(x.score == -(WIN - l), "%s: loses in %d, depth %d gives %d with %s (%s)", t.c_str(), l, depth, x.score, moveText(x.move).c_str(), who);
			if (!w && !l) CHECKP(x.score < WIN - FAR && x.score > -(WIN - FAR), "%s: nothing in %d, depth %d gives %d with %s (%s)", t.c_str(), FAR, depth, x.score, moveText(x.move).c_str(), who);
			// the move itself has to win, and as soon
			if (w && lawful(r, x.move)) CHECKP(ref::loses(ref::play(r, codeOf(x.move)).after, w - 1), "%s: %s doesn't win in %d (%s)", t.c_str(), moveText(x.move).c_str(), w, who);
			CHECKP(!w || movesToWin(x.score) == (w + 1) / 2, "%s", t.c_str());
			// what it expects can be played
			ref::Pos q = r;
			bool fine = x.line.empty() || x.line[0] == x.move;
			for (const Move& m : x.line) { if (!lawful(q, m)) { fine = false; break; } q = ref::play(q, codeOf(m)).after; }
			CHECKP(fine, "%s: its line can't be played", t.c_str());
		}
		// and on through the game, asked each time as in the app: what it remembers from before counts from there on
		ref::Pos q = r;
		Position f = e;
		for (int left = w ? w : l; left > 0;)
		{
			const Thought x = kept.think(f, {}, {left + 1, 0});
			const bool mine = ref::wins(q, left);
			CHECKP(x.score == (mine ? WIN - left : -(WIN - left)), "%s: %s in %d, gives %d with %s, come to from %s", ref::text(q).c_str(), mine ? "wins" : "loses", left, x.score, moveText(x.move).c_str(), t.c_str());
			if (!lawful(q, x.move)) break;
			q = ref::play(q, codeOf(x.move)).after;
			f.play(x.move);
			int who;
			left = ref::over(q, who) != ref::None ? 0 : left - 1;
		}
	}
	printf("computer: wins in 1..4: %d %d %d %d, losses %d %d %d %d, neither %d; %.1f s, %.1f of it trying everything\n", won[1], won[2], won[3], won[4], lost[1], lost[2], lost[3], lost[4], won[0] - (lost[1] + lost[2] + lost[3] + lost[4]), now() - began, brute);
	CHECK(won[1] && won[2] && won[3] && won[4] && lost[1] && lost[2]);

	// with what the game has had, with little time, and told to stop before it began: still a legal move
	const std::atomic<bool> halt{true};
	for (int i = 0; i < 400 / SLOW; i++)
	{
		ref::Pos r;
		Position e;
		std::vector<uint64_t> seen;
		somewhere(r, e, &seen);
		const double a = now();
		const Thought x = kept.think(e, seen, {40, 1 + (int)roll(4)});
		CHECKP(lawful(r, x.move) && now() - a < 0.5, "%s: %s after %.3f s", ref::text(r).c_str(), moveText(x.move).c_str(), now() - a);
		CHECKP(lawful(r, kept.think(e, seen, {40, 0}, &halt).move), "%s", ref::text(r).c_str());
		const auto all = kept.weigh(e, seen, 2);
		int list[ref::CODES];
		ref::Set have;
		bool down = true;
		for (size_t k = 0; k < all.size(); k++) { have.set((size_t)codeOf(all[k].move)); down = down && (!k || all[k - 1].score >= all[k].score); }
		const int n = ref::moves(r, list);
		CHECKP((int)all.size() == n && (int)have.count() == n && down, "%s: %zu of %d moves weighed", ref::text(r).c_str(), all.size(), n);
		for (const auto& k : all) CHECKP(lawful(r, k.move), "%s: %s weighed", ref::text(r).c_str(), moveText(k.move).c_str());
	}
	// nothing to do when it's over
	{
		Position p;
		CHECK(Position::read("C.P/.../.../pkc 002-000 11 000 0 1", p) && p.end() == End::Caught && !kept.think(p, {}, {4, 0}).move);
		CHECK(Position::read("C.P/.../.../pKc 001-001 11 000 0 1", p) && p.end() == End::Camp && !kept.think(p, {}, {4, 0}).move);
	}
	CHECK(chance(0) > 0.49f && chance(0) < 0.51f && chance(300) > chance(100) && chance(WIN - 3) == 1 && chance(-(WIN - 3)) == 0);

	// the levels
	for (int i = 0; i < 480 / SLOW; i++)
	{
		ref::Pos r;
		Position e;
		std::vector<uint64_t> seen;
		somewhere(r, e, &seen);
		const int level = 1 + i % 4;
		const uint64_t d = (uint64_t)i * 7919;
		const Move m = playAs(kept, level, e, seen, d);
		CHECKP(lawful(r, m), "%s: level %d plays %s", ref::text(r).c_str(), level, moveText(m).c_str());
		if (i % 8 < 4)
		{
			Brain a(12), b(12);
			CHECKP(playAs(a, level, e, seen, d) == playAs(b, level, e, seen, d), "%s: level %d, one throw, two moves", ref::text(r).c_str(), level);
		}
		CHECKP(lawful(r, playAs(kept, level, e, seen, d, &halt)), "%s: level %d, stopped", ref::text(r).c_str(), level);
	}
	// whole games among them
	for (int g = 0; g < (SLOW > 1 ? RULES : 8); g++)
	{
		Setup s;
		s.two = true;
		s.rule = (Rule)(g % 3);
		Match m(s);
		while (!m.over())
		{
			const Move x = playAs(kept, m.now().turn ? 1 + g % 4 : 3, m.now(), m.seen(), (uint64_t)g * 1000 + (uint64_t)m.plies());
			CHECKP(m.play(x), "%s: %s", m.now().text().c_str(), moveText(x).c_str());
			if (m.plies() && m.moves().back() != x) break;
		}
	}
}

static void thinkers()
{
	Thinker t;
	CHECK(!t.busy() && !t.poll());
	int given = 0;
	Thought got;
	t.ask([&](Brain& b, const std::atomic<bool>& stop) { got = b.think(Position(), {}, {4, 0}, &stop); }, [&] { given++; });
	CHECK(t.busy());
	for (const double a = now(); !t.poll() && now() - a < 20;) usleep(1000);
	CHECK(given == 1 && !t.busy() && !t.poll() && got.move && got.depth == 4);

	// called off in the middle: soon, and no answer comes
	for (int i = 0; i < 30; i++)
	{
		std::atomic<bool> in{false}, ended{false};
		int answers = 0;
		t.ask([&](Brain& b, const std::atomic<bool>& stop) { in = true; b.think(Position(i & 1), {}, {60, 0}, &stop); ended = true; }, [&] { answers++; });
		if (i % 3) while (!in) usleep(100);
		if (i % 3 == 2) usleep(20000);
		const double a = now();
		t.cancel();
		CHECKP(now() - a < 1, "%.3f s till it stopped", now() - a);
		CHECK(!t.busy() && ended && !t.poll() && !answers);
		t.cancel();
	}
	// another question takes the place of the first; the last one is left open when it all goes away
	int first = 0, second = 0;
	t.ask([](Brain& b, const std::atomic<bool>& stop) { b.think(Position(), {}, {60, 0}, &stop); }, [&] { first++; });
	t.ask([](Brain& b, const std::atomic<bool>& stop) { b.think(Position(), {}, {2, 0}, &stop); }, [&] { second++; });
	for (const double a = now(); !t.poll() && now() - a < 20;) usleep(1000);
	CHECK(!first && second == 1);
	// (the answer may ask the next question itself)
	int chain = 0;
	{
		Thinker u;
		u.ask([](Brain&, const std::atomic<bool>&) {}, [&] { chain++; u.ask([](Brain& b, const std::atomic<bool>& stop) { b.think(Position(), {}, {60, 0}, &stop); }, [&] { chain++; }); });
		for (const double a = now(); !u.poll() && now() - a < 20;) usleep(1000);
		CHECK(chain == 1 && u.busy());
	}
	CHECK(chain == 1);
}

// ---- the puzzles

static void riddles(const std::string& tmp)
{
	const std::string d = fresh(tmp, "puzzles");
	CHECK(!loadPuzzles(d) && puzzles().empty());
	put(d + "/puzzles.txt", "# a remark\n\n1 CKP/.G./.g./pkc 000-000 11 000 0 1\r\n2 rubbish\nx\n0 CKP/.G./.g./pkc 000-000 11 000 0 1\n3 CKP/.G./.g./pkc 000-000 00 000 0 0\n");
	CHECK(loadPuzzles(d) && puzzles().size() == 2);
	if (puzzles().size() == 2) CHECK(puzzles()[0].moves == 1 && puzzles()[0].start.text() == "CKP/.G./.g./pkc 000-000 11 000 0 1" && puzzles()[1].moves == 3 && !puzzles()[1].start.slippery);
	CHECK(movesToWin(0) == 0 && movesToWin(500) == 0 && movesToWin(-(WIN - 2)) == 0 && movesToWin(WIN - 1) == 1 && movesToWin(WIN - 2) == 1 && movesToWin(WIN - 3) == 2 && movesToWin(WIN - 4) == 2 && movesToWin(WIN - 5) == 3);

	if (!there("assets/puzzles/puzzles.txt")) { printf("puzzles: there are none yet\n"); return; }
	int lines = 0;
	{
		std::ifstream in("assets/puzzles/puzzles.txt");
		for (std::string l; std::getline(in, l);) if (!l.empty() && l[0] != '#' && l != "\r") lines++;
	}
	CHECK(loadPuzzles("assets/puzzles"));
	CHECKP((int)puzzles().size() == lines, "%zu of %d puzzles can be read", puzzles().size(), lines);
	std::unordered_set<std::string> been;
	Brain b(18);
	int n = 0;
	const double began = now();
	for (const Puzzle& p : puzzles())
	{
		n++;
		const std::string t = p.start.text();
		const ref::Pos r = ref::from(p.start);
		int w;
		CHECKP(p.start.end() == End::None && ref::over(r, w) == ref::None, "puzzle %d: %s is over", n, t.c_str());
		CHECKP(been.insert(t).second, "puzzle %d is there twice: %s", n, t.c_str());
		if (SLOW > 1 && n % SLOW) continue;
		int plies = 0;
		for (int k = 1; k <= 4 && !plies; k++) if (ref::wins(r, k)) plies = k;
		if (p.moves <= 2) CHECKP((plies + 1) / 2 == p.moves, "puzzle %d: %s is said to take %d moves, it takes %d half-moves (0: more than 4)", n, t.c_str(), p.moves, plies);
		else
		{
			CHECKP(!plies, "puzzle %d: %s is said to take %d moves, it takes %d half-moves", n, t.c_str(), p.moves, plies);
			const Thought x = b.think(p.start, {}, {p.moves * 2 + 1, 4000});
			CHECKP(movesToWin(x.score) == p.moves, "puzzle %d: %s is said to take %d moves, the computer gives %d at depth %d", n, t.c_str(), p.moves, x.score, x.depth);
		}
	}
	printf("puzzles: %d, %.1f s\n", n, now() - began);
}

int main()
{
	setvbuf(stdout, nullptr, _IOLBF, 0);
	const char* base = getenv("TMPDIR");
	// (in memory where there's such a folder: what's written is written through to the disk each time, and that takes long)
	std::string tmp = std::string(base && *base ? base : access("/dev/shm", W_OK) == 0 ? "/dev/shm" : "/tmp") + "/banana-unit-XXXXXX";
	if (!mkdtemp(&tmp[0])) { printf("no folder to write in\n"); return 2; }

	{
		Position p;
		CHECK(Position::read("CKP/.G./.g./pkc 000-000 21 000 0 1", p));
		p.play(readMove("b2b3*"));
		CHECK(p.peels[0] == 1 || p.peels[0] == 2);
		ref::leftFirst = p.peels[0] == 2;
	}
	startAndHand();
	againstTheEngine(false, 110000);
	againstTheEngine(true, 150000);
	stuck();
	brokenText();
	matches();
	files(tmp);
	brains();
	thinkers();
	riddles(tmp);

	if (system(("rm -rf '" + tmp + "'").c_str())) printf("%s is left over\n", tmp.c_str());
	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
