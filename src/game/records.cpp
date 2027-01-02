#include "game/records.h"
#include "store.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace app
{
	void Records::count(const Match& m)
	{
		if (m.setup.two || !m.over()) return;
		const int i = std::clamp(m.setup.level, 1, 5) - 1;
		if (m.winner() < 0) { level[i].drawn++; return; }
		if (m.winner() == m.setup.mine)
		{
			level[i].won++;
			if (!m.hints && !m.undone) clean[i]++;
			longest = std::max(longest, ++row);
		}
		else { level[i].lost++; row = 0; }
	}

	bool Records::load(const std::string& d)
	{
		dir = d;
		std::ifstream in(dir + "/records.conf");
		for (std::string l; std::getline(in, l);)
		{
			int i, a, b, c, e;
			if (sscanf(l.c_str(), "level%d=%d %d %d %d", &i, &a, &b, &c, &e) == 5 && i >= 1 && i <= 5 && a >= 0 && b >= 0 && c >= 0 && e >= 0) { level[i - 1] = {a, b, c}; clean[i - 1] = std::min(a, e); }
			else if (sscanf(l.c_str(), "row=%d %d", &a, &b) == 2 && a >= 0 && b >= 0) { row = a; longest = std::max(a, b); }
			else if (l.compare(0, 9, "solved-2=") == 0) { std::istringstream s(l.substr(9));	// (before 0.3.0 "solved=": those were other puzzles)
				 for (int n; s >> n;) if (n > 0) solved.insert(n); }
		}
		return true;
	}

	bool Records::save() const
	{
		std::ostringstream o;
		for (int i = 0; i < 5; i++) o << "level" << i + 1 << '=' << level[i].won << ' ' << level[i].lost << ' ' << level[i].drawn << ' ' << clean[i] << '\n';
		o << "row=" << row << ' ' << longest << "\nsolved-2=";
		for (int n : solved) o << n << ' ';
		o << '\n';
		return writeWhole(dir + "/records.conf", o.str());
	}
}
