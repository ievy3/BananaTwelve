#include "sound.h"
#include "applog.h"
#include "lang.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace app
{
	constexpr float TURN = 6.2831853f;

	// one note: in within a millisecond and a half, then dying away, down to nothing at its end
	static void note(std::vector<float>& w, float ms, float hertz, float peak)
	{
		constexpr float RATE = Sounds::RATE;
		const size_t n = (size_t)(ms * RATE / 1000);
		for (size_t i = 0; i < n; i++)
		{
			const float t = i / RATE, left = (n - i) / (float)n;
			const float loud = std::min(1.f, t / .0015f) * std::exp(-3.f * i / n) * std::min(1.f, left * 5);
			w.push_back(peak * loud * (std::sin(TURN * hertz * t) + .22f * std::sin(2 * TURN * hertz * t)));
		}
	}
	static void rest(std::vector<float>& w, float ms) { w.resize(w.size() + (size_t)(ms * Sounds::RATE / 1000)); }
	// wood on wood: the knock itself, which is mostly noise, and the board that sounds after it, never in tune
	static void knock(std::vector<float>& w, float ms, float hertz, float peak)
	{
		constexpr float RATE = Sounds::RATE;
		const size_t n = (size_t)(ms * RATE / 1000);
		uint32_t dice = 1;
		float soft = 0;
		for (size_t i = 0; i < n; i++)
		{
			const float t = i / RATE, left = (n - i) / (float)n;
			dice = dice * 1664525 + 1013904223;
			soft += ((dice >> 16) / 32768.f - 1 - soft) * .35f;
			const float body = std::exp(-t * 70) * (std::sin(TURN * hertz * t) + .5f * std::sin(TURN * hertz * 2.76f * t) * std::exp(-t * 60));
			w.push_back(peak * std::min(1.f, t / .0004f) * std::min(1.f, left * 5) * (.62f * body + .8f * soft * std::exp(-t * 260)));
		}
	}

	// a tone that slides from one pitch to another
	static void glide(std::vector<float>& w, float ms, float from, float to, float peak)
	{
		constexpr float RATE = Sounds::RATE;
		const size_t n = (size_t)(ms * RATE / 1000);
		float at = 0;
		for (size_t i = 0; i < n; i++)
		{
			const float k = i / (float)n, left = 1 - k;
			at += TURN * (from + (to - from) * k * k) / RATE;
			w.push_back(peak * std::min(1.f, i / (.004f * RATE)) * std::min(1.f, left * 5) * (std::sin(at) + .2f * std::sin(2 * at)));
		}
	}

	const std::vector<float>& Sounds::wave(Kind k)
	{
		static const std::vector<std::vector<float>> all = [] {
			std::vector<std::vector<float>> a(KINDS);
			note(a[Move], 28, 1320, .22f);
			note(a[Choose], 45, 880, .30f);
			note(a[Choose], 85, 1320, .34f);
			note(a[Back], 45, 880, .30f);
			note(a[Back], 85, 587, .36f);
			for (const float f : {523.f, 659.f, 784.f}) note(a[Begin], 95, f, .34f);
			note(a[Begin], 260, 1047, .38f);
			knock(a[Piece], 90, 410, .75f);
			knock(a[Take], 45, 520, .60f);
			knock(a[Take], 110, 350, .85f);
			glide(a[Peel], 110, 520, 300, .30f);
			glide(a[Slip], 260, 420, 1250, .32f);
			knock(a[Slip], 90, 300, .70f);
			for (const float f : {784.f, 1047.f, 1319.f}) note(a[Ripen], 65, f, .28f);
			note(a[Ripen], 220, 1568, .30f);
			knock(a[Danger], 60, 410, .60f);
			note(a[Danger], 90, 587, .36f);
			note(a[Danger], 150, 554, .38f);
			note(a[Draw], 130, 659, .34f);
			note(a[Draw], 280, 659, .36f);
			note(a[Lose], 150, 523, .36f);
			note(a[Lose], 150, 440, .36f);
			note(a[Lose], 380, 349, .42f);
			for (const float f : {523.f, 659.f, 784.f, 1047.f}) note(a[Win], 90, f, .34f);
			rest(a[Win], 40);
			note(a[Win], 90, 784, .32f);
			note(a[Win], 420, 1047, .40f);
			rest(a[Right], 90);
			note(a[Right], 60, 988, .26f);
			note(a[Right], 150, 1319, .30f);
			rest(a[Wrong], 90);
			note(a[Wrong], 90, 311, .42f);
			note(a[Wrong], 190, 233, .48f);
			rest(a[Solved], 90);
			for (const float f : {784.f, 988.f, 1175.f}) note(a[Solved], 70, f, .30f);
			note(a[Solved], 300, 1568, .34f);
			return a;
		}();
		return all[k];
	}

	void Sounds::level(const std::string& s)
	{
		std::string l = s.empty() ? systemSetting("sounds", "on") : s;
		gain = l == "off" || l == "no" || l == "false" || l == "0" ? 0 : l == "quiet" ? .4f : 1;
		// (left open, silent, from then on: each start of a stream starts the RG DS Plus's amplifiers again, and a start can
		// leave a speaker mute)
		if (gain > 0) open();
	}

	void Sounds::open()
	{
		if (device || (tried && SDL_GetTicks() - triedAt < 5000)) return;
		tried = true;
		triedAt = SDL_GetTicks();
		SDL_AudioSpec want = {}, got = {};
		want.freq = RATE;
		want.format = AUDIO_S16SYS;
		want.channels = 2;
		want.samples = 1024;
		want.callback = [](void* self, Uint8* out, int bytes) {
			memset(out, 0, (size_t)bytes);
			((Sounds*)self)->mix((int16_t*)out, (size_t)bytes / 4);
		};
		want.userdata = this;
		if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) { logf("audio: %s", SDL_GetError()); return; }
		device = SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
		if (!device) { logf("audio: %s", SDL_GetError()); return; }
		logf("audio: %s, %d Hz, %d samples", SDL_GetCurrentAudioDriver(), got.freq, got.samples);
		SDL_PauseAudioDevice(device, 0);
	}

	void Sounds::close()
	{
		if (device) SDL_CloseAudioDevice(device);
		device = 0;
	}

	// (nothing is kept for later: what found no device would all be heard at once with the first that's there)
	void Sounds::play(Kind k)
	{
		if (k == None || gain <= 0) return;
		open();
		if (!device) return;
		const auto& w = wave(k);
		std::lock_guard<std::mutex> g(m);
		voices[next] = {&w, 0, gain};
		next = (next + 1) % VOICES;
	}

	void Sounds::mix(int16_t* out, size_t n)
	{
		std::lock_guard<std::mutex> g(m);
		for (auto& v : voices)
		{
			if (!v.wave) continue;
			const size_t end = std::min(n, v.wave->size() - v.at);
			for (size_t i = 0; i < end; i++)
			{
				const int s = (int)std::lround((*v.wave)[v.at + i] * v.gain * 32767);
				for (int c = 0; c < 2; c++) out[i * 2 + c] = (int16_t)std::clamp(out[i * 2 + c] + s, -32768, 32767);
			}
			v.at += end;
			if (v.at == v.wave->size()) v.wave = nullptr;
		}
	}
}
