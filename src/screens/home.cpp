#include "app.h"
#include "game/puzzles.h"
#include "lang.h"
#include "theme.h"
#include "ui/board.h"
#include "ui/tiles.h"
#include "version.h"
#include <algorithm>

namespace app
{
	namespace
	{
		class Home : public Screen
		{
		public:
			explicit Home(App& a) : Screen(a)
			{
				a.saved();	// (the last move may still be on its way to the card)
				has = keptMatch(a.store.folder(), kept);
				const int y = has ? 108 : 16, big = has ? 148 : 200;
				auto add = [this](SDL_Rect r, const char* title, const std::string& sub, SDL_Color c, int size, std::function<void()> f) -> Tile& {
					tiles.all.push_back({r, title, sub, std::move(f), size});
					tiles.all.back().tint = c;
					return tiles.all.back();
				};
				auto kind = [](int k) { return [k](Panel& p, SDL_Rect r) { p.piece(k, r.x, r.y, r.w); }; };
				if (has)
				{
					tiles.all.push_back({{16, 16, 608, 84}, tr("Go on"), (kept.setup.two ? std::string(tr("Two players")) : tr("Against {1}", tr(levelName(kept.setup.level)))) + "  \u00B7  " + tr("Move {1}", std::to_string(kept.plies() + 1)), [this] { app.go(playScreen(app, kept)); }, 24});
					tiles.all.back().with(Icon::Play).first();
				}
				add({16, y, 300, big}, tr("Against the computer"), tr("Five monkeys to beat"), tint::PLUM, 24, [&a] { a.go(setupScreen(a, false)); }).with([](Panel& p, SDL_Rect r) { p.monkey(3, r.x, r.y, r.w); });
				add({324, y, 300, big}, tr("Two players"), tr("On this handheld"), tint::LEAF, 24, [&a] { a.go(setupScreen(a, true)); }).with(kind(Honey));
				const int y2 = y + big + 8, h = (464 - y2 - 8) / 2;
				const int done = (int)std::count_if(a.records.solved.begin(), a.records.solved.end(), [](int n) { return n <= (int)puzzles().size(); });
				add({16, y2, 300, h}, tr("Puzzles"), tr("{1} of {2} solved", std::to_string(done), std::to_string(puzzles().size())), tint::ROSE, 22, [&a] { a.go(puzzlesScreen(a)); }).with(kind(Coco));
				add({324, y2, 300, h}, tr("How to play"), tr("With pictures"), tint::SEA, 22, [&a] { a.go(rulesScreen(a)); }).with(kind(PEEL));
				add({16, y2 + h + 8, 300, h}, tr("Records"), tr("Won and lost"), tint::BRASS, 22, [&a] { a.go(recordsScreen(a)); }).with(Icon::Trophy);
				tiles.all.push_back({{324, y2 + h + 8, 300, h}, tr("Settings"), "", [&a] { a.go(settingsScreen(a)); }, 20});
				tiles.all.back().with(Icon::Gear);
				tiles.chosen = has ? 0 : std::clamp(app.homeChosen, 0, (int)tiles.all.size() - 1);
				app.homeChosen = -1;
				keep = !has;
			}
			~Home() override { if (keep) app.homeChosen = tiles.chosen; }
			void press(Button b) override
			{
				if (b == Button::Start) app.go(settingsScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawBottom(Panel& p) override { tiles.draw(p); }
			void drawTop(Panel& p) override
			{
				drawCard(p, 16, 16, 300, 404);
				p.logo(96, 34, 140);
				p.label(30, 184, tr("Banana Twelve"), 28, 272, theme.ink, true, 0);
				int y = 226;
				for (auto& l : p.wrap(tr("Twelve cells, four pieces each, and peels to slip on."), 16, 260, 3)) { p.label(36, y, l, 16, 260, theme.dim, false, 0); y += 25; }
				y = 316;
				int won = 0;
				for (auto& l : app.records.level) won += l.won;
				const struct { const char* name; int n; } BOXES[] = {{tr("Won"), won}, {tr("In a row"), app.records.row}};
				for (int i = 0; i < 2; i++)
				{
					const int x = 32 + i * 138;
					p.round(x, y, 130, 86, 12, fade(theme.ink, 18));
					p.label(x + 6, y + 10, BOXES[i].name, 15, 118, theme.dim, false, 0);
					p.label(x + 6, y + 36, std::to_string(BOXES[i].n), 28, 118, theme.ink, true, 0);
				}
				const Position start((Rule)app.store.set.rule);
				Trace last;
				if (has) last = kept.position(kept.plies() - 1).trace(kept.moves().back());
				drawMini(p, has ? kept.now() : start, has ? kept.setup.mine : 0, 336, 20, 96, has ? &last : nullptr);
				drawHint(p, 20, 440, tr("F + Start  Quit"), 15, 300);
				p.label(330, 440, std::string("v") + VERSION, 14, 290, theme.dim, false, 1);
			}

		private:
			Match kept;
			bool has = false, keep = false;
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> homeScreen(App& a) { return std::make_unique<Home>(a); }
}
