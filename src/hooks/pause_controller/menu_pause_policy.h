#pragma once

namespace Hooks::PauseController
{
	// What the UpdatePause detour does on one tick.
	struct PauseDecision
	{
		bool callOriginal;       // run the game's own UpdatePause
		bool restoreNormalSpeed; // write the world's time dilation back to 1.0
	};

	// players: connected players. pauseWhenAllInMenu: the host setting.
	// originalRanLastTick: the game's UpdatePause ran on the previous tick (or
	// may have, before the hook was installed), so it may have left the world
	// at its pause speed.
	inline PauseDecision DecidePause(int players, bool pauseWhenAllInMenu, bool originalRanLastTick)
	{
		if (players <= 0)
			return { false, true };              // nobody online: keep the world at normal speed
		if (pauseWhenAllInMenu)
			return { true, false };              // the game's own menu pause
		return { false, originalRanLastTick };   // keep running; undo a pause the game left behind, once
	}
}
