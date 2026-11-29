#pragma once

#include <danikk_engine/internal/global_usings.h>
#include <danikk_engine/internal/error.h>

namespace danikk_engine
{
	extern float screen_ratio_gz;
	extern float screen_ratio_lz;

	static constexpr size_t gl_version_major = 4;
	static constexpr size_t gl_version_minor = 3;

    void exit();

    void setWindowTitle(const String& title);

    float gameTime();

    /** @brief Returns monotonic elapsed time in milliseconds as a wrapping uint32 timestamp. */
    uint32 getMsTimestamp();

    float getTimeFactor();

    float getTargetFPS();

    float getTargetFrameDelay();

    uint64 frameCount();

	enum class FrameProfileEvent : uint8
	{
		begin_frame,
		measured_scope,
		end_frame
	};

	/** @brief Receives engine frame boundaries and wall-clock times for named main-thread scopes. */
	using FrameProfileCallback = void (*)(FrameProfileEvent event, const char* name, uint64 elapsed_nanoseconds);

	/** @brief Installs an optional main-thread profiler hook. Pass nullptr to disable it. */
	void setFrameProfileCallback(FrameProfileCallback callback);

    vec2 getPixelSize();

	class Texture;
	class Sprite;
	class TextStyle;
	class Model;
}
