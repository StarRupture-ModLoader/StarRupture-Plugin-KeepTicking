#pragma once

#include "plugin_interface.h"
#include <windows.h>

namespace KeepTickingConfig
{
	static const ConfigEntry CONFIG_ENTRIES[] = {
		{
			"General",
			"Enabled",
			ConfigValueType::Boolean,
			"true",
			"Enable or disable the plugin."
		},
		{
			"General",
			"PauseWhenAllInMenu",
			ConfigValueType::Boolean,
			"false",
			"Pause when every player is in the menu"
		}
	};

	static const ConfigSchema SCHEMA = {
		CONFIG_ENTRIES,
		sizeof(CONFIG_ENTRIES) / sizeof(ConfigEntry)
	};

	class Config
	{
	public:
		static void Initialize(IPluginSelf* self)
		{
			s_self = self;
			if (s_self)
				s_self->config->InitializeFromSchema(s_self, &SCHEMA);
		}

		static bool IsPluginEnabled()
		{
			return s_self ? s_self->config->ReadBool(s_self, "General", "Enabled", true) : false;
		}

		// Game thread only (the UpdatePause detour). Re-reads the loader's cached
		// value at most once a second; the loader re-reads the ini on change.
		static bool PauseWhenAllInMenu()
		{
			const ULONGLONG now = GetTickCount64();
			if (s_self && now >= s_nextPauseRead)
			{
				s_pauseWhenAllInMenu = s_self->config->ReadBool(s_self, "General", "PauseWhenAllInMenu", false);
				s_nextPauseRead = now + 1000;
			}
			return s_pauseWhenAllInMenu;
		}

	private:
		static IPluginSelf* s_self;
		static bool s_pauseWhenAllInMenu;
		static ULONGLONG s_nextPauseRead;
	};
}
