// Finds the puzzles: make-puzzles find <pool> [games] writes down all there are in so many games (some 2 s each),
// make-puzzles choose <pool> <file> picks the 60 hardest that are unlike each other, make-puzzles verify <file> proves them.
// g++ -std=c++17 -O3 -march=native -Isrc -pthread tools/make-puzzles.cpp src/ai/brain.cpp src/game/rules.cpp src/game/puzzles.cpp
//
// Two that err play from random openings; where one of them has a forced win of 1 to 5 moves and only one first move that
// keeps it, there's a puzzle. The Brain finds them, and a prover of its own in here, which leaves nothing out, makes sure.
// The same number of games gives the same file, on however many threads.
#include "ai/brain.h"
#include "applog.h"
#include "game/puzzles.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
using namespace app;

// (puzzles.cpp wants it. Built by hand there's no app log: then this one's used)
__attribute__((weak)) void app::logf(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); }

static constexpr int MOST = 5, THREADS = 10, GAMES = 400;
static constexpr int WANTED[MOST + 1] = {0, 2, 4, 18, 20, 16};	// how many of each length
static constexpr int PEELED[MOST + 1] = {0, 1, 2, 9, 10, 8};	// of those at least: the winning line needs a peel
static constexpr int PEELED_FIRST[MOST + 1] = {0, 1, 1, 5, 5, 4};	// and its first move does
static constexpr int CAPTURES[MOST + 1] = {0, 2, 0, 2, 3, 3};	// at most: begin by taking something

static uint64_t mixed(uint64_t x) { x += 0x9e3779b97f4a7c15ull; x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9ull; x = (x ^ x >> 27) * 0x94d049bb133111ebull; return x ^ x >> 31; }

// Every move and every answer, none left out and none looked at less far: what it says is so
class Prover
{
public:
	Prover() : wins(SIZE), losses(SIZE) {}
	// the side to move wins with at most n moves of its own
	bool win(const Position& p, int n)
	{
		const int theirs = p.chief(!p.turn);
		if (n < 1 || p.chief(p.turn) < 0) return false;
		if (p.attacked(theirs, p.turn)) return true;
		if (n == 1)
		{
			std::vector<Move>& all = lists[0];
			p.moves(all);
			for (const Move& m : all) { Position q = p; q.play(m); if (lost(q, 0)) return true; }
			return false;
		}
		const Entry* e = look(wins, p);
		if (e) { if (n >= e->yes) return true; if (n <= e->no) return false; }
		// (fewer moves first: that finds what to look at first with more)
		if (win(p, n - 1)) return true;
		e = look(wins, p);
		const Move before = e ? e->best : Move{};
		std::vector<Next> next;
		for (const Move& m : p.moves())
		{
			Position q = p;
			q.play(m);
			next.push_back({q, m, m == before ? 2 : q.attacked(q.chief(q.turn), p.turn) ? 1 : 0});
		}
		std::stable_sort(next.begin(), next.end(), [](const Next& a, const Next& b) { return a.first > b.first; });
		for (const Next& x : next) if (lost(x.p, n - 1)) { note(wins, p, n, true, x.m); return true; }
		note(wins, p, n, false, before);
		return false;
	}
	// the side to move loses, whatever it does, to at most n more moves of the other side
	bool lost(const Position& p, int n)
	{
		const int mine = p.chief(p.turn), theirs = p.chief(!p.turn);
		if (mine < 0) return true;
		if (theirs < 0 || mine / COLS == camp(!p.turn) || p.attacked(theirs, !!p.turn)) return false;
		if (theirs / COLS == camp(p.turn)) return true;
		if (n < 1) { std::vector<Move>& all = lists[1]; p.moves(all); return all.empty(); }
		const Entry* e = look(losses, p);
		if (e) { if (n >= e->yes) return true; if (n <= e->no) return false; }
		if (n > 1 && lost(p, n - 1)) return true;
		e = look(losses, p);
		const Move before = e ? e->best : Move{};
		std::vector<Next> next;
		for (const Move& m : p.moves())
		{
			Position q = p;
			q.play(m);
			if (!win(q, 1)) next.push_back({q, m, m == before});
		}
		if (n == 1 && !next.empty()) { note(losses, p, n, false, next[0].m); return false; }
		std::stable_sort(next.begin(), next.end(), [](const Next& a, const Next& b) { return a.first > b.first; });
		for (const Next& x : next) if (!win(x.p, n)) { note(losses, p, n, false, x.m); return false; }
		note(losses, p, n, true, before);
		return true;
	}
	int fewest(const Position& p, int most) { for (int n = 1; n <= most; n++) if (win(p, n)) return n; return 0; }

private:
	struct Next { Position p; Move m; int first; };
	struct Entry { Position p{true}; bool known = false; int8_t yes = 99, no = 0; Move best; };	// wins with yes moves; doesn't with no
	static constexpr size_t SIZE = 1 << 17;
	// (the whole position is compared, not its key alone)
	static const Entry* look(const std::vector<Entry>& t, const Position& p) { const Entry& e = t[p.key() & (SIZE - 1)]; return e.known && e.p == p ? &e : nullptr; }
	static void note(std::vector<Entry>& t, const Position& p, int n, bool yes, const Move& best)
	{
		Entry& e = t[p.key() & (SIZE - 1)];
		if (!e.known || !(e.p == p)) { e = Entry{}; e.p = p; e.known = true; }
		if (yes) e.yes = (int8_t)std::min<int>(e.yes, n); else e.no = (int8_t)std::max<int>(e.no, n);
		e.best = best;
	}
	std::vector<Entry> wins, losses;
	std::vector<Move> lists[2];
};

struct Found
{
	Position p;
	int n = 0, game = 0;
	Move first;
	std::vector<Move> line;
	int mover = 0;	// the Kind; + KINDS: out of the basket
	bool takes = false, camp = false;	// the first move takes something; it ends in the camp
	bool peel = false, peelFirst = false;	// the solver needs one somewhere, with the first move
	int hard = 0;
	bool attacks = false;	// the first move threatens the chief: what anybody tries first
};

// as side 0 sees it, and its mirror image
static Position turned(const Position& p)
{
	if (!p.turn) return p;
	Position q = p;
	q.lain = 0;
	for (int i = 0; i < CELLS; i++)
	{
		const int8_t c = p.at[CELLS - 1 - i];
		q.at[i] = c == Position::EMPTY ? c : Position::piece(Position::kind(c), !Position::side(c));
		if (p.peelAt(CELLS - 1 - i)) q.lain |= (uint16_t)(1 << i);
	}
	for (int h = 0; h < HELD; h++) { q.held[0][h] = p.held[1][h]; q.held[1][h] = p.held[0][h]; }
	q.peels[0] = p.peels[1];
	q.peels[1] = p.peels[0];
	q.turn = 0;
	return q;
}
static Position mirrored(const Position& p)
{
	Position q = p;
	q.lain = 0;
	for (int i = 0; i < CELLS; i++)
	{
		const int j = i / COLS * COLS + COLS - 1 - i % COLS;
		q.at[i] = p.at[j];
		if (p.peelAt(j)) q.lain |= (uint16_t)(1 << i);
	}
	return q;
}
// in how many things two (turned) positions differ
static int apart(const Position& a, const Position& b)
{
	int n = 0;
	for (int i = 0; i < CELLS; i++) n += (a.at[i] != b.at[i]) + (a.peelAt(i) != b.peelAt(i));
	for (int s = 0; s < 2; s++) { n += a.peels[s] != b.peels[s]; for (int h = 0; h < HELD; h++) n += std::abs(a.held[s][h] - b.held[s][h]); }
	return n;
}
static int apartAnyWay(const Position& a, const Position& b) { const Position x = turned(a), y = turned(b); return std::min(apart(x, y), apart(mirrored(x), y)); }

// The solver's own moves in the line, the same for a position turned or mirrored
static std::string way(const Found& f)
{
	std::string best;
	for (int mirror = 0; mirror < 2; mirror++)
	{
		auto cell = [&](int c) { if (c >= CELLS) return c; if (f.p.turn) c = CELLS - 1 - c; return mirror ? c / COLS * COLS + COLS - 1 - c % COLS : c; };
		std::string s;
		for (size_t i = 0; i < f.line.size(); i += 2) s += moveText({(int8_t)cell(f.line[i].from), (int8_t)cell(f.line[i].to), f.line[i].peel}) + " ";
		if (!mirror || s < best) best = s;
	}
	return best;
}

// The first moves that win with at most n
static std::vector<Move> keys(Prover& v, const Position& p, int n)
{
	std::vector<Move> k;
	for (const Move& m : p.moves()) { Position q = p; if (q.play(m) == Chief || v.lost(q, n - 1)) k.push_back(m); }
	return k;
}

// How it goes when the other side holds out as long as it can. The solver leaves a peel or slips only when nothing else
// wins as fast
static void follow(Prover& v, Found& f)
{
	Position p = f.p;
	for (int n = f.n; n > 0;)
	{
		Move best;
		int low = 99;
		for (const Move& m : keys(v, p, n))
		{
			const int k = m.peel * 2 + !p.trace(m).slips.empty() * 2;
			if (k < low) { low = k; best = m; }
		}
		if (!best) break;
		const Trace t = p.trace(best);
		const bool needs = best.peel || !t.slips.empty();
		if (f.line.empty())
		{
			f.first = best;
			f.mover = best.drop() ? best.kind() + KINDS : Position::kind(p.at[best.from]);
			f.takes = t.taken >= 0;
			f.peelFirst = needs;
			Position q = p;
			q.play(best);
			f.attacks = t.taken != Chief && q.attacked(q.chief(q.turn), p.turn);
		}
		f.peel |= needs;
		f.line.push_back(best);
		p.play(best);
		f.camp = t.taken != Chief && p.chief(!p.turn) / COLS == camp(p.turn);
		if (t.taken == Chief || f.camp) break;
		// the answer that lasts the longest
		Move answer;
		int longest = 0;
		for (const Move& m : p.moves())
		{
			Position q = p;
			q.play(m);
			const int k = v.fewest(q, n - 1) * 2 - m.peel;
			if (k > longest) { longest = k; answer = m; }
		}
		if (!answer) break;
		f.line.push_back(answer);
		p.play(answer);
		n = (longest + 1) / 2;
	}
}

// more: harder. What looks as good at first sight, what fails to one answer alone, and how many answers last to the end
static int hardness(Brain& b, Prover& v, const Found& f)
{
	int tempting = 0, nearly = 0, lasting = 0;
	int own = -WIN;
	b.forget();
	const auto w = b.weigh(f.p, {}, 2);
	for (auto& x : w) if (x.move == f.first) own = x.score;
	for (auto& x : w)
	{
		if (x.move == f.first || (x.move.from == f.first.from && x.move.to == f.first.to)) continue;
		if (x.score >= own && !x.move.peel) tempting++;
		if (f.n < 2 || x.move.peel) continue;
		Position q = f.p;
		q.play(x.move);
		int saves = 0;
		for (const Move& m : q.moves()) { Position r = q; if (r.play(m) == Chief) { saves = 9; break; } if (!v.win(r, f.n - 1) && ++saves > 1) break; }
		nearly += saves == 1;
	}
	Position q = f.p;
	q.play(f.first);
	if (f.n > 1) for (const Move& m : q.moves()) { Position r = q; r.play(m); lasting += !m.peel && !v.win(r, f.n - 2); }
	return std::min(tempting, 12) * 2 + nearly * 3 + std::min(lasting, 12) + (f.takes ? 0 : 3) + (f.attacks ? 0 : 8) + (f.first.peel ? 4 : 0) + (f.mover >= KINDS ? 2 : 0);
}

// what the Brain says of it: exactly n with that first move alone
static bool agrees(Brain& b, const Position& p, int n, const Move& first)
{
	b.forget();
	const auto w = b.weigh(p, {}, 2 * n + 2);
	for (auto& x : w) { const int k = movesToWin(x.score); if (x.move == first ? k != n : k && k <= n) return false; }
	return !w.empty();
}

// (at first sight, to spare the prover work: does more than one first move win?)
static bool several(Brain& b, const Position& p, int n)
{
	const auto w = b.weigh(p, {}, 2 * n);
	return w.size() > 1 && movesToWin(w[1].score) && movesToWin(w[1].score) <= n;
}

static void playOne(int game, Brain& quick, Brain& deep, Prover& v, std::vector<Found>& out)
{
	uint64_t dice = mixed(game * 7919ull + 12);
	auto roll = [&](int n) { dice = mixed(dice); return (int)((dice >> 20) % (uint64_t)n); };
	Position p(true);
	// (said here, not taken from the rules: a change there leaves the puzzles as they are)
	static constexpr int8_t HANDS[6][2] = {{1, 1}, {1, 1}, {0, 1}, {1, 0}, {2, 1}, {1, 2}};
	const int8_t* hand = HANDS[roll(6)];
	p.peels[0] = hand[0];
	p.peels[1] = hand[1];
	const int opening = 2 + roll(8), depth[2] = {1 + roll(3), 1 + roll(3)}, heat[2] = {30 + roll(120), 30 + roll(120)};
	quick.forget();
	std::vector<uint64_t> seen{p.key()};
	for (int ply = 0; ply < 70 && p.end() == End::None; ply++)
	{
		if (ply >= 4)
		{
			const int n = movesToWin(deep.think(p, {}, {2 * MOST, 0}).score);
			if (n >= 1 && n <= MOST && !several(deep, p, n) && v.win(p, n) && !v.win(p, n - 1))
			{
				const auto k = keys(v, p, n);
				if (k.size() == 1)
				{
					Found f;
					f.p = p;
					f.n = n;
					f.game = game;
					follow(v, f);
					f.hard = hardness(quick, v, f);
					out.push_back(f);
				}
			}
		}
		const auto all = p.moves();
		Move m = all[roll((int)all.size())];
		if (ply < opening)
		{
			// any move that doesn't lose the chief at once
			for (int k = 0; k < 50; k++) { Position q = p; q.play(m); if (q.chief(q.turn) >= 0 && !q.attacked(q.chief(p.turn), q.turn)) break; m = all[roll((int)all.size())]; }
		}
		else
		{
			const auto w = quick.weigh(p, seen, depth[p.turn]);
			std::vector<double> q;
			double sum = 0;
			for (auto& x : w) { q.push_back(std::exp((std::max(x.score, -4000) - std::min(w[0].score, 4000)) / (double)heat[p.turn])); sum += q.back(); }
			double at = roll(1 << 24) / (double)(1 << 24) * sum;
			for (size_t i = 0; i < w.size(); i++) if ((at -= q[i]) < 0) { m = w[i].move; break; }
		}
		p.play(m);
		if (std::count(seen.begin(), seen.end(), p.key()) > 1) break;
		seen.push_back(p.key());
	}
}

static const char* const MOVERS[KINDS * 2] = {"chief", "pineapple", "coconut", "green", "honey", "", "pineapple put", "coconut put", "green put", ""};

static std::string lineText(const std::vector<Move>& l) { std::string s; for (const Move& m : l) s += (s.empty() ? "" : " ") + moveText(m); return s; }

static void summary(const std::vector<Found>& all)
{
	int n[MOST + 1] = {}, attacks = 0, peel = 0, first = 0, camps = 0, takes = 0, side[2] = {}, mover[KINDS * 2] = {};
	for (auto& f : all) { n[f.n]++; peel += f.peel; first += f.peelFirst; camps += f.camp; takes += f.takes && f.n > 1; attacks += f.attacks; side[f.p.turn]++; mover[f.mover]++; }
	printf("%d puzzles: %d/%d/%d/%d/%d of 1/2/3/4/5 moves; peel in the line %d, with the first move %d; end: chief taken %d, camp %d; begin by taking (2 and up) %d, by threatening the chief %d; side 0 %d, side 1 %d\nfirst mover:", (int)all.size(), n[1], n[2], n[3], n[4], n[5], peel, first, (int)all.size() - camps, camps, takes, attacks, side[0], side[1]);
	for (int i = 0; i < KINDS * 2; i++) if (mover[i]) printf(" %s %d", MOVERS[i], mover[i]);
	printf("\n");
}

// The pool: a line for each, what's in Found and then the position
static int find(const char* file, int games)
{
	std::vector<std::vector<Found>> by(games);
	std::vector<std::thread> ts;
	std::atomic<int> next{0};
	for (int k = 0; k < THREADS; k++) ts.emplace_back([&] {
		Brain quick(12), deep(16);
		Prover v;
		for (int i; (i = next++) < games;) { deep.forget(); playOne(i + 1, quick, deep, v, by[i]); }
	});
	for (auto& t : ts) t.join();
	std::ofstream out(file, std::ios::binary);
	int n = 0;
	for (auto& g : by) for (auto& f : g)
	{
		n++;
		out << f.n << ' ' << f.game << ' ' << f.mover << ' ' << f.takes << f.camp << f.peel << f.peelFirst << f.attacks << ' ' << f.hard << ' ' << f.line.size();
		for (const Move& m : f.line) out << ' ' << (int)m.from << ' ' << (int)m.to << ' ' << m.peel;
		out << ' ' << f.p.text() << '\n';
	}
	printf("%d found in %d games\n", n, games);
	return out.good() ? 0 : 1;
}

static int choose(const char* from, const char* file)
{
	std::vector<Found> pool[MOST + 1], chosen;
	std::ifstream in(from);
	for (std::string l; std::getline(in, l);)
	{
		std::istringstream s(l);
		Found f;
		std::string flags, text;
		size_t moves = 0;
		s >> f.n >> f.game >> f.mover >> flags >> f.hard >> moves;
		for (size_t i = 0; i < moves; i++) { int a = 0, b = 0, c = 0; s >> a >> b >> c; f.line.push_back({(int8_t)a, (int8_t)b, c == 1}); }
		std::getline(s >> std::ws, text);
		if (!s || f.n < 1 || f.n > MOST || flags.size() != 5 || f.line.empty() || !Position::read(text, f.p)) { printf("can't be read: %s\n", l.c_str()); return 1; }
		f.first = f.line[0];
		f.takes = flags[0] == '1', f.camp = flags[1] == '1', f.peel = flags[2] == '1', f.peelFirst = flags[3] == '1', f.attacks = flags[4] == '1';
		pool[f.n].push_back(f);
	}
	Brain brain(18);
	int mover[KINDS * 2] = {}, camps = 0, odd = 0;
	for (int n = MOST; n >= 1; n--)
	{
		int peel = 0, first = 0, takes = 0, pf = 0;
		for (auto& f : pool[n]) { peel += f.peel; first += f.peelFirst; }
		printf("%d moves: %d found, %d with a peel in the line, %d with the first move\n", n, (int)pool[n].size(), peel, first);
		peel = 0;
		std::vector<char> gone(pool[n].size());
		for (int got = 0; got < WANTED[n];)
		{
			const int left = WANTED[n] - got;
			int best = -1;
			double top = -1e9;
			for (size_t i = 0; i < pool[n].size(); i++)
			{
				const Found& f = pool[n][i];
				if (gone[i] || (f.takes && takes >= CAPTURES[n])) continue;
				if (PEELED_FIRST[n] - pf >= left && !f.peelFirst) continue;
				if (PEELED[n] - peel >= left && !f.peel) continue;
				// (the ones chosen so far: as unlike them as can be)
				const double all = chosen.size() + 1.0;
				double s = std::min(f.hard, 70) / 14.0 - mover[f.mover] / all * 5 - (f.camp ? camps : all - 1 - camps) / all * 2;
				s += (f.peelFirst && pf < PEELED_FIRST[n]) * 1.0 + (f.peel && peel < PEELED[n]) * 0.6 + (n > 1 && f.takes) * (takes * 2 < CAPTURES[n] ? 0.5 : -0.5);
				if (s <= top) continue;
				bool like = false;
				for (auto& c : chosen) if (c.game == f.game || apartAnyWay(c.p, f.p) < 6 || (n > 1 && way(c) == way(f))) { like = true; break; }
				if (like) { gone[i] = 1; continue; }
				top = s;
				best = (int)i;
			}
			if (best < 0) { printf("%d moves: only %d\n", n, got); break; }
			gone[best] = 1;
			const Found& f = pool[n][best];
			if (!agrees(brain, f.p, n, f.first)) { odd++; printf("the Brain sees this one another way: %d %s (%s)\n", n, f.p.text().c_str(), lineText(f.line).c_str()); continue; }
			chosen.push_back(f);
			got++;
			mover[f.mover]++;
			camps += f.camp;
			takes += f.takes;
			peel += f.peel;
			pf += f.peelFirst;
		}
	}
	std::stable_sort(chosen.begin(), chosen.end(), [](const Found& a, const Found& b) { return a.n != b.n ? a.n < b.n : a.hard < b.hard; });
	std::ofstream out(file, std::ios::binary);
	out << "# Banana Twelve's puzzles: whoever moves wins by force, with so many moves of their own, and only one first move does it.\n"
		"# One to a line, from easy to hard: <moves> <Position::text()>\n"
		"# tools/make-puzzles.cpp made this file, and proves it too (make-puzzles verify <file>). Don't edit it by hand.\n";
	for (auto& f : chosen) out << f.n << ' ' << f.p.text() << '\n';
	out.close();
	printf("%d that the Brain sees another way were left out\n", odd);
	summary(chosen);
	return out.good() && chosen.size() == 60 ? 0 : 1;
}

static int verify(const std::string& file)
{
	std::ifstream in(file);
	Prover v;
	Brain b(18);
	std::vector<Found> all;
	int bad = 0, at = 0;
	for (std::string l; std::getline(in, l);)
	{
		at++;
		if (l.empty() || l[0] == '#') continue;
		Found f;
		f.n = atoi(l.c_str());
		const size_t gap = l.find(' ');
		auto wrong = [&](const std::string& why) { bad++; printf("line %d: WRONG, %s: %s\n", at, why.c_str(), l.c_str()); };
		if (gap == l.npos || f.n < 1 || f.n > MOST || !Position::read(l.substr(gap + 1), f.p) || f.p.text() != l.substr(gap + 1)) { wrong("can't be read"); continue; }
		if (f.p.end() != End::None) { wrong("it's over already"); continue; }
		if (!v.win(f.p, f.n)) { wrong("no win in so many"); continue; }
		if (v.win(f.p, f.n - 1)) { wrong("it goes faster"); continue; }
		const auto k = keys(v, f.p, f.n);
		if (k.size() != 1) { wrong(std::to_string(k.size()) + " first moves win"); continue; }
		follow(v, f);
		f.hard = hardness(b, v, f);
		if (!agrees(b, f.p, f.n, f.first)) wrong("the Brain sees it another way");
		for (auto& o : all) if (!apartAnyWay(o.p, f.p)) wrong("twice");
		if (!all.empty() && (all.back().n > f.n)) wrong("out of order");
		all.push_back(f);
		printf("%2d. %d  %-52s %-34s %-13s %s%s%s hard %d\n", (int)all.size(), f.n, f.p.text().c_str(), lineText(f.line).c_str(), MOVERS[f.mover], f.camp ? "camp " : "chief", f.peelFirst ? " PEEL" : f.peel ? " peel" : "", f.takes ? " takes" : f.attacks ? " attacks" : "", f.hard);
	}
	summary(all);
	// (the app reads them from a folder, always by the same name)
	const size_t cut = file.find_last_of('/');
	if (file.substr(cut == file.npos ? 0 : cut + 1) != "puzzles.txt") printf("(not called puzzles.txt: not read the app's way)\n");
	else if (!loadPuzzles(cut == file.npos ? "." : file.substr(0, cut)) || puzzles().size() != all.size()) { bad++; printf("WRONG: the app reads %d\n", (int)puzzles().size()); }
	printf(bad || all.empty() ? "%d wrong\n" : "all proved: readable, exactly so many moves, one first move\n", bad);
	return bad || all.empty();
}

int main(int argc, char** argv)
{
	if (argc == 3 && !strcmp(argv[1], "verify")) return verify(argv[2]);
	if (argc >= 3 && !strcmp(argv[1], "find")) return find(argv[2], argc > 3 ? atoi(argv[3]) : GAMES);
	if (argc == 4 && !strcmp(argv[1], "choose")) return choose(argv[2], argv[3]);
	printf("make-puzzles find <pool> [games]\nmake-puzzles choose <pool> <file>\nmake-puzzles verify <file>\n");
	return 2;
}
