#pragma once
#include "game/match.h"
#include "gfx.h"
#include "input.h"
#include "touch.h"
#include <cstdint>
#include <memory>

namespace app
{
	class App;

	// What's on both panels at a time. All of it on the main thread; times are bootMs().
	class Screen
	{
	public:
		explicit Screen(App& a) : app(a) {}
		virtual ~Screen() = default;
		virtual void press(Button) {}	// a press, or a held direction again
		virtual bool pointer(Pointer::Kind, int, int) { return false; }	// the bottom panel, in units; true: it looks different now
		virtual void lid(bool) {}	// closed, open
		virtual void woke() {}	// after a sleep, which bootMs() has gone on through
		virtual void tick(int64_t) {}
		virtual int waitMs(int64_t) const { return 1000; }	// how long nothing will change by itself
		virtual bool playing() const { return false; }	// a game is under way: updates wait
		virtual void drawTop(Panel&) = 0;
		virtual void drawBottom(Panel&) = 0;

	protected:
		App& app;
	};

	std::unique_ptr<Screen> homeScreen(App& a);
	std::unique_ptr<Screen> setupScreen(App& a, bool two);	// a new game: against the computer, or for two
	std::unique_ptr<Screen> playScreen(App& a, const Match& m);	// one that begins, or goes on
	std::unique_ptr<Screen> puzzlesScreen(App& a);
	std::unique_ptr<Screen> puzzleScreen(App& a, int number);
	std::unique_ptr<Screen> recordsScreen(App& a);
	std::unique_ptr<Screen> rulesScreen(App& a);
	std::unique_ptr<Screen> settingsScreen(App& a);
	std::unique_ptr<Screen> languageScreen(App& a);
	std::unique_ptr<Screen> aboutScreen(App& a);
}
