// The app itself: its version, a new one where there's a place for them, who made what's in it.
#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include "version.h"

namespace app
{
	namespace
	{
		class AboutPage : public Screen
		{
		public:
			explicit AboutPage(App& a) : Screen(a) { fill(); }
			void press(Button b) override
			{
				if (b == Button::B) app.go(settingsScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawTop(Panel& p) override
			{
				const std::string v = std::string("v") + VERSION + " (" + COMMIT + ")";
				const int vw = p.width(v, 14);
				p.logo(20, 14, 96);
				p.label(134, 12, APP, 27, 476 - vw, theme.ink, true);
				p.text(W - 20 - vw, 22, v, 14, theme.dim);
				p.label(134, 50, tr("Made by {1}", AUTHOR), 17, 486, theme.ink);
				p.label(134, 78, "GPL-3.0-or-later", 14, 486, theme.dim);
				drawCard(p, 16, 124, 608, 314);
				p.label(34, 134, tr("Made with"), 17, 572, theme.accent, true);
				// (as packaging/licenses/THIRD-PARTY.txt has them)
				static const struct { const char *what, *who, *licence; } PARTS[] = {
					{"BananaChess", "Noctil Patchworks", "GPL 3+"},
					{"Twinana", "Noctil Patchworks", "GPL 3+"},
					{"banana-os-app-dev-guide", "tonywei92", "MIT"},
					{"stb_image", "Sean Barrett", "MIT"},
					{"Noto Sans CJK", "Adobe, Google", "OFL 1.1"},
					{"DejaVu Sans", "DejaVu, Bitstream, Tavmjong Bah", "Bitstream Vera"}};
				int y = 170;
				for (auto& part : PARTS)
				{
					const int w = p.width(part.licence, 14);
					p.label(34, y, part.what, 16, 226, theme.ink);
					p.label(266, y + 1, part.who, 15, 330 - w, theme.dim);
					p.text(606 - w, y + 2, part.licence, 14, theme.dim);
					y += 37;
				}
				p.label(20, 446, tr("The licenses are in {1}", std::string("share/") + APP_ID + "/licenses"), 14, W - 40, theme.dim);
			}
			void drawBottom(Panel& p) override
			{
				fill();
				drawHead(p, updates ? tr("About and updates") : tr("About"), tr("B  Back"));
				tiles.draw(p);
				if (!updates) { notes(p); return; }
				if (app.updater.state() == Updater::Loading)
				{
					p.round(90, 148, 516, 8, 4, fade(theme.ink, 40));
					p.round(90, 148, std::max(8, 516 * app.updater.loaded() / 100), 8, 4, theme.accent);
				}
				int y = 306;
				for (auto& l : p.wrap(note(), 17, 560, 3)) { p.label(40, y, l, 17, 560, theme.dim, false, 0); y += 26; }
			}

		private:
			// what stands here as long as there's no place for new versions
			static void notes(Panel& p)
			{
				const struct { Icon icon; std::string what, more; } NOTES[] = {
					{Icon::NoWifi, tr("Everything works without Wi-Fi"), tr("The app connects to nothing and sends nothing.")},
					{Icon::Robot, tr("The computer plays fair"), tr("It knows the same board as you do, and thinks on this handheld alone.")},
					{Icon::Check, tr("Your game and your records are kept"), tr("On the card in {1}, also when the app is removed.", std::string("home/.config/") + APP_ID)}};
				drawCard(p, 16, 66, 608, 328);
				int y = 82;
				for (auto& n : NOTES)
				{
					p.disc(58, y + 42, 24, fade(theme.accent, 34));
					p.icon(n.icon, 45, y + 29, 26, theme.accent);
					p.label(100, y, n.what, 19, 506, theme.ink, true);
					int at = y + 32;
					for (auto& l : p.wrap(n.more, 16, 500, 2)) { p.label(100, at, l, 16, 506, theme.dim); at += 24; }
					y += 102;
				}
			}
			std::string note() const
			{
				const Updater& u = app.updater;
				switch (u.state())
				{
				case Updater::Off: return tr("This copy can't update itself. New versions come from where it was installed.");
				case Updater::Found: return tr("{1} MB. Your settings, your records and your game stay as they are.", std::to_string((u.release.size + 500000) / 1000000));
				case Updater::Ready: return tr("The update is ready and is put in at the next start.");
				case Updater::Failed: return u.problem == "space" ? tr("There isn't enough space on the card.") : u.problem == "damaged" || u.problem == "unpack" ? tr("The download was damaged. Nothing was changed.") : tr("GitHub can't be reached. Check the Wi-Fi.");
				default: return "";
				}
			}
			void fill()
			{
				tiles.all.clear();
				if (updates) offer();
				tiles.all.push_back({{16, 408, 608, 60}, tr("Back"), "", [this] { app.go(settingsScreen(app)); }, 19});
				tiles.all.back().with(Icon::Left);
			}
			void offer()
			{
				const Updater& u = app.updater;
				std::string say, sub;
				Icon icon = Icon::Update;
				switch (u.state())
				{
				case Updater::Off: say = tr("Updates"); sub = tr("Not available"); break;
				case Updater::Looking: say = tr("Looking for a new version"); icon = Icon::Search; break;
				case Updater::Latest: say = tr("This is the newest version"); sub = std::string("v") + VERSION; icon = Icon::Check; break;
				case Updater::None: say = tr("Nothing has been released yet"); sub = std::string("v") + VERSION; icon = Icon::Check; break;
				case Updater::Found: say = tr("Download {1}", u.release.version); break;
				case Updater::Loading: say = tr("Downloading {1}", u.release.version); sub = std::to_string(u.loaded()) + "%"; break;
				case Updater::Ready: say = tr("Restart now"); icon = Icon::Again; break;
				case Updater::Failed: say = tr("Try again"); icon = Icon::Again; break;
				default: say = tr("Look for a new version"); icon = Icon::Search;
				}
				tiles.all = {
					{{16, 66, 608, 104}, say, sub, [this] {
						if (app.updater.state() == Updater::Ready) { app.restart = app.quit = true; return; }
						app.updater.press();
						app.refresh();
					}, 21},
					{{16, 184, 608, 92}, tr("Update by itself"), tr("New versions are fetched, and put in at the next start"), [this] {
						app.store.set.updates = !app.store.set.updates;
						app.saveSettings();
						app.refresh();
					}, 19}};
				tiles.all[0].with(icon);
				tiles.all[0].main = u.state() == Updater::Found || u.state() == Updater::Ready;
				tiles.all[0].off = u.state() == Updater::Off || u.state() == Updater::Looking || u.state() == Updater::Loading;
				tiles.all[1].with(Icon::Again).toggle = app.store.set.updates;
			}
			const bool updates = *repository();	// there's a place for them
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> aboutScreen(App& a) { return std::make_unique<AboutPage>(a); }
}
