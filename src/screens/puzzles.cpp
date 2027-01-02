#include "app.h"
#include "game/puzzles.h"
#include "lang.h"
#include "theme.h"
#include "ui/board.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	namespace
	{
		std::string task(int moves) { return moves == 1 ? std::string(tr("Win with one move")) : tr("Win in {1} moves", std::to_string(moves)); }

		class List : public Screen
		{
		public:
			explicit List(App& a) : Screen(a)
			{
				const int n = (int)puzzles().size(), rows = std::max(1, (n + ACROSS - 1) / ACROSS), h = std::min(60, (400 - (rows - 1) * 6) / rows);
				int next = -1;
				for (int i = 0; i < n; i++)
				{
					const bool done = a.records.solved.count(i + 1);
					if (!done && next < 0) next = i;
					tiles.all.push_back({{17 + i % ACROSS * 61, 66 + i / ACROSS * (h + 6), 56, h}, std::to_string(i + 1), "", [this, i] { app.go(puzzleScreen(app, i)); }, 18, done});
					// (how hard: the monkey of that level)
					tiles.all.back().with([level = std::clamp(puzzles()[(size_t)i].moves, 1, 5)](Panel& p, SDL_Rect r) { p.monkey(level, r.x - 6, r.y - 7, r.w + 12); }).small = true;
				}
				tiles.chosen = std::max(0, next);
			}
			void press(Button b) override
			{
				if (b == Button::B) { app.go(homeScreen(app)); return; }
				tiles.press(b);
				app.top.dirty = true;
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Puzzles"), tr("B  Back"));
				tiles.draw(p);
			}
			void drawTop(Panel& p) override
			{
				const Puzzle& z = puzzles()[(size_t)tiles.chosen];
				int done = 0;
				for (int n : app.records.solved) done += n <= (int)puzzles().size();
				drawHead(p, tr("Puzzle {1}", std::to_string(tiles.chosen + 1)), tr("{1} of {2} solved", std::to_string(done), std::to_string(puzzles().size())));
				drawMini(p, z.start, z.start.turn, 40, 82, 88);
				drawCard(p, 340, 82, 284, 352);
				p.label(352, 100, task(z.moves), 22, 260, theme.accent, true, 0);
				int y = 146;
				for (auto& l : p.wrap(tr("You sit at the bottom and move first. Take the chief, or bring yours safely into the other camp."), 16, 248, 6)) { p.label(358, y, l, 16, 248, theme.ink); y += 26; }
				for (int s = 0; s < 2; s++)	// (the other side's basket above)
				{
					const int side = s ? z.start.turn : !z.start.turn, by = 316 + s * 56;
					p.label(354, by + 12, s ? tr("You") : tr("Other side"), 14, 76, theme.dim);
					int x = 434;
					for (int h = 0; h < HELD; h++) for (int k = 0; k < z.start.held[side][h]; k++) { drawPiece(p, h + 1, side, s, x, by, 42); x += 46; }
					for (int k = 0; k < z.start.peels[side]; k++) { p.piece(PEEL, x, by + 3, 36); x += 30; }
				}
				if (app.records.solved.count(tiles.chosen + 1)) { p.disc(586, 292, 17, board::MARK); p.icon(Icon::Check, 575, 281, 22, {255, 255, 255, 255}); }
			}

		private:
			static constexpr int ACROSS = 10;
			Tiles tiles;
		};

		// One of them. The computer answers with what holds out longest.
		class Solve : public Screen
		{
		public:
			Solve(App& a, int number) : Screen(a), n(number), z(puzzles()[(size_t)number]), now(z.start), moves(z.moves)
			{
				input.turn(z.start.turn);
				show();
			}
			~Solve() override { app.thinker.cancel(); }

			void press(Button b) override
			{
				if (done) { if (b == Button::B) app.go(puzzlesScreen(app)); else tiles.press(b); return; }
				if (b == Button::X) { peel(); return; }
				if (b == Button::Y) { hint(); return; }
				if (b == Button::L || b == Button::Start) { restart(); return; }
				if (input.press(b)) { played(); return; }
				if (b == Button::B) app.go(puzzlesScreen(app));
			}
			bool pointer(Pointer::Kind k, int x, int y) override
			{
				const bool a = tiles.pointer(k, x, y), b = !done && input.pointer(k, x, y);
				if (!done) tiles.chosen = -1;	// (the d-pad is the board's)
				if (b) played();
				return a || b;
			}
			void tick(int64_t) override
			{
				if (!motion.landed()) return;
				if (!motion.trace.slips.empty()) app.sound(Sounds::Slip);
				if (motion.trace.taken >= 0) app.sound(Sounds::Take);
				if (motion.trace.ripened) app.sound(Sounds::Ripen);
				last = motion.trace;
				if (answering) { answering = false; moves--; show(); }
				else judge();
				app.refresh();
			}
			int waitMs(int64_t) const override { return motion.active() ? 10 : motion.pending() ? 1 : 1000; }

			void drawBottom(Panel& p) override
			{
				BoardLook look;
				if (last.end >= 0) look.last = &last;
				look.hint = hinted;
				if (done && now.chief(z.start.turn) >= 0) look.won = now.chief(z.start.turn);
				const Position& hands = motion.active() ? motion.before : now;
				drawPlate(p, 94, tr("Other side"), !z.start.turn, 0, hands.peels[!z.start.turn], true, false);
				drawPlate(p, 350, tr("You"), z.start.turn, 0, hands.peels[z.start.turn], true, !done && now.turn == z.start.turn && !motion.active());
				const bool strong = done || wrong;
				const auto lines = p.wrap(say(), strong ? 19 : 17, 248, 2, strong);
				int y = 138 + (54 - (int)lines.size() * 25) / 2;
				for (auto& l : lines) { p.label(BoardInput::SIDE + 4, y, l, strong ? 19 : 17, 248, wrong ? theme.warn : done ? theme.accent : theme.ink, strong, 0); y += 25; }
				tiles.draw(p);
				drawTable(p, now, input, motion, look);
			}
			void drawTop(Panel& p) override
			{
				drawHead(p, tr("Puzzle {1}", std::to_string(n + 1)), "");
				p.label(20, 70, task(z.moves), 30, 600, theme.accent, true, 0);
				// a banana for each move: eaten once it's been made
				for (int i = 0; i < z.moves; i++) p.piece(i < z.moves - moves + (done ? moves : 0) ? PEEL : Honey, 320 - z.moves * 34 + i * 68, 122, 64);
				drawCard(p, 16, 204, 608, 158);
				for (int k = 0; k < KINDS; k++)
				{
					const int x = 20 + k * 120;
					drawPiece(p, k, z.start.turn, true, x + 24, 214, 72);
					p.label(x + 2, 294, tr(kindName(k)), 15, 116, theme.ink, true, 0);
					int ly = 316;
					for (auto& l : p.wrap(tr(kindWays(k)), 13, 114, 2)) { p.label(x + 2, ly, l, 13, 116, theme.dim, false, 0); ly += 19; }
				}
				int y = 380;
				for (auto& l : p.wrap(tr("A win is the chief taken, or your own chief in the other camp where nothing can take it."), 16, 560, 2)) { p.label(40, y, l, 16, 560, theme.dim, false, 0); y += 26; }
				drawHint(p, 20, 446, done ? tr("B  Back") : tr("X  Get a peel ready"), 15, 600, 0);
			}

		private:
			bool mayMove() const { return !done && !checking && !motion.active() && now.turn == z.start.turn; }
			void show() { input.show(now, mayMove()); fill(); }
			std::string say() const
			{
				if (done) return helped ? tr("Solved, with a hint") : tr("Solved!");
				if (wrong) return tr("Not that one. Try again!");
				if (checking) return tr("Thinking");
				if (!mayMove()) return "";
				return moves == 1 ? std::string(tr("One move left")) : tr("{1} moves left", std::to_string(moves));
			}
			void played()
			{
				const bool carried = input.dropped();
				const Move m = input.take();
				fill();
				if (!m) { app.refresh(); return; }
				go(m, carried);
			}
			void go(const Move& m, bool carried)
			{
				app.thinker.cancel();	// (a hint that's still being looked for was for the position before)
				wrong = false;
				hinted = {};
				before = now;
				lastBefore = last;
				begin(m, carried);
			}
			void begin(const Move& m, bool carried)
			{
				motion.begin(now, m, carried, app.store.set.fast);
				app.sound(m.peel ? Sounds::Peel : Sounds::Piece);
				now.play(m);
				show();
				app.refresh();
			}
			// is it still won within the moves that are left?
			void judge()
			{
				if (now.end() != End::None) { if (now.winner() == z.start.turn) solved(); else missed(); return; }
				checking = true;
				auto found = std::make_shared<Thought>();
				app.thinker.ask([p = now, deep = moves * 2, found](Brain& b, const std::atomic<bool>& stop) { *found = b.think(p, {}, {deep, 0}, &stop); }, [this, found] {
					checking = false;
					const int need = movesToWin(-found->score - 1);
					if (!need || need > moves) { missed(); return; }
					if (moves == 1) { solved(); return; }	// (the chief is in the camp, and nothing can take it)
					answering = true;
					begin(found->move, false);
				});
			}
			void missed()
			{
				wrong = true;
				now = before;
				last = lastBefore;
				app.sound(Sounds::Wrong);
				show();
				app.refresh();
			}
			void solved()
			{
				done = true;
				input.rest();
				app.sound(Sounds::Solved);
				if (!helped && app.records.solved.insert(n + 1).second) app.save([r = app.records] { return r.save(); });
				show();
				tiles.chosen = 0;
				app.refresh();
			}
			void peel()
			{
				if (!mayMove()) return;
				if (!input.canPeel()) { app.toast(tr("No peel in your hand. Take a banana to get one")); return; }
				input.peel();
				fill();
				app.refresh();
			}
			void hint()
			{
				if (!mayMove()) return;
				if (hinted) { const Move h = hinted; input.cancel(); go(h, false); return; }
				if (app.thinker.busy()) return;	// (it's being looked for)
				app.toast(tr("Thinking"), 800);
				auto found = std::make_shared<Thought>();
				app.thinker.ask([p = now, deep = moves * 2 + 2, found](Brain& b, const std::atomic<bool>& stop) { *found = b.think(p, {}, {deep, 0}, &stop); }, [this, found] {
					hinted = found->move;
					helped = true;
					wrong = false;
					input.cancel();
					fill();
					app.refresh();
				});
			}
			void restart()
			{
				app.thinker.cancel();
				checking = answering = done = wrong = helped = false;
				motion.stop();
				now = z.start;
				moves = z.moves;
				hinted = {};
				last = {};
				input.cancel();
				show();
				app.refresh();
			}
			void fill()
			{
				const int chosen = tiles.chosen, X = BoardInput::SIDE, w = 124, h = 68, y0 = 196, y1 = y0 + h + 6;
				tiles.all.clear();
				auto add = [&](int x, int y, int wide, const std::string& t, Icon i, std::function<void()> f) -> Tile& {
					tiles.all.push_back({{x, y, wide, h}, t, "", std::move(f), 15});
					tiles.all.back().small = true;
					return tiles.all.back().with(i);
				};
				if (done)
				{
					const int next = (n + 1) % (int)puzzles().size();
					add(X, y0, 256, tr("Next puzzle"), Icon::Play, [this, next] { app.go(puzzleScreen(app, next)); }).first();
					add(X, y1, w, tr("Once more"), Icon::Again, [this] { restart(); });
					add(X + w + 8, y1, w, tr("All puzzles"), Icon::Puzzle, [this] { app.go(puzzlesScreen(app)); });
				}
				else
				{
					Tile& t = add(X, y0, w, tr("Leave a peel"), Icon::None, [this] { peel(); });
					t.with([](Panel& p, SDL_Rect r) { p.piece(PEEL, r.x, r.y, r.w); });
					t.on = input.peelReady();
					t.off = !mayMove() || !input.canPeel();
					add(X + w + 8, y0, w, hinted ? tr("Play it") : tr("Hint"), Icon::Star, [this] { hint(); }).off = !mayMove();
					add(X, y1, w, tr("From the start"), Icon::Again, [this] { restart(); });
					add(X + w + 8, y1, w, tr("All puzzles"), Icon::Puzzle, [this] { app.go(puzzlesScreen(app)); });
				}
				tiles.chosen = done ? std::clamp(chosen, 0, (int)tiles.all.size() - 1) : -1;
			}
			const int n;
			const Puzzle z;
			Position now, before;
			int moves;	// left
			Move hinted;
			Trace last, lastBefore;
			bool done = false, wrong = false, helped = false, answering = false, checking = false;
			BoardInput input;
			Motion motion;
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> puzzlesScreen(App& a) { return std::make_unique<List>(a); }
	std::unique_ptr<Screen> puzzleScreen(App& a, int number) { return std::make_unique<Solve>(a, number); }
}
