// SPDX-License-Identifier: GPL-3.0-or-later
// What to draw, without knowing how: main.cpp sends it to the game, test/ to an SVG
#pragma once
#include "icons.h"
#include "settings.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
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

struct Load
{
	float current = 0;
	float max = 0;  // 0 = not known
};

// Everything the game tells
struct State
{
	Timer            timers[kKinds];
	std::vector<int> afflictions;  // indexes of kAfflictionIcons
	std::vector<Aid> aids;         // the first to end, first
	Load             load;
	float            suit = 1;  // protection left, 0 to 1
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
	double w = 0;

	bool operator==(const Label&) const = default;
};

// The texts: one per kind, weight, suit, the two times and the aid lines
inline constexpr int kMaxAids = 8;
inline constexpr int kLoadText = kKinds;
inline constexpr int kSuitText = kKinds + 1;
inline constexpr int kLocalText = kKinds + 2;
inline constexpr int kUniversalText = kKinds + 3;
inline constexpr int kFirstAidText = kKinds + 4;
inline constexpr int kTexts = kFirstAidText + kMaxAids;

struct Layout
{
	std::vector<Rect>  rects;
	std::vector<Glyph> icons;
	Label              labels[kTexts];

	bool operator==(const Layout&) const = default;
	bool Empty() const { return rects.empty() && icons.empty() && std::ranges::all_of(labels, [](const Label& l) { return l.text.empty(); }); }
};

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
//   (clock) 14:30  09:15 UT
//   (weight) 180/230  (suit) 85%
//   ===============   ==========
//   (rest) 20:00
//   ============================
//   =============  =============
//   (food) 28:12   (drink) 14:03
//   (affliction) (contraband)
inline Layout MakeLayout(const Settings& s, const State& a_state)
{
	constexpr double kGap = 4;
	constexpr double kColumnGap = 10;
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

	if (shown[kFood] || shown[kDrink]) {
		const auto bar = -rowGap - s.barHeight;
		timerPart(kFood, 0, -row, bar, half, s.barHeight);
		timerPart(kDrink, right, -row, bar, half, s.barHeight);
		y = bar - (shown[kRest] ? 1 : 2) * kGap;
	}
	if (shown[kRest]) {
		const auto bar = y - s.restBarHeight;
		timerPart(kRest, 0, bar - rowGap, bar, s.width, s.restBarHeight);
		y = bar - rowGap - 2 * kGap;
	}

	const auto upperBar = y - s.barHeight;
	const auto upperRow = upperBar - rowGap;
	auto       suitX = right;
	if (s.showWeight && a_state.load.max > 0) {
		// The game compares them without decimals too
		const auto current = std::floor(std::max(a_state.load.current, 0.0f));
		const auto max = std::max(std::floor(a_state.load.max), 1.0f);
		const auto percent = 100.0 * current / max;
		const auto color = percent > s.weightRedAbove ? s.red : percent > s.weightOrangeAbove ? s.orange : s.green;
		const auto text = std::to_string(static_cast<int>(current)) + "/" + std::to_string(static_cast<int>(max));
		if (percent >= s.showWeightAbove) {
			y = upperRow - kGap;
			if (s.showTime)
				suitX = std::max(suitX, partText + textWidth(text) + kColumnGap);
			part(kLoadText, kWeightIcon, text,
				0, upperRow, upperBar, half, s.barHeight, std::min(percent / 100, 1.0), color, color == s.green ? 0xFFFFFF : color);
		}
	}

	if (const auto percent = std::floor(std::clamp(a_state.suit, 0.0f, 1.0f) * 100 + 0.5); s.showSuit && percent < 100) {
		y = upperRow - kGap;
		const auto color = percent < s.redBelow ? s.red : percent < s.orangeBelow ? s.orange : s.green;
		part(kSuitText, kSuitIcon, std::to_string(static_cast<int>(percent)) + "%", suitX, upperRow, upperBar, half, s.barHeight, percent / 100, color, color == s.green ? 0xFFFFFF : color);
	}

	// The rows above the bars, from here upwards. They have small icons
	const auto step = textHeight + 3;
	const auto smallText = s.showIcons ? s.textSize + 5 : 0.0;
	const auto smallIcon = [&](const Icon& a_icon) {
		const auto scale = s.textSize / (a_icon.bottom - a_icon.top);
		if (s.showIcons)
			out.icons.push_back({ &a_icon, -scale * a_icon.left, y + (textHeight - s.textSize) / 2 - scale * a_icon.top, scale, 0xFFFFFF, 1.0 });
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

	if (s.showAid) {
		const auto count = std::min({ static_cast<int>(a_state.aids.size()), static_cast<int>(s.maxAid), kMaxAids });
		for (int i = 0; i < count; i++) {
			y -= step;
			use(y, textHeight);
			smallIcon(kAidIcon);
			out.labels[kFirstAidText + i] = { FormatTime(a_state.aids[i].left) + "  " + a_state.aids[i].name, smallText, y, s.width * 1.5 };
		}
	}

	double     x = 0;
	const auto below = [&](const Icon& a_icon, std::uint32_t a_color) {
		const auto scale = s.afflictionSize / (a_icon.bottom - a_icon.top);
		out.icons.push_back({ &a_icon, x - scale * a_icon.left, kGap - scale * a_icon.top, scale, a_color, 1.0 });
		x += scale * (a_icon.right - a_icon.left) + 4;
		use(kGap, s.afflictionSize);
	};
	if (s.showAfflictions)
		for (const auto type : a_state.afflictions)
			below(kAfflictionIcons[type].icon, kAfflictionIcons[type].color);
	if (s.showContraband && a_state.contraband)
		below(kContrabandIcon, kContrabandColor);

	if (s.backgroundOpacity > 0 && bottom > top)
		out.rects.insert(out.rects.begin(), { -kMargin, top - kMargin, s.width + 2 * kMargin, bottom - top + 2 * kMargin, 0x000000, s.backgroundOpacity / 100 });
	return out;
}
