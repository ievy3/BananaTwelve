#include "ai/brain.h"
#include "clock.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace app
{
	float chance(int s) { return s > SURE ? 1 : s < -SURE ? 0 : 1 / (1 + std::exp(-s / 220.f)); }

	static constexpr int WORTH[KINDS] = {0, 300, 280, 100, 340}, INHAND[HELD] = {330, 300, 110};
	static constexpr int PEEL = 45, LYING = 0;

	// for side 0
	static int judge(const Position& p)
	{
		int s = 0;
		for (int i = 0; i < CELLS; i++)
		{
			const int8_t c = p.at[i];
			if (c == Position::EMPTY) continue;
			const int side = Position::side(c), r = side ? ROWS - 1 - i / COLS : i / COLS;
			int v = WORTH[Position::kind(c)];
			if (Position::kind(c) == Chief) v = r * 22;
			else if (Position::kind(c) == Green) v += r * 12;
			if (i % COLS == 1) v += 8;
			s += side ? -v : v;
		}
		for (int h = 0; h < HELD; h++) s += INHAND[h] * (p.held[0][h] - p.held[1][h]);
		return s + PEEL * (p.peels[0] - p.peels[1]);
	}

	Brain::Brain(int bits) : table((size_t)1 << bits) { forget(); }
	void Brain::forget() { std::fill(table.begin(), table.end(), Entry{}); memset(history, 0, sizeof history); }

	void Brain::order(const Position& p, std::vector<Move>& m, const Move& first, int ply)
	{
		int keys[160];
		const int n = std::min<int>((int)m.size(), 160);
		for (int i = 0; i < n; i++)
		{
			const Move& x = m[i];
			int k = history[p.turn][(int)x.from][(int)x.to];
			if (x == first) k = 1 << 30;
			else if (!x.drop() && p.at[x.to] != Position::EMPTY) k = (1 << 28) + WORTH[Position::kind(p.at[x.to])] * 8 - WORTH[Position::kind(p.at[x.from])] - x.peel;
			else if (x == killers[ply][0]) k = 1 << 27;
			else if (x == killers[ply][1]) k = (1 << 27) - 1;
			else if (!x.drop() && p.peelAt(x.to)) k += 1 << 26;
			if (x.peel) k -= k >> 2;
			keys[i] = k;
		}
		// (short lists: by hand, both together)
		for (int i = 1; i < n; i++)
		{
			const Move x = m[i];
			const int k = keys[i];
			int j = i;
			for (; j > 0 && keys[j - 1] < k; j--) { m[j] = m[j - 1]; keys[j] = keys[j - 1]; }
			m[j] = x;
			keys[j] = k;
		}
	}

	int Brain::search(const Position& p, int depth, int alpha, int beta, int ply)
	{
		if ((++nodes & 1023) == 0 && ((stop && *stop) || (until && bootMs() >= until))) out = true;
		if (out) return 0;
		const int mine = p.chief(p.turn);
		if (mine < 0) return -(WIN - ply);
		if (mine / COLS == camp(!p.turn)) return WIN - ply;
		const uint64_t key = p.key();
		for (size_t i = path.size(); i-- > 0;) if (path[i] == key) return 0;
		// the other chief can be had: nothing is better
		const int theirs = p.chief(!p.turn);
		if (p.attacked(theirs, p.turn)) return WIN - ply - 1;
		if (ply >= DEEPEST) return p.turn ? -judge(p) : judge(p);
		// one that stands in this side's camp and can't be taken has won with the next move, whatever's done here; and one
		// that's in danger is looked at a little further
		if (theirs / COLS == camp(p.turn)) return -(WIN - ply - 1);
		const bool danger = p.attacked(mine, !p.turn);
		if (danger && ply < 24) depth++;
		if (depth <= 0) return p.turn ? -judge(p) : judge(p);

		Entry& e = table[key & (table.size() - 1)];
		Move first;
		if (e.key == key)
		{
			first = {e.from, e.to, e.peel};
			if (e.depth >= depth)
			{
				const int s = e.score > SURE ? e.score - ply : e.score < -SURE ? e.score + ply : e.score;
				if (e.bound == 0 || (e.bound > 0 && s >= beta) || (e.bound < 0 && s <= alpha)) return s;
			}
		}
		auto& list = lists[ply];
		p.moves(list);
		if (list.empty()) return -(WIN - ply);
		order(p, list, first, ply);
		path.push_back(key);
		int best = -WIN * 2, low = alpha, n = 0;
		Move top;
		for (size_t i = 0; i < list.size(); i++)
		{
			const Move m = list[i];
			Position q = p;
			const bool took = q.play(m) >= 0;
			int s;
			// (a move that looks late is looked at less far first, and again if it's better than thought)
			const int less = depth >= 3 && n >= 4 && !took && !danger ? 1 + (n >= 12) + (m.peel && n >= 8) : 0;
			if (n == 0) s = -search(q, depth - 1, -beta, -low, ply + 1);
			else
			{
				s = -search(q, depth - 1 - less, -low - 1, -low, ply + 1);
				if (s > low && (less || s < beta)) s = -search(q, depth - 1, -beta, -low, ply + 1);
			}
			if (out) break;
			n++;
			if (s > best) { best = s; top = m; }
			if (s > low) low = s;
			if (low >= beta)
			{
				if (!took)
				{
					if (killers[ply][0] != m) { killers[ply][1] = killers[ply][0]; killers[ply][0] = m; }
					int& h = history[p.turn][(int)m.from][(int)m.to];
					h = std::min(h + depth * depth, 1 << 20);
				}
				break;
			}
		}
		path.pop_back();
		if (out) return 0;
		e = {key, (int16_t)(best > SURE ? best + ply : best < -SURE ? best - ply : best), (int8_t)depth, (int8_t)(best >= beta ? 1 : best <= alpha ? -1 : 0), top.from, top.to, top.peel, 0};
		return best;
	}

	Thought Brain::think(const Position& p, const std::vector<uint64_t>& seen, const Limits& l, const std::atomic<bool>* st)
	{
		stop = st;
		out = false;
		until = l.ms ? bootMs() + l.ms : 0;
		Thought t;
		auto all = p.moves();
		if (p.end() != End::None || all.empty()) return t;
		t.move = all[0];
		for (auto& k : killers) k[0] = k[1] = {};
		for (auto& s : history) for (auto& f : s) for (int& h : f) h /= 8;
		path = seen;
		if (path.empty() || path.back() != p.key()) path.push_back(p.key());
		for (int d = 1; d <= l.depth; d++)
		{
			order(p, all, t.move, 0);
			int low = -WIN * 2, n = 0;
			Move top = all[0];
			for (const Move& m : all)
			{
				Position q = p;
				q.play(m);
				int s;
				if (!n) s = -search(q, d - 1, -WIN * 2, WIN * 2, 1);
				else
				{
					s = -search(q, d - 1, -low - 1, -low, 1);
					if (s > low) s = -search(q, d - 1, -WIN * 2, -low, 1);
				}
				if (out) break;
				n++;
				if (s > low) { low = s; top = m; }
			}
			// (what was looked at first is the best so far: a round that isn't whole is still of use)
			if (n) { t.move = top; t.score = low; }
			if (out) break;
			t.depth = d;
			if (std::abs(low) > SURE && WIN - std::abs(low) <= d) break;
		}
		// what's to be expected, out of the table
		Position q = p;
		Move m = t.move;
		for (int i = 0; i < 12 && m && q.end() == End::None && q.legal(m); i++)
		{
			t.line.push_back(m);
			q.play(m);
			const Entry& e = table[q.key() & (table.size() - 1)];
			m = e.key == q.key() ? Move{e.from, e.to, e.peel} : Move{};
		}
		return t;
	}

	std::vector<Brain::Worth> Brain::weigh(const Position& p, const std::vector<uint64_t>& seen, int depth, const std::atomic<bool>* st)
	{
		stop = st;
		out = false;
		until = 0;
		for (auto& k : killers) k[0] = k[1] = {};
		path = seen;
		if (path.empty() || path.back() != p.key()) path.push_back(p.key());
		std::vector<Worth> w;
		for (const Move& m : p.moves())
		{
			Position q = p;
			q.play(m);
			int s = 0;
			for (int d = std::max(1, depth - 2); d <= depth; d++) s = -search(q, d - 1, -WIN * 2, WIN * 2, 1);
			if (out) break;
			w.push_back({m, s});
		}
		std::stable_sort(w.begin(), w.end(), [](const Worth& a, const Worth& b) { return a.score > b.score; });
		return w;
	}

	Move playAs(Brain& b, int level, const Position& p, const std::vector<uint64_t>& seen, uint64_t dice, const std::atomic<bool>* stop)
	{
		// how far it looks, how much it errs (in hundredths of a green banana), how often it doesn't look at all (of 100)
		static constexpr struct { int depth, heat, absent; } HOW[LEVELS] = {{1, 170, 22}, {2, 90, 8}, {4, 38, 0}, {6, 12, 0}, {40, 0, 0}};
		const auto& h = HOW[std::clamp(level, 1, LEVELS) - 1];
		if (!h.heat) return b.think(p, seen, {h.depth, 1200}, stop).move;
		auto roll = [&dice] { dice += 0x9e3779b97f4a7c15ull; uint64_t x = dice; x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9ull; x = (x ^ x >> 27) * 0x94d049bb133111ebull; return (x ^ x >> 31) >> 11; };
		const auto w = b.weigh(p, seen, h.depth, stop);
		if (w.empty()) return p.moves().empty() ? Move{} : p.moves()[0];
		if ((int)(roll() % 100) < h.absent)
		{
			// (even then it doesn't leave a chief that can be had)
			if (w[0].score >= WIN - 1) return w[0].move;
			return w[roll() % w.size()].move;
		}
		// the worse a move, the less often: a small mistake now and then, a big one hardly ever
		double sum = 0;
		std::vector<double> q;
		for (auto& x : w) { q.push_back(std::exp((std::max(x.score, -4000) - std::min(w[0].score, 4000)) / (double)h.heat)); sum += q.back(); }
		double at = roll() / 9007199254740992.0 * sum;
		for (size_t i = 0; i < w.size(); i++) if ((at -= q[i]) < 0) return w[i].move;
		return w[0].move;
	}

	void Thinker::ask(std::function<void(Brain&, const std::atomic<bool>&)> work, std::function<void()> f)
	{
		cancel();
		if (!brain) brain = std::make_shared<Brain>();
		job = std::make_shared<Job>();
		then = std::move(f);
		thread = std::thread([j = job, b = brain, work = std::move(work)] { work(*b, j->stop); j->done = true; });
	}

	bool Thinker::poll()
	{
		if (!job || !job->done) return false;
		thread.join();
		job.reset();
		const auto f = std::move(then);
		then = nullptr;
		if (f) f();
		return true;
	}

	void Thinker::cancel()
	{
		if (!job) return;
		job->stop = true;
		thread.join();
		job.reset();
		then = nullptr;
	}
}
