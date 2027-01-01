// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

enum Style
{
	kBasic = 1,  // flat
	kVisor,      // curved
	kScreen,     // curved, a digital screen with interference
};

struct Settings
{
	bool enabled = true;
	int    style = kScreen;
	double interference = 50;  // of the screen
	double linesOpacity = 22;  // of the screen

	// Bottom left corner of the food and drink row, on the game's 1920x1080 interface grid
	double x = 68;
	double y = 770;
	double scale = 0.85;

	double width = 300;
	double restBarHeight = 8;
	double barHeight = 4;
	double iconSize = 24;
	double textSize = 16;

	bool showRest = true;
	bool showContraband = true;
	double contrabandSize = 22;

	bool showWeight = true;  // on foot, what the player carries; in the ship, its cargo
	double showWeightAbove = 0;
	double weightOrangeAbove = 85;
	double weightRedAbove = 100;
	bool showSuit = true;
	double showSuitBelow = 100;

	bool showLocalTime = true;
	bool showUniversalTime = true;
	bool clock24 = true;

	bool showAid = true;
	double maxAid = 4;
	bool showAddiction = true;

	bool showCredits = true;  // their total, for a moment, when it changes
	double creditsX = 960;    // the middle of the total
	double creditsY = 760;
	double creditsSize = 28;

	bool showTime = true;
	bool showIcons = true;
	bool showEmpty = true;
	bool showInVehicle = true;
	bool showInShip = true;
	double shipX = 101;
	double shipY = 740;
	double showBelowMinutes = 0;  // 0 = always

	double opacity = 100;
	double backgroundOpacity = 40;
	double curve = 50;

	double orangeBelow = 50;
	double redBelow = 20;
	std::uint32_t green = 0x48FF95;
	std::uint32_t orange = 0xFFB347;
	std::uint32_t red = 0xFC6270;
};

// Every option, once: the .ini and the menu of OSF Settings (osf/schemas) use the same names
template <class Visit>
void ForEachSetting(Settings& a_settings, Visit&& a_visit)
{
	a_visit("bEnabled", a_settings.enabled);
	a_visit("iStyle", a_settings.style, kBasic, kScreen);
	a_visit("fLinesOpacity", a_settings.linesOpacity, 0, 100);
	a_visit("fInterference", a_settings.interference, 0, 100);
	a_visit("fX", a_settings.x, -2000, 4000);
	a_visit("fY", a_settings.y, -2000, 4000);
	a_visit("fScale", a_settings.scale, 0.25, 5);
	a_visit("fWidth", a_settings.width, 40, 1900);
	a_visit("fRestBarHeight", a_settings.restBarHeight, 1, 100);
	a_visit("fBarHeight", a_settings.barHeight, 1, 100);
	a_visit("fIconSize", a_settings.iconSize, 6, 200);
	a_visit("bShowRest", a_settings.showRest);
	a_visit("bShowContraband", a_settings.showContraband);
	a_visit("fContrabandSize", a_settings.contrabandSize, 6, 200);
	a_visit("bShowWeight", a_settings.showWeight);
	a_visit("fShowWeightAbove", a_settings.showWeightAbove, 0, 1000);
	a_visit("fWeightOrangeAbove", a_settings.weightOrangeAbove, 0, 1000);
	a_visit("fWeightRedAbove", a_settings.weightRedAbove, 0, 1000);
	a_visit("bShowSuit", a_settings.showSuit);
	a_visit("fShowSuitBelow", a_settings.showSuitBelow, 0, 100);
	a_visit("bShowLocalTime", a_settings.showLocalTime);
	a_visit("bShowUniversalTime", a_settings.showUniversalTime);
	a_visit("b24HourClock", a_settings.clock24);
	a_visit("bShowAid", a_settings.showAid);
	a_visit("fMaxAid", a_settings.maxAid, 1, 8);
	a_visit("bShowAddiction", a_settings.showAddiction);
	a_visit("bShowCredits", a_settings.showCredits);
	a_visit("fCreditsX", a_settings.creditsX, -2000, 4000);
	a_visit("fCreditsY", a_settings.creditsY, -2000, 4000);
	a_visit("fCreditsSize", a_settings.creditsSize, 8, 200);
	a_visit("fTextSize", a_settings.textSize, 6, 100);
	a_visit("bShowTime", a_settings.showTime);
	a_visit("bShowIcons", a_settings.showIcons);
	a_visit("bShowEmpty", a_settings.showEmpty);
	a_visit("bShowInVehicle", a_settings.showInVehicle);
	a_visit("bShowInShip", a_settings.showInShip);
	a_visit("fShipX", a_settings.shipX, -2000, 4000);
	a_visit("fShipY", a_settings.shipY, -2000, 4000);
	a_visit("fShowBelowMinutes", a_settings.showBelowMinutes, 0, 1000);
	a_visit("fOpacity", a_settings.opacity, 0, 100);
	a_visit("fBackgroundOpacity", a_settings.backgroundOpacity, 0, 100);
	a_visit("fCurve", a_settings.curve, -100, 100);
	a_visit("fOrangeBelow", a_settings.orangeBelow, 0, 100);
	a_visit("fRedBelow", a_settings.redBelow, 0, 100);
	a_visit("sGreen", a_settings.green);
	a_visit("sOrange", a_settings.orange);
	a_visit("sRed", a_settings.red);
}

// Six hexadecimal digits, with or without #; anything else changes nothing
void ParseColor(std::string a_text, std::uint32_t& a_out);

// The mod in OSF Settings, an optional mod with a menu in the game
inline constexpr const char* kMenuId = "essentialshud";

// Whether that menu has saved something for this mod already
bool HasMenuValues();

// Folder this DLL is in
std::filesystem::path PluginFolder();

// Missing files, missing keys and bad values fall back to the defaults. What a_custom has goes
// before a_file: it is the player's own file, which no update of the mod replaces
Settings LoadSettings(const std::filesystem::path& a_file, const std::filesystem::path& a_custom = {});
