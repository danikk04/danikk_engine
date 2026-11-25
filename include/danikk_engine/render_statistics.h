#pragma once

#include <danikk_engine/danikk_engine.h>

namespace danikk_engine
{
	/** @brief Moves the completed draw-call count to the last-frame value and starts a new count. */
	void beginRenderStatisticsFrame();
	/** @brief Returns the number of Mesh instances that currently own allocated OpenGL buffers. */
	uint64 getActiveMeshCount();
	/** @brief Returns the draw calls counted during the most recently completed frame. */
	uint64 getLastFrameDrawCallCount();
}
