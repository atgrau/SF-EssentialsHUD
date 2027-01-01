// SPDX-License-Identifier: GPL-3.0-or-later
// Checks what can be checked without the game, and draws the bars to an SVG
#include "../src/credits.h"

#include <format>
#include <fstream>
#include <iostream>
#include <sstream>

int failures = 0;
void Check(bool a_ok, const char* a_what)
{
	std::cout << (a_ok ? "ok    " : "FAIL  ") << a_what << '\n';
	failures += !a_ok;
}

std::uint32_t FillColor(const Layout& a_layout) { return a_layout.rects.back().color; }

// Only the statuses
Layout TimerLayout(const Settings& s, const Timer (&a_timers)[kKinds])
{
	State state;
	std::ranges::copy(a_timers, state.timers);
	return MakeLayout(s, state);
}

int main(int argc, char** argv)
{
	const std::filesystem::path out = argc > 1 ? argv[1] : ".";
	const Settings              defaults;
	// Without the empty bars, the panel and the curve, to look at the other parts one by one
	const auto d = [] { Settings s; s.showEmpty = false; s.backgroundOpacity = 0; s.curve = 0; return s; }();

	const auto shipped = LoadSettings("EssentialsHUD.ini");
	Check(shipped.x == d.x && shipped.y == d.y && shipped.scale == d.scale && shipped.width == d.width && shipped.restBarHeight == d.restBarHeight && shipped.iconSize == d.iconSize && shipped.showRest == d.showRest && shipped.contrabandSize == d.contrabandSize && shipped.barHeight == d.barHeight &&
			  shipped.textSize == d.textSize && shipped.enabled == d.enabled && shipped.showTime == d.showTime &&
			  shipped.showIcons == d.showIcons && shipped.showEmpty == defaults.showEmpty && shipped.showInVehicle == d.showInVehicle &&
			  shipped.showBelowMinutes == d.showBelowMinutes && shipped.opacity == d.opacity && shipped.backgroundOpacity == defaults.backgroundOpacity && shipped.curve == defaults.curve &&
			  shipped.showContraband == d.showContraband && shipped.showWeight == d.showWeight && shipped.showWeightAbove == d.showWeightAbove &&
			  shipped.weightOrangeAbove == d.weightOrangeAbove && shipped.weightRedAbove == d.weightRedAbove && shipped.showSuit == d.showSuit && shipped.showSuitBelow == d.showSuitBelow && shipped.style == d.style && shipped.interference == d.interference && shipped.linesOpacity == d.linesOpacity &&
			  shipped.showLocalTime == d.showLocalTime && shipped.showUniversalTime == d.showUniversalTime && shipped.clock24 == d.clock24 && shipped.showAid == d.showAid && shipped.maxAid == d.maxAid && shipped.showAddiction == d.showAddiction && shipped.showCredits == d.showCredits && shipped.creditsX == d.creditsX && shipped.creditsY == d.creditsY && shipped.creditsSize == d.creditsSize && shipped.showInShip == d.showInShip && shipped.shipX == d.shipX && shipped.shipY == d.shipY &&
			  shipped.orangeBelow == d.orangeBelow && shipped.redBelow == d.redBelow && shipped.green == d.green && shipped.orange == d.orange && shipped.red == d.red,
		"shipped .ini equals the defaults");
	{
		std::ofstream(out / "t.ini") << "[HUD]\n FX = 100 ; note\nbShowIcons=0\nsRed = #0000ff\nsGreen = zzz\nfScale = abc\nfTextSize = 9999\nfShowBelowMinutes=5\n";
		auto s = LoadSettings(out / "t.ini");
		s.showEmpty = false;
		s.backgroundOpacity = 0;
		Check(s.x == 100 && !s.showIcons && s.red == 0xFF && s.showBelowMinutes == 5, "changed values are read");
		Check(s.green == d.green && s.scale == d.scale && s.textSize == 100, "bad values are ignored or limited");
		Check(LoadSettings(out / "missing.ini").y == d.y, "missing file gives the defaults");
		Check(TimerLayout(s, { { 301, 900 }, {}, {} }).rects.empty(), "hidden above fShowBelowMinutes");
		Check(!TimerLayout(s, { { 300, 900 }, {}, {} }).rects.empty(), "shown below fShowBelowMinutes");
	}
	{
		// The menu of OSF Settings has every option, with the same defaults
		std::ifstream file("osf/schemas/essentialshud.json");
		std::string   menu(std::istreambuf_iterator<char>(file), {});
		std::erase(menu, '\r');
		auto       s = defaults;
		int        count = 0;
		bool       same = true;
		const auto check = [&](const char* a_key, const std::string& a_default) {
			const auto start = menu.find(std::format("\"key\": \"{}\"", a_key));
			const auto end = menu.find("\"key\"", start + 1);
			const auto entry = start == std::string::npos ? "" : menu.substr(start, end - start);
			const auto value = std::format("\"default\": {}", a_default);
			const auto ok = entry.contains(value + ",") || entry.contains(value + "\n");
			if (!ok)
				std::cout << "      " << a_key << " is not in the menu with " << a_default << '\n';
			same = same && ok;
			count++;
		};
		ForEachSetting(s, [&](const char* a_key, auto& a_value, auto...) {
			using T = std::remove_reference_t<decltype(a_value)>;
			if constexpr (std::is_same_v<T, std::uint32_t>)
				check(a_key, std::format("\"{:06X}\"", a_value));
			else if constexpr (std::is_same_v<T, int>)
				check(a_key, std::format("\"{}\"", a_value));
			else
				check(a_key, std::format("{}", a_value));
		});
		std::size_t keys = 0;
		for (auto at = menu.find("\"key\""); at != std::string::npos; at = menu.find("\"key\"", at + 1))
			keys++;
		Check(same && count == 47 && keys == 47, "the menu has the same options and defaults");
	}
	{
		std::ofstream(out / "t.ini") << "fX = 100\nfY = 200\n";
		std::ofstream(out / "custom.ini") << "\xEF\xBB\xBF" << "fx = 300\nfScale = abc\n";
		const auto s = LoadSettings(out / "t.ini", out / "custom.ini");
		Check(s.x == 300 && s.y == 200 && s.scale == defaults.scale, "the custom .ini goes first, and only for what it has");
		Check(LoadSettings(out / "t.ini", out / "missing.ini").x == 100, "without a custom .ini, the normal one");
		Check(LoadSettings(out / "missing.ini", out / "custom.ini").x == 300, "only a custom .ini");
	}
	Check(FormatTime(3600) == "60:00" && FormatTime(0.2f) == "0:01" && FormatTime(754.5f) == "12:35" && FormatTime(7200) == "120:00", "times");
	Check(TimerLayout(d, { {}, {}, {} }).rects.empty(), "nothing without statuses");
	Check(FillColor(TimerLayout(d, { {}, { 500, 900 }, {} })) == d.green, "green");
	Check(FillColor(TimerLayout(d, { {}, { 400, 900 }, {} })) == d.orange, "orange");
	Check(FillColor(TimerLayout(d, { {}, { 100, 900 }, {} })) == d.red, "red");
	Check(TimerLayout(d, { {}, { 450, 900 }, {} }).rects.back().w * 2 == TimerLayout(d, { {}, { 900, 900 }, {} }).rects.back().w, "half the time, half the bar");

	Check(std::string(kIcons[kRest][0].path) != kIcons[kRest][1].path && TimerLayout(d, { {}, {}, { 900, 1440, 1 } }).icons[0].icon == &kIcons[kRest][1], "rest with a partner: its own icon");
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
		Check(MakeLayout(s, state).Empty(), "suit not known: nothing");
		state.suit = 1;
		Check(MakeLayout(s, state).labels[kSuitText].text == "100%", "suit full: shown too");
		s.showSuitBelow = 99;
		Check(MakeLayout(s, state).Empty(), "fShowSuitBelow = 99: not when it is full");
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
		auto  s = d;
		State state;
		state.addiction.suppressed = 300;
		Check(MakeLayout(s, state).Empty(), "suppressed, but no addiction: nothing");
		state.addiction = { "Stimulants Addiction" };
		const auto alone = MakeLayout(s, state);
		Check(alone.icons.size() == 1 && alone.icons[0].color == s.red && alone.labels[kAddictionText].text == "Stimulants Addiction", "addiction: in red");
		state.addiction.suppressed = 299.5f;
		const auto suppressed = MakeLayout(s, state);
		Check(suppressed.icons[0].color == s.orange && suppressed.labels[kAddictionText].text == "5:00  Stimulants Addiction", "addiction suppressed: in orange, with the time left");
		state.localHour = 14;
		state.aids = { { "Amp", 95 } };
		const auto all = MakeLayout(s, state);
		Check(all.labels[kFirstAidText].y + s.textSize * 1.2 < all.labels[kAddictionText].y && all.labels[kAddictionText].y + s.textSize * 1.2 < all.labels[kLocalText].y, "addiction between the clock and the aid effects");
		state.localHour = -1;
		state.aids.clear();
		s.showAddiction = false;
		Check(MakeLayout(s, state).Empty(), "bShowAddiction = 0 hides it");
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
	{
		// Any combination: the panel ends at the same place, on the left and at the bottom
		auto s = d;
		s.showEmpty = false;
		s.curve = 0;
		s.backgroundOpacity = 40;
		bool fixed = true;
		for (int mask = 1; mask < 256; mask++) {
			State state;
			for (int i = 0; i < kKinds; i++)
				if (mask & (1 << i))
					state.timers[i] = { 500, 900 };
			if (mask & 8)
				state.load = { 100, 200 };
			if (mask & 16)
				state.suit = 1;
			state.contraband = mask & 32;
			if (mask & 64)
				state.localHour = 14;
			if (mask & 128)
				state.aids = { { "Amp", 95 } };
			const auto layout = MakeLayout(s, state);
			const auto& panel = layout.rects.front();
			double      left = 1e9, lowest = -1e9;
			for (const auto& icon : layout.icons) {
				left = std::min(left, icon.x + icon.scale * icon.icon->left);
				lowest = std::max(lowest, icon.y + icon.scale * icon.icon->bottom);
			}
			const auto end = panel.y + panel.h;
			fixed = fixed && std::abs(panel.x + 8) < 1e-9 && left < 6 && end >= 5 && end <= 8 + 1e-9 && lowest <= 1e-9;
			if (mask & 32 || mask & 3)
				fixed = fixed && std::abs(end - 8) < 1e-9;
		}
		Check(fixed, "whatever is hidden, no holes at the bottom or on the left");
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
		auto  s = d;
		State state;
		Check(MakeLayout([&] { auto p = s; p.backgroundOpacity = 40; return p; }(), state).Empty(), "no panel with nothing to show");
		state.timers[kFood] = { 500, 900 };
		state.load = { 100, 200 };
		state.aids = { { "A very long name of a medicine", 95 } };
		s.backgroundOpacity = 40;
		s.style = kVisor;
		const auto straight = MakeLayout(s, state);
		const auto& panel = straight.rects.front();
		const auto& aid = straight.labels[kFirstAidText];
		Check(panel.color == 0 && panel.y < aid.y && panel.y + panel.h > 0 && panel.x + panel.w > aid.x + aid.text.size() * s.textSize * 0.6, "the panel is behind everything");
		const auto same = TextMatrix(straight, aid, s.textSize);
		Check(std::abs(same.a - 1) < 1e-9 && std::abs(same.b) < 1e-9 && std::abs(same.d - 1) < 1e-9 && std::abs(same.x - aid.x) < 1e-9 && std::abs(same.y - aid.y) < 1e-9, "fCurve = 0: flat");
		s.curve = 45;
		const auto bent = MakeLayout(s, state);
		const auto height = [&](double a_x) { return Curved(bent, a_x, 0).y - Curved(bent, a_x, -100).y; };
		Check(height(0) > height(100) && height(100) > height(200) && Curved(bent, 0, 0).y > Curved(bent, 200, 0).y && !(bent == straight), "curve: bigger and lower near the side");
		s.curve = -45;
		const auto other = MakeLayout(s, state);
		Check(std::abs(Curved(other, s.width, 0).y - Curved(bent, 0, 0).y) < 1e-9 && std::abs(s.width - Curved(other, s.width - 50, 0).x - Curved(bent, 50, 0).x) < 1e-9, "curve below 0: the other way round");
		s.curve = 100;
		const auto most = MakeLayout(s, state);
		bool order = true;
		for (int i = -10; i < 400; i++)
			order = order && Curved(most, i + 1, 0).x > Curved(most, i, 0).x;
		Check(order, "curve = 100: nothing folds over itself");
	}

	{
		auto  s = d;
		State state;
		state.load = { 100, 200 };
		state.aids = { { "Amp", 95 } };
		s.curve = 50;
		s.style = kBasic;
		const auto basic = MakeLayout(s, state);
		Check(basic.curve == 0 && ScreenLines(basic).empty() && MakeInterference(basic, 3, 100).rects.empty(), "iStyle = 1: flat, no lines");
		s.style = kVisor;
		const auto visor = MakeLayout(s, state);
		Check(visor.curve == 50 && ScreenLines(visor).empty() && MakeInterference(visor, 3, 100).rects.empty(), "iStyle = 2: curved, no lines");
		s.style = kScreen;
		const auto screen = MakeLayout(s, state);
		Check(screen.curve == 50 && !ScreenLines(screen).empty() && MakeInterference(screen, 3, 0).rects.empty(), "iStyle = 3: curved, with lines; fInterference = 0 stops it");

		s.linesOpacity = 0;
		Check(ScreenLines(MakeLayout(s, state)).size() == 8, "fLinesOpacity = 0: only the corners");

		const auto& p = screen.panel;
		bool        inside = true;
		const auto  check = [&](const std::vector<Rect>& a_rects) {
			for (const auto& r : a_rects)
				inside = inside && r.x >= p.x - 1e-9 && r.y >= p.y - 1e-9 && r.x + r.w <= p.x + p.w + 1e-9 && r.y + r.h <= p.y + p.h + 1e-9 && r.alpha > 0 && r.alpha <= 1;
		};
		check(ScreenLines(screen));
		int glitches = 0, frames = 0;
		for (double time = 0; time < 600; time += 1.0 / 30, frames++) {
			const auto now = MakeInterference(screen, time, 100);
			check(now.rects);
			inside = inside && std::abs(now.shift) <= 5 && now.light >= 0.9 && now.light <= 1;
			glitches += now.shift != 0;
		}
		Check(inside, "the interference never leaves the panel");
		Check(glitches > 0 && glitches < frames / 10, "glitches are short");
		std::ofstream(out / "t.ini") << "iStyle = 3\nfInterference = 20\n";
		Check(LoadSettings(out / "t.ini").style == kScreen && LoadSettings(out / "t.ini").interference == 20, "iStyle and fInterference are read");
	}

	Check(FormatCredits(0) == "0" && FormatCredits(999) == "999" && FormatCredits(-1000) == "1 000" && FormatCredits(1234567) == "1 234 567", "credits in groups of three");
	{
		constexpr double kCounted = CreditsAnimation::kWait + CreditsAnimation::kCount, kEnd = kCounted + CreditsAnimation::kStay + CreditsAnimation::kFade;
		CreditsAnimation a;
		Check(!a.Update(0, 1000, true).visible && !a.Update(1, 1000, true).visible, "credits: the first total is not a change");
		const auto first = a.Update(2, 1250, true);
		Check(first.visible && first.total == 1000 && first.from == 1000 && first.to == 1250, "credits: starts with the old total");
		int  last = 1000;
		bool up = true;
		for (double t = 0; t < kCounted; t += 0.03) {
			const auto now = a.Update(2 + t, 1250, true).total;
			up = up && now >= last && now <= 1250;
			last = now;
		}
		Check(up && a.Update(2 + kCounted, 1250, true).total == 1250, "credits: counts up to the new total");
		Check(a.Update(2 + kEnd - 0.01, 1250, true).visible && !a.Update(2 + kEnd + 0.01, 1250, true).visible && !a.Update(20, 1250, true).visible, "credits: goes away, once");

		a.Update(30, 1200, true);
		const auto more = a.Update(30.5, 1100, true);
		Check(more.from == 1250 && more.to == 1100 && more.open == 1, "credits: two changes in a row are added");
		const auto middle = a.Update(31.2, 1100, true).total;
		const auto joined = a.Update(31.2, 2000, true);
		Check(middle < 1250 && middle > 1100 && joined.total == middle && joined.to == 2000, "credits: a change while counting goes on from there");

		CreditsAnimation shop;
		shop.Update(0, 1000, true);
		Check(!shop.Update(1, 900, false).visible && !shop.Update(5, 400, false).visible, "credits: nothing while the HUD is covered");
		const auto after = shop.Update(9, 400, true);
		Check(after.visible && after.from == 1000 && after.to == 400 && after.alpha == 0, "credits: all of it on leaving the shop");
		shop.Update(9.2, 400, false);
		Check(shop.Update(12, 400, true).from == 1000, "credits: interrupted before counting, shown again");
		Check(shop.Update(12.1, kCreditsNotKnown, true).to == 400, "credits: not known for a moment changes nothing");
		shop.Update(13, kCreditsForget, true);
		Check(!shop.Update(14, 50000, true).visible && shop.Update(15, 50001, true).visible, "credits: another game is not a change");

		auto s = defaults;
		for (const auto& [from, to] : { std::pair{ 9990, 10240 }, { 2147483647, 0 }, { 0, 5 } }) {
			bool fits = true, still = true;
			double icon = 0;
			for (double part = 0; part <= 1; part += 0.05) {
				const auto layout = MakeCreditsLayout(s, { true, from, to, from + static_cast<int>((double(to) - from) * part), part, 1, 1, 1 });
				if (part == 0)
					icon = layout.icons[0].x;
				still = still && layout.icons[0].x == icon;
				for (const auto& label : layout.labels)
					fits = fits && (label.text.empty() || (label.x > layout.panel.x && label.x + label.length < layout.panel.x + layout.panel.w && label.y > layout.panel.y));
			}
			Check(fits && still, "credits: inside the panel, and nothing moves while counting");
		}
		Check(MakeCreditsLayout(s, { true, 5, 9, 5, 0, 1, 1, 1 }).labels[kDeltaText].text == "+4" && MakeCreditsLayout(s, { true, 9, 5, 5, 0, 1, 1, 1 }).labels[kDeltaText].text == "-4", "credits: the sign of the change");
		Check(MakeCreditsLayout(s, {}).Empty(), "credits: nothing when they do not change");
	}

	std::ofstream svg(out / "bars.svg");
	svg << "<svg xmlns='http://www.w3.org/2000/svg' width='1400' height='400' viewBox='0 0 1600 400'><rect width='1600' height='400' fill='#56708a'/>";
	const Timer cases[][kKinds]{ { { 3500, 3600, 2 }, { 1500, 1800, 1 }, { 1300, 1440 } }, { { 1500, 3600, 2 }, { 100, 900, 0 }, { 600, 1440 } }, { { 850, 900, 0 }, { 7100, 7200, 2 }, { 1300, 1440, 1 } } };
	double      x = 15;
	for (const auto& [timers, style] : { std::pair{ cases[0], kVisor }, { cases[2], kVisor }, { cases[0], kBasic }, { cases[0], kScreen } }) {
		State state;
		state.localHour = 14.51f;
		state.universalHour = 9.26f;
		std::copy_n(timers, static_cast<int>(kKinds), state.timers);
		if (timers == cases[0]) {
			state.load = { 180, 230 };
			state.suit = 0.85f;
			state.contraband = true;
			state.aids = { { "Amp", 95 }, { "Heart+", 272 } };
			state.addiction = { "Stimulants Addiction", style == kBasic ? 272.0f : 0.0f };
		} else {
			state.load = { 2130, 2400 };
			state.suit = 1;
			state.contraband = true;
		}
		auto s = defaults;
		s.style = style;
		const auto layout = MakeLayout(s, state);
		svg << "<g transform='translate(" << x << ",350)'>";
		const auto color = [](std::uint32_t a_color) { return std::format("#{:06X}", a_color); };
		const auto draw = [&](const std::vector<Rect>& a_rects) { for (const auto& r : a_rects) {
			svg << "<polygon fill='" << color(r.color) << "' fill-opacity='" << r.alpha << "' points='";
			for (const auto& point : Outline(layout, r))
				svg << point.x << ',' << point.y << ' ';
			svg << "'/>";
		} };
		draw(layout.rects);
		for (const auto& g : layout.icons) {
			const auto open = "<path fill-rule='evenodd' fill='" + color(g.color) + "' d='";
			svg << open;
			std::istringstream path(g.icon->path);
			for (char command; path >> command;) {
				if (command == 'F') {
					svg << "'/>" << open;
					continue;
				}
				svg << command;
				for (int i = 0; i < (command == 'Q' ? 2 : 1); i++) {
					double a = 0, b = 0;
					path >> a >> b;
					const auto point = Curved(layout, g.x + a * g.scale, g.y + b * g.scale);
					svg << ' ' << point.x << ' ' << point.y;
				}
				svg << ' ';
			}
			svg << "'/>";
		}
		for (const auto& label : layout.labels) {
			if (label.text.empty())
				continue;
			const auto matrix = TextMatrix(layout, label, d.textSize);
			svg << "<text transform='matrix(" << matrix.a << ' ' << matrix.b << ' ' << matrix.c << ' ' << matrix.d << ' ' << matrix.x << ' ' << matrix.y << ")' y='" << d.textSize * 0.98 << "' font-family='Arial' font-size='" << d.textSize << "' fill='white'>" << label.text << "</text>";
		}
		draw(ScreenLines(layout));
		double time = 2;
		while (layout.screen && MakeInterference(layout, time, s.interference).shift == 0)
			time += 0.02;  // in a glitch
		draw(MakeInterference(layout, time, s.interference).rects);
		svg << "</g>";
		x += 400;
	}
	svg << "</svg>";
	return failures;
}
