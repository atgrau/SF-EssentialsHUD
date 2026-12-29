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

	bool operator==(const Label&) const = default;
};

struct Layout
{
	std::vector<Rect>  rects;
	std::vector<Glyph> icons;
	Label              labels[kKinds];

	bool operator==(const Layout&) const = default;
	bool Empty() const { return rects.empty(); }
};

inline std::string FormatTime(float a_seconds)
{
	// Rounded up, so it says 0:01 until the effect really ends
	const auto seconds = static_cast<int>(std::ceil(std::max(a_seconds, 0.0f)));
	char text[32];
	std::snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
	return text;
}

// Rest above, on a thick bar of the whole width; food and drink below, half each:
//
//   (icon) 20:00
//   ==============================
//   --------------  --------------
//   (icon) 28:12    (icon) 14:03
inline Layout MakeLayout(const Settings& s, const Timer (&a_timers)[kKinds])
{
	constexpr double kGap = 6;
	constexpr double kMargin = 8;  // of the dark panel, around everything

	Layout out;
	bool   visible[kKinds];
	bool   any = false;
	for (int i = 0; i < kKinds; i++) {
		const auto active = a_timers[i].left > 0;
		visible[i] = active ? (s.showBelowMinutes <= 0 || a_timers[i].left <= s.showBelowMinutes * 60) : s.showEmpty && a_timers[i].available;
		visible[i] = visible[i] && (i != kRest || s.showRest);
		any = any || visible[i];
	}
	if (!any)
		return out;

	// Every bar keeps its place even when the others are not shown
	const auto row = std::max(s.showIcons ? s.iconSize : 0.0, s.showTime ? s.textSize * 1.2 : 0.0);
	const auto restBar = row > 0 ? row + kGap : 0.0;
	const auto bars = restBar + s.restBarHeight + kGap;
	const auto lowerRow = bars + s.barHeight + kGap;
	const auto half = (s.width - 2 * kGap) / 2;

	if (s.backgroundOpacity > 0) {
		const auto top = (visible[kRest] ? 0.0 : bars) - kMargin;
		const auto bottom = (visible[kFood] || visible[kDrink] ? lowerRow + row : restBar + s.restBarHeight) + kMargin;
		out.rects.push_back({ -kMargin, top, s.width + 2 * kMargin, bottom - top, 0x000000, s.backgroundOpacity / 100 });
	}

	for (int i = 0; i < kKinds; i++) {
		if (!visible[i])
			continue;

		const auto& timer = a_timers[i];
		const auto  rest = i == kRest;
		const auto  x = i == kDrink ? half + 2 * kGap : 0.0;
		const auto  y = rest ? restBar : bars;
		const auto  width = rest ? s.width : half;
		const auto  height = rest ? s.restBarHeight : s.barHeight;
		const auto  rowTop = rest ? 0.0 : lowerRow;

		// In whole seconds, like the text: nothing to redraw in between
		const auto left = std::ceil(std::max(timer.left, 0.0f));
		const auto fraction = timer.total > 0 ? std::clamp(static_cast<double>(left) / timer.total, 0.0, 1.0) : 0.0;
		const auto percent = fraction * 100;
		const auto color = fraction <= 0 || percent < s.redBelow ? s.red : percent < s.orangeBelow ? s.orange : s.green;

		out.rects.push_back({ x, y, width, height, 0xFFFFFF, 0.25 });
		if (fraction > 0)
			out.rects.push_back({ x, y, width * fraction, height, color, 0.95 });

		auto textX = x;
		if (s.showIcons) {
			const auto& icon = kIcons[i][std::clamp(timer.level, 0, 2)];
			const auto  scale = s.iconSize / (icon.bottom - icon.top);
			// All of them as wide as the first level, so that the times stay in line
			const auto slot = s.iconSize * 0.9;
			out.icons.push_back({ &icon, x + slot / 2 - scale * (icon.left + icon.right) / 2, rowTop + (row - s.iconSize) / 2 - scale * icon.top, scale, color, 1.0 });
			textX += slot + 6;
		}
		if (s.showTime)
			out.labels[i] = { FormatTime(timer.left), textX, rowTop + (row - s.textSize * 1.2) / 2 };
	}
	return out;
}
