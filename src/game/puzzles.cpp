#include "game/puzzles.h"
#include "ai/brain.h"
#include "applog.h"
#include <cstdlib>
#include <fstream>

namespace app
{
	static std::vector<Puzzle> all;
	const std::vector<Puzzle>& puzzles() { return all; }

	int movesToWin(int s) { return s > SURE ? (WIN - s + 1) / 2 : 0; }

	bool loadPuzzles(const std::string& dir)
	{
		all.clear();
		std::ifstream in(dir + "/puzzles.txt");
		int n = 0;
		for (std::string l; std::getline(in, l);)
		{
			n++;
			if (!l.empty() && l.back() == '\r') l.pop_back();
			if (l.empty() || l[0] == '#') continue;
			const size_t gap = l.find(' ');
			Puzzle p{atoi(l.c_str()), Position()};
			if (gap == l.npos || p.moves < 1 || p.moves > 9 || !Position::read(l.substr(gap + 1), p.start)) { logf("puzzles: line %d can't be read", n); continue; }
			all.push_back(p);
		}
		return !all.empty();
	}
}
