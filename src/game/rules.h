#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace app
{
	// Banana Twelve's rules, and nothing else: no screen, no clock, no dice.
	//
	// The board is 3 wide and 4 deep. Cell = row * 3 + column; row 0 is side 0's own row (its camp), row 3 is side 1's. Side 0
	// begins, sits at the bottom and moves towards row 3.
	constexpr int COLS = 3, ROWS = 4, CELLS = COLS * ROWS;

	// The chief monkey goes one cell any way, the pineapple straight, the coconut aslant, the green banana one ahead. A green
	// banana that gets to the other side's camp ripens: the honey banana goes any way but aslant backwards.
	enum Kind : int8_t { Chief, Pine, Coco, Green, Honey, KINDS };
	constexpr int HELD = 3;	// what can lie in a basket: Pine, Coco, Green (held[kind - 1])
	constexpr int MOST_PEELS = 2;	// one side can hold

	struct Move
	{
		int8_t from = -1, to = -1;	// from: a cell, or CELLS + kind out of the basket. to: the cell it's aimed at, before it slips
		bool peel = false;	// a peel stays where it came from
		bool drop() const { return from >= CELLS; }
		Kind kind() const { return (Kind)(from - CELLS); }	// what's put down
		bool operator==(const Move& o) const { return from == o.from && to == o.to && peel == o.peel; }
		bool operator!=(const Move& o) const { return !(*this == o); }
		explicit operator bool() const { return to >= 0; }
	};

	// What a move does, for the eye and the ear
	struct Trace
	{
		std::vector<int8_t> path;	// the cells it goes over, where it came from first (a drop: only where it lands)
		std::vector<int8_t> slips;	// the peels it has trodden on: gone now
		int8_t end = -1;	// where it is then
		int8_t taken = -1;	// the Kind it took; -1: nothing
		bool ripened = false;
	};

	enum class End : int8_t { None, Caught, Camp, Stuck, Repeated, Long, Resigned, Agreed, Time };

	// What a game is played by. (The numbers stand in match.save: they stay)
	enum class Rule : int8_t
	{
		Classic,	// without peels
		Open,	// peels come from the bananas that are taken
		Fair,	// and one lies before the pineapple of the side that begins: going first is a little harder (tools/balance.sh)
	};
	constexpr int RULES = 3;

	struct Position
	{
		static constexpr int8_t EMPTY = -1;
		std::array<int8_t, CELLS> at;	// EMPTY, or kind + side * KINDS
		int8_t held[2][HELD] = {};
		int8_t peels[2] = {0, 0};	// in the hand. None to begin with: of all the numbers tried, that's the fairest
		uint16_t lain = 0;	// a bit for each cell a peel lies on
		int8_t turn = 0;
		bool slippery = true;	// the peel rule is on

		explicit Position(bool peelRule = true);	// nothing lies on the board yet
		explicit Position(Rule r);
		static int side(int8_t p) { return p >= KINDS; }
		static Kind kind(int8_t p) { return (Kind)(p % KINDS); }
		static int8_t piece(Kind k, int side) { return (int8_t)(k + side * KINDS); }
		bool peelAt(int cell) const { return lain >> cell & 1; }

		void moves(std::vector<Move>& out) const;	// all there are: a chief may be left in danger
		std::vector<Move> moves() const { std::vector<Move> v; moves(v); return v; }
		bool legal(const Move& m) const;
		Trace trace(const Move& m) const;	// (a legal one)
		int8_t play(const Move& m);	// a legal one; gives the Kind that was taken, or -1
		int chief(int side) const;	// its cell; -1: caught
		bool attacked(int cell, int by) const;	// that side could take what's there (or would be there) with one move
		// over by what's on the board alone: see winner()
		End end() const;	// Caught, Camp or Stuck
		int winner() const;	// with end(); -1: nobody
		uint64_t key() const;	// the same for the same position with the same side to move
		bool operator==(const Position& o) const { return at == o.at && lain == o.lain && turn == o.turn && slippery == o.slippery && peels[0] == o.peels[0] && peels[1] == o.peels[1]
			&& held[0][0] == o.held[0][0] && held[0][1] == o.held[0][1] && held[0][2] == o.held[0][2] && held[1][0] == o.held[1][0] && held[1][1] == o.held[1][1] && held[1][2] == o.held[1][2]; }

		std::string text() const;	// in one line, and back. "": can't be read
		static bool read(const std::string& s, Position& p);
	};

	// where a piece can go: up to 8 ways as {columns, rows}, for side 0 (side 1's are upside down)
	struct Way { int8_t dx, dy; };
	struct Ways { int n; Way way[8]; };
	extern const Ways WAYS[KINDS];

	constexpr int camp(int side) { return side ? ROWS - 1 : 0; }	// its own row
	std::string moveText(const Move& m);	// "b2b3", "b2b3*" with a peel left, "Pb2" out of the basket
	Move readMove(const std::string& s);	// {} when it isn't one
	std::string cellName(int cell);	// "a1" is side 0's left corner
}
