// The games the pictures are taken of (tests/seeds): the computer against itself, one that side 0 wins with the next move,
// and the same one in the middle. make-seeds <folder of the seeds>
#include "ai/brain.h"
#include "game/match.h"
#include <cstdio>
#include <fstream>
using namespace app;
int main(int argc, char** argv)
{
	if (argc < 2) return 2;
	for (uint64_t seed = 1; seed < 400; seed++)
	{
		Setup s;
		s.level = 3;
		Match m(s);
		Brain b;
		int middle = 0;
		for (int i = 0; !m.over(); i++)
		{
			const Position& p = m.now();
			if (!p.turn && m.plies() >= 8 && m.plies() <= 16 && __builtin_popcount(p.lain) >= 1 && p.held[0][0] + p.held[0][1] + p.held[0][2] && p.held[1][0] + p.held[1][1] + p.held[1][2]
				&& p.peels[0] && !p.attacked(p.chief(0), 1)) middle = m.plies();
			const Thought t = b.think(p, m.seen(), {8, 0});
			m.worth(m.plies(), p.turn ? -t.score : t.score);
			m.play(playAs(b, p.turn ? 3 : 4, p, m.seen(), seed * 1000 + (uint64_t)i));
		}
		if (m.winner() != 0 || !middle || m.plies() < 19 || m.plies() > 33 || m.end() != End::Caught) continue;
		auto cut = [&](int plies, const char* name) {
			Match c(s);
			for (int i = 0; i < plies; i++) { c.worth(i, m.worth(i)); c.play(m.moves()[(size_t)i]); }
			c.worth(plies, m.worth(plies));
			std::ofstream(std::string(argv[1]) + "/" + name) << c.text();
			printf("%s: %d half-moves, %s\n", name, plies, c.now().text().c_str());
		};
		cut(middle, "pictures.match.save");
		cut(middle, "light.match.save");
		cut(m.plies() - 1, "review.match.save");
		return 0;
	}
	return 1;
}
