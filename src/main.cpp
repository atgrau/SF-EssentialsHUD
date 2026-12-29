// SPDX-License-Identifier: GPL-3.0-or-later
// Needs HUD: how long the food, drink and rest statuses have left, on screen.
//
// Two parts that only share a small snapshot:
//   Collect()  runs in the game's main thread and reads the player's active effects
//   Draw()     runs inside the HUD movie's own update and draws on top of it
#include "layout.h"
#include "settings.h"

#include <SFSE/SFSE.h>

#include <RE/A/Actor.h>
#include <RE/B/BSLock.h>
#include <RE/P/PlayerCamera.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/T/TESGlobal.h>
#include <RE/U/UI.h>

#include <RE/S/ScaleformGFxASMovieRootBase.h>  // needs UI.h before it

#include <atomic>
#include <chrono>
#include <mutex>
#include <sstream>

SFSE_PLUGIN_VERSION = []() noexcept {
	SFSE::PluginVersionData v{};
	v.PluginVersion({ 1, 0, 0, 0 });
	v.PluginName("NeedsHUD");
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
	constexpr auto kName = "NeedsHUD";

	constexpr const char* kKindNames[kKinds] = { "Food", "Drink", "Rest" };
	constexpr const char* kTextNames[kKinds] = { "Text0", "Text1", "Text2" };

	// Starfield.esm: the effects behind each status, by level
	constexpr std::uint32_t kEffects[kKinds][3] = {
		{ 0x2EE5C4, 0x2EE5BD, 0x2EE5EF },
		{ 0x2EE992, 0x2EE995, 0x2EE994 },
		{ 0x05C527, 0, 0 },  // WellRestedEffect
	};

	struct Snapshot
	{
		Settings settings;
		Timer    timers[kKinds];
		bool     visible = false;
	};

	std::mutex              g_lock;
	Snapshot                g_snapshot;             // guarded by g_lock
	std::atomic<MovieRoot*> g_hudRoot{ nullptr };  // only compared, never followed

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

	void ReadTimers(RE::PlayerCharacter* a_player, Timer (&a_timers)[kKinds])
	{
		auto* target = static_cast<RE::MagicTarget*>(a_player);
		using GetList = ActiveEffectList* (*)(RE::MagicTarget*);
		auto* list = (*reinterpret_cast<GetList**>(target))[8](target);
		if (!list)
			return;

		list->lock.LockRead();
		for (std::uint32_t i = 0; i < list->size; i++) {
			const auto* effect = list->data[i];
			const auto* item = effect ? Field<const std::byte*>(effect, 0x60) : nullptr;
			const auto* base = item ? Field<const RE::TESForm*>(item, 0x10) : nullptr;
			if (!base)
				continue;

			const auto id = base->GetFormID();
			for (int kind = 0; kind < kKinds; kind++) {
				const auto found = std::ranges::find(kEffects[kind], id);
				if (!id || found == std::end(kEffects[kind]))
					continue;
				const auto total = Field<float>(effect, 0x84);
				const auto left = total - Field<float>(effect, 0x80);
				// A shorter status can be hidden under a longer one
				if (left > a_timers[kind].left)
					a_timers[kind] = { left, total, static_cast<int>(found - std::begin(kEffects[kind])), true };
			}
		}
		list->lock.UnlockRead();
	}

	// The items give their status only while this global is 1 or more
	bool IsSustenanceOn()
	{
		static const auto* global = RE::TESForm::LookupByID<RE::TESGlobal>(0x31324C);
		return !global || global->GetValue() >= 1;
	}

	bool IsOnFoot(const RE::UI* a_ui, bool a_allowVehicle)
	{
		static const auto* shipHud = new RE::BSFixedString("SpaceshipHudMenu");
		if (a_ui->IsMenuOpen(*shipHud))
			return false;

		const auto* camera = RE::PlayerCamera::GetSingleton();
		return a_allowVehicle || !camera || !camera->QCameraEquals(RE::CameraState::kVehicle);
	}

	// The .ini is read again when it changes, so it can be adjusted with the game open
	bool ReloadSettings(Settings& a_settings)
	{
		static const auto                      path = PluginFolder() / "NeedsHUD.ini";
		static std::filesystem::file_time_type lastWrite{};
		static Clock::time_point               nextCheck{};
		static bool                            loaded = false;

		const auto now = Clock::now();
		if (loaded && now < nextCheck)
			return false;
		nextCheck = now + std::chrono::seconds(2);

		std::error_code error;
		auto            write = std::filesystem::last_write_time(path, error);
		if (error)
			write = {};
		if (loaded && write == lastWrite)
			return false;

		if (error)
			REX::WARN("NeedsHUD.ini not found: using the defaults");
		loaded = true;
		lastWrite = write;
		a_settings = LoadSettings(path);
		REX::INFO("Settings loaded: position {}, {}; scale {}", a_settings.x, a_settings.y, a_settings.scale);
		return true;
	}

	void Collect()
	{
		static Clock::time_point next{};
		static Settings          settings;
		static bool              logged[kKinds]{};

		const auto now = Clock::now();
		if (now < next)
			return;
		next = now + kInterval;

		ReloadSettings(settings);

		Snapshot snapshot;
		snapshot.settings = settings;

		MovieRoot*  root = nullptr;
		const auto* ui = RE::UI::GetSingleton();
		auto*       player = RE::PlayerCharacter::GetSingleton();
		if (ui && player && player->parentCell) {
			static const auto* hudMenu = new RE::BSFixedString("HUDMenu");
			if (const auto movie = ui->GetMenuMovie(*hudMenu))
				root = movie->asMovieRoot.get();

			if (root && settings.enabled) {
				const auto  sustenance = IsSustenanceOn();
				static auto loggedSustenance = !sustenance;
				if (std::exchange(loggedSustenance, sustenance) != sustenance)
					REX::INFO("Sustenance option: {}", sustenance ? "on" : "off");
				snapshot.timers[kFood].available = snapshot.timers[kDrink].available = sustenance;
				ReadTimers(player, snapshot.timers);
				snapshot.visible = IsOnFoot(ui, settings.showInVehicle);
			}
		}

		for (int kind = 0; kind < kKinds; kind++) {
			const auto active = snapshot.timers[kind].left > 0;
			if (active != logged[kind] && root) {
				logged[kind] = active;
				if (active)
					REX::INFO("{} status: {} left of {}", kKindNames[kind], FormatTime(snapshot.timers[kind].left), FormatTime(snapshot.timers[kind].total));
				else
					REX::INFO("{} status ended", kKindNames[kind]);
			}
		}

		{
			const std::scoped_lock lock{ g_lock };
			g_snapshot = snapshot;
		}
		g_hudRoot.store(root);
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

	// The HUDMenu object: the movie's root, in the original HUD and in StarUI's
	Value FindHud(MovieRoot* a_root)
	{
		for (const auto* path : { "root1", "root", "root1.Menu_mc" }) {
			Value hud;
			if (a_root->GetVariable(&hud, path) && hud.IsDisplayObject() && hud.HasMember("BottomLeftGroup_mc"))
				return hud;
		}
		return {};
	}

	Value CreateWidget(MovieRoot* a_root, Value& a_hud)
	{
		// A MovieClip, because the HUD applies the game's HUD opacity to its MovieClip children
		auto widget = Create(a_root, "flash.display.MovieClip");
		if (!widget.IsDisplayObject())
			return {};
		widget.SetMember("name", kName);
		widget.SetMember("mouseEnabled", false);
		widget.SetMember("mouseChildren", false);

		// Inside, so that fOpacity and the game's HUD opacity do not overwrite each other
		auto panel = Create(a_root, "flash.display.Sprite");
		if (!panel.IsDisplayObject())
			return {};
		panel.SetMember("name", "Panel");
		for (const auto* name : kTextNames) {
			auto text = Create(a_root, "flash.text.TextField");
			if (!text.IsDisplayObject())
				return {};
			text.SetMember("name", name);
			text.SetMember("selectable", false);
			text.SetMember("embedFonts", true);
			Call(panel, "addChild", { text });
		}
		Call(widget, "addChild", { panel });

		Value group, alpha;
		if (a_hud.GetMember("BottomLeftGroup_mc", &group) && group.IsObject() && group.GetMember("alpha", &alpha) && alpha.IsNumber())
			widget.SetMember("alpha", alpha);

		if (!Call(a_hud, "addChild", { widget }))
			return {};
		return Child(a_hud, kName);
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

	void WriteText(MovieRoot* a_root, Value& a_field, const std::string& a_text, double a_size, TextStyle a_style)
	{
		if (a_style == TextStyle::kHtml) {
			const auto html = std::format("<p align=\"left\"><font face=\"{}\" size=\"{}\" color=\"#{:06X}\">{}</font></p>",
				kFont, static_cast<int>(a_size), kTextColor, a_text);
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
		format.SetMember("color", kTextColor);
		format.SetMember("align", "left");
		a_field.SetMember("defaultTextFormat", format);
		Call(a_field, "setTextFormat", { format });
	}

	bool HasStyle(Value& a_field, double a_size)
	{
		Value format, size, color;
		return Call(a_field, "getTextFormat", {}, &format) && format.IsObject() &&
		       format.GetMember("size", &size) && std::abs(Number(size) - a_size) < 1 &&
		       format.GetMember("color", &color) && (static_cast<std::int64_t>(Number(color)) & 0xFFFFFF) == kTextColor;
	}

	void SetText(MovieRoot* a_root, Value& a_field, const Label& a_label, const Settings& s)
	{
		static auto style = TextStyle::kTotal;

		a_field.SetMember("visible", !a_label.text.empty());
		if (a_label.text.empty())
			return;

		const auto width = s.textSize * 5;
		a_field.SetMember("width", width);
		a_field.SetMember("height", s.textSize * 1.6);
		a_field.SetMember("x", a_label.x);
		a_field.SetMember("y", a_label.y);

		if (style != TextStyle::kTotal) {
			WriteText(a_root, a_field, a_label.text, s.textSize, style);
			return;
		}
		for (int i = 0; i < static_cast<int>(TextStyle::kTotal); i++) {
			const auto candidate = static_cast<TextStyle>(i);
			WriteText(a_root, a_field, a_label.text, s.textSize, candidate);
			const auto ok = HasStyle(a_field, s.textSize);
			REX::INFO("Text style {}: {}", i, ok ? "accepted" : "not accepted");
			if (ok || candidate == TextStyle::kHtml) {
				style = candidate;
				return;
			}
		}
	}

	void DrawIcon(Value& a_graphics, const Glyph& a_glyph)
	{
		const auto x = [&](double a_value) { return Value(a_glyph.x + a_value * a_glyph.scale); };
		const auto y = [&](double a_value) { return Value(a_glyph.y + a_value * a_glyph.scale); };

		Call(a_graphics, "beginFill", { Value(a_glyph.color), Value(a_glyph.alpha) });
		std::istringstream path(a_glyph.icon->path);
		for (char command; path >> command;) {
			double a = 0, b = 0, c = 0, d = 0;
			path >> a >> b;
			if (command == 'M') {
				Call(a_graphics, "moveTo", { x(a), y(b) });
			} else if (command == 'L') {
				Call(a_graphics, "lineTo", { x(a), y(b) });
			} else {
				path >> c >> d;
				Call(a_graphics, "curveTo", { x(a), y(b), x(c), y(d) });
			}
		}
		Call(a_graphics, "endFill");
	}

	void Draw(MovieRoot* a_root)
	{
		static bool   reported = false;
		static Layout drawn;  // what the widget shows now

		Snapshot snapshot;
		{
			const std::scoped_lock lock{ g_lock };
			snapshot = g_snapshot;
		}

		auto hud = FindHud(a_root);
		if (!hud.IsDisplayObject()) {
			if (!std::exchange(reported, true))
				REX::ERROR("HUD not recognised: nothing will be shown");
			return;
		}

		const auto layout = snapshot.visible ? MakeLayout(snapshot.settings, snapshot.timers) : Layout{};
		auto       widget = Child(hud, kName);
		if (!widget.IsDisplayObject()) {
			if (layout.Empty())
				return;
			widget = CreateWidget(a_root, hud);
			if (!widget.IsDisplayObject()) {
				if (!std::exchange(reported, true))
					REX::ERROR("The bars could not be added to the HUD");
				return;
			}
			drawn = {};
			REX::INFO("Bars added to the HUD");
		}

		// Hide together with the watch: dialogue, scanner and other moments without HUD
		bool  hudVisible = true;
		Value group, visible;
		if (hud.GetMember("BottomLeftGroup_mc", &group) && group.IsObject() && group.GetMember("visible", &visible) && visible.IsBoolean())
			hudVisible = visible.GetBoolean();

		const auto show = hudVisible && !layout.Empty();
		widget.SetMember("visible", show);
		if (!show)
			return;

		const auto& s = snapshot.settings;
		auto        panel = Child(widget, "Panel");
		if (!panel.IsDisplayObject())
			return;
		panel.SetMember("x", s.x);
		panel.SetMember("y", s.y);
		panel.SetMember("scaleX", s.scale);
		panel.SetMember("scaleY", s.scale);
		panel.SetMember("alpha", s.opacity / 100);

		if (layout == drawn)
			return;
		drawn = layout;

		Value graphics;
		if (panel.GetMember("graphics", &graphics) && graphics.IsObject()) {
			Call(graphics, "clear");
			for (const auto& rect : layout.rects) {
				Call(graphics, "beginFill", { Value(rect.color), Value(rect.alpha) });
				Call(graphics, "drawRect", { Value(rect.x), Value(rect.y), Value(rect.w), Value(rect.h) });
				Call(graphics, "endFill");
			}
			for (const auto& icon : layout.icons)
				DrawIcon(graphics, icon);
		} else if (!std::exchange(reported, true)) {
			REX::ERROR("The HUD does not allow drawing: only the times will be shown");
		}

		for (int i = 0; i < kKinds; i++) {
			auto text = Child(panel, kTextNames[i]);
			if (text.IsDisplayObject())
				SetText(a_root, text, layout.labels[i], s);
		}
	}

	// ASMovieRootBase::AdvanceFrame, shared by every menu's movie
	using AdvanceFrame = void (*)(MovieRoot*, bool);
	AdvanceFrame g_advanceFrame = nullptr;

	void OnAdvanceFrame(MovieRoot* a_root, bool a_nextFrame)
	{
		g_advanceFrame(a_root, a_nextFrame);

		if (a_root != g_hudRoot.load())
			return;

		static Clock::time_point next{};
		const auto               now = Clock::now();
		if (now < next)
			return;
		next = now + kInterval;
		Draw(a_root);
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
