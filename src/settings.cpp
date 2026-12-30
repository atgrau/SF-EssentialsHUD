// SPDX-License-Identifier: GPL-3.0-or-later
// Kept apart from main.cpp because CommonLibSF does not allow windows.h
#include "settings.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <windows.h>
#include <shlobj.h>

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

	void Read(const Values& a_values, const char* a_key, int& a_out, int a_min, int a_max)
	{
		double value = a_out;
		Read(a_values, a_key, value, a_min, a_max);
		a_out = static_cast<int>(value);
	}

	void Read(const Values& a_values, const char* a_key, std::uint32_t& a_out)
	{
		const auto it = a_values.find(Lower(a_key));
		if (it != a_values.end())
			ParseColor(it->second, a_out);
	}
}

void ParseColor(std::string a_text, std::uint32_t& a_out)
{
	if (!a_text.empty() && a_text[0] == '#')
		a_text.erase(0, 1);
	if (a_text.size() == 6 && std::ranges::all_of(a_text, [](unsigned char c) { return std::isxdigit(c) != 0; }))
		a_out = static_cast<std::uint32_t>(std::stoul(a_text, nullptr, 16));
}

bool HasMenuValues()
{
	wchar_t*   documents = nullptr;
	const auto found = SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documents));
	const auto folder = found ? std::filesystem::path(documents) : std::filesystem::path();
	CoTaskMemFree(documents);
	std::error_code error;
	return found && std::filesystem::exists(folder / "My Games/Starfield/OSF/Settings" / (std::string(kMenuId) + ".json"), error);
}

Settings LoadSettings(const std::filesystem::path& a_file, const std::filesystem::path& a_custom)
{
	Values values;
	for (const auto* path : { &a_file, &a_custom }) {
		std::ifstream file(*path);
		for (std::string line; std::getline(file, line);) {
			if (line.starts_with("\xEF\xBB\xBF"))  // Notepad can put it at the beginning
				line.erase(0, 3);
			if (const auto comment = line.find(';'); comment != std::string::npos)
				line.erase(comment);
			if (const auto equals = line.find('='); equals != std::string::npos)
				values[Lower(Trim(line.substr(0, equals)))] = Trim(line.substr(equals + 1));
		}
	}

	Settings s;
	ForEachSetting(s, [&](const char* a_key, auto& a_out, auto... a_limits) { Read(values, a_key, a_out, a_limits...); });
	return s;
}
