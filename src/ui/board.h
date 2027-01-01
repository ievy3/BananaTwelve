#pragma once
#include "game/match.h"
#include "gfx.h"
#include "ui/hand.h"
#include <cstdint>
#include <string>

namespace app
{
	constexpr int PEEL = KINDS;	// its picture, after the pieces'
	const char* kindName(int kind);	// "Chief monkey"; PEEL too. For tr()
	const char* kindWays(int kind);	// how it moves, in a few words
	const char* levelName(int level);	// 1..5
	std::string sideName(const Setup& s, int side);	// "You", the computer's name, or the colour's
	std::string endReason(const Match& m);
	std::string clockText(int64_t ms);	// what's left: "1:05"

	// a piece on its plate, with a mark at its edge for each way it can go. up: it looks up the panel
	void drawPiece(Panel& p, int kind, int side, bool up, int x, int y, int size, int alpha = 255, double turned = 0);

	// A move seen being made: the piece goes from cell to cell, and spins where it slips.
	class Motion
	{
	public:
		void begin(const Position& before, const Move& m, bool carried, bool fast);	// carried: a finger has brought it there already
		void stop() { going = false; }
		bool active() const;	// it isn't there yet
		bool pending() const { return going; }	// landed() is still to tell
		bool landed();	// told once: it has just come to its end
		Position before;
		Move move;
		Trace trace;
		float at() const;	// along the path: 1.5 is halfway from the second cell to the third

	private:
		int64_t begun = 0;
		int step = 180;
		float from = 0;
		bool going = false;
	};

	struct BoardLook
	{
		const Trace* last = nullptr;	// the last move, if it's to be marked
		int danger = -1;	// a chief that could be taken
		Move hint;
		int won = -1;	// a cell to cheer: the winner's chief
	};
	// the bottom panel's board and both baskets
	void drawTable(Panel& p, const Position& now, const BoardInput& in, const Motion& motion, const BoardLook& look);
	void drawMini(Panel& p, const Position& now, int below, int x, int y, int cell, const Trace* last = nullptr);	// a small one, without baskets
	// a side's line beside the board: who it is, and the peels in the hand
	void drawPlate(Panel& p, int y, const std::string& name, int side, int level, int peels, bool slippery, bool turn);
	// who stands better, from the bottom side's view. share: 0..1
	void drawOdds(Panel& p, int x, int y, int w, float share, int below);
}
