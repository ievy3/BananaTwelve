#include "app.h"
#include "game/puzzles.h"
#include "lang.h"
#include "theme.h"
#include "ui/board.h"
#include "ui/tiles.h"

namespace app
{
	namespace
	{
		class RecordsPage : public Screen
		{
		public:
			explicit RecordsPage(App& a) : Screen(a)
			{
				tiles.all = {{{16, 404, 608, 64}, tr("Back"), "", [this] { app.go(homeScreen(app)); }, 19}};
				tiles.all[0].with(Icon::Left);
			}
			void press(Button b) override { if (b == Button::B) app.go(homeScreen(app)); else tiles.press(b); }
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawTop(Panel& p) override
			{
				const Records& r = app.records;
				drawHead(p, tr("Records"), "");
				p.piece(Honey, 245, 70, 150);
				int won = 0, all = 0;
				for (auto& l : r.level) { won += l.won; all += l.won + l.lost + l.drawn; }
				int solved = 0;
				for (int n : r.solved) solved += n <= (int)puzzles().size();
				const struct { const char* name; std::string n; } BOXES[] = {{tr("Games"), std::to_string(all)}, {tr("Won"), std::to_string(won)}, {tr("In a row"), std::to_string(r.row)}, {tr("Longest row"), std::to_string(r.longest)}, {tr("Puzzles"), std::to_string(solved) + " / " + std::to_string(puzzles().size())}};
				for (int i = 0; i < 5; i++)
				{
					const int w = i < 3 ? 192 : 292, x = i < 3 ? 24 + i * 200 : 24 + (i - 3) * 300, y = i < 3 ? 240 : 336;
					drawCard(p, x, y, w, 88);
					p.label(x + 8, y + 11, BOXES[i].name, 15, w - 16, theme.dim, false, 0);
					p.label(x + 8, y + 37, BOXES[i].n, 27, w - 16, theme.ink, true, 0);
				}
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Against the computer"), tr("B  Back"));
				const char* const heads[] = {tr("Won"), tr("Lost"), tr("Drawn"), tr("No help")};
				for (int i = 0; i < 4; i++) p.label(292 + i * 82, 58, heads[i], 14, 80, theme.dim, false, 0);
				for (int i = 0; i < 5; i++)
				{
					const int y = 80 + i * 64;
					drawCard(p, 16, y, 608, 60);
					p.monkey(i + 1, 24, y + 4, 52);
					p.label(84, y + 17, tr(levelName(i + 1)), 18, 204, theme.ink, true);
					const auto& l = app.records.level[i];
					const int n[] = {l.won, l.lost, l.drawn, app.records.clean[i]};
					for (int k = 0; k < 4; k++) p.label(292 + k * 82, y + 15, std::to_string(n[k]), 20, 80, n[k] ? k ? theme.ink : theme.accent : theme.faint, true, 0);
				}
				tiles.draw(p);
			}

		private:
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> recordsScreen(App& a) { return std::make_unique<RecordsPage>(a); }
}
