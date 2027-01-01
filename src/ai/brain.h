#pragma once
#include "game/rules.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace app
{
	constexpr int WIN = 30000;	// less the half-moves it takes
	constexpr int SURE = WIN - 1000;	// beyond it: somebody wins by force

	struct Limits { int depth = 8, ms = 0; };	// ms 0: as long as it takes
	struct Thought
	{
		Move move;	// {} when there's nothing to move
		int score = 0;	// for the side to move, in hundredths of a green banana
		int depth = 0;
		std::vector<Move> line;	// what it expects, its own move first
	};
	// how likely the side that score is for is to win: 0..1
	float chance(int score);

	// Looks ahead: alpha-beta with a table of what it has seen. One for each thread.
	class Brain
	{
	public:
		explicit Brain(int bits = 18);	// the table's size: 2^bits positions, 16 bytes each
		// seen: the keys of the positions the game has had (one that comes again counts as drawn)
		Thought think(const Position& p, const std::vector<uint64_t>& seen, const Limits& l, const std::atomic<bool>* stop = nullptr);
		// every move with what it's worth, looked at depth far: for the levels that err, and for what a move has cost
		struct Worth { Move move; int score; };
		std::vector<Worth> weigh(const Position& p, const std::vector<uint64_t>& seen, int depth, const std::atomic<bool>* stop = nullptr);
		void forget();
		uint64_t nodes = 0;

	private:
		struct Entry { uint64_t key = 0; int16_t score = 0; int8_t depth = -1, bound = 0; int8_t from = -1, to = -1; bool peel = false; int8_t pad = 0; };
		int search(const Position& p, int depth, int alpha, int beta, int ply);
		void order(const Position& p, std::vector<Move>& m, const Move& first, int ply);
		std::vector<Entry> table;
		static constexpr int DEEPEST = 64;
		std::vector<Move> lists[DEEPEST + 2];
		Move killers[DEEPEST + 2][2];
		int history[2][CELLS + KINDS][CELLS];
		std::vector<uint64_t> path;
		const std::atomic<bool>* stop = nullptr;
		int64_t until = 0;
		bool out = false;
	};

	// The computer's levels, as the player sees them: 1..LEVELS
	constexpr int LEVELS = 5;
	// what that level plays here. dice: any number, the same gives the same
	Move playAs(Brain& b, int level, const Position& p, const std::vector<uint64_t>& seen, uint64_t dice, const std::atomic<bool>* stop = nullptr);

	// One question at a time on a thread of its own; the answer is fetched by the main thread
	class Thinker
	{
	public:
		~Thinker() { cancel(); }
		void ask(std::function<void(Brain&, const std::atomic<bool>&)> work, std::function<void()> then);	// then: on the main thread, by poll()
		bool poll();	// true: an answer has been given out
		bool busy() const { return !!job; }
		void cancel();	// and no answer comes

	private:
		struct Job { std::atomic<bool> stop{false}, done{false}; };
		std::shared_ptr<Job> job;
		std::function<void()> then;
		std::thread thread;
		std::shared_ptr<Brain> brain;
	};
}
