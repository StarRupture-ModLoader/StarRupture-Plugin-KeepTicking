#include "plugin_config.h"

namespace KeepTickingConfig
{
	IPluginSelf* Config::s_self = nullptr;
	bool Config::s_pauseWhenAllInMenu = false;
	ULONGLONG Config::s_nextPauseRead = 0;
}
