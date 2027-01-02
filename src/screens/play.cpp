#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/board.h"
#include "ui/tiles.h"
#include <algorithm>
#include <cmath>

namespace app
{
	namespace
	{
		constexpr int X = BoardInput::SIDE, WIDE = 256;
		constexpr int LOOK = 8;	// how far positions are looked at for the bar and the review

		// A game, against the computer or for two, and a look back at it once it's over.
		class Play : public Screen
		{
		public:
			Play(App& a, const Match& kept) : Screen(a), m(kept)
			{
				input.turn(m.setup.mine);	// (for two as well: who sat at the bottom stays there when the colors change)
				if (!m.plies()) app.sound(Sounds::Begin);
				at = m.plies();
				show();
				fill();
				// (the turn itself begins with the first tick: the page before this one is still there, and stops the thinker as it goes)
			}
			~Play() override { app.thinker.cancel(); }
			bool playing() const override { return !m.over(); }

			void press(Button b) override
			{
				if (m.over() && motion.pending()) return;	// (the last move is still on its way)
				if (!menu.all.empty())
				{
					if (b == Button::B || b == Button::Start) closeMenu();
					else menu.press(b);
					return;
				}
				if (m.over())
				{
					if (b == Button::L || b == Button::R) step(b == Button::L ? -1 : 1);
					else if (b == Button::B) app.go(homeScreen(app));
					else tiles.press(b);
					return;
				}
				switch (b)
				{
				case Button::X: peel(); return;
				case Button::Y: hint(); return;
				case Button::L: takeBack(); return;
				case Button::Start: openMenu(); return;
				default: break;
				}
				if (input.press(b)) { played(); return; }
				if (b == Button::B) openMenu();
			}

			bool pointer(Pointer::Kind k, int x, int y) override
			{
				if (m.over() && motion.pending()) return false;
				if (!menu.all.empty()) return menu.pointer(k, x, y);
				const bool a = tiles.pointer(k, x, y), b = menu.all.empty() && !m.over() && input.pointer(k, x, y);
				if (!m.over()) tiles.chosen = -1;	// (the d-pad is the board's)
				if (b) played();
				return a || b;
			}

			void lid(bool closed) override
			{
				shut = closed;
				if (closed) hold(); else resume();
			}

			void tick(int64_t now) override
			{
				// (a handheld that slept: that time isn't the player's)
				if (endsAt && now - tickedAt > 3000) endsAt += now - tickedAt;
				tickedAt = now;
				if (!begun) { begun = true; turnBegins(); app.refresh(); }
				if (motion.landed())
				{
					const Trace& t = motion.trace;
					if (!t.slips.empty()) app.sound(Sounds::Slip);
					if (t.taken >= 0) app.sound(Sounds::Take);
					if (t.ripened) app.sound(Sounds::Ripen);
					turnBegins();
					app.refresh();
				}
				if (reply && now >= replyAt && !motion.active() && menu.all.empty()) { const Move r = reply; reply = {}; make(r, false); }
				if (endsAt)
				{
					const int s = (int)((endsAt - now + 999) / 1000);
					if (s != shownSecond) { shownSecond = s; if (s <= 5 && s > 0) app.sound(Sounds::Move); app.refresh(); }
					if (now >= endsAt)
					{
						endsAt = 0;
						m.stop(End::Time, !m.now().turn);
						finish();
					}
				}
			}
			int waitMs(int64_t now) const override
			{
				if (!begun) return 1;
				if (motion.pending()) return motion.active() ? 10 : 1;
				if (reply && menu.all.empty()) return (int)std::clamp<int64_t>(replyAt - now, 5, 1000);
				return endsAt ? 100 : 1000;
			}

			void drawTop(Panel& p) override;
			void drawBottom(Panel& p) override;

		private:
			int below() const { return input.sideBelow(); }
			bool mayMove() const { return !m.over() && m.person() && !motion.active() && menu.all.empty() && !reply; }
			void show() { input.show(m.position(at), mayMove()); }

			// ---- the turns

			void turnBegins()
			{
				at = m.plies();
				hinted = {};
				if (m.over()) { finish(); return; }
				show();
				danger = -1;
				camped = false;
				if (m.person())
				{
					const Position& p = m.now();
					const int mine = p.chief(p.turn), theirs = p.chief(!p.turn);
					camped = theirs >= 0 && theirs / COLS == camp(p.turn);
					if (app.store.set.warn && mine >= 0 && p.attacked(mine, !p.turn)) danger = mine;
					if (camped) danger = theirs;	// (the one to take is marked, not the one to guard: taking it wins)
					if (danger >= 0) app.sound(Sounds::Danger);
					if (m.setup.clock) { left = m.setup.clock * 1000LL; endsAt = 0; resume(); }	// (after a move taken back the clock still runs, for the one before)
				}
				think();
				fill();
			}

			// what the position is worth, and after it the computer's move if it's to move
			void think()
			{
				const bool moves = !m.person();
				const bool bar = app.store.set.odds && m.worth(m.plies()) == Match::UNKNOWN;
				if (!moves && !bar) return;
				const int64_t since = bootMs();
				auto found = std::make_shared<std::pair<Thought, Move>>();
				app.thinker.ask([p = m.now(), seen = m.seen(), level = m.setup.level, dice = app.dice(), moves, bar, found](Brain& b, const std::atomic<bool>& stop) {
					if (bar) found->first = b.think(p, seen, {LOOK, 250}, &stop);
					if (moves && !stop) found->second = playAs(b, level, p, seen, dice, &stop);
				}, [this, found, since, moves, bar, ply = m.plies()] {
					if (bar && found->first.move) m.worth(ply, m.now().turn ? -found->first.score : found->first.score);
					// (not at once: one wants to see whose turn it is)
					if (moves && found->second) { reply = found->second; replyAt = since + (app.store.set.fast ? 250 : 700); }
					app.refresh();
				});
			}

			void played()
			{
				const bool carried = input.dropped();
				if (const Move mv = input.take()) make(mv, carried);
				fill();
				app.top.dirty = true;
			}

			void make(const Move& mv, bool carried)
			{
				const Position before = m.now();
				if (!m.play(mv)) return;
				begun = true;
				app.thinker.cancel();
				endsAt = 0;
				hinted = {};
				danger = -1;
				camped = false;
				motion.begin(before, mv, carried, app.store.set.fast);
				app.sound(mv.peel ? Sounds::Peel : Sounds::Piece);
				at = m.plies();
				show();
				if (m.over()) count(); else keep();
				fill();
				app.refresh();
			}
			void keep() { app.save([dir = app.store.folder(), copy = m] { return keepMatch(dir, copy); }); }
			// at once when it's over, whatever is pressed next
			void count()
			{
				if (counted) return;
				counted = true;
				app.records.count(m);
				app.save([dir = app.store.folder(), copy = m, r = app.records] { const bool kept = keepMatch(dir, copy); return r.save() && kept; });
			}

			void finish()
			{
				endsAt = 0;
				danger = -1;
				camped = false;
				hinted = {};
				app.thinker.cancel();
				at = m.plies();
				menu.all.clear();
				tiles.cancel();	// (a finger that's down was on another button)
				input.rest();
				show();
				count();
				app.sound(m.winner() < 0 ? Sounds::Draw : m.setup.two || m.winner() == m.setup.mine ? Sounds::Win : Sounds::Lose);
				fill();
				tiles.chosen = 0;
				app.refresh();
				lookBack();
			}

			// once it's over every position is looked at again, one after another
			void lookBack()
			{
				int next = -1;
				if (best.empty()) best.resize((size_t)m.plies() + 1);
				for (int i = 0; i < m.plies() && next < 0; i++) if (!best[(size_t)i]) next = i;
				if (next < 0) { analysed = true; app.refresh(); return; }
				auto found = std::make_shared<Thought>();
				auto seen = m.seen();
				seen.resize((size_t)next + 1);
				app.thinker.ask([p = m.position(next), seen, found](Brain& b, const std::atomic<bool>& stop) { *found = b.think(p, seen, {LOOK + 1, 400}, &stop); },
					[this, found, next] {
						best[(size_t)next] = found->move ? found->move : m.moves()[(size_t)next];
						if (found->move) m.worth(next, m.position(next).turn ? -found->score : found->score);
						app.top.dirty = true;
						if (next == at) app.bottom.dirty = true;
						lookBack();
					});
			}
			// what the move that led to that position cost, as a share of the chances to win
			float cost(int ply) const
			{
				if (ply < 1) return 0;
				if (ply == m.plies() && (m.end() == End::Resigned || m.end() == End::Agreed || m.end() == End::Time)) return 0;	// (not that move's doing)
				const int a = m.worth(ply - 1), b = worthAt(ply);
				if (a == Match::UNKNOWN || b == Match::UNKNOWN) return 0;
				const float d = chance(a) - chance(b);
				return m.position(ply - 1).turn ? -d : d;
			}
			int worthAt(int ply) const
			{
				if (ply == m.plies() && m.over() && m.winner() >= 0) return m.winner() ? -WIN : WIN;
				if (ply == m.plies() && m.over()) return 0;
				return m.worth(ply);
			}

			// in the review: was there a move that's clearly better than the one played from there?
			bool better(int ply) const { return ply < m.plies() && ply < (int)best.size() && best[(size_t)ply] && best[(size_t)ply] != m.moves()[(size_t)ply] && cost(ply + 1) > .05f; }

			void step(int d)
			{
				at = std::clamp(at + d, 0, m.plies());
				show();
				fill();
				app.refresh();
			}

			// ---- what the buttons do

			void peel()
			{
				if (!mayMove()) return;
				if (!m.now().slippery) { app.toast(tr("This game is without peels")); return; }
				if (!input.canPeel()) { app.toast(tr("No peel in your hand. Take a banana to get one")); return; }
				input.peel();
				fill();
				app.refresh();
			}

			void hint()
			{
				if (!mayMove()) return;
				if (hinted) { const Move h = hinted; input.cancel(); make(h, false); return; }
				auto found = std::make_shared<Thought>();
				app.thinker.ask([p = m.now(), seen = m.seen(), found](Brain& b, const std::atomic<bool>& stop) { *found = b.think(p, seen, {20, 900}, &stop); }, [this, found] {
					if (!found->move) return;
					if (m.worth(m.plies()) == Match::UNKNOWN) m.worth(m.plies(), m.now().turn ? -found->score : found->score);
					hinted = found->move;
					m.hints++;
					keep();	// (so that it counts after a visit to the first page too)
					input.cancel();
					fill();
					app.refresh();
				});
				app.toast(tr("Thinking"), 800);
			}

			void takeBack()
			{
				if (m.over() || motion.pending() || !m.person()) return;
				if (!m.canTakeBack()) { app.toast(tr("There is nothing to take back")); return; }
				app.thinker.cancel();
				reply = {};
				m.takeBack();
				input.cancel();
				keep();
				turnBegins();
				app.refresh();
			}

			void again()
			{
				Match next(m.again());
				app.go(playScreen(app, next));
			}

			// ---- the menu

			void hold() { if (endsAt) { left = std::max<int64_t>(1000, endsAt - tickedAt); endsAt = 0; } }
			void resume() { if (m.setup.clock && !m.over() && m.person() && !motion.active() && menu.all.empty() && !shut && !endsAt) { tickedAt = bootMs(); endsAt = tickedAt + left; shownSecond = -1; } }
			void openMenu()
			{
				hold();
				input.cancel();
				menu.all = {{{20, 62, 332, 60}, tr("Go on"), "", [this] { closeMenu(); }, 20}};
				menu.all[0].with(Icon::Play).first();
				int y = 130;
				auto add = [&](const char* title, Icon i, std::function<void()> f) { menu.all.push_back({{20, y, 332, 58}, title, "", std::move(f), 18}); menu.all.back().with(i); y += 66; };
				if (m.setup.two)
				{
					add(tr("Turn the board"), Icon::Flip, [this] { input.turn(!below()); closeMenu(); });
					add(tr("Agree on a draw"), Icon::Draw, [this] { stop(End::Agreed, -1); });
				}
				add(tr("Give up"), Icon::Flag, [this] { stop(End::Resigned, m.setup.two ? !m.now().turn : !m.setup.mine); });
				add(tr("Start again"), Icon::Again, [this] { Setup s = m.setup; app.go(playScreen(app, Match(s))); });
				add(tr("To the first page"), Icon::Home, [this] { app.go(homeScreen(app)); });
				menu.chosen = 0;
				show();
				app.refresh();
			}
			void closeMenu()
			{
				menu.all.clear();
				show();
				resume();
				fill();
				app.refresh();
			}
			void stop(End e, int winner)
			{
				menu.all.clear();
				reply = {};
				if (!m.plies()) { app.go(homeScreen(app)); return; }	// (nothing has happened yet)
				m.stop(e, winner);
				motion.stop();
				finish();
			}

			// ---- the buttons beside the board

			void fill()
			{
				const int chosen = tiles.chosen;
				tiles.all.clear();
				const int w = (WIDE - 8) / 2, h = 68, y0 = 196, y1 = y0 + h + 6;
				auto add = [&](int x, int y, int wide, const std::string& t, Icon i, std::function<void()> f) -> Tile& {
					tiles.all.push_back({{x, y, wide, h}, t, "", std::move(f), 15});
					tiles.all.back().small = true;
					return tiles.all.back().with(i);
				};
				if (m.over())
				{
					add(X, y0, w, tr("Play again"), Icon::Again, [this] { again(); }).first();
					add(X + w + 8, y0, w, tr("First page"), Icon::Home, [this] { app.go(homeScreen(app)); });
					add(X, y1, w, tr("Earlier"), Icon::Left, [this] { step(-1); }).off = at == 0;
					add(X + w + 8, y1, w, tr("Later"), Icon::Right, [this] { step(1); }).off = at == m.plies();
				}
				else
				{
					const bool mine = mayMove();
					if (m.now().slippery)
					{
						Tile& t = add(X, y0, w, tr("Leave a peel"), Icon::None, [this] { peel(); });
						t.with([](Panel& p, SDL_Rect r) { p.piece(PEEL, r.x, r.y, r.w); });
						t.on = input.peelReady();
						t.off = !mine || !input.canPeel();
					}
					add(m.now().slippery ? X + w + 8 : X, y0, m.now().slippery ? w : WIDE, hinted ? tr("Play it") : tr("Hint"), Icon::Star, [this] { hint(); }).off = !mine;
					add(X, y1, w, tr("Take back"), Icon::Undo, [this] { takeBack(); }).off = !m.canTakeBack() || motion.active();
					add(X + w + 8, y1, w, tr("Menu"), Icon::Menu, [this] { openMenu(); });
				}
				tiles.chosen = m.over() ? std::clamp(chosen, 0, (int)tiles.all.size() - 1) : -1;
			}

			// what's said between the two baskets
			struct Said { std::string text; bool strong = false; };
			Said status() const
			{
				if (m.over() && at == m.plies())
				{
					if (m.winner() < 0) return {tr("Drawn"), true};
					if (!m.setup.two) return {m.winner() == m.setup.mine ? tr("You win!") : tr("You lost"), true};
					return {tr("{1} wins!", sideName(m.setup, m.winner())), true};
				}
				if (m.over())
				{
					const float c = cost(at);
					if (at && c > .35f) return {tr("A big mistake"), true};
					if (at && c > .15f) return {tr("A mistake"), true};
					return {tr("Move {1} of {2}", std::to_string(at), std::to_string(m.plies())), false};
				}
				if (motion.active()) return {""};
				if (!m.person()) return {tr("{1} is thinking", sideName(m.setup, m.now().turn))};
				if (camped) return {m.now().attacked(danger, m.now().turn) ? tr("The chief is in your camp! Take it now") : tr("The chief is in your camp, and nothing can take it"), true};
				if (danger >= 0) return {tr("Your chief is in danger!"), true};
				if (input.peelReady()) return {tr("A peel will stay where you leave")};
				if (input.selected() >= 0) return {tr("Tap where it should go")};
				return {m.setup.two ? tr("{1} to move", sideName(m.setup, m.now().turn)) : tr("Your move")};
			}

			Match m;
			BoardInput input;
			Motion motion;
			Tiles tiles, menu;
			Move reply, hinted;
			std::vector<Move> best;	// of each position, once it's over
			int64_t replyAt = 0, endsAt = 0, left = 0, tickedAt = 0;
			int at = 0;	// the position that's shown
			int danger = -1, shownSecond = -1;
			bool camped = false, counted = false, analysed = false, shut = false, begun = false;
		};

		void Play::drawBottom(Panel& p)
		{
			const bool seeing = at > 0 && !motion.active();
			Trace last;
			if (seeing) last = m.position(at - 1).trace(m.moves()[(size_t)at - 1]);
			BoardLook look;
			if (seeing) look.last = &last;
			look.danger = danger;
			look.hint = !m.over() ? hinted : better(at) ? best[(size_t)at] : Move{};
			if (m.over() && at == m.plies() && m.winner() >= 0) look.won = m.now().chief(m.winner());
			const Position& now = m.position(at);
			const Position& hands = motion.active() ? motion.before : now;
			for (const bool above : {true, false})
			{
				const int side = above ? !below() : below();
				const bool computer = !m.setup.two && side != m.setup.mine;
				drawPlate(p, above ? 94 : 350, sideName(m.setup, side), side, computer ? m.setup.level : 0, hands.peels[side], m.now().slippery, !m.over() && m.now().turn == side && !motion.active());
			}
			const Said s = status();
			const auto lines = p.wrap(s.text, s.strong ? 19 : 17, WIDE - 8, 2, s.strong);
			int y = 138 + (54 - (int)lines.size() * 25) / 2;
			for (auto& l : lines) { p.label(X + 4, y, l, s.strong ? 19 : 17, WIDE - 8, s.strong ? (danger >= 0 || camped ? theme.warn : theme.accent) : theme.ink, s.strong, 0); y += 25; }
			tiles.draw(p);
			drawTable(p, now, input, motion, look);	// (last: what a finger carries is over everything)
			if (menu.all.empty()) return;
			p.fill(0, 0, W, H, {0, 0, 0, 150});
			drawCard(p, 8, 8, 356, menu.all.back().r.y + menu.all.back().r.h + 4);
			p.label(24, 20, tr("Menu"), 21, 320, theme.ink, true);
			menu.draw(p);
		}

		void Play::drawTop(Panel& p)
		{
			const Setup& s = m.setup;
			drawHead(p, s.two ? tr("Two players") : tr("Against {1}", tr(levelName(s.level))), m.over() ? "" : tr("Move {1}", std::to_string(m.plies() + 1)));
			// the two sides
			for (int i = 0; i < 2; i++)
			{
				const int side = i ? !below() : below(), x = 16 + i * 308;
				const bool turn = !m.over() && m.now().turn == side, computer = !s.two && side != s.mine;
				drawCard(p, x, 66, 300, 76);
				if (turn) p.ring(x, 66, 300, 76, 14, 3, theme.accent);
				if (computer) p.monkey(s.level, x + 8, 72, 64);
				else { p.disc(x + 40, 104, 26, board::EDGE[side]); p.disc(x + 40, 104, 22, board::PLATE_LOW[side]); p.piece(Chief, x + 20, 84, 40); }
				p.label(x + 80, 74, sideName(s, side), 20, 210, theme.ink, true);
				const int first = s.two ? 0 : s.mine;	// whose the row's first number is
				const int won = s.won[side != (s.two ? s.mine : first)];
				std::string sub = side == 0 ? tr("Begins") : tr("Second");
				if (s.won[0] + s.won[1] + s.drawn) sub = tr("{1} won", std::to_string(won)) + "  \u00B7  " + sub;
				if (s.clock && turn && endsAt) p.label(x + 80, 104, clockText(endsAt - bootMs()), 22, 210, endsAt - bootMs() < 10000 ? theme.warn : theme.accent, true);
				else p.label(x + 80, 106, sub, 15, 210, theme.dim);
			}
			int y = 152;
			if (m.over())
			{
				// how it went: the chances of whoever sits at the bottom, from the first move to the last
				const bool end = at == m.plies();
				if (end)
				{
					const Said w = status();
					p.label(20, y + 2, w.text, 28, 600, theme.accent, true, 0);
					p.label(20, y + 42, endReason(m), 17, 600, theme.ink, false, 0);
				}
				else
				{
					const float c = cost(at);
					p.label(20, y + 2, status().text, 24, 600, c > .15f ? theme.warn : theme.ink, true, 0);
					// (the heading is about the move that led here, the dots are about the next one)
					p.label(20, y + 42, better(at) ? tr("The dots show a better move than the one played next") : c > .15f ? tr("One move back, the dots show what was better") : at < (int)best.size() && best[(size_t)at] && cost(at + 1) <= .05f ? tr("The next move was a good one") : "", 16, 600, theme.dim, false, 0);
				}
				constexpr int GX = 24, GY = 234, GW = 592, GH = 176;
				drawCard(p, GX - 8, GY - 8, GW + 16, GH + 16);
				p.fill(GX, GY + GH / 2, GW, 1, theme.line);
				const int n = std::max(1, m.plies());
				for (int i = 0; i <= m.plies(); i++)
				{
					const int v = worthAt(i), x0 = GX + GW * i / (n + 1), x1 = GX + GW * (i + 1) / (n + 1);
					if (v == Match::UNKNOWN) continue;
					float c = chance(v);
					if (below()) c = 1 - c;
					const int h = (int)std::lround((c - .5f) * GH), gap = x1 - x0 > 5 ? 2 : 0;
					const int side = h >= 0 ? below() : !below();
					const SDL_Color ink = theme.light ? board::EDGE[side] : board::PLATE_LOW[side];
					p.fill(x0, h >= 0 ? GY + GH / 2 - h : GY + GH / 2, std::max(1, x1 - x0 - gap), std::max(2, std::abs(h)), ink);
					if (cost(i) > .15f) p.disc((x0 + x1) / 2 - gap / 2, GY + GH - 6, 4, theme.warn);
					if (i == at) p.frame(x0 - 2, GY - 2, x1 - x0 - gap + 4, GH + 4, 2, theme.ink);
				}
				p.label(20, 424, analysed ? tr("A bar for each move: who stood better. Dots: mistakes") : tr("Looking at the moves"), 15, 600, theme.dim, false, 0);
				drawHint(p, 20, 448, tr("L/R  Through the moves"), 15, 600, 0);
				return;
			}
			if (app.store.set.odds)
			{
				// (the newest that's known: it doesn't jump back while it's being thought about)
				int v = Match::UNKNOWN;
				for (int i = m.plies(); i >= std::max(0, m.plies() - 2) && v == Match::UNKNOWN; i--) v = m.worth(i);
				float c = v == Match::UNKNOWN ? .5f : chance(v);
				if (below()) c = 1 - c;
				p.label(20, y, tr("Who stands better"), 15, 200, theme.dim);
				drawOdds(p, 228, y + 3, 392, c, below());
				y += 30;
			}
			// how each piece moves
			drawCard(p, 16, y, 608, 158);
			for (int k = 0; k < KINDS; k++)
			{
				const int x = 20 + k * 120;
				drawPiece(p, k, below(), true, x + 24, y + 10, 72);
				p.label(x + 2, y + 90, tr(kindName(k)), 15, 116, theme.ink, true, 0);
				int ly = y + 112;
				for (auto& l : p.wrap(tr(kindWays(k)), 13, 114, 2)) { p.label(x + 2, ly, l, 13, 116, theme.dim, false, 0); ly += 19; }
			}
			y += 168;
			// the last moves, the newest at the right
			const int n = m.plies(), most = 5, from = std::max(0, n - most);
			if (!n)
			{
				const auto lines = p.wrap(s.rule != Rule::Classic ? tr("Take a banana and you have its peel. X, then a move: it stays behind, and whoever steps on it slides") : tr("Take the chief, or bring yours into the other camp"), 16, 600, 2);
				for (size_t i = 0; i < lines.size(); i++) p.label(20, y + 46 - 13 * (int)lines.size() + 26 * (int)i, lines[i], 16, 600, theme.dim, false, 0);
				return;
			}
			p.label(20, y, tr("Last moves"), 14, 300, theme.dim);
			y += 24;
			for (int i = from; i < n; i++)
			{
				const Move& mv = m.moves()[(size_t)i];
				const Position& b = m.position(i);
				const Trace t = b.trace(mv);
				const int x = 16 + (i - from) * 122;
				drawCard(p, x, y, 118, 84);
				if (i == n - 1) p.ring(x, y, 118, 84, 14, 2, theme.accent);
				drawPiece(p, mv.drop() ? mv.kind() : Position::kind(b.at[(size_t)mv.from]), b.turn, b.turn == below(), x + 6, y + 8, 44);
				if (t.taken >= 0) { p.icon(Icon::Close, x + 53, y + 23, 14, theme.warn); drawPiece(p, t.taken, !b.turn, b.turn != below(), x + 70, y + 8, 44); }
				else if (mv.peel) p.piece(PEEL, x + 70, y + 10, 40);
				else if (mv.drop()) p.icon(Icon::Plus, x + 76, y + 18, 24, theme.faint);
				else if (!t.slips.empty()) p.piece(PEEL, x + 70, y + 10, 40, 120);
				std::string way = mv.drop() ? tr("put on {1}", cellName(mv.to)) : cellName(mv.from) + " \u2192 " + cellName(t.end);
				p.label(x + 4, y + 57, way, 14, 110, theme.dim, false, 0);
			}
		}
	}
	std::unique_ptr<Screen> playScreen(App& a, const Match& m) { return std::make_unique<Play>(a, m); }
}
