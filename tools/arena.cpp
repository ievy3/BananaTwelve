// The computer against itself, to see what the rules are like: arena games <n> <depth> [peel 0/1], arena same <n> <level>
// (one level against itself from the real start), arena levels <n>, arena deep <ms>
#include "ai/brain.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <thread>
#include <mutex>
using namespace app;
struct Tally { int n = 0, first = 0, second = 0, drawn = 0, caught = 0, camp = 0, other = 0; long plies = 0, laid = 0, slips = 0, slipTakes = 0, drops = 0, honey = 0, peelGames = 0; };
static uint64_t mixed(uint64_t x) { x += 0x9e3779b97f4a7c15ull; x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9ull; x = (x ^ x >> 27) * 0x94d049bb133111ebull; return x ^ x >> 31; }
template<class F> static int game(bool peel, int opening, uint64_t seed, F choose, Tally& t)
{
	Position p(peel);
	if (peel) if (const char* e = getenv("PEELS")) { p.peels[0] = (int8_t)(e[0] - '0'); p.peels[1] = (int8_t)(e[1] - '0'); }
	if (peel) if (const char* e = getenv("LAIN")) p.lain = (uint16_t)strtol(e, nullptr, 16);	// (peels on the board: bit 0 is a1, bit 11 c4)
	std::vector<uint64_t> seen{p.key()};
	std::map<uint64_t, int> times{{p.key(), 1}};
	bool laid = false;
	int won = -1, ply = 0;
	for (; ply < 300; ply++)
	{
		if (p.end() != End::None) { won = p.winner(); (p.end() == End::Caught ? t.caught : p.end() == End::Camp ? t.camp : t.other)++; break; }
		Move m;
		auto all = p.moves();
		if (ply < opening)
		{
			// any move that doesn't lose the chief at once
			for (int k = 0; k < 50; k++) { m = all[mixed(seed * 1000 + ply * 50 + k) % all.size()]; Position q = p; q.play(m); if (q.chief(!p.turn) >= 0 && !q.attacked(q.chief(p.turn), !p.turn)) break; }
		}
		else m = choose(p, seen, mixed(seed * 7919 + ply));
		const Trace tr = p.trace(m);
		if (m.peel) { t.laid++; laid = true; }
		if (!tr.slips.empty()) { t.slips++; if (tr.taken >= 0) t.slipTakes++; }
		t.drops += m.drop(); t.honey += tr.ripened;
		p.play(m);
		seen.push_back(p.key());
		if (++times[p.key()] == 3) break;
	}
	t.n++; t.plies += ply; t.peelGames += laid;
	if (won == 0) t.first++; else if (won == 1) t.second++; else t.drawn++;
	return won;
}
static void show(const char* name, const Tally& t)
{
	printf("%-26s n %4d  first %4.1f%% second %4.1f%% drawn %4.1f%%  plies %5.1f  caught %4.1f%% camp %4.1f%%  a game: peels %.2f slips %.2f (takes %.2f) drops %.1f honey %.2f  games with a peel %4.1f%%\n", name, t.n,
		100. * t.first / t.n, 100. * t.second / t.n, 100. * t.drawn / t.n, (double)t.plies / t.n, 100. * t.caught / t.n, 100. * t.camp / t.n, (double)t.laid / t.n, (double)t.slips / t.n, (double)t.slipTakes / t.n, (double)t.drops / t.n, (double)t.honey / t.n, 100. * t.peelGames / t.n);
	fflush(stdout);
}
static void add(Tally& a, const Tally& b) { int* x = &a.n; const int* y = &b.n; for (int i = 0; i < 7; i++) x[i] += y[i]; long* u = &a.plies; const long* v = &b.plies; for (int i = 0; i < 7; i++) u[i] += v[i]; }
int main(int argc, char** argv)
{
	const std::string what = argc > 1 ? argv[1] : "";
	const int N = argc > 2 ? atoi(argv[2]) : 100, threads = getenv("THREADS") ? atoi(getenv("THREADS")) : 10;
	if (what == "games")
	{
		const int depth = argc > 3 ? atoi(argv[3]) : 6;
		for (int peel = argc > 4 ? atoi(argv[4]) : 0; peel <= (argc > 4 ? atoi(argv[4]) : 1); peel++)
		{
			Tally all; std::mutex m; std::vector<std::thread> ts;
			for (int k = 0; k < threads; k++) ts.emplace_back([&, k] {
				Brain b; Tally t;
				for (int i = k; i < N; i += threads) { b.forget(); game(peel, getenv("OPENING") ? atoi(getenv("OPENING")) : 4, i + 1, [&](const Position& p, const std::vector<uint64_t>& s, uint64_t) { return b.think(p, s, {depth, 0}).move; }, t); }
				std::lock_guard<std::mutex> g(m); add(all, t); });
			for (auto& t : ts) t.join();
			char n[64]; snprintf(n, sizeof n, "peel %d depth %d", peel, depth); show(n, all);
		}
	}
	else if (what == "same")
	{
		const int level = argc > 3 ? atoi(argv[3]) : 4, from = getenv("FROM") ? atoi(getenv("FROM")) : 0;	// (FROM: other games than those before)
		Tally all; std::mutex m; std::vector<std::thread> ts;
		for (int k = 0; k < threads; k++) ts.emplace_back([&, k] {
			Brain b; Tally t;
			for (int i = k; i < N; i += threads) game(!getenv("PLAIN"), 0, from + i + 1, [&](const Position& p, const std::vector<uint64_t>& s, uint64_t d) { return playAs(b, level, p, s, d); }, t);
			std::lock_guard<std::mutex> g(m); add(all, t); });
		for (auto& t : ts) t.join();
		char n[64]; snprintf(n, sizeof n, "level %d with itself", level); show(n, all);
	}
	else if (what == "levels")
	{
		for (int a = argc > 3 ? atoi(argv[3]) : 1; a < (argc > 3 ? atoi(argv[3]) + 1 : LEVELS); a++)
		{
			Tally all; int wins = 0, losses = 0; std::mutex m; std::vector<std::thread> ts;
			for (int k = 0; k < threads; k++) ts.emplace_back([&, k] {
				Brain b; Tally t; int w = 0, l = 0;
				for (int i = k; i < N; i += threads)
				{
					const int strong = i & 1;	// its side
					const int won = game(true, 1, i + 1, [&](const Position& p, const std::vector<uint64_t>& s, uint64_t d) { const int level = p.turn == strong ? a + 1 : a; return level == LEVELS ? b.think(p, s, {9, 300}).move : playAs(b, level, p, s, d); }, t);
					if (won == strong) w++; else if (won >= 0) l++;
				}
				std::lock_guard<std::mutex> g(m); add(all, t); wins += w; losses += l; });
			for (auto& t : ts) t.join();
			printf("level %d against %d: won %.1f%%, lost %.1f%%  ", a + 1, a, 100. * wins / N, 100. * losses / N); show("", all);
		}
	}
	else if (what == "deep")
	{
		for (int peel = 0; peel < 2; peel++)
		{
			Brain b(24); Position p(peel != 0);
			const Thought t = b.think(p, {}, {40, N});
			printf("start, peel %d: depth %d score %d nodes %llu:", peel, t.depth, t.score, (unsigned long long)b.nodes);
			for (auto& m : t.line) printf(" %s", moveText(m).c_str());
			printf("\n");
		}
	}
}
