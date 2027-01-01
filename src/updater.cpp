#include "updater.h"
#include "applog.h"
#include "clock.h"
#include "lang.h"
#include "version.h"
#include <algorithm>

namespace app
{
	void Updater::start(const std::string& programDir, Jobs* j, std::function<void(const std::string&, int)> t, std::function<void()> c)
	{
		jobs = j;
		tell = std::move(t);
		changed = std::move(c);
		folder = *repository() ? appFolder(programDir) : "";
		if (folder.empty()) return;
		now = updateReady(folder) ? Ready : Idle;
		if (now == Idle) at = bootMs() + 6000;
		jobs->run([to = folder](Http&) -> Jobs::Done { tidyUpdate(to); return nullptr; });
	}

	void Updater::tick(int64_t t, bool automatic, bool quiet, bool online)
	{
		*hold = !quiet;
		if (quiet && !ready.empty()) { tell(tr("Version {1} is ready. It's put in at the next start.", ready), 5000); ready.clear(); }
		if (now == Loading && shown != *percent) { shown = *percent; changed(); }
		if (!at || t < at || !quiet || !online || !automatic) return;
		at = 0;
		if (now == Found) load(false);
		else if (now == Idle || now == Latest || now == None || now == Failed) look(false);
	}

	void Updater::later(const std::string& why)
	{
		// (what the network did may be over in a minute; what the release or the card did won't be, and each try fetches it all)
		static constexpr int64_t MINUTE = 60000, PAUSES[] = {MINUTE, 5 * MINUTE, 30 * MINUTE};
		const bool settled = why.empty() || why == "none" || why == "space" || why == "damaged" || why == "unpack";
		at = bootMs() + (settled ? 360 * MINUTE : PAUSES[std::min(fails, 2)]);
		fails = settled ? 0 : fails + 1;
	}

	void Updater::press()
	{
		at = 0;
		if (now == Found || (now == Failed && !release.version.empty())) load(true);
		else if (now == Idle || now == Latest || now == None || now == Failed) look(true);
	}

	void Updater::look(bool asked)
	{
		now = Looking;
		jobs->run([this, asked](Http& h) -> Jobs::Done {
			Release r;
			const std::string why = app::look(h, r);
			return [this, asked, r, why] {
				const bool news = why.empty() && compareVersions(r.version, VERSION) > 0;
				logf("update: %s", !why.empty() ? why.c_str() : (r.version + (news ? " is out" : " is the latest")).c_str());
				problem = why;
				release = news ? r : Release();
				now = news ? Found : why.empty() ? Latest : why == "none" ? None : asked ? Failed : Idle;
				if (!news) later(why);
				else at = asked ? bootMs() + 60000 : 1;	// (as soon as nobody is at a game; one who looks at it may press the button)
				changed();
			};
		});
		changed();
	}

	void Updater::load(bool asked)
	{
		now = Loading;
		*percent = shown = 0;
		jobs->run([this, asked, r = release, n = percent, wait = hold, to = folder](Http& h) -> Jobs::Done {
			const std::string why = fetch(h, to, r, *n, *wait);
			return [this, asked, why, v = r.version] {
				now = why.empty() ? Ready : Failed;
				problem = why;
				if (!why.empty() && why != "space") release = Release();	// (it can have been replaced: another try looks again)
				if (why.empty()) { ready = v; at = 0; }
				else later(why);
				if (!why.empty() && asked) tell(tr("The update couldn't be downloaded"), 4000);
				changed();
			};
		});
		changed();
	}
}
