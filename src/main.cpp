// SPDX-License-Identifier: GPL-3.0-or-later
// Essentials HUD: time, food, drink and rest left, aid effects, addiction, weight, spacesuit
// protection and contraband, on screen, on foot and in the ship.
//
// Two parts that only share a small snapshot:
//   Collect()  runs in the game's main thread and reads the player
//   Draw()     runs inside the HUD movie's own update and draws on top of it
#include "credits.h"
#include "layout.h"
#include "settings.h"

#include <SFSE/SFSE.h>

#include <RE/A/Actor.h>
#include <RE/A/ActorValueInfo.h>
#include <RE/A/AlchemyItem.h>
#include <RE/B/BGSKeyword.h>
#include <RE/B/BGSInventoryItem.h>
#include <RE/B/BGSInventoryList.h>
#include <RE/B/BSLock.h>
#include <RE/C/Calendar.h>
#include <RE/E/EffectSetting.h>
#include <RE/M/MagicItem.h>
#include <RE/P/PlayerCamera.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/T/TESGlobal.h>
#include <RE/T/TESObjectMISC.h>
#include <RE/U/UI.h>

#include <RE/S/ScaleformGFxASMovieRootBase.h>  // needs UI.h before it

#include <OSFSettings.h>

#include <atomic>
#include <chrono>
#include <limits>
#include <mutex>
#include <span>
#include <sstream>

SFSE_PLUGIN_VERSION = []() noexcept {
	SFSE::PluginVersionData v{};
	v.PluginVersion({ 1, 3, 0, 0 });
	v.PluginName("EssentialsHUD");
	v.AuthorName("Artioner");
	v.UsesAddressLibrary(true);
	v.IsLayoutDependent(true);
	v.CompatibleVersions({ SFSE::RUNTIME_SF_1_16_244 });
	return v;
}();

namespace
{
	using Clock = std::chrono::steady_clock;
	using Value = RE::Scaleform::GFx::Value;
	using MovieRoot = RE::Scaleform::GFx::ASMovieRootBase;

	constexpr auto kInterval = std::chrono::milliseconds(200);
	constexpr auto kName = "EssentialsHUD";
	constexpr auto kCreditsName = "EssentialsHUDCredits";

	constexpr const char* kKindNames[kKinds] = { "Food", "Drink", "Rest" };

	// Starfield.esm: the effects behind each status, by level
	constexpr std::uint32_t kEffects[kKinds][3] = {
		{ 0x2EE5C4, 0x2EE5BD, 0x2EE5EF },
		{ 0x2EE992, 0x2EE995, 0x2EE994 },
		{ 0x05C527, 0x0F3C1C, 0 },  // WellRestedEffect; COM_EmotionalSecurityPerkEffect, in its place after sleeping with a partner
	};

	constexpr std::uint32_t kAidKeywords[] = { 0x0F4AE7, 0x2C1C7A };  // ObjectTypeChem, ObjectTypeAid
	constexpr std::uint32_t kAddictionSpell = 0x268D35;     // Addiction_Stimulants, the only one in the game: it lasts until it is cured
	constexpr std::uint32_t kAddictionKeyword = 0x1C9A6D;   // AddictionEffect, on the effects of any addiction
	constexpr std::uint32_t kSuppressionEffect = 0x268D36;  // Chem_Addiction_CurbWithdrawal
	constexpr std::uint32_t kContrabandKeyword = 0x2CD252;
	constexpr std::uint32_t kSuitValue = 0x000313;  // ENV_Damage_Soak: full = protected, 0 = used up

	// The two HUDs of the game, each one a different movie
	enum Hud
	{
		kFoot,
		kShip,
		kHuds
	};

	struct HudInfo
	{
		const char* menu;
		const char* group;  // a part of it to go along with: shown and hidden at the same time
	};
	constexpr HudInfo kHudInfo[kHuds] = {
		{ "HUDMenu", "BottomLeftGroup_mc" },
		{ "SpaceshipHudMenu", "PowerAllocationComponentWrapper_mc" },
	};

	struct Snapshot
	{
		Settings settings;
		State    state;
		bool     visible[kHuds]{};
		int      credits = kCreditsNotKnown;
		bool     covered = false;  // by another menu
	};

	std::mutex              g_lock;
	Snapshot                g_snapshot;             // guarded by g_lock
	std::atomic<MovieRoot*> g_hudRoots[kHuds]{};    // only compared, never followed

	// ---------------------------------------------------------------- game data

	// Not in CommonLibSF; checked in Starfield 1.16.244
	struct ActiveEffectList
	{
		RE::BSReadWriteLock lock;      // 00
		std::uint32_t       size;      // 08
		std::uint32_t       capacity;  // 0C
		std::byte**         data;      // 10
	};
	static_assert(offsetof(ActiveEffectList, data) == 0x10);

	template <class T>
	T Field(const std::byte* a_object, std::size_t a_offset)
	{
		return *reinterpret_cast<const T*>(a_object + a_offset);
	}

	bool HasKeyword(const RE::BGSKeywordForm& a_form, std::span<const std::uint32_t> a_ids)
	{
		return std::ranges::any_of(a_form.keywords, [&](const auto* a_keyword) {
			return a_keyword && std::ranges::find(a_ids, a_keyword->GetFormID()) != a_ids.end();
		});
	}

	void ReadEffects(RE::PlayerCharacter* a_player, State& a_state)
	{
		auto* target = static_cast<RE::MagicTarget*>(a_player);
		using GetList = ActiveEffectList* (*)(RE::MagicTarget*);
		auto* list = (*reinterpret_cast<GetList**>(target))[8](target);
		if (!list)
			return;

		std::vector<const RE::MagicItem*> spells;  // an item can have several effects
		std::vector<std::pair<const RE::MagicItem*, float>> aids;

		float suppressed = 0;

		list->lock.LockRead();
		for (std::uint32_t i = 0; i < list->size; i++) {
			const auto* effect = list->data[i];
			const auto* item = effect ? Field<const std::byte*>(effect, 0x60) : nullptr;
			const auto* base = item ? Field<const RE::TESForm*>(item, 0x10) : nullptr;
			if (!base)
				continue;

			const auto* spell = Field<const RE::MagicItem*>(effect, 0x58);
			if (spell && std::ranges::find(spells, spell) == spells.end()) {
				spells.push_back(spell);
				if (spell->Is(RE::FormType::kALCH) && HasKeyword(*spell, kAidKeywords))
					aids.push_back({ spell, 0.0f });
			}

			const auto total = Field<float>(effect, 0x84);
			const auto left = total - Field<float>(effect, 0x80);
			// The shortest ones are healing and screen effects
			if (const auto aid = std::ranges::find(aids, spell, &std::pair<const RE::MagicItem*, float>::first); aid != aids.end() && total >= 30)
				aid->second = std::max(aid->second, left);

			const auto id = base->GetFormID();
			if (id == kSuppressionEffect)
				suppressed = std::max(suppressed, left);
			if (spell && a_state.addiction.name.empty()) {
				const auto* setting = base->As<RE::EffectSetting>();
				if (spell->GetFormID() == kAddictionSpell || (setting && HasKeyword(*setting, { &kAddictionKeyword, 1 })))
					if (const auto* name = spell->GetFullName(); name && *name)
						a_state.addiction.name = name;
			}
			for (int kind = 0; kind < kKinds; kind++) {
				const auto found = std::ranges::find(kEffects[kind], id);
				if (!id || found == std::end(kEffects[kind]))
					continue;
				// A shorter status can be hidden under a longer one
				if (left > a_state.timers[kind].left)
					a_state.timers[kind] = { left, total, static_cast<int>(found - std::begin(kEffects[kind])), true };
			}
		}
		list->lock.UnlockRead();
		a_state.addiction.suppressed = suppressed;

		for (const auto& [item, left] : aids) {
			const auto* name = item->GetFullName();
			if (left > 0 && name && *name)
				a_state.aids.push_back({ name, left });
		}
		std::ranges::sort(a_state.aids, {}, [](const Aid& a_aid) { return std::pair(a_aid.left, a_aid.name); });
	}

	// The ship the player flies. The ship HUD reads its cargo from here
	RE::TESObjectREFR* GetShip()
	{
		static const REL::Relocation<RE::TESObjectREFR**> ship{ REL::ID(918548) };
		return *ship;
	}

	Load ReadLoad(RE::PlayerCharacter* a_player, RE::TESObjectREFR* a_ship)
	{
		using GetFloat = float (*)(RE::TESObjectREFR*);
		static const REL::Relocation<GetFloat> weight{ REL::ID(63597) };
		static const REL::Relocation<GetFloat> maxWeight{ REL::ID(100785) };
		static const REL::Relocation<GetFloat> maxCargo{ REL::ID(119925) };

		if (a_ship)
			return { weight(a_ship), maxCargo(a_ship) };
		return { weight(a_player), maxWeight(a_player) };
	}

	float ReadSuit(RE::PlayerCharacter* a_player)
	{
		static const auto* value = RE::TESForm::LookupByID<RE::ActorValueInfo>(kSuitValue);
		if (!value)
			return -1;
		const auto current = a_player->GetActorValue(*value);
		const auto full = current - a_player->GetModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, *value);
		return full > 0 ? std::max(current / full, 0.0f) : -1;
	}

	// The same two times as the menu to sleep and wait
	void ReadClock(State& a_state)
	{
		static const REL::Relocation<float (*)()> localTime{ REL::ID(117451) };
		if (const auto* calendar = RE::Calendar::GetSingleton()) {
			a_state.universalHour = calendar->GetHour();
			a_state.localHour = localTime();
		}
	}

	bool HasContraband(const RE::TESObjectREFR* a_owner)
	{
		bool found = false;
		a_owner->ForEachInventoryItem([&](const RE::BGSInventoryItem& a_item) {
			const RE::BGSKeywordForm* keywords = nullptr;
			if (const auto* misc = a_item.object->As<RE::TESObjectMISC>())
				keywords = misc;
			else if (const auto* aid = a_item.object->As<RE::AlchemyItem>())
				keywords = aid;
			found = keywords && HasKeyword(*keywords, { &kContrabandKeyword, 1 });
			return found ? RE::BSContainer::ForEachResult::kStop : RE::BSContainer::ForEachResult::kContinue;
		});
		return found;
	}

	// Looks at every item, so not as often as the rest
	bool ReadContraband(const RE::PlayerCharacter* a_player, const RE::TESObjectREFR* a_ship)
	{
		static Clock::time_point            next{};
		static const RE::TESObjectREFR*     lastShip = nullptr;
		static bool                         found = false;

		const auto now = Clock::now();
		if (now < next && a_ship == lastShip)
			return found;
		next = now + std::chrono::seconds(2);
		lastShip = a_ship;
		found = HasContraband(a_player) || (a_ship && HasContraband(a_ship));
		return found;
	}

	int ReadCredits(const RE::PlayerCharacter* a_player)
	{
		bool          any = false;
		std::uint64_t total = 0;
		a_player->ForEachInventoryItem([&](const RE::BGSInventoryItem& a_item) {
			any = true;
			if (!a_item.object->IsCredits())
				return RE::BSContainer::ForEachResult::kContinue;
			for (const auto& stack : a_item.stacks)
				total += stack.count;
			return RE::BSContainer::ForEachResult::kStop;
		});
		return any ? static_cast<int>(std::min<std::uint64_t>(total, std::numeric_limits<int>::max())) : kCreditsNotKnown;
	}

	// The credits of another game are not a change
	std::atomic<bool> g_gameLoaded = false;

	// As in RE/E/Events.h, which needs many other headers
	struct LoadGameEvent
	{
		static RE::BSTEventSource<LoadGameEvent>* GetEventSource()
		{
			static const REL::Relocation<RE::BSTEventSource<LoadGameEvent>* (*)()> func{ RE::ID::TESLoadGameEvent::GetEventSource };
			return func();
		}
	};

	struct LoadSink : RE::BSTEventSink<LoadGameEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const LoadGameEvent&, RE::BSTEventSource<LoadGameEvent>*) override
		{
			g_gameLoaded = true;
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	bool IsAnyOpen(const RE::UI* a_ui, std::span<const RE::BSFixedString> a_menus)
	{
		return std::ranges::any_of(a_menus, [&](const auto& a_menu) { return a_ui->IsMenuOpen(a_menu); });
	}

	// Menus that can cover the HUD without hiding it
	bool IsCovered(const RE::UI* a_ui)
	{
		static const auto* menus = new std::vector<RE::BSFixedString>{ "BarterMenu", "ContainerMenu", "PickpocketMenu", "InventoryMenu", "DataMenu", "StatusMenu", "SkillsMenu", "PowersMenu", "MissionMenu",
			"MissionBoardMenu", "GalaxyStarMapMenu", "SurfaceMapMenu", "ShipCrewMenu", "SpaceshipEditorMenu", "SpaceshipInfoMenu", "WorkshopMenu", "ResearchMenu", "ArmorCraftingMenu", "WeaponsCraftingMenu",
			"DrugsCraftingMenu", "FoodCraftingMenu", "IndustrialCraftingMenu", "ChargenMenu", "TerminalMenu", "GenesisTerminalMenu", "DialogueMenu", "MessageBoxMenu", "SleepWaitMenu", "PauseMenu", "LoadingMenu", "MainMenu" };
		return IsAnyOpen(a_ui, *menus);
	}

	// The items give their status only while this global is 1 or more
	bool IsSustenanceOn()
	{
		static const auto* global = RE::TESForm::LookupByID<RE::TESGlobal>(0x31324C);
		return !global || global->GetValue() >= 1;
	}

	bool IsDriving()
	{
		const auto* camera = RE::PlayerCamera::GetSingleton();
		return camera && camera->QCameraEquals(RE::CameraState::kVehicle);
	}

	// Only when something changes, to check it later
	void LogState(const State& a_state, bool a_inShip)
	{
		static bool        timers[kKinds]{};
		static std::string last;

		for (int kind = 0; kind < kKinds; kind++) {
			const auto& timer = a_state.timers[kind];
			const auto  active = timer.left > 0;
			if (std::exchange(timers[kind], active) == active)
				continue;
			if (active)
				REX::INFO("{} status: {} left of {}", kKindNames[kind], FormatTime(timer.left), FormatTime(timer.total));
			else
				REX::INFO("{} status ended", kKindNames[kind]);
		}

		const auto text = std::format("{}: aid effects {}, addiction {}, contraband {}, suit {}, maximum weight {:.0f}", a_inShip ? "Ship" : "On foot",
			a_state.aids.size(), a_state.addiction.name.empty() ? "no" : a_state.addiction.suppressed > 0 ? "suppressed" : "yes", a_state.contraband ? "yes" : "no", a_state.suit < 0 ? "not known" : a_state.suit < 0.995f ? "in use" : "full", a_state.load.max);
		if (std::exchange(last, text) != text)
			REX::INFO("{}; weight {:.1f}, local time {:.2f}, UT {:.2f}", text, a_state.load.current, a_state.localHour, a_state.universalHour);
	}

	// ------------------------------------------- the menu in the game, if OSF Settings is installed

	using MenuStatus = OSFSettings::API::Status;
	OSFSettings::API::Client g_menu;
	std::atomic<bool>        g_menuChanged = true;

	void OnMenuChanged(const char*, const char*, void*) noexcept
	{
		g_menuChanged = true;
	}

	struct MenuReader
	{
		int failed = 0;

		void operator()(const char* a_key, bool& a_out) { Check(g_menu.GetBool(kMenuId, a_key, &a_out)); }
		void operator()(const char* a_key, double& a_out, double, double) { Check(g_menu.GetFloat(kMenuId, a_key, &a_out)); }
		void operator()(const char* a_key, int& a_out, int a_min, int a_max)
		{
			std::string text;
			Check(g_menu.GetEnum(kMenuId, a_key, text));
			for (int value = a_min; value <= a_max; value++)
				if (text == std::to_string(value))
					a_out = value;
		}
		void operator()(const char* a_key, std::uint32_t& a_out)
		{
			std::string text;
			Check(g_menu.GetString(kMenuId, a_key, text));
			ParseColor(text, a_out);
		}
		void Check(MenuStatus a_status) { failed += a_status != MenuStatus::Ok; }
	};

	struct MenuWriter
	{
		void operator()(const char* a_key, bool& a_value) { Check(a_key, g_menu.SetBool(kMenuId, a_key, a_value)); }
		void operator()(const char* a_key, double& a_value, double, double) { Check(a_key, g_menu.SetFloat(kMenuId, a_key, a_value)); }
		void operator()(const char* a_key, int& a_value, int, int) { Check(a_key, g_menu.SetEnum(kMenuId, a_key, std::to_string(a_value).c_str())); }
		void operator()(const char* a_key, std::uint32_t& a_value) { Check(a_key, g_menu.SetString(kMenuId, a_key, std::format("{:06X}", a_value))); }
		void Check(const char* a_key, MenuStatus a_status)
		{
			if (a_status != MenuStatus::Ok)
				REX::WARN("{} could not be copied from the .ini to the menu", a_key);
		}
	};

	std::filesystem::path IniPath() { return PluginFolder() / "EssentialsHUD.ini"; }
	std::filesystem::path CustomIniPath() { return PluginFolder() / "EssentialsHUD_custom.ini"; }

	bool ConnectMenu()
	{
		bool enabled = false;
		if (!g_menu.Init() || !g_menu.IsReady() || g_menu.GetBool(kMenuId, "bEnabled", &enabled) != MenuStatus::Ok) {
			REX::INFO("Settings from the .ini: no menu of OSF Settings");
			return false;
		}
		static OSFSettings::API::Subscription subscription{};
		if (g_menu.Subscribe(kMenuId, OnMenuChanged, nullptr, &subscription) != MenuStatus::Ok) {
			REX::WARN("Settings from the .ini: OSF Settings does not tell the changes");
			return false;
		}
		// The first time, start with what the player had in the .ini
		if (!HasMenuValues()) {
			auto settings = LoadSettings(IniPath(), CustomIniPath());
			ForEachSetting(settings, MenuWriter{});
			REX::INFO("Settings copied from the .ini to the menu");
		}
		REX::INFO("Settings from the menu of OSF Settings");
		return true;
	}

	// The menu when there is one. If not, the two .ini, which are read again when they change. All
	// can be adjusted with the game open
	bool ReloadSettings(Settings& a_settings)
	{
		static const auto menu = ConnectMenu();
		if (menu) {
			if (!g_menuChanged.exchange(false))
				return false;
			MenuReader reader;
			ForEachSetting(a_settings, reader);
			REX::INFO("Settings read from the menu: position {}, {}; scale {}; {} failed", a_settings.x, a_settings.y, a_settings.scale, reader.failed);
			return true;
		}

		static std::filesystem::file_time_type lastWrites[2]{};
		static Clock::time_point               nextCheck{};
		static bool                            loaded = false;

		const auto now = Clock::now();
		if (loaded && now < nextCheck)
			return false;
		nextCheck = now + std::chrono::seconds(2);

		// A missing file has no time; the custom one can come and go
		std::filesystem::file_time_type writes[2]{};
		const std::filesystem::path     paths[2]{ IniPath(), CustomIniPath() };
		for (int i = 0; i < 2; i++) {
			std::error_code error;
			writes[i] = std::filesystem::last_write_time(paths[i], error);
			if (error)
				writes[i] = {};
		}
		if (loaded && std::ranges::equal(writes, lastWrites))
			return false;

		if (writes[0] == std::filesystem::file_time_type{})
			REX::WARN("EssentialsHUD.ini not found: using the defaults");
		loaded = true;
		std::ranges::copy(writes, lastWrites);
		a_settings = LoadSettings(paths[0], paths[1]);
		REX::INFO("Settings loaded{}: position {}, {}; scale {}", writes[1] == std::filesystem::file_time_type{} ? "" : ", with EssentialsHUD_custom.ini", a_settings.x, a_settings.y, a_settings.scale);
		return true;
	}

	void Collect()
	{
		static Clock::time_point next{};
		static Settings          settings;

		const auto now = Clock::now();
		if (now < next)
			return;
		next = now + kInterval;

		ReloadSettings(settings);

		Snapshot snapshot;
		snapshot.settings = settings;

		static Clock::time_point ignoreCredits{};
		if (g_gameLoaded.exchange(false)) {
			REX::INFO("Game loaded");
			ignoreCredits = now + std::chrono::seconds(3);
		}
		if (!settings.showCredits || !settings.enabled || now < ignoreCredits)
			snapshot.credits = kCreditsForget;

		MovieRoot*  roots[kHuds]{};
		const auto* ui = RE::UI::GetSingleton();
		auto*       player = RE::PlayerCharacter::GetSingleton();
		if (ui && player && player->parentCell) {
			static bool listening = false;
			if (!std::exchange(listening, true)) {
				static LoadSink sink;
				if (auto* source = LoadGameEvent::GetEventSource())
					source->RegisterSink(&sink);
			}
			static const RE::BSFixedString* menus[kHuds] = { new RE::BSFixedString(kHudInfo[kFoot].menu), new RE::BSFixedString(kHudInfo[kShip].menu) };
			for (int hud = 0; hud < kHuds; hud++)
				if (const auto movie = ui->GetMenuMovie(*menus[hud]))
					roots[hud] = movie->asMovieRoot.get();

			const auto inShip = ui->IsMenuOpen(*menus[kShip]);
			if (settings.enabled && roots[inShip ? kShip : kFoot]) {
				const auto  sustenance = IsSustenanceOn();
				static auto loggedSustenance = !sustenance;
				if (std::exchange(loggedSustenance, sustenance) != sustenance)
					REX::INFO("Sustenance option: {}", sustenance ? "on" : "off");

				auto& state = snapshot.state;
				auto* ship = inShip ? GetShip() : nullptr;
				state.timers[kFood].available = state.timers[kDrink].available = sustenance;
				ReadEffects(player, state);
				if (settings.showWeight)
					state.load = ReadLoad(player, ship);
				if (settings.showSuit)
					state.suit = ReadSuit(player);
				if (settings.showLocalTime || settings.showUniversalTime)
					ReadClock(state);
				if (settings.showContraband)
					state.contraband = ReadContraband(player, ship);
				LogState(state, inShip);
				if (snapshot.credits != kCreditsForget) {
					snapshot.credits = ReadCredits(player);
					snapshot.covered = IsCovered(ui);
				}

				snapshot.visible[kShip] = inShip && settings.showInShip;
				snapshot.visible[kFoot] = !inShip && (settings.showInVehicle || !IsDriving());
			}
		}

		{
			const std::scoped_lock lock{ g_lock };
			g_snapshot = std::move(snapshot);
		}
		for (int hud = 0; hud < kHuds; hud++)
			g_hudRoots[hud].store(roots[hud]);
	}

	// ----------------------------------------------------------------- HUD movie

	bool Call(Value& a_object, const char* a_method, std::initializer_list<Value> a_args = {}, Value* a_result = nullptr)
	{
		Value ignored;
		return a_object.Invoke(a_method, a_result ? a_result : &ignored, a_args.size() ? a_args.begin() : nullptr, a_args.size());
	}

	Value Child(Value& a_parent, const char* a_name)
	{
		Value child;
		if (!Call(a_parent, "getChildByName", { Value(a_name) }, &child) || !child.IsObject())
			return {};
		return child;
	}

	Value Create(MovieRoot* a_root, const char* a_class)
	{
		Value object;
		a_root->CreateObject(&object, a_class);
		return object;
	}

	// The object of the menu: the movie's root in the HUD on foot, one of its children in the ship's
	Value FindHud(MovieRoot* a_root, const char* a_group)
	{
		for (const auto* path : { "root1", "root", "root1.Menu_mc" }) {
			Value hud;
			if (a_root->GetVariable(&hud, path) && hud.IsDisplayObject() && hud.HasMember(a_group))
				return hud;
		}
		return {};
	}

	std::string TextName(int a_index)
	{
		return std::format("Text{}", a_index);
	}

	Value CreateWidget(MovieRoot* a_root, Value& a_hud, const char* a_group, const char* a_name, int a_texts)
	{
		// A MovieClip, because the HUD applies the game's HUD opacity to its MovieClip children
		auto widget = Create(a_root, "flash.display.MovieClip");
		if (!widget.IsDisplayObject())
			return {};
		widget.SetMember("name", a_name);
		widget.SetMember("mouseEnabled", false);
		widget.SetMember("mouseChildren", false);

		// Inside, so that fOpacity and the game's HUD opacity do not overwrite each other
		auto panel = Create(a_root, "flash.display.Sprite");
		if (!panel.IsDisplayObject())
			return {};
		panel.SetMember("name", "Panel");
		for (int i = 0; i < a_texts; i++) {
			auto text = Create(a_root, "flash.text.TextField");
			if (!text.IsDisplayObject())
				return {};
			text.SetMember("name", TextName(i).c_str());
			text.SetMember("selectable", false);
			text.SetMember("embedFonts", true);
			Call(panel, "addChild", { text });
		}
		// On top of the texts too
		for (const auto* name : { "Lines", "Interference" }) {
			auto sprite = Create(a_root, "flash.display.Sprite");
			if (!sprite.IsDisplayObject())
				return {};
			sprite.SetMember("name", name);
			Call(panel, "addChild", { sprite });
		}
		Call(widget, "addChild", { panel });

		Value group, alpha;
		if (a_hud.GetMember(a_group, &group) && group.IsObject() && group.GetMember("alpha", &alpha) && alpha.IsNumber())
			widget.SetMember("alpha", alpha);

		if (!Call(a_hud, "addChild", { widget }))
			return {};
		return Child(a_hud, a_name);
	}

	double Number(const Value& a_value)
	{
		return a_value.IsNumber() ? a_value.GetNumber() :
		       a_value.IsInt()    ? a_value.GetInt() :
		       a_value.IsUInt()   ? a_value.GetUInt() :
		                            -1;
	}

	constexpr auto          kFont = "$MAIN_Font";
	constexpr std::uint32_t kTextColor = 0xFFFFFF;

	// Ways to give the text its font, best first; the first one that the game accepts is kept
	enum class TextStyle
	{
		kOwnFormat,  // change the format the field already has
		kNewFormat,  // make a new format
		kHtml,
		kTotal
	};

	void WriteText(MovieRoot* a_root, Value& a_field, const std::string& a_text, double a_size, std::uint32_t a_color, TextStyle a_style)
	{
		if (a_style == TextStyle::kHtml) {
			const auto html = std::format("<p align=\"left\"><font face=\"{}\" size=\"{}\" color=\"#{:06X}\">{}</font></p>",
				kFont, static_cast<int>(a_size), a_color, a_text);
			a_field.SetMember("htmlText", html.c_str());
			return;
		}

		a_field.SetMember("text", a_text.c_str());
		Value format;
		if (a_style == TextStyle::kOwnFormat)
			Call(a_field, "getTextFormat", {}, &format);
		else
			a_root->CreateObject(&format, "flash.text.TextFormat");
		if (!format.IsObject())
			return;
		format.SetMember("font", kFont);
		format.SetMember("size", a_size);
		format.SetMember("color", a_color);
		format.SetMember("align", "left");
		a_field.SetMember("defaultTextFormat", format);
		Call(a_field, "setTextFormat", { format });
	}

	bool HasStyle(Value& a_field, double a_size, std::uint32_t a_color)
	{
		Value format, size, color;
		return Call(a_field, "getTextFormat", {}, &format) && format.IsObject() &&
		       format.GetMember("size", &size) && std::abs(Number(size) - a_size) < 1 &&
		       format.GetMember("color", &color) && (static_cast<std::int64_t>(Number(color)) & 0xFFFFFF) == a_color;
	}

	bool SetMatrix(MovieRoot* a_root, Value& a_object, const Matrix& a_matrix)
	{
		Value transform, matrix, now, b;
		a_root->CreateObject(&matrix, "flash.geom.Matrix");
		if (!a_object.GetMember("transform", &transform) || !transform.IsObject() || !matrix.IsObject())
			return false;
		matrix.SetMember("a", a_matrix.a);
		matrix.SetMember("b", a_matrix.b);
		matrix.SetMember("c", a_matrix.c);
		matrix.SetMember("d", a_matrix.d);
		matrix.SetMember("tx", a_matrix.x);
		matrix.SetMember("ty", a_matrix.y);
		transform.SetMember("matrix", matrix);
		return transform.GetMember("matrix", &now) && now.IsObject() && now.GetMember("b", &b) && b.IsNumber() && std::abs(b.GetNumber() - a_matrix.b) < 0.01;
	}

	void SetText(MovieRoot* a_root, Value& a_field, const Layout& a_layout, const Label& a_label, double a_size, std::uint32_t a_color = kTextColor)
	{
		static auto style = TextStyle::kTotal;

		a_field.SetMember("visible", !a_label.text.empty());
		if (a_label.text.empty())
			return;

		// Its size is that of the flat field, so first flat and then curved
		SetMatrix(a_root, a_field, {});
		a_field.SetMember("width", a_label.w);
		a_field.SetMember("height", a_size * 1.6);
		static bool logged = false;
		const auto  matrix = TextMatrix(a_layout, a_label, a_size);
		const auto  bent = SetMatrix(a_root, a_field, matrix);
		if (!std::exchange(logged, true))
			REX::INFO("Curved texts: {}", bent ? "accepted" : "not accepted");
		if (!bent) {
			a_field.SetMember("x", matrix.x);
			a_field.SetMember("y", matrix.y);
		}

		if (style != TextStyle::kTotal) {
			WriteText(a_root, a_field, a_label.text, a_size, a_color, style);
			return;
		}
		for (int i = 0; i < static_cast<int>(TextStyle::kTotal); i++) {
			const auto candidate = static_cast<TextStyle>(i);
			WriteText(a_root, a_field, a_label.text, a_size, a_color, candidate);
			const auto ok = HasStyle(a_field, a_size, a_color);
			REX::INFO("Text style {}: {}", i, ok ? "accepted" : "not accepted");
			if (ok || candidate == TextStyle::kHtml) {
				style = candidate;
				return;
			}
		}
	}

	void DrawIcon(Value& a_graphics, const Layout& a_layout, const Glyph& a_glyph)
	{
		const auto at = [&](double a_x, double a_y) { return Curved(a_layout, a_glyph.x + a_x * a_glyph.scale, a_glyph.y + a_y * a_glyph.scale); };

		Call(a_graphics, "beginFill", { Value(a_glyph.color), Value(a_glyph.alpha) });
		std::istringstream path(a_glyph.icon->path);
		for (char command; path >> command;) {
			if (command == 'F') {
				Call(a_graphics, "endFill");
				Call(a_graphics, "beginFill", { Value(a_glyph.color), Value(a_glyph.alpha) });
				continue;
			}
			double a = 0, b = 0, c = 0, d = 0;
			path >> a >> b;
			const auto p = at(a, b);
			if (command == 'M') {
				Call(a_graphics, "moveTo", { Value(p.x), Value(p.y) });
			} else if (command == 'L') {
				Call(a_graphics, "lineTo", { Value(p.x), Value(p.y) });
			} else {
				path >> c >> d;
				const auto q = at(c, d);
				Call(a_graphics, "curveTo", { Value(p.x), Value(p.y), Value(q.x), Value(q.y) });
			}
		}
		Call(a_graphics, "endFill");
	}

	void DrawRects(Value& a_graphics, const Layout& a_layout, const std::vector<Rect>& a_rects)
	{
		for (const auto& rect : a_rects) {
			Call(a_graphics, "beginFill", { Value(rect.color), Value(rect.alpha) });
			bool first = true;
			for (const auto& [x, y] : Outline(a_layout, rect))
				Call(a_graphics, std::exchange(first, false) ? "moveTo" : "lineTo", { Value(x), Value(y) });
			Call(a_graphics, "endFill");
		}
	}

	// Replaces what one of the two sprites on top shows
	void DrawOnTop(Value& a_panel, const char* a_name, const Layout& a_layout, const std::vector<Rect>& a_rects)
	{
		auto  sprite = Child(a_panel, a_name);
		Value graphics;
		if (!sprite.IsDisplayObject() || !sprite.GetMember("graphics", &graphics) || !graphics.IsObject())
			return;
		Call(graphics, "clear");
		DrawRects(graphics, a_layout, a_rects);
	}

	// What each widget shows now. Each one is only used from the update of its own movie
	struct Shown
	{
		bool     reported = false;
		bool     visible = false;
		bool     placeLogged = false;
		Layout   layout;
		Settings settings;
	};
	Shown g_shown[kHuds];

	// The moving part of the screen design, many times per second
	void Animate(MovieRoot* a_root, Hud a_hud)
	{
		const auto& [reported, visible, placeLogged, layout, s] = g_shown[a_hud];
		if (!visible || !layout.screen || s.interference <= 0)
			return;
		auto hud = FindHud(a_root, kHudInfo[a_hud].group);
		if (!hud.IsDisplayObject())
			return;
		auto widget = Child(hud, kName);
		if (!widget.IsDisplayObject())
			return;
		auto panel = Child(widget, "Panel");
		if (!panel.IsDisplayObject())
			return;

		static const auto start = Clock::now();
		const auto        now = MakeInterference(layout, std::chrono::duration<double>(Clock::now() - start).count(), s.interference);
		panel.SetMember("x", (a_hud == kShip ? s.shipX : s.x) + now.shift * s.scale);
		panel.SetMember("alpha", s.opacity / 100 * now.light);
		DrawOnTop(panel, "Interference", layout, now.rects);
	}

	// Where the game puts its own part of the HUD, to know what it does on wide screens
	void LogPlace(Value& a_hud, Value& a_group, const char* a_menu)
	{
		const auto read = [](Value& a_object, const char* a_name) {
			Value value;
			return a_object.IsObject() && a_object.GetMember(a_name, &value) ? Number(value) : -1;
		};
		Value stage;
		a_hud.GetMember("stage", &stage);
		REX::INFO("{}: its group is at {}, {}; the menu at {}, {}, scale {}; stage {}x{}", a_menu, read(a_group, "x"), read(a_group, "y"),
			read(a_hud, "x"), read(a_hud, "y"), read(a_hud, "scaleX"), read(stage, "stageWidth"), read(stage, "stageHeight"));
	}

	// Whether the game shows that part of its HUD: not in dialogue, with the scanner and at other moments
	bool IsGroupVisible(Value& a_hud, const char* a_group)
	{
		Value group, visible;
		return !a_hud.GetMember(a_group, &group) || !group.IsObject() || !group.GetMember("visible", &visible) || !visible.IsBoolean() || visible.GetBoolean();
	}

	double Seconds()
	{
		static const auto start = Clock::now();
		return std::chrono::duration<double>(Clock::now() - start).count();
	}

	std::mutex       g_creditsLock;
	CreditsAnimation g_credits;  // guarded by g_creditsLock: the two HUDs share it, so nothing is shown twice

	// The credits in the middle of the screen, many times per second while they are shown
	void DrawCredits(MovieRoot* a_root, Hud a_hud)
	{
		struct Drawn
		{
			bool   visible = false;
			bool   failed = false;
			Layout layout;
		};
		static Drawn all[kHuds];
		auto&        drawn = all[a_hud];

		Settings s;
		int      credits;
		bool     active, covered;
		{
			const std::scoped_lock lock{ g_lock };
			s = g_snapshot.settings;
			credits = g_snapshot.credits;
			active = g_snapshot.visible[a_hud];
			covered = g_snapshot.covered;
		}
		if (drawn.failed)
			return;
		{
			const std::scoped_lock lock{ g_creditsLock };
			if (!drawn.visible && (!active || !g_credits.IsPending(credits)))
				return;
		}

		auto hud = FindHud(a_root, kHudInfo[a_hud].group);
		if (!hud.IsDisplayObject())
			return;
		CreditsView view;
		if (active) {
			const auto             canShow = !covered && IsGroupVisible(hud, kHudInfo[a_hud].group);
			const std::scoped_lock lock{ g_creditsLock };
			view = g_credits.Update(Seconds(), credits, canShow);
		}

		auto widget = Child(hud, kCreditsName);
		if (!view.visible) {
			if (widget.IsDisplayObject())
				widget.SetMember("visible", false);
			drawn.visible = false;
			return;
		}
		if (!widget.IsDisplayObject()) {
			widget = CreateWidget(a_root, hud, kHudInfo[a_hud].group, kCreditsName, kCreditsTexts);
			drawn.layout = {};
		}
		auto panel = widget.IsDisplayObject() ? Child(widget, "Panel") : Value();
		if (!panel.IsDisplayObject()) {
			drawn.failed = true;
			REX::ERROR("The credits could not be added to {}", kHudInfo[a_hud].menu);
			return;
		}
		if (!std::exchange(drawn.visible, true)) {
			REX::INFO("Credits: {} to {}", view.from, view.to);
			widget.SetMember("visible", true);
		}
		panel.SetMember("x", s.creditsX);
		panel.SetMember("y", s.creditsY);
		panel.SetMember("alpha", s.opacity / 100 * view.alpha);

		const auto layout = MakeCreditsLayout(s, view);
		if (layout.rects != drawn.layout.rects || layout.icons != drawn.layout.icons) {
			Value graphics;
			if (panel.GetMember("graphics", &graphics) && graphics.IsObject()) {
				Call(graphics, "clear");
				DrawRects(graphics, layout, layout.rects);
				for (const auto& icon : layout.icons)
					DrawIcon(graphics, layout, icon);
			}
		}
		if (layout.panel != drawn.layout.panel || layout.screen != drawn.layout.screen || layout.lines != drawn.layout.lines)
			DrawOnTop(panel, "Lines", layout, ScreenLines(layout));
		for (int i = 0; i < kCreditsTexts; i++) {
			auto text = Child(panel, TextName(i).c_str());
			if (!text.IsDisplayObject())
				continue;
			if (layout.labels[i] != drawn.layout.labels[i])
				SetText(a_root, text, layout, layout.labels[i], CreditsTextSize(s, i), i == kDeltaText ? CreditsColor(s, view) : kTextColor);
			if (i == kDeltaText)
				text.SetMember("alpha", view.deltaAlpha);
		}
		drawn.layout = layout;
	}

	void Draw(MovieRoot* a_root, Hud a_hud)
	{
		auto&       reported = g_shown[a_hud].reported;
		auto&       drawn = g_shown[a_hud].layout;
		g_shown[a_hud].visible = false;
		const auto* groupName = kHudInfo[a_hud].group;

		Snapshot snapshot;
		{
			const std::scoped_lock lock{ g_lock };
			snapshot = g_snapshot;
		}

		auto hud = FindHud(a_root, groupName);
		if (!hud.IsDisplayObject()) {
			if (!std::exchange(reported, true))
				REX::ERROR("{} not recognised: nothing will be shown there", kHudInfo[a_hud].menu);
			return;
		}

		const auto layout = snapshot.visible[a_hud] ? MakeLayout(snapshot.settings, snapshot.state) : Layout{};
		auto       widget = Child(hud, kName);
		if (!widget.IsDisplayObject()) {
			if (layout.Empty())
				return;
			widget = CreateWidget(a_root, hud, groupName, kName, kTexts);
			if (!widget.IsDisplayObject()) {
				if (!std::exchange(reported, true))
					REX::ERROR("The bars could not be added to {}", kHudInfo[a_hud].menu);
				return;
			}
			drawn = {};
			REX::INFO("Bars added to {}", kHudInfo[a_hud].menu);
		}

		// Hide together with that part of the HUD: dialogue, scanner and other moments without HUD
		bool  hudVisible = true;
		Value group, visible;
		if (hud.GetMember(groupName, &group) && group.IsObject() && group.GetMember("visible", &visible) && visible.IsBoolean())
			hudVisible = visible.GetBoolean();

		const auto show = hudVisible && !layout.Empty();
		widget.SetMember("visible", show);
		if (!show)
			return;
		if (!std::exchange(g_shown[a_hud].placeLogged, true))
			LogPlace(hud, group, kHudInfo[a_hud].menu);

		const auto& s = snapshot.settings;
		auto        panel = Child(widget, "Panel");
		if (!panel.IsDisplayObject())
			return;
		g_shown[a_hud].visible = true;
		const auto calmed = g_shown[a_hud].settings.interference > 0 && s.interference <= 0;
		g_shown[a_hud].settings = s;
		if (calmed)
			DrawOnTop(panel, "Interference", layout, {});
		panel.SetMember("x", a_hud == kShip ? s.shipX : s.x);
		panel.SetMember("y", a_hud == kShip ? s.shipY : s.y);
		panel.SetMember("scaleX", s.scale);
		panel.SetMember("scaleY", s.scale);
		panel.SetMember("alpha", s.opacity / 100);

		if (layout == drawn)
			return;
		const auto sameLines = layout.screen == drawn.screen && layout.lines == drawn.lines && layout.panel == drawn.panel && layout.curve == drawn.curve && layout.width == drawn.width;
		drawn = layout;
		if (!sameLines) {
			DrawOnTop(panel, "Lines", layout, ScreenLines(layout));
			DrawOnTop(panel, "Interference", layout, {});
		}

		Value graphics;
		if (panel.GetMember("graphics", &graphics) && graphics.IsObject()) {
			Call(graphics, "clear");
			DrawRects(graphics, layout, layout.rects);
			for (const auto& icon : layout.icons)
				DrawIcon(graphics, layout, icon);
		} else if (!std::exchange(reported, true)) {
			REX::ERROR("The HUD does not allow drawing: only the times will be shown");
		}

		for (int i = 0; i < kTexts; i++) {
			auto text = Child(panel, TextName(i).c_str());
			if (text.IsDisplayObject())
				SetText(a_root, text, layout, layout.labels[i], s.textSize);
		}
	}

	// ASMovieRootBase::AdvanceFrame, shared by every menu's movie
	using AdvanceFrame = void (*)(MovieRoot*, bool);
	AdvanceFrame g_advanceFrame = nullptr;

	void OnAdvanceFrame(MovieRoot* a_root, bool a_nextFrame)
	{
		g_advanceFrame(a_root, a_nextFrame);

		for (int hud = 0; hud < kHuds; hud++) {
			if (a_root != g_hudRoots[hud].load())
				continue;

			static Clock::time_point next[kHuds]{};
			const auto               now = Clock::now();
			if (now >= next[hud]) {
				next[hud] = now + kInterval;
				Draw(a_root, static_cast<Hud>(hud));
			}

			static Clock::time_point nextFrame[kHuds]{};
			if (now >= nextFrame[hud]) {
				nextFrame[hud] = now + std::chrono::milliseconds(33);
				Animate(a_root, static_cast<Hud>(hud));
				DrawCredits(a_root, static_cast<Hud>(hud));
			}
			return;
		}
	}
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	// Everything here was checked in one version of the game: in any other, do nothing
	if (a_sfse->RuntimeVersion() != SFSE::RUNTIME_SF_1_16_244)
		return false;

	// Without this file CommonLibSF would close the game
	std::error_code error;
	if (!std::filesystem::exists(PluginFolder() / "versionlib-1-16-244-0.bin", error))
		return false;

	SFSE::Init(a_sfse);

	const auto* tasks = SFSE::GetTaskInterface();
	if (!tasks) {
		REX::ERROR("This SFSE is too old: nothing will be shown");
		return false;
	}

	REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE::Scaleform__GFx__AS3__MovieRoot[0] };
	g_advanceFrame = reinterpret_cast<AdvanceFrame>(*reinterpret_cast<std::uintptr_t*>(vtable.address() + 2 * sizeof(void*)));
	vtable.write_vfunc(2, OnAdvanceFrame);

	tasks->AddPermanentTask([]() { Collect(); });
	REX::INFO("Ready");
	return true;
}
