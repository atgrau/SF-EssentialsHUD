// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

struct Settings
{
	bool enabled = true;

	// Bottom left corner of the food and drink row, on the game's 1920x1080 interface grid
	double x = 345;
	double y = 1000;
	double scale = 0.85;

	double width = 200;
	double restBarHeight = 8;
	double barHeight = 4;
	double iconSize = 24;
	double textSize = 16;

	bool showRest = true;
	bool showAfflictions = false;  // the watch shows them already
	double afflictionSize = 22;
	bool showContraband = true;

	bool showWeight = true;  // on foot, what the player carries; in the ship, its cargo
	double showWeightAbove = 0;
	double weightOrangeAbove = 85;
	double weightRedAbove = 100;
	bool showSuit = true;

	bool showLocalTime = true;
	bool showUniversalTime = true;
	bool clock24 = true;

	bool showAid = true;
	double maxAid = 4;

	bool showTime = true;
	bool showIcons = true;
	bool showEmpty = false;
	bool showInVehicle = false;
	bool showInShip = true;
	double shipX = 70;
	double shipY = 660;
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
