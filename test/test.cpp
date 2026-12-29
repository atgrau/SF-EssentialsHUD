// SPDX-License-Identifier: GPL-3.0-or-later
// Checks what can be checked without the game, and draws the bars to an SVG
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

int main(int argc, char** argv)
{
	const std::filesystem::path out = argc > 1 ? argv[1] : ".";
	const Settings              d;

	const auto shipped = LoadSettings("NeedsHUD.ini");
	Check(shipped.x == d.x && shipped.y == d.y && shipped.scale == d.scale && shipped.width == d.width && shipped.restBarHeight == d.restBarHeight && shipped.iconSize == d.iconSize && shipped.showRest == d.showRest && shipped.barHeight == d.barHeight &&
			  shipped.textSize == d.textSize && shipped.enabled == d.enabled && shipped.showTime == d.showTime &&
			  shipped.showIcons == d.showIcons && shipped.showEmpty == d.showEmpty && shipped.showInVehicle == d.showInVehicle &&
			  shipped.showBelowMinutes == d.showBelowMinutes && shipped.opacity == d.opacity && shipped.backgroundOpacity == d.backgroundOpacity &&
			  shipped.orangeBelow == d.orangeBelow && shipped.redBelow == d.redBelow && shipped.green == d.green && shipped.orange == d.orange && shipped.red == d.red,
		"shipped .ini equals the defaults");
	{
		std::ofstream(out / "t.ini") << "[HUD]\n FX = 100 ; note\nbShowIcons=0\nsRed = #0000ff\nsGreen = zzz\nfScale = abc\nfTextSize = 9999\nfShowBelowMinutes=5\n";
		const auto s = LoadSettings(out / "t.ini");
		Check(s.x == 100 && !s.showIcons && s.red == 0xFF && s.showBelowMinutes == 5, "changed values are read");
		Check(s.green == d.green && s.scale == d.scale && s.textSize == 100, "bad values are ignored or limited");
		Check(LoadSettings(out / "missing.ini").y == d.y, "missing file gives the defaults");
		Check(MakeLayout(s, { { 301, 900 }, {}, {} }).rects.empty(), "hidden above fShowBelowMinutes");
		Check(!MakeLayout(s, { { 300, 900 }, {}, {} }).rects.empty(), "shown below fShowBelowMinutes");
	}
	Check(FormatTime(3600) == "60:00" && FormatTime(0.2f) == "0:01" && FormatTime(754.5f) == "12:35" && FormatTime(7200) == "120:00", "times");
	Check(MakeLayout(d, { {}, {}, {} }).rects.empty(), "nothing without statuses");
	Check(FillColor(MakeLayout(d, { {}, { 500, 900 }, {} })) == d.green, "green");
	Check(FillColor(MakeLayout(d, { {}, { 400, 900 }, {} })) == d.orange, "orange");
	Check(FillColor(MakeLayout(d, { {}, { 100, 900 }, {} })) == d.red, "red");
	Check(MakeLayout(d, { {}, { 450, 900 }, {} }).rects.back().w * 2 == MakeLayout(d, { {}, { 900, 900 }, {} }).rects.back().w, "half the time, half the bar");

	{
		auto s = d;
		s.showRest = false;
		Check(MakeLayout(s, { {}, {}, { 900, 1440 } }).Empty(), "bShowRest = 0 hides rest");
		Check(MakeLayout(d, { { 9.4f, 900 }, {}, {} }) == MakeLayout(d, { { 9.1f, 900 }, {}, {} }), "same second, same drawing");
	}

	{
		auto s = d;
		s.showEmpty = true;
		s.redBelow = 0;
		const auto empty = MakeLayout(s, { {}, {}, {} });
		Check(empty.icons.size() == 3 && empty.rects.size() == 3 && empty.icons[0].color == s.red, "bShowEmpty = 1: empty bars, red icons");
		const Timer off{ 0, 0, 0, false };
		Check(MakeLayout(s, { off, off, {} }).icons.size() == 1, "Sustenance off: only rest can be empty");
		Check(MakeLayout(s, { { 60, 900, 0, false }, off, {} }).icons.size() == 2, "Sustenance off: a running status is still shown");
	}
	std::ofstream svg(out / "bars.svg");
	svg << "<svg xmlns='http://www.w3.org/2000/svg' width='1000' height='300' viewBox='0 0 900 270'><rect width='900' height='270' fill='#56708a'/>";
	const Timer cases[][kKinds]{ { { 3500, 3600, 2 }, { 1500, 1800, 1 }, { 1300, 1440 } }, { { 1500, 3600, 2 }, { 100, 900, 0 }, { 600, 1440 } }, { { 850, 900, 0 }, { 7100, 7200, 2 }, {} } };
	double      x = 15;
	for (const auto& timers : cases) {
		const auto layout = MakeLayout(d, timers);
		svg << "<g transform='translate(" << x << ",90)'>";
		for (const auto& r : layout.rects) {
			char color[8];
			std::snprintf(color, sizeof(color), "#%06X", r.color);
			svg << "<rect x='" << r.x << "' y='" << r.y << "' width='" << r.w << "' height='" << r.h << "' fill='" << color << "' fill-opacity='" << r.alpha << "'/>";
		}
		for (const auto& g : layout.icons) {
			char color[8];
			std::snprintf(color, sizeof(color), "#%06X", g.color);
			svg << "<path fill-rule='evenodd' fill='" << color << "' transform='translate(" << g.x << "," << g.y << ") scale(" << g.scale << ")' d='" << g.icon->path << "'/>";
		}
		for (const auto& l : layout.labels)
			svg << "<text x='" << l.x << "' y='" << l.y + d.textSize * 0.98 << "' font-family='Arial' font-size='" << d.textSize << "' fill='white'>" << l.text << "</text>";
		svg << "</g>";
		x += 300;
	}
	svg << "</svg>";
	return failures;
}
