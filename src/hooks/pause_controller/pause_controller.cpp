#include "pause_controller.h"
#include "plugin_helpers.h"
#include "plugin_interface.h"
#include "sdk_helpers.h"
#include "keepticking_fields.h"
#include "menu_pause_policy.h"
#include "plugin_config.h"
#include <windows.h>
#include <atomic>

namespace Hooks::PauseController
{
	using FUpdatePause = void*(__fastcall*)(void*);

	// The fallback for a loader or build whose map has no row for
	// KeepTickingFields::UpdatePause.
	static constexpr const char* kUpdatePausePattern =
		"40 53 55 56 41 56 41 57 48 83 EC ?? 45 33 FF 48 8B E9";

	static HookHandle   g_updatePauseHandle = nullptr;
	static FUpdatePause Original_UpdatePause = nullptr;
	static uintptr_t    g_imageBase = 0;

	// Resolved during OnPluginLoadHooks; 0 means the pattern missed on this build.
	static uintptr_t    g_updatePauseAddr = 0;

	// True when the game's UpdatePause ran on the last tick, or may have before
	// the hook went in, so the world may still sit at pause speed. The detour
	// runs on the game thread; Uninstall can run elsewhere, so it is atomic.
	static std::atomic<bool> g_originalRanLastTick{true};

	// Puts the world's time dilation back to 1.0. False when there is no world
	// yet, so the caller tries again on the next tick.
	static bool SetNormalSpeed()
	{
		SDK::UWorld* World = SDKHelpers::GetWorld();
		if (!World)
			return false;

		SDK::AWorldSettings* WorldSettings = World->K2_GetWorldSettings();
		float* timeDilation = KeepTickingFields::WorldSettingsTimeDilation.In(WorldSettings);
		if (!timeDilation)
			return false;

		*timeDilation = 1.0f;
		return true;
	}

	static void* __fastcall Detour_UpdatePause(void* thisPtr)
	{
		const int32_t players = SDKHelpers::GetPlayerCount();
		const bool pauseWhenAllInMenu = players > 0 && KeepTickingConfig::Config::PauseWhenAllInMenu();
		const PauseDecision d = DecidePause(players, pauseWhenAllInMenu, g_originalRanLastTick);

		bool restored = true;
		if (d.restoreNormalSpeed)
			restored = SetNormalSpeed();

		if (d.callOriginal)
		{
			g_originalRanLastTick = true;
			return Original_UpdatePause(thisPtr);
		}

		// A restore that could not write (no world yet) is tried again next tick.
		g_originalRanLastTick = !restored;
		return nullptr;
	}

	void Resolve(IPluginSelf* self, IPluginHookScanner* scanner)
	{
		if (!self || !scanner)
			return;

		// Optional: a miss does not fail the scan itself, but the loader then
		// reports the plugin as not loaded and refuses it, with the reason in
		// ModLoader.log. Install() also logs the unresolved address.
		//
		// FUNCTION_START: a detour is written over this address, so it has to be
		// a function's primary entry with room for the 14-byte jump. The
		// prologue here (40 53 55 56 41 56 41 57 ...) is an ordinary one that
		// plenty of other functions share, which is precisely when a match
		// needs checking against the exception directory rather than trusting
		// the bytes.
		//
		// The loader's map answers first; the pattern is this plugin's own
		// fallback.
		g_updatePauseAddr = PluginMap::Function(scanner, self, KeepTickingFields::UpdatePause,
			kUpdatePausePattern, PLUGIN_SCAN_FUNCTION_START, PLUGIN_SCAN_FLAG_OPTIONAL);
	}

	void Install(IPluginHookUtils* hookUtils)
	{
		if (!hookUtils)
		{
			LOG_ERROR("[KeepTicking] hookUtils is null");
			return;
		}

		g_imageBase = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));

		const uintptr_t addr = g_updatePauseAddr;
		if (!addr)
		{
			LOG_ERROR("[KeepTicking] UpdatePause unresolved - server pause will NOT be suppressed");
			return;
		}

		g_updatePauseHandle = hookUtils->Install(
			addr,
			reinterpret_cast<void*>(Detour_UpdatePause),
			reinterpret_cast<void**>(&Original_UpdatePause)
		);

		if (g_updatePauseHandle)
			LOG_INFO("[KeepTicking] UpdatePause suppressed (abs: 0x%llX, RVA: 0x%llX)", addr, addr - g_imageBase);
		else
			LOG_ERROR("[KeepTicking] Pattern found but hook install failed (abs: 0x%llX)", addr);
	}

	void Uninstall(IPluginHookUtils* hookUtils)
	{
		if (g_updatePauseHandle && hookUtils)
		{
			hookUtils->Remove(g_updatePauseHandle);
			g_updatePauseHandle = nullptr;
			Original_UpdatePause = nullptr;
			g_originalRanLastTick = true;
			LOG_INFO("[KeepTicking] UpdatePause hook removed");
		}
	}
}
