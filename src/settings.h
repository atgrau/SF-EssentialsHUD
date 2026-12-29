// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

struct Settings
{
	bool enabled = true;

	// Top left corner, on the game's 1920x1080 interface grid
	double x = 325;
	double y = 955;
	double scale = 0.85;

	double width = 260;
	double restBarHeight = 8;
	double barHeight = 4;
	double iconSize = 24;
	double textSize = 16;

	bool showRest = true;
	bool showTime = true;
	bool showIcons = true;
	bool showEmpty = false;
	bool showInVehicle = false;
	double showBelowMinutes = 0;  // 0 = always

	double opacity = 100;
	double backgroundOpacity = 0;

	double orangeBelow = 50;
	double redBelow = 20;
	std::uint32_t green = 0x48FF95;
	std::uint32_t orange = 0xFFB347;
	std::uint32_t red = 0xFC6270;
};

// Folder this DLL is in
std::filesystem::path PluginFolder();

// Missing file, missing keys and bad values fall back to the defaults
Settings LoadSettings(const std::filesystem::path& a_file);
