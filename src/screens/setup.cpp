#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/board.h"
#include "ui/tiles.h"

namespace app
{
	namespace
	{
		constexpr int CLOCKS[] = {0, 90, 30};

		// what a new game is to be like
		class SetupPage : public Screen
		{
		public:
			SetupPage(App& a, bool two) : Screen(a), two(two)
			{
				fill();
				tiles.chosen = two ? (int)tiles.all.size() - 1 : app.store.set.level - 1;
			}
			void press(Button b) override
			{
				if (b == Button::B) app.go(homeScreen(app));
				else if (b == Button::Start) begin();
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawBottom(Panel& p) override
			{
				drawHead(p, two ? tr("Two players") : tr("Against the computer"), tr("B  Back"));
				tiles.draw(p);
			}
			void drawTop(Panel& p) override
			{
				const Settings& s = app.store.set;
				if (two)
				{
					drawHead(p, tr("Two players"), "");
					drawMini(p, Position((Rule)s.rule), 0, 40, 84, 84);
					drawCard(p, 330, 74, 294, 360);
					int y = 92;
					for (const char* t : {N_("Yellow sits at the bottom and begins, violet at the top."), N_("The marks at a piece's edge show where it can go, so both of you can read them."), N_("The menu can turn the board around.")})
					{
						for (auto& l : p.wrap(tr(t), 17, 262, 5)) { p.label(346, y, l, 17, 262, theme.ink); y += 27; }
						y += 14;
					}
					about(p);
					return;
				}
				static const char* const ABOUT[] = {
					N_("Has just learned how the pieces move, and forgets half of it."),
					N_("Loves to lay peels, and often slips on its own."),
					N_("Sees two moves ahead and punishes carelessness."),
					N_("Plans three moves ahead and hardly ever errs."),
					N_("Thinks as far as it can. Beat it if you can!")};
				drawHead(p, tr("Who do you play?"), "");
				drawCard(p, 40, 70, 560, 364);
				p.monkey(s.level, 243, 80, 154);
				p.label(60, 240, tr(levelName(s.level)), 28, 520, theme.ink, true, 0);
				int y = 282;
				for (auto& l : p.wrap(tr(ABOUT[s.level - 1]), 18, 480, 2)) { p.label(80, y, l, 18, 480, theme.dim, false, 0); y += 27; }
				const auto& r = app.records.level[s.level - 1];
				const struct { const char* name; int n; } BOXES[] = {{tr("Won"), r.won}, {tr("Lost"), r.lost}, {tr("Drawn"), r.drawn}};
				for (int i = 0; i < 3; i++)
				{
					const int x = 104 + i * 146;
					p.round(x, 346, 138, 74, 12, fade(theme.ink, 18));
					p.label(x + 6, 354, BOXES[i].name, 15, 126, theme.dim, false, 0);
					p.label(x + 6, 378, std::to_string(BOXES[i].n), 24, 126, theme.ink, true, 0);
				}
				about(p);
			}

		private:
			// the rules that are chosen, at the foot of the top panel
			void about(Panel& p)
			{
				static const char* const WORDS[RULES] = {N_("Classic rules: there are no peels."), N_("Open rules: no peels lie on the board at first. They come from the bananas you take."),
					N_("Fair rules: a peel lies before the pineapple of the side that begins, because going first is a little harder.")};
				const auto lines = p.wrap(tr(WORDS[app.store.set.rule]), 15, 600, 2);
				for (size_t i = 0; i < lines.size(); i++) p.label(20, (lines.size() > 1 ? 435 : 446) + 19 * (int)i, lines[i], lines.size() > 1 ? 14 : 15, 600, theme.dim, false, 0);
			}
			void begin()
			{
				Setup s;
				s.two = two;
				s.level = app.store.set.level;
				s.rule = (Rule)app.store.set.rule;
				s.clock = CLOCKS[app.store.set.clock];
				const int first = app.store.set.first;
				s.mine = two || first == 0 ? 0 : first == 2 ? 1 : (int)(app.dice() >> 33 & 1);
				app.go(playScreen(app, Match(s)));
			}
			void changed() { app.saveSettings(); const int at = tiles.chosen; fill(); tiles.chosen = at; app.refresh(); }
			void fill()
			{
				Settings& s = app.store.set;
				tiles.all.clear();
				int y = 66;
				if (!two)
				{
					for (int i = 0; i < 5; i++)
					{
						tiles.all.push_back({{16 + i * 123, y, 116, 118}, tr(levelName(i + 1)), "", [this, i] { app.store.set.level = i + 1; changed(); }, 14, s.level == i + 1});
						Tile& t = tiles.all.back();
						t.small = true;
						t.with([i](Panel& p, SDL_Rect r) { p.monkey(i + 1, r.x, r.y, r.w); });
					}
					y += 126;
				}
				const int h = two ? 92 : 76;
				static const char* const NAMES[RULES] = {N_("Classic"), N_("Open"), N_("Fair")};
				for (int i = 0; i < RULES; i++)
				{
					const int rule = RULES - 1 - i;	// (the one it comes with first)
					tiles.all.push_back({{16 + i * 205, y, 198, h}, tr(NAMES[rule]), "", [this, rule] { app.store.set.rule = rule; changed(); }, 19, s.rule == rule});
					tiles.all.back().with([rule](Panel& p, SDL_Rect r) {
						if (rule == (int)Rule::Open) { p.piece(PEEL, r.x, r.y, r.w); return; }
						p.piece(rule == (int)Rule::Fair ? Pine : Chief, r.x, r.y, r.w);
						if (rule == (int)Rule::Fair) p.piece(PEEL, r.x + r.w * 2 / 5, r.y + r.h * 2 / 5, r.w * 3 / 5);
					});
				}
				y += h + 8;
				static const char* const CLOCK[] = {N_("No limit"), N_("90 seconds a move"), N_("30 seconds a move")};
				auto clock = [this] { app.store.set.clock = (app.store.set.clock + 1) % 3; changed(); };
				if (two) tiles.all.push_back({{16, y, 608, h}, tr("Time"), tr(CLOCK[s.clock]), clock, 19});
				else
				{
					static const char* const FIRST[] = {N_("You"), N_("By chance"), N_("The computer")};
					tiles.all.push_back({{16, y, 300, h}, tr("Who begins"), tr(FIRST[s.first]), [this] { app.store.set.first = (app.store.set.first + 1) % 3; changed(); }, 19});
					tiles.all.back().with(Icon::Flag);
					tiles.all.push_back({{324, y, 300, h}, tr("Time"), tr(CLOCK[s.clock]), clock, 19});
				}
				tiles.all.back().with(s.clock ? Icon::Clock : Icon::NoClock);
				y += h + 8;
				tiles.all.push_back({{16, y, 608, 464 - y}, tr("Begin"), "", [this] { begin(); }, 26});
				tiles.all.back().with(Icon::Play).first();
			}
			const bool two;
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> setupScreen(App& a, bool two) { return std::make_unique<SetupPage>(a, two); }
}
