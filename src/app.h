#pragma once
#include "ai/brain.h"
#include "clock.h"
#include "errands.h"
#include "game/records.h"
#include "gfx.h"
#include "jobs.h"
#include "screen.h"
#include "sound.h"
#include "store.h"
#include "updater.h"
#include <algorithm>
#include <functional>
#include <memory>
#include <string>

namespace app
{
	// What the screens share: the panels, the one who thinks, what's kept on the card, a short message
	// over everything, and the way from one screen to the next.
	class App
	{
	public:
		App(Panel& top, Panel& bottom, Uint32 evDone);
		void start(const std::string& stateDir);
		void end();	// closes the screen, and waits till all that was given aside() is done
		void press(Button b, bool down);
		void pointer(Pointer::Kind kind, float x, float y);	// 0..1 across the bottom panel
		void lid(bool closed);
		void woke();
		void done(const Jobs::Done& d) { if (d) d(); settle(); }	// a job's answer
		void tick();
		int waitMs() const;	// how long nothing will happen by itself
		void draw();	// the panels that changed
		bool quit = false, restart = false;	// restart: quit, and begin again with the update

		// for the screens
		void go(std::unique_ptr<Screen> s) { next = std::move(s); }	// once what's under way is done
		void toast(const std::string& s, int ms = 2500);
		void sound(Sounds::Kind k) { heard = std::max(heard, k); }	// (one at a time: the one that matters most)
		// done on a thread of its own, in order, so that a slow card holds nothing up. With copies of what it needs: what's here is the main thread's
		void aside(std::function<void()> f) { errands.run(std::move(f)); }
		void save(std::function<bool()> f);	// the same for what writes to the card. false: it couldn't, and that's said
		void saveSettings() { save([s = store] { return s.save(); }); }
		void saved() { errands.finish(); }	// waits till all that was given aside() is done
		bool holds(Button b) const { return downs >> (int)b & 1; }	// it's down now
		void refresh() { top.dirty = bottom.dirty = true; }
		void speak();	// the app's language, as it's set
		bool online() const { return wifi; }
		Panel &top, &bottom;
		Thinker thinker;	// the computer's moves, hints, and who stands better
		uint64_t dice();	// any number
		Store store;
		Records records;
		Sounds sounds;
		Updater updater;
		int homeChosen = -1;	// what was chosen there last; -1: nothing yet

	private:
		void lookAtWifi();
		void settle();	// goes to the next screen, if there is one
		void play();	// what sound() was told
		void unsaved();	// a save() has failed: it's said, once on each screen
		Uint32 evDone;
		uint64_t seed = 0;
		Jobs fetching;	// for the app's own updates
		Errands errands;
		Sounds::Kind heard = Sounds::None;
		bool backDown = false;	// a finger came down on the way back
		struct { int n = 0, most = 0; int64_t all = 0; } drawn;	// how long drawing takes, for the log
		int64_t turnedAt = 0;	// when this screen took the last one's place
		std::unique_ptr<Screen> screen, next;
		unsigned downs = 0;	// a bit for each button that's down
		Button held = Button::None;	// a direction, which is pressed again and again while it is
		int64_t heldAt = 0, repeatAt = 0, wifiAt = 0, toastUntil = 0, toastAt = 0;
		std::string toastText;
		bool warned = false, unsaid = false;	// that nothing can be saved: it's been said on this screen; it's still to be said
		bool wifi = false, shut = false, deaf = false;	// deaf: the finger on the panel came down on another screen
	};
}
