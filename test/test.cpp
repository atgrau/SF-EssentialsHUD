// SPDX-License-Identifier: GPL-3.0-or-later
// Checks what can be checked without the game, and draws the bars to an SVG
#include "../src/afflictions.h"
#include "../src/layout.h"

#include <fstream>
#include <iostream>

int failures = 0;
void Check(bool a_ok, const char* a_what)
{
	std::cout << (a_ok ? "ok    " : "FAIL  ") << a_what << '\n';
	failures += !a_ok;
}

std::uint32_t FillColor(const Layout& a_layout) { return a_layout.rects.back().color; }

// Only the statuses and the afflictions
Layout TimerLayout(const Settings& s, const Timer (&a_timers)[kKinds], const std::vector<int>& a_afflictions = {})
{
	State state;
	std::ranges::copy(a_timers, state.timers);
	state.afflictions = a_afflictions;
	return MakeLayout(s, state);
}

int main(int argc, char** argv)
{
	const std::filesystem::path out = argc > 1 ? argv[1] : ".";
	const Settings              defaults;
	// Without the empty bars, to look at the other parts one by one
	const auto d = [] { Settings s; s.showEmpty = false; return s; }();

	const auto shipped = LoadSettings("EssentialsHUD.ini");
	Check(shipped.x == d.x && shipped.y == d.y && shipped.scale == d.scale && shipped.width == d.width && shipped.restBarHeight == d.restBarHeight && shipped.iconSize == d.iconSize && shipped.showRest == d.showRest && shipped.showAfflictions == d.showAfflictions && shipped.afflictionSize == d.afflictionSize && shipped.barHeight == d.barHeight &&
			  shipped.textSize == d.textSize && shipped.enabled == d.enabled && shipped.showTime == d.showTime &&
			  shipped.showIcons == d.showIcons && shipped.showEmpty == defaults.showEmpty && shipped.showInVehicle == d.showInVehicle &&
			  shipped.showBelowMinutes == d.showBelowMinutes && shipped.opacity == d.opacity && shipped.backgroundOpacity == d.backgroundOpacity &&
			  shipped.showContraband == d.showContraband && shipped.showWeight == d.showWeight && shipped.showWeightAbove == d.showWeightAbove &&
			  shipped.weightOrangeAbove == d.weightOrangeAbove && shipped.weightRedAbove == d.weightRedAbove && shipped.showSuit == d.showSuit &&
			  shipped.showLocalTime == d.showLocalTime && shipped.showUniversalTime == d.showUniversalTime && shipped.clock24 == d.clock24 && shipped.showAid == d.showAid && shipped.maxAid == d.maxAid && shipped.showInShip == d.showInShip && shipped.shipX == d.shipX && shipped.shipY == d.shipY &&
			  shipped.orangeBelow == d.orangeBelow && shipped.redBelow == d.redBelow && shipped.green == d.green && shipped.orange == d.orange && shipped.red == d.red,
		"shipped .ini equals the defaults");
	{
		std::ofstream(out / "t.ini") << "[HUD]\n FX = 100 ; note\nbShowIcons=0\nsRed = #0000ff\nsGreen = zzz\nfScale = abc\nfTextSize = 9999\nfShowBelowMinutes=5\n";
		auto s = LoadSettings(out / "t.ini");
		s.showEmpty = false;
		Check(s.x == 100 && !s.showIcons && s.red == 0xFF && s.showBelowMinutes == 5, "changed values are read");
		Check(s.green == d.green && s.scale == d.scale && s.textSize == 100, "bad values are ignored or limited");
		Check(LoadSettings(out / "missing.ini").y == d.y, "missing file gives the defaults");
		Check(TimerLayout(s, { { 301, 900 }, {}, {} }).rects.empty(), "hidden above fShowBelowMinutes");
		Check(!TimerLayout(s, { { 300, 900 }, {}, {} }).rects.empty(), "shown below fShowBelowMinutes");
	}
	Check(FormatTime(3600) == "60:00" && FormatTime(0.2f) == "0:01" && FormatTime(754.5f) == "12:35" && FormatTime(7200) == "120:00", "times");
	Check(TimerLayout(d, { {}, {}, {} }).rects.empty(), "nothing without statuses");
	Check(FillColor(TimerLayout(d, { {}, { 500, 900 }, {} })) == d.green, "green");
	Check(FillColor(TimerLayout(d, { {}, { 400, 900 }, {} })) == d.orange, "orange");
	Check(FillColor(TimerLayout(d, { {}, { 100, 900 }, {} })) == d.red, "red");
	Check(TimerLayout(d, { {}, { 450, 900 }, {} }).rects.back().w * 2 == TimerLayout(d, { {}, { 900, 900 }, {} }).rects.back().w, "half the time, half the bar");

	{
		auto s = d;
		s.showRest = false;
		Check(TimerLayout(s, { {}, {}, { 900, 1440 } }).Empty(), "bShowRest = 0 hides rest");
		Check(TimerLayout(d, { { 9.4f, 900 }, {}, {} }) == TimerLayout(d, { { 9.1f, 900 }, {}, {} }), "same second, same drawing");
	}

	{
		auto s = d;
		s.showEmpty = true;
		s.redBelow = 0;
		const auto empty = TimerLayout(s, { {}, {}, {} });
		Check(empty.icons.size() == 3 && empty.rects.size() == 3 && empty.icons[0].color == s.red, "bShowEmpty = 1: empty bars, red icons");
		const Timer off{ 0, 0, 0, false };
		Check(TimerLayout(s, { off, off, {} }).icons.size() == 1, "Sustenance off: only rest can be empty");
		Check(TimerLayout(s, { { 60, 900, 0, false }, off, {} }).icons.size() == 2, "Sustenance off: a running status is still shown");
	}
	{
		auto       s = d;
		Check(TimerLayout(s, { {}, {}, {} }, { 0, 0, 4 }).Empty(), "afflictions are off by default");
		s.showAfflictions = true;
		const auto layout = TimerLayout(s, { {}, {}, {} }, { 0, 0, 4 });
		Check(layout.icons.size() == 3 && layout.icons[2].color == kAfflictionIcons[4].color && !layout.Empty(), "afflictions without statuses");
		s.showAfflictions = false;
		Check(TimerLayout(s, { {}, {}, {} }, { 1 }).Empty(), "bShowAfflictions = 0 hides them");
	}

	{
		auto       s = d;
		const auto weight = [&](float a_current, float a_max) { State state; state.load = { a_current, a_max }; return MakeLayout(s, state); };
		Check(weight(100, 200).labels[kLoadText].text == "100/200" && FillColor(weight(100, 200)) == d.green, "weight");
		Check(FillColor(weight(190, 200)) == d.orange && FillColor(weight(200.9f, 200)) == d.orange && FillColor(weight(201, 200)) == d.red, "weight: orange near the limit, red above it");
		Check(weight(400, 200).rects.back().w == weight(200, 200).rects.back().w, "weight: the bar never goes past its end");
		Check(weight(10, 0).Empty(), "weight not known: nothing");
		s.showWeightAbove = 80;
		Check(weight(100, 200).Empty() && !weight(160, 200).Empty(), "fShowWeightAbove");
		s.showWeight = false;
		Check(weight(300, 200).Empty(), "bShowWeight = 0 hides it");
	}
	{
		auto  s = d;
		State state;
		state.suit = 0.996f;
		Check(MakeLayout(s, state).Empty(), "suit full: nothing");
		state.suit = 0.1f;
		Check(MakeLayout(s, state).labels[kSuitText].text == "10%" && FillColor(MakeLayout(s, state)) == d.red, "suit almost used up");
		s.showSuit = false;
		Check(MakeLayout(s, state).Empty(), "bShowSuit = 0 hides it");
	}
	{
		auto  s = d;
		State state;
		state.contraband = true;
		Check(MakeLayout(s, state).icons.size() == 1, "contraband");
		s.showContraband = false;
		Check(MakeLayout(s, state).Empty(), "bShowContraband = 0 hides it");
	}
	{
		auto  s = d;
		State state;
		for (int i = 0; i < 12; i++)
			state.aids.push_back({ "Amp", 60.0f + i });
		const auto four = MakeLayout(s, state);
		Check(four.icons.size() == 4 && four.labels[kFirstAidText].text == "1:00  Amp" && four.labels[kFirstAidText + 4].text.empty(), "aid effects, up to fMaxAid");
		s.maxAid = 8;
		s.showIcons = false;
		Check(!MakeLayout(s, state).labels[kTexts - 1].text.empty() && !MakeLayout(s, state).Empty(), "eight aid effects without icons");
		s.showAid = false;
		Check(MakeLayout(s, state).Empty(), "bShowAid = 0 hides them");
	}

	{
		State state;
		state.timers[kFood] = { 500, 900 };
		state.load = { 1234, 5678 };
		state.suit = 0.5f;
		const auto without = MakeLayout(d, state);
		state.timers[kRest] = { 500, 900 };
		const auto with = MakeLayout(d, state);
		Check(without.labels[kFood] == with.labels[kFood] && without.labels[kLoadText].y > with.labels[kLoadText].y, "no hole for the rest bar when it is not shown");
		Check(with.labels[kSuitText].x > with.labels[kLoadText].x + 9 * d.textSize * 0.6, "a long weight does not touch the suit");
	}
	Check(FormatHour(0, true) == "00:00" && FormatHour(14.51f, true) == "14:30" && FormatHour(23.999f, true) == "23:59" && FormatHour(24, true) == "00:00", "hours, 24");
	Check(FormatHour(0, false) == "12:00 AM" && FormatHour(12.5f, false) == "12:30 PM" && FormatHour(14.51f, false) == "2:30 PM", "hours, 12");
	{
		auto  s = d;
		State state;
		state.localHour = 14.51f;
		state.universalHour = 9.26f;
		const auto both = MakeLayout(s, state);
		Check(both.labels[kLocalText].text == "14:30" && both.labels[kUniversalText].text == "09:15 UT" && both.icons.size() == 1, "clock");
		s.showLocalTime = false;
		const auto universal = MakeLayout(s, state);
		Check(universal.labels[kLocalText].text.empty() && universal.labels[kUniversalText].x == both.labels[kLocalText].x, "only UT: in the first place");
		s.showUniversalTime = false;
		Check(MakeLayout(s, state).Empty(), "both times off");
	}

	{
		// Not constants, so that it runs like in the game
		int found[std::size(kAfflictionIcons)]{};
		int others = 0;
		for (volatile std::uint32_t id = 0x303900; id < 0x303A00; id = id + 1) {
			const auto type = AfflictionTypeOf(id);
			type >= 0 ? found[type]++ : others++;
		}
		Check(found[0] == 3 && found[1] == 2 && found[2] == 8 && found[3] == 5 && found[4] == 5 && others == 256 - 23, "every affliction has its icon");
		Check(AfflictionTypeOf(0x30398E) == 1 && AfflictionTypeOf(0x303997) == 3 && AfflictionTypeOf(0) == -1, "afflictions by type");
	}

	std::ofstream svg(out / "bars.svg");
	svg << "<svg xmlns='http://www.w3.org/2000/svg' width='1000' height='300' viewBox='0 0 900 270'><rect width='900' height='270' fill='#56708a'/>";
	const Timer cases[][kKinds]{ { { 3500, 3600, 2 }, { 1500, 1800, 1 }, { 1300, 1440 } }, { { 1500, 3600, 2 }, { 100, 900, 0 }, { 600, 1440 } }, { { 850, 900, 0 }, { 7100, 7200, 2 }, {} } };
	double      x = 15;
	for (const auto& timers : cases) {
		State state;
		state.localHour = 14.51f;
		state.universalHour = 9.26f;
		std::ranges::copy(timers, state.timers);
		if (x < 100) {
			state.load = { 180, 230 };
			state.suit = 0.85f;
			state.contraband = true;
			state.aids = { { "Amp", 95 }, { "Heart+", 272 } };
		} else if (x < 400) {
			state.load = { 243, 230 };
			state.suit = 0.12f;
		} else {
			state.load = { 2130, 2400 };
			state.contraband = true;
		}
		const auto layout = MakeLayout(d, state);
		svg << "<g transform='translate(" << x << ",215)'>";
		for (const auto& r : layout.rects) {
			char color[8];
			std::snprintf(color, sizeof(color), "#%06X", r.color);
			svg << "<rect x='" << r.x << "' y='" << r.y << "' width='" << r.w << "' height='" << r.h << "' fill='" << color << "' fill-opacity='" << r.alpha << "'/>";
		}
		for (const auto& g : layout.icons) {
			char color[8];
			std::snprintf(color, sizeof(color), "#%06X", g.color);
			svg << "<path fill-rule='evenodd' fill='" << color << "' transform='translate(" << g.x << "," << g.y << ") scale(" << g.scale << ")' d='";
			for (const char* c = g.icon->path; *c; c++) {
				if (*c == 'F')
					svg << "'/><path fill-rule='evenodd' fill='" << color << "' transform='translate(" << g.x << "," << g.y << ") scale(" << g.scale << ")' d='";
				else
					svg << *c;
			}
			svg << "'/>";
		}
		for (const auto& l : layout.labels)
			svg << "<text x='" << l.x << "' y='" << l.y + d.textSize * 0.98 << "' font-family='Arial' font-size='" << d.textSize << "' fill='white'>" << l.text << "</text>";
		svg << "</g>";
		x += 300;
	}
	svg << "</svg>";
	return failures;
}
