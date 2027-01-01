#pragma once
#include "game/rules.h"
#include <string>
#include <vector>

namespace app
{
	// Positions in which whoever moves wins by force, with so many moves of their own (taking the chief, or a chief that gets
	// into the other camp and can't be taken, which has won then). assets/puzzles/puzzles.txt: one to a line, from easy to hard:
	// <moves> <Position::text()>; lines that begin with # are left out. tools/make-puzzles.cpp finds them.
	struct Puzzle { int moves; Position start; };
	bool loadPuzzles(const std::string& dir);	// false: there's none that can be read
	const std::vector<Puzzle>& puzzles();
	// a score of the Brain's for the side to move as moves of its own till it has won; 0: no win that's certain
	int movesToWin(int score);
}
