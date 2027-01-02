#include "game/match.h"
#include "applog.h"
#include "store.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

namespace app
{
	Match::Match(const Setup& s) : setup(s), at{Position(s.rule)}, worths{UNKNOWN} {}

	std::vector<uint64_t> Match::seen() const
	{
		std::vector<uint64_t> k;
		for (auto& p : at) k.push_back(p.key());
		return k;
	}

	int Match::times() const { return (int)std::count(at.begin(), at.end(), at.back()); }

	void Match::judge()
	{
		how = now().end();
		won = now().winner();
		if (how != End::None) return;
		if (times() >= 3) how = End::Repeated;
		else if (plies() >= LONGEST) how = End::Long;
	}

	bool Match::play(const Move& m)
	{
		if (over() || !now().legal(m)) return false;
		Position p = now();
		p.play(m);
		at.push_back(p);
		made.push_back(m);
		worths.push_back(UNKNOWN);
		judge();
		return true;
	}

	bool Match::canTakeBack() const
	{
		if (over()) return false;
		if (setup.two) return !made.empty();
		// (a computer that began has made the first move)
		return person() && plies() >= 2;
	}

	bool Match::takeBack()
	{
		if (!canTakeBack()) return false;
		for (int i = setup.two ? 1 : 2; i > 0; i--) { at.pop_back(); made.pop_back(); worths.pop_back(); }
		undone++;
		return true;
	}

	void Match::stop(End e, int winner)
	{
		if (over()) return;
		how = e;
		won = winner;
	}

	Setup Match::again() const
	{
		Setup s = setup;
		if (over())
		{
			if (won < 0) s.drawn++;
			else s.won[won != setup.mine]++;
		}
		s.mine = !setup.mine;
		return s;
	}

	std::string Match::text() const
	{
		std::ostringstream o;
		o << "two=" << setup.two << "\nlevel=" << setup.level << "\npeels=" << (int)setup.rule << "\nmine=" << setup.mine << "\nclock=" << setup.clock
			<< "\nrow=" << setup.won[0] << ' ' << setup.won[1] << ' ' << setup.drawn << "\nused=" << hints << ' ' << undone << "\nmoves=";
		for (size_t i = 0; i < made.size(); i++) o << (i ? " " : "") << moveText(made[i]);
		o << "\nworth=";
		for (size_t i = 0; i < worths.size(); i++) o << (i ? " " : "") << worths[i];
		o << "\n";
		return o.str();
	}

	bool Match::read(const std::string& s, Match& out)
	{
		std::istringstream in(s);
		std::string moves, worth;
		Setup u;
		int hints = 0, undone = 0;
		bool any = false;
		for (std::string l; std::getline(in, l);)
		{
			if (!l.empty() && l.back() == '\r') l.pop_back();
			const size_t eq = l.find('=');
			if (eq == l.npos) continue;
			const std::string k = l.substr(0, eq), v = l.substr(eq + 1);
			const int n = atoi(v.c_str());
			if (k == "two") u.two = n == 1;
			else if (k == "level") { if (n < 1 || n > 5) return false; u.level = n; }
			else if (k == "peels") { if (n < 0 || n >= RULES) return false; u.rule = (Rule)n; }	// (0.1.0 had 0 and 1, and they mean the same)
			else if (k == "mine") u.mine = n == 1;
			else if (k == "clock") u.clock = std::clamp(n, 0, 600);
			else if (k == "row") { if (sscanf(v.c_str(), "%d %d %d", &u.won[0], &u.won[1], &u.drawn) != 3) return false; for (int* x : {&u.won[0], &u.won[1], &u.drawn}) *x = std::clamp(*x, 0, 9999); }
			else if (k == "used") { if (sscanf(v.c_str(), "%d %d", &hints, &undone) != 2) return false; }
			else if (k == "moves") { moves = v; any = true; }
			else if (k == "worth") worth = v;
		}
		if (!any) return false;
		Match m(u);
		std::istringstream ms(moves), ws(worth);
		for (std::string x; ms >> x;)
			if (const Move y = readMove(x); !y || !m.play(y)) return false;
		int i = 0;
		for (int w; i <= m.plies() && ws >> w; i++) m.worths[(size_t)i] = (int16_t)std::clamp<int>(w, INT16_MIN, INT16_MAX);
		m.hints = std::max(0, hints);
		m.undone = std::max(0, undone);
		out = m;
		return true;
	}

	static std::string file(const std::string& dir) { return dir + "/match.save"; }

	bool keptMatch(const std::string& dir, Match& m)
	{
		std::ifstream in(file(dir), std::ios::binary);
		if (!in) return false;
		const std::string s{std::istreambuf_iterator<char>(in), {}};
		if (Match::read(s, m) && !m.over()) return true;
		logf("the game that was kept can't be read, %zu bytes; put aside", s.size());
		rename(file(dir).c_str(), (file(dir) + ".bad").c_str());
		return false;
	}

	bool keepMatch(const std::string& dir, const Match& m)
	{
		if (m.over() || !m.plies()) return removeWhole(file(dir));
		return writeWhole(file(dir), m.text());
	}
}
