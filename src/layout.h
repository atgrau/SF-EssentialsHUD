// SPDX-License-Identifier: GPL-3.0-or-later
// What to draw, without knowing how: main.cpp sends it to the game, test/ to an SVG
#pragma once
#include "icons.h"
#include "settings.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

enum Kind
{
	kFood,
	kDrink,
	kRest,
	kKinds
};

struct Timer
{
	float left = 0;   // seconds
	float total = 0;  // seconds
	int   level = 0;  // 0 to 2
	bool  available = true;  // false: the game cannot give this status now
};

struct Aid
{
	std::string name;
	float left = 0;  // seconds

	bool operator==(const Aid&) const = default;
};

struct Addiction
{
	std::string name;  // empty = none
	float suppressed = 0;  // seconds left without its symptoms, thanks to a medicine
};

struct Load
{
	float current = 0;
	float max = 0;  // 0 = not known
};

// Everything the game tells
struct State
{
	Timer            timers[kKinds];
	std::vector<Aid> aids;         // the first to end, first
	Addiction        addiction;
	Load             load;
	float            suit = -1;  // protection left, 0 to 1; below 0 = not known
	bool             contraband = false;
	float            localHour = -1;      // 0 to 24; below 0 = not known
	float            universalHour = -1;
};

struct Rect
{
	double x, y, w, h;
	std::uint32_t color;
	double alpha;  // 0 to 1

	bool operator==(const Rect&) const = default;
};

struct Glyph
{
	const Icon* icon;
	double x, y, scale;  // where the icon's own 0,0 goes
	std::uint32_t color;
	double alpha;

	bool operator==(const Glyph&) const = default;
};

struct Label
{
	std::string text;  // empty = hidden
	double x = 0;
	double y = 0;
	double w = 0;       // of its field
	double length = 0;  // of the text, more or less

	bool operator==(const Label&) const = default;
};

// The texts: one per kind, weight, suit, the two times, the addiction and the aid lines
inline constexpr int kMaxAids = 8;
inline constexpr int kLoadText = kKinds;
inline constexpr int kSuitText = kKinds + 1;
inline constexpr int kLocalText = kKinds + 2;
inline constexpr int kUniversalText = kKinds + 3;
inline constexpr int kAddictionText = kKinds + 4;
inline constexpr int kFirstAidText = kKinds + 5;
inline constexpr int kTexts = kFirstAidText + kMaxAids;

struct Layout
{
	std::vector<Rect>  rects;
	std::vector<Glyph> icons;
	Label              labels[kTexts];
	double             width = 0;
	double             curve = 0;
	bool               screen = false;  // the design with lines and interference
	double             lines = 0;       // how dark they are, 0 to 1
	Rect               panel{};         // around everything

	bool operator==(const Layout&) const = default;
	bool Empty() const { return rects.empty() && icons.empty() && std::ranges::all_of(labels, [](const Label& l) { return l.text.empty(); }); }
};

struct Point
{
	double x, y;
};

// Where a point of the flat layout goes on the curved display, as if it were on the
// inside of a visor: very stretched near the side of the screen, and flatter and flatter
// towards its middle. The bottom corner at the side does not move
inline Point Curved(const Layout& a_layout, double a_x, double a_y)
{
	constexpr double kEyes = -118;  // the height the rows bend around

	const auto strength = std::abs(a_layout.curve) / 50;
	const auto mirrored = a_layout.curve < 0;
	const auto x = mirrored ? a_layout.width - a_x : a_x;
	const auto t = x / a_layout.width;
	const auto bend = t < 1 ? 2 * t - t * t : 1;
	const auto side = 1 + strength * 0.28;
	const auto size = side / (1 + strength * 0.42 * bend);
	const auto newX = x * (1 + strength * 0.12 * (1 - std::min(t, 1.0)));
	return { mirrored ? a_layout.width - newX : newX, kEyes * side + (a_y - kEyes) * size - strength * 26 * bend };
}

inline std::string FormatTime(float a_seconds)
{
	// Rounded up, so it says 0:01 until the effect really ends
	const auto seconds = static_cast<int>(std::ceil(std::max(a_seconds, 0.0f)));
	char text[32];
	std::snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
	return text;
}

// Cut to the minute, as the game shows it
inline std::string FormatHour(float a_hour, bool a_24)
{
	const auto minutes = static_cast<int>(std::floor(a_hour * 60)) % (24 * 60);
	const auto hour = minutes / 60;
	char       text[32];
	if (a_24)
		std::snprintf(text, sizeof(text), "%02d:%02d", hour, minutes % 60);
	else
		std::snprintf(text, sizeof(text), "%d:%02d %s", (hour + 11) % 12 + 1, minutes % 60, hour < 12 ? "AM" : "PM");
	return text;
}

// 0,0 is the bottom left corner of the food and drink row. Everything else is stacked
// upwards from there, without holes for what is not shown; only the last row goes below:
//
//   (aid) 4:32  Name
//   (addiction) Name
//   (clock) 14:30  09:15 UT
//   (weight) 180/230  (suit) 85%
//   ===============   ==========
//   (rest) 20:00
//   ============================
//   =============  =============
//   (food) 28:12   (drink) 14:03
//   (contraband)
inline Layout MakeLayout(const Settings& s, const State& a_state)
{
	constexpr double kGap = 4;
	constexpr double kColumnGap = 10;
	constexpr double kContrabandGap = 12;  // below the food and drink row
	constexpr double kMargin = 8;  // of the dark panel, around everything

	Layout out;
	double top = 1e9, bottom = -1e9;  // what is used
	const auto use = [&](double a_top, double a_height) {
		top = std::min(top, a_top);
		bottom = std::max(bottom, a_top + a_height);
	};

	const auto textHeight = s.textSize * 1.2;
	const auto row = std::max(s.showIcons ? s.iconSize : 0.0, s.showTime ? textHeight : 0.0);
	const auto rowGap = row > 0 ? row + kGap : 0.0;
	const auto half = (s.width - kColumnGap) / 2;
	const auto right = half + kColumnGap;
	// The game's font is this wide, more or less
	const auto textWidth = [&](const std::string& a_text) { return a_text.size() * s.textSize * 0.6; };
	const auto slot = s.iconSize * 0.9;  // all the icons the same width, so that the texts stay in line
	const auto partText = s.showIcons ? slot + 5 : 0.0;
	double     y = 0;  // from here upwards everything is free

	// An icon with its text, and their bar
	const auto part = [&](int a_text, const Icon& a_icon, const std::string& a_value, double a_x, double a_rowTop, double a_barTop, double a_width, double a_height, double a_fraction, std::uint32_t a_color, std::uint32_t a_iconColor) {
		use(std::min(a_rowTop, a_barTop), std::max(a_rowTop + row, a_barTop + a_height) - std::min(a_rowTop, a_barTop));
		out.rects.push_back({ a_x, a_barTop, a_width, a_height, 0xFFFFFF, 0.25 });
		if (a_fraction > 0)
			out.rects.push_back({ a_x, a_barTop, a_width * a_fraction, a_height, a_color, 0.95 });

		if (s.showIcons) {
			const auto scale = s.iconSize / std::max(a_icon.bottom - a_icon.top, a_icon.right - a_icon.left);
			out.icons.push_back({ &a_icon, a_x + slot / 2 - scale * (a_icon.left + a_icon.right) / 2, a_rowTop + row / 2 - scale * (a_icon.top + a_icon.bottom) / 2, scale, a_iconColor, 1.0 });
		}
		if (s.showTime)
			out.labels[a_text] = { a_value, a_x + partText, a_rowTop + (row - textHeight) / 2, s.width };
	};

	bool shown[kKinds];
	for (int i = 0; i < kKinds; i++) {
		const auto& timer = a_state.timers[i];
		shown[i] = timer.left > 0 ? (s.showBelowMinutes <= 0 || timer.left <= s.showBelowMinutes * 60) : s.showEmpty && timer.available;
		shown[i] = shown[i] && (i != kRest || s.showRest);
	}

	const auto timerPart = [&](int a_kind, double a_x, double a_rowTop, double a_barTop, double a_width, double a_height) {
		if (!shown[a_kind])
			return;
		// In whole seconds, like the text: nothing to redraw in between
		const auto& timer = a_state.timers[a_kind];
		const auto  left = std::ceil(std::max(timer.left, 0.0f));
		const auto  fraction = timer.total > 0 ? std::clamp(static_cast<double>(left) / timer.total, 0.0, 1.0) : 0.0;
		const auto  percent = fraction * 100;
		const auto  color = fraction <= 0 || percent < s.redBelow ? s.red : percent < s.orangeBelow ? s.orange : s.green;
		part(a_kind, kIcons[a_kind][std::clamp(timer.level, 0, 2)], FormatTime(timer.left), a_x, a_rowTop, a_barTop, a_width, a_height, fraction, color, color);
	};

	// The lowest one: the bottom never moves, everything else goes on top
	if (s.showContraband && a_state.contraband) {
		const auto scale = s.contrabandSize / (kContrabandIcon.bottom - kContrabandIcon.top);
		y = -s.contrabandSize;
		out.icons.push_back({ &kContrabandIcon, -scale * kContrabandIcon.left, y - scale * kContrabandIcon.top, scale, kContrabandColor, 1.0 });
		use(y, s.contrabandSize);
		y -= kContrabandGap;
	}

	if (shown[kFood] || shown[kDrink]) {
		const auto rowTop = y - row;
		const auto bar = y - rowGap - s.barHeight;
		timerPart(kFood, 0, rowTop, bar, half, s.barHeight);
		timerPart(kDrink, shown[kFood] ? right : 0, rowTop, bar, half, s.barHeight);
		y = bar - (shown[kRest] ? 1 : 2) * kGap;
	}
	if (shown[kRest]) {
		const auto bar = y - s.restBarHeight;
		timerPart(kRest, 0, bar - rowGap, bar, s.width, s.restBarHeight);
		y = bar - rowGap - 2 * kGap;
	}

	const auto upperBar = y - s.barHeight;
	const auto upperRow = upperBar - rowGap;
	auto       suitX = 0.0;  // on the left when there is no weight
	if (s.showWeight && a_state.load.max > 0) {
		// The game compares them without decimals too
		const auto current = std::floor(std::max(a_state.load.current, 0.0f));
		const auto max = std::max(std::floor(a_state.load.max), 1.0f);
		const auto percent = 100.0 * current / max;
		const auto color = percent > s.weightRedAbove ? s.red : percent > s.weightOrangeAbove ? s.orange : s.green;
		const auto text = std::to_string(static_cast<int>(current)) + "/" + std::to_string(static_cast<int>(max));
		if (percent >= s.showWeightAbove) {
			y = upperRow - kGap;
			suitX = right;
			if (s.showTime)
				suitX = std::max(suitX, partText + textWidth(text) + kColumnGap);
			part(kLoadText, kWeightIcon, text,
				0, upperRow, upperBar, half, s.barHeight, std::min(percent / 100, 1.0), color, color == s.green ? 0xFFFFFF : color);
		}
	}

	if (const auto percent = std::floor(std::clamp(a_state.suit, 0.0f, 1.0f) * 100 + 0.5); s.showSuit && a_state.suit >= 0 && percent <= s.showSuitBelow) {
		y = upperRow - kGap;
		const auto color = percent < s.redBelow ? s.red : percent < s.orangeBelow ? s.orange : s.green;
		part(kSuitText, kSuitIcon, std::to_string(static_cast<int>(percent)) + "%", suitX, upperRow, upperBar, std::clamp(s.width - suitX, 0.0, half), s.barHeight, percent / 100, color, color == s.green ? 0xFFFFFF : color);
	}

	// The rows above the bars, from here upwards. They have small icons
	const auto step = textHeight + 3;
	const auto smallText = s.showIcons ? s.textSize + 5 : 0.0;
	const auto smallIcon = [&](const Icon& a_icon, std::uint32_t a_color = 0xFFFFFF) {
		const auto scale = s.textSize / (a_icon.bottom - a_icon.top);
		if (s.showIcons)
			out.icons.push_back({ &a_icon, -scale * a_icon.left, y + (textHeight - s.textSize) / 2 - scale * a_icon.top, scale, a_color, 1.0 });
	};

	if (s.showLocalTime || s.showUniversalTime) {
		const auto local = s.showLocalTime && a_state.localHour >= 0;
		const auto universal = s.showUniversalTime && a_state.universalHour >= 0;
		const auto localText = local ? FormatHour(a_state.localHour, s.clock24) : "";
		if (local || universal)
			y -= step;
		if (local)
			out.labels[kLocalText] = { localText, smallText, y, s.width };
		if (universal)
			out.labels[kUniversalText] = { FormatHour(a_state.universalHour, s.clock24) + " UT", smallText + (local ? textWidth(localText) + kColumnGap : 0), y, s.width };
		if (local || universal) {
			smallIcon(kClockIcon);
			use(y, textHeight);
		}
	}

	auto apart = !out.labels[kLocalText].text.empty() || !out.labels[kUniversalText].text.empty();  // from the clock
	if (s.showAddiction && !a_state.addiction.name.empty()) {
		const auto& [name, suppressed] = a_state.addiction;
		y -= step + (std::exchange(apart, false) ? 2 * kGap : 0);
		use(y, textHeight);
		smallIcon(kAddictionIcon, suppressed > 0 ? s.orange : s.red);
		out.labels[kAddictionText] = { suppressed > 0 ? FormatTime(suppressed) + "  " + name : name, smallText, y, s.width * 1.5 };
	}

	if (s.showAid) {
		const auto count = std::min({ static_cast<int>(a_state.aids.size()), static_cast<int>(s.maxAid), kMaxAids });
		if (count > 0 && apart)
			y -= 2 * kGap;
		for (int i = 0; i < count; i++) {
			y -= step;
			use(y, textHeight);
			smallIcon(kAidIcon);
			out.labels[kFirstAidText + i] = { FormatTime(a_state.aids[i].left) + "  " + a_state.aids[i].name, smallText, y, s.width * 1.5 };
		}
	}

	out.screen = s.style == kScreen;
	out.lines = out.screen ? s.linesOpacity / 100 : 0;
	if (bottom > top) {
		auto width = s.width;
		for (const auto& label : out.labels)
			if (!label.text.empty())
				width = std::max(width, label.x + textWidth(label.text));
		out.panel = { -kMargin, top - kMargin, width + 2 * kMargin, bottom - top + 2 * kMargin, out.screen ? 0x04202Bu : 0u, s.backgroundOpacity / 100 };
		if (s.backgroundOpacity > 0)
			out.rects.insert(out.rects.begin(), out.panel);
	}
	for (auto& label : out.labels)
		label.length = textWidth(label.text);
	out.width = s.width;
	out.curve = s.style == kBasic ? 0 : s.curve;
	return out;
}

// The outline of a bar or of the panel on the curved display, in short straight steps
inline std::vector<Point> Outline(const Layout& a_layout, const Rect& a_rect)
{
	constexpr int      kSteps = 12;
	const auto         down = a_rect.h > 20 ? kSteps : 1;
	std::vector<Point> points;
	const auto add = [&](double a_right, double a_down) {
		points.push_back(Curved(a_layout, a_rect.x + a_rect.w * a_right / kSteps, a_rect.y + a_rect.h * a_down / down));
	};
	for (int i = 0; i < kSteps; i++)
		add(i, 0);
	for (int i = 0; i < down; i++)
		add(kSteps, i);
	for (int i = kSteps; i > 0; i--)
		add(i, down);
	for (int i = down; i > 0; i--)
		add(0, i);
	return points;
}

struct Matrix
{
	double a = 1, b = 0, c = 0, d = 1, x = 0, y = 0;
};

// A text cannot be bent, only turned and stretched: from its beginning to its end
inline Matrix TextMatrix(const Layout& a_layout, const Label& a_label, double a_size)
{
	const auto length = std::max(a_label.length, 1.0);
	const auto start = Curved(a_layout, a_label.x, a_label.y);
	const auto end = Curved(a_layout, a_label.x + length, a_label.y);
	const auto below = Curved(a_layout, a_label.x, a_label.y + a_size);
	return { (end.x - start.x) / length, (end.y - start.y) / length, (below.x - start.x) / a_size, (below.y - start.y) / a_size, start.x, start.y };
}

inline constexpr std::uint32_t kScreenColor = 0x8CEBFF;

// What the screen has on top of everything and does not move: its lines and its corners
inline std::vector<Rect> ScreenLines(const Layout& a_layout)
{
	std::vector<Rect> lines;
	const auto& p = a_layout.panel;
	if (!a_layout.screen || p.h <= 0)
		return lines;
	for (double y = 1; a_layout.lines > 0 && y + 1.3 < p.h; y += 4)
		lines.push_back({ p.x, p.y + y, p.w, 1.3, 0x000000, a_layout.lines });

	constexpr double kLong = 14, kThick = 1.5, kAlpha = 0.7;
	for (const auto x : { p.x, p.x + p.w - kLong })
		for (const auto y : { p.y, p.y + p.h - kThick })
			lines.push_back({ x, y, kLong, kThick, kScreenColor, kAlpha });
	for (const auto x : { p.x, p.x + p.w - kThick })
		for (const auto y : { p.y, p.y + p.h - kLong })
			lines.push_back({ x, y, kThick, kLong, kScreenColor, kAlpha });
	return lines;
}

struct Interference
{
	std::vector<Rect> rects;
	double            shift = 0;  // of everything, to one side
	double            light = 1;
};

// The part of the screen that moves, a_time in seconds: a faint band that goes down, a very
// light flicker and, about every five seconds, a glitch of a few tenths of a second
inline Interference MakeInterference(const Layout& a_layout, double a_time, double a_amount)
{
	Interference out;
	const auto&  p = a_layout.panel;
	if (!a_layout.screen || p.h <= 0 || a_amount <= 0)
		return out;

	const auto amount = a_amount / 50;
	const auto random = [](std::uint32_t a_seed, std::uint32_t a_which) {
		auto n = a_seed * 0x9E3779B1u + a_which * 0x85EBCA77u;
		n = (n ^ (n >> 15)) * 0x2C1B3C6Du;
		n = (n ^ (n >> 12)) * 0x297A2D39u;
		return (n ^ (n >> 15)) / 4294967296.0;
	};
	const auto add = [&](double a_x, double a_y, double a_w, double a_h, std::uint32_t a_color, double a_alpha) {
		const auto top = std::clamp(a_y, p.y, p.y + p.h);
		const auto bottom = std::clamp(a_y + a_h, p.y, p.y + p.h);
		if (bottom > top)
			out.rects.push_back({ a_x, top, a_w, bottom - top, a_color, std::min(a_alpha * amount, 1.0) });
	};

	constexpr double kBand = 18, kBandTime = 7;
	add(p.x, p.y - kBand + (p.h + kBand) * std::fmod(a_time, kBandTime) / kBandTime, p.w, kBand, kScreenColor, 0.07);
	out.light = 1 - 0.05 * amount * random(static_cast<std::uint32_t>(a_time * 15), 1);

	constexpr double kEvery = 5;
	const auto       turn = static_cast<std::uint32_t>(a_time / kEvery);
	const auto       since = a_time - turn * kEvery - random(turn, 2) * 4.5;
	if (since < 0 || since > 0.15 + 0.2 * random(turn, 3))
		return out;
	const auto step = static_cast<std::uint32_t>(a_time * 20);
	out.shift = (random(step, 4) - 0.5) * 5 * amount;
	const auto count = 2 + static_cast<std::uint32_t>(random(step, 5) * 3);
	for (std::uint32_t i = 0; i < count; i++) {
		const auto w = p.w * (0.3 + 0.7 * random(step, 10 + i));
		add(p.x + (p.w - w) * random(step, 20 + i), p.y + p.h * random(step, 30 + i), w, 1 + 4 * random(step, 40 + i), i % 2 ? 0xFFFFFF : kScreenColor, 0.12 + 0.18 * random(step, 50 + i));
	}
	return out;
}
