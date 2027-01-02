#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/board.h"
#include "ui/tiles.h"

namespace app
{
	namespace
	{
		struct Page { const char* title; const char* lines[3]; };
		const Page PAGES[] = {
			{N_("The aim"), {N_("Take the other side's chief monkey, and you win."),
				N_("Or bring your own chief into the other side's camp, the row at the far end. If it can't be taken with the next move, you win too."),
				N_("You move in turns, one piece at a time.")}},
			{N_("The pieces"), {N_("Each piece goes one cell. The marks at its edge show which ways: a bar for straight, a dot for diagonal."), nullptr, nullptr}},
			{N_("The basket"), {N_("What you take goes into your basket and is yours."),
				N_("Instead of moving, you can put a piece from your basket on an empty cell, but not in the other side's camp and not on a peel."),
				N_("A honey banana that was taken is a green one again.")}},
			{N_("Ripening"), {N_("A green banana only goes ahead. Once it is in the other side's camp it ripens."),
				N_("The honey banana goes every way except diagonally back.")}},
			{N_("Peels"), {N_("Take a banana, and you have its peel. You can hold two."),
				N_("When you move a piece, you can leave a peel where it stood."),
				N_("A piece that steps on a peel slides one cell further the same way, and takes an enemy that stands there. At the edge, or before a piece of its own side, it stays where it is. The peel is gone then.")}},
			{N_("Draws, time and rules"), {N_("The same position for the third time is a draw, and so are 100 moves each."),
				N_("With a time limit, whoever runs out of time loses."),
				N_("You choose the rules before a game. Fair: one peel lies before the pineapple of the side that begins. Open: none lies there at first. Classic: without peels.")}},
			{N_("The buttons"), {N_("By finger: tap a piece and then where it goes, or drag it. With the buttons: the D-pad and A."),
				N_("X  Get a peel ready"), N_("Y  Ask for a hint")}}};
		constexpr int COUNT = sizeof PAGES / sizeof *PAGES;

		class RulesPage : public Screen
		{
		public:
			explicit RulesPage(App& a) : Screen(a)
			{
				for (int i = 0; i < COUNT; i++) tiles.all.push_back({{16 + i % 2 * 308, 66 + i / 2 * 84, 300, 76}, std::to_string(i + 1) + "  " + tr(PAGES[i].title), "", [this, i] { tiles.chosen = i; app.refresh(); }, 19});
				tiles.all.push_back({{324, 66 + 3 * 84, 300, 76}, tr("Back"), "", [this] { app.go(homeScreen(app)); }, 19});
				tiles.all.back().with(Icon::Home);
				const int kinds[] = {Chief, Pine, Coco, Honey, PEEL};
				for (int i = 0; i < 5; i++) tiles.all[(size_t)i].with([k = kinds[i]](Panel& p, SDL_Rect r) { p.piece(k, r.x, r.y, r.w); });
				tiles.all[5].with(Icon::Draw);
				tiles.all[6].with(Icon::Touch);
			}
			void press(Button b) override
			{
				if (b == Button::B) { app.go(homeScreen(app)); return; }
				if (b == Button::L || b == Button::R) tiles.chosen = (page() + (b == Button::L ? COUNT - 1 : 1)) % COUNT;
				else tiles.press(b);
				app.refresh();
			}
			bool pointer(Pointer::Kind k, int x, int y) override
			{
				if (!tiles.pointer(k, x, y)) return false;
				app.top.dirty = true;
				return true;
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("How to play"), tr("B  Back"));
				for (int i = 0; i < COUNT; i++) tiles.all[(size_t)i].on = i == page();
				tiles.draw(p);
				drawHint(p, 16, 420, tr("L/R  Page by page"), 16, 608, 0);
			}
			void drawTop(Panel& p) override
			{
				const int n = page();
				const Page& g = PAGES[n];
				drawHead(p, tr(g.title), std::to_string(n + 1) + " / " + std::to_string(COUNT));
				if (n == 1) { pieces(p, tr(g.lines[0])); return; }
				if (n != 5 && n != 6) picture(p, n);
				const int x = n == 5 || n == 6 ? 60 : 300, w = W - x - 24;
				int y = 74;
				if (n == 6) y = 110;
				for (const char* l : g.lines)
				{
					if (!l) break;
					const std::string s = tr(l);
					if (s.size() > 3 && s[1] == ' ' && s[2] == ' ') { drawHint(p, x, y, s, 19, w); y += 44; continue; }
					for (auto& one : p.wrap(s, 18, w, 8)) { p.label(x, y, one, 18, w, theme.ink); y += 29; }
					y += 16;
				}
				if (n == 5) for (int i = 1; i <= 5; i++) p.monkey(i, 24 + (i - 1) * 120, 320, 110);
				if (n == 6)
				{
					for (const char* l : {N_("L  Take a move back"), N_("Start  Menu")}) { drawHint(p, x, y, tr(l), 19, w); y += 44; }
				}
			}

		private:
			int page() const { return std::min(tiles.chosen, COUNT - 1); }

			void pieces(Panel& p, const std::string& words)
			{
				int y = 70;
				for (auto& l : p.wrap(words, 17, 592, 2)) { p.label(24, y, l, 17, 592, theme.ink); y += 27; }
				for (int k = 0; k < KINDS; k++)
				{
					const int x = 24 + k % 3 * 200 + (k >= 3 ? 100 : 0), at = k < 3 ? 134 : 308;
					drawCard(p, x, at, 192, 164);
					drawPiece(p, k, 0, true, x + 49, at + 10, 94);
					p.label(x + 6, at + 110, tr(kindName(k)), 17, 180, theme.ink, true, 0);
					p.label(x + 6, at + 135, tr(kindWays(k)), 13, 180, theme.dim, false, 0);
				}
			}

			// a small board with what's told beside it
			void picture(Panel& p, int n)
			{
				Position b;
				b.at.fill(Position::EMPTY);
				auto put = [&](int cell, Kind k, int side) { b.at[(size_t)cell] = Position::piece(k, side); };
				const int X0 = 24, Y0 = 76, C = 84;
				auto middle = [&](int c) { return std::make_pair(X0 + c % COLS * C + C / 2, Y0 + (ROWS - 1 - c / COLS) * C + C / 2); };
				auto way = [&](int from, int to, SDL_Color ink) {
					const auto [x0, y0] = middle(from);
					const auto [x1, y1] = middle(to);
					for (int k = 3; k <= 9; k++) p.disc(x0 + (x1 - x0) * k / 10, y0 + (y1 - y0) * k / 10, 3 + k / 3, board::DARK);
					for (int k = 3; k <= 9; k++) p.disc(x0 + (x1 - x0) * k / 10, y0 + (y1 - y0) * k / 10, 2 + k / 3, ink);
				};
				switch (n)
				{
				case 0: put(7, Chief, 0); put(1, Pine, 0); put(3, Chief, 1); put(9, Coco, 1); break;
				case 2: put(1, Chief, 0); put(3, Pine, 0); put(10, Chief, 1); put(7, Green, 1); break;
				case 3: put(6, Green, 0); put(1, Chief, 0); put(11, Chief, 1); break;
				default: put(1, Chief, 0); put(6, Coco, 1); put(0, Pine, 0); put(9, Pine, 1); put(11, Chief, 1); b.lain = 1 << 3; break;
				}
				drawMini(p, b, 0, X0, Y0, C);
				if (n == 0) { way(7, 11, board::MARK); }
				if (n == 2) { drawPiece(p, Green, 0, true, 40, 424, 46); p.label(96, 434, tr("In the basket"), 15, 180, theme.dim); const auto [x1, y1] = middle(0); for (int k = 2; k <= 9; k++) p.disc(63 + (x1 - 63) * k / 10, 447 + (y1 - 447) * k / 10, 2 + k / 3, board::MARK); }
				if (n == 3) { way(6, 9, board::MARK); drawPiece(p, Honey, 0, true, X0 + C * 0 + 20, 424, 46); p.label(104, 434, tr("Ripe"), 15, 160, theme.dim); }
				if (n == 4) { way(0, 3, board::MARK); way(3, 6, {250, 190, 30, 255}); }
			}
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> rulesScreen(App& a) { return std::make_unique<RulesPage>(a); }
}
