#pragma once
#include "game/match.h"
#include <set>
#include <string>

namespace app
{
	// What has been won so far, and the puzzles that were solved: records.conf in the state folder.
	struct Records
	{
		struct Line { int won = 0, lost = 0, drawn = 0; };
		Line level[5];	// against each of the computer's
		int row = 0, longest = 0;	// games won one after another: now, and at most
		int clean[5] = {};	// won without a hint or a move taken back
		std::set<int> solved;	// the puzzles' numbers, from 1
		void count(const Match& m);	// one that's over, against the computer
		bool load(const std::string& dir);
		bool save() const;

	private:
		std::string dir;
	};
}
