// SPDX-License-Identifier: GPL-3.0-or-later
// Kept apart from main.cpp because CommonLibSF does not allow windows.h
#include "settings.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <windows.h>

std::filesystem::path PluginFolder()
{
	HMODULE module = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<LPCWSTR>(&PluginFolder), &module);
	std::wstring path(32768, L'\0');
	path.resize(GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size())));
	return std::filesystem::path(path).parent_path();
}

namespace
{
	std::string Trim(const std::string& a_text)
	{
		const auto first = a_text.find_first_not_of(" \t\r\n");
		if (first == std::string::npos)
			return {};
		return a_text.substr(first, a_text.find_last_not_of(" \t\r\n") - first + 1);
	}

	std::string Lower(std::string a_text)
	{
		std::ranges::transform(a_text, a_text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return a_text;
	}

	using Values = std::map<std::string, std::string>;

	void Read(const Values& a_values, const char* a_key, double& a_out, double a_min, double a_max)
	{
		const auto it = a_values.find(Lower(a_key));
		if (it == a_values.end())
			return;
		char* end = nullptr;
		const auto value = std::strtod(it->second.c_str(), &end);
		if (end != it->second.c_str() && std::isfinite(value))
			a_out = std::clamp(value, a_min, a_max);
	}

	void Read(const Values& a_values, const char* a_key, bool& a_out)
	{
		double value = a_out ? 1 : 0;
		Read(a_values, a_key, value, 0, 1);
		a_out = value != 0;
	}

	void ReadColor(const Values& a_values, const char* a_key, std::uint32_t& a_out)
	{
		const auto it = a_values.find(Lower(a_key));
		if (it == a_values.end())
			return;
		auto text = it->second;
		if (!text.empty() && text[0] == '#')
			text.erase(0, 1);
		if (text.size() == 6 && std::ranges::all_of(text, [](unsigned char c) { return std::isxdigit(c) != 0; }))
			a_out = static_cast<std::uint32_t>(std::stoul(text, nullptr, 16));
	}
}

Settings LoadSettings(const std::filesystem::path& a_file)
{
	Values values;
	std::ifstream file(a_file);
	for (std::string line; std::getline(file, line);) {
		if (const auto comment = line.find(';'); comment != std::string::npos)
			line.erase(comment);
		if (const auto equals = line.find('='); equals != std::string::npos)
			values[Lower(Trim(line.substr(0, equals)))] = Trim(line.substr(equals + 1));
	}

	Settings s;
	Read(values, "bEnabled", s.enabled);
	double style = s.style;
	Read(values, "iStyle", style, kBasic, kScreen);
	s.style = static_cast<int>(style);
	Read(values, "fLinesOpacity", s.linesOpacity, 0, 100);
	Read(values, "fInterference", s.interference, 0, 100);
	Read(values, "fX", s.x, -2000, 4000);
	Read(values, "fY", s.y, -2000, 4000);
	Read(values, "fScale", s.scale, 0.25, 5);
	Read(values, "fWidth", s.width, 40, 1900);
	Read(values, "fRestBarHeight", s.restBarHeight, 1, 100);
	Read(values, "fBarHeight", s.barHeight, 1, 100);
	Read(values, "fIconSize", s.iconSize, 6, 200);
	Read(values, "bShowRest", s.showRest);
	Read(values, "bShowContraband", s.showContraband);
	Read(values, "fContrabandSize", s.contrabandSize, 6, 200);
	Read(values, "bShowWeight", s.showWeight);
	Read(values, "fShowWeightAbove", s.showWeightAbove, 0, 1000);
	Read(values, "fWeightOrangeAbove", s.weightOrangeAbove, 0, 1000);
	Read(values, "fWeightRedAbove", s.weightRedAbove, 0, 1000);
	Read(values, "bShowSuit", s.showSuit);
	Read(values, "fShowSuitBelow", s.showSuitBelow, 0, 100);
	Read(values, "bShowLocalTime", s.showLocalTime);
	Read(values, "bShowUniversalTime", s.showUniversalTime);
	Read(values, "b24HourClock", s.clock24);
	Read(values, "bShowAid", s.showAid);
	Read(values, "fMaxAid", s.maxAid, 1, 8);
	Read(values, "bShowAddiction", s.showAddiction);
	Read(values, "fTextSize", s.textSize, 6, 100);
	Read(values, "bShowTime", s.showTime);
	Read(values, "bShowIcons", s.showIcons);
	Read(values, "bShowEmpty", s.showEmpty);
	Read(values, "bShowInVehicle", s.showInVehicle);
	Read(values, "bShowInShip", s.showInShip);
	Read(values, "fShipX", s.shipX, -2000, 4000);
	Read(values, "fShipY", s.shipY, -2000, 4000);
	Read(values, "fShowBelowMinutes", s.showBelowMinutes, 0, 1000);
	Read(values, "fOpacity", s.opacity, 0, 100);
	Read(values, "fBackgroundOpacity", s.backgroundOpacity, 0, 100);
	Read(values, "fCurve", s.curve, -100, 100);
	Read(values, "fOrangeBelow", s.orangeBelow, 0, 100);
	Read(values, "fRedBelow", s.redBelow, 0, 100);
	ReadColor(values, "sGreen", s.green);
	ReadColor(values, "sOrange", s.orange);
	ReadColor(values, "sRed", s.red);
	return s;
}
