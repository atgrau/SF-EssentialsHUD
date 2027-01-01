// SPDX-License-Identifier: GPL-3.0-or-later
// The credits in the middle of the screen when they change: when to show them and what to draw
#pragma once
#include "layout.h"

inline constexpr int kCreditsNotKnown = -2;  // not now: wait for them
inline constexpr int kCreditsForget = -1;    // another game was loaded: what was known is of no use

struct CreditsView
{
	bool   visible = false;
	int    from = 0;
	int    to = 0;
	int    total = 0;       // on its way between the two
	double progress = 0;    // of the count, 0 to 1
	double open = 0;        // of the line, 0 to 1
	double alpha = 0;
	double deltaAlpha = 0;  // it goes before the total
};

// The change is shown, the total counts to its new value, stays and goes away. What changes while
// the HUD is hidden, in a shop for example, is shown together when it is back
class CreditsAnimation
{
public:
	static constexpr double kOpen = 0.25, kWait = 0.7, kCount = 0.9, kStay = 1.6, kFade = 0.4;  // seconds

	// Whether there is something to show. Learns the first total without showing it
	bool IsPending(int a_credits)
	{
		if (a_credits == kCreditsNotKnown)
			return _active;
		if (a_credits < 0 || _known < 0) {
			_known = a_credits;
			_active = false;
			return false;
		}
		return _active || a_credits != _known;
	}

	CreditsView Update(double a_time, int a_credits, bool a_canShow)
	{
		if (!IsPending(a_credits))
			return {};
		if (!a_canShow) {
			// What was not counted yet is shown again later
			if (std::exchange(_active, false))
				_known = At(a_time).total;
			return {};
		}
		if (a_credits >= 0 && a_credits != (_active ? _to : _known)) {
			_from = _active ? At(a_time).total : _known;
			_to = a_credits;
			_start = _active ? a_time - std::min(a_time - _start, kOpen) : a_time;
			_active = true;
		}
		const auto view = At(a_time);
		if (!view.visible || _from == _to) {
			_known = _to;
			_active = false;
			return {};
		}
		return view;
	}

private:
	CreditsView At(double a_time) const
	{
		constexpr double kCounted = kWait + kCount, kFading = kCounted + kStay;
		const auto       time = a_time - _start;
		const auto       part = [&](double a_from, double a_length) { return std::clamp((time - a_from) / a_length, 0.0, 1.0); };
		const auto       smooth = [](double a_part) { return 1 - std::pow(1 - a_part, 3); };

		CreditsView view;
		view.visible = time < kFading + kFade;
		view.from = _from;
		view.to = _to;
		view.progress = smooth(part(kWait, kCount));
		view.total = _from + static_cast<int>(std::lround((static_cast<double>(_to) - _from) * view.progress));
		view.open = smooth(part(0, kOpen));
		view.alpha = std::min(part(0, kOpen), 1 - part(kFading, kFade));
		view.deltaAlpha = 1 - part(kCounted + 0.3, kFade);
		return view;
	}

	int    _known = kCreditsForget;
	int    _from = 0;
	int    _to = 0;
	double _start = 0;
	bool   _active = false;
};

// In groups of three: 12 345
inline std::string FormatCredits(int a_credits)
{
	auto text = std::to_string(std::abs(static_cast<long long>(a_credits)));
	for (auto at = static_cast<int>(text.size()) - 3; at > 0; at -= 3)
		text.insert(at, " ");
	return text;
}

enum CreditsText
{
	kTotalText,
	kDeltaText,
	kCreditsTexts
};

inline double CreditsTextSize(const Settings& s, int a_text) { return a_text == kTotalText ? s.creditsSize : s.creditsSize * 0.65; }

inline std::uint32_t CreditsColor(const Settings& s, const CreditsView& a_view) { return a_view.to > a_view.from ? s.green : s.red; }

// 0,0 is the middle of the total:
//
//        +250
//   (icon) 12 345
//   -------------
inline Layout MakeCreditsLayout(const Settings& s, const CreditsView& a_view)
{
	Layout out;
	out.width = s.width;
	if (!a_view.visible)
		return out;

	const auto size = s.creditsSize;
	const auto letter = [&](int a_text) { return CreditsTextSize(s, a_text) * 0.6; };  // the width of the game's font
	const auto total = FormatCredits(a_view.total);
	// Room for the longest of the two, so that nothing moves while it counts
	const auto longest = std::max({ FormatCredits(a_view.from).size(), FormatCredits(a_view.to).size(), total.size() }) * letter(kTotalText);
	const auto icon = s.showIcons ? size * 0.8 : 0.0;
	const auto gap = s.showIcons ? size * 0.35 : 0.0;
	const auto width = icon + gap + longest;
	const auto left = -width / 2;

	const auto delta = (a_view.to > a_view.from ? "+" : "-") + FormatCredits(a_view.to - a_view.from);
	const auto deltaWidth = delta.size() * letter(kDeltaText);
	const auto deltaTop = -size * 1.5;

	const auto line = (std::max(width, deltaWidth) + size * 1.6) * a_view.open;
	const auto lineTop = size * 0.8;
	const auto color = CreditsColor(s, a_view);

	out.screen = s.style == kScreen;
	out.lines = out.screen ? s.linesOpacity / 100 : 0;
	out.panel = { -line / 2, deltaTop - size * 0.2, line, lineTop - deltaTop + size * 0.45, out.screen ? 0x04202Bu : 0u, s.backgroundOpacity / 100 };
	if (s.backgroundOpacity > 0)
		out.rects.push_back(out.panel);
	const auto thick = std::max(size / 14, 1.5);
	out.rects.push_back({ -line * 0.44, lineTop, line * 0.88, thick, 0xFFFFFF, 0.25 });
	if (a_view.progress > 0)
		out.rects.push_back({ -line * 0.44 * a_view.progress, lineTop, line * 0.88 * a_view.progress, thick, color, 0.95 });

	if (s.showIcons) {
		const auto scale = icon / (kCreditsIcon.bottom - kCreditsIcon.top);
		out.icons.push_back({ &kCreditsIcon, left - scale * kCreditsIcon.left, -icon / 2 - scale * kCreditsIcon.top, scale, 0xFFFFFF, 1.0 });
	}
	const auto totalWidth = total.size() * letter(kTotalText);
	out.labels[kTotalText] = { total, left + width - totalWidth, -size * 0.6, totalWidth + size, totalWidth };
	out.labels[kDeltaText] = { delta, -deltaWidth / 2, deltaTop, deltaWidth + size, deltaWidth };
	return out;
}
