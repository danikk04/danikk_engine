#pragma once

#include <danikk_engine/danikk_engine.h>

namespace danikk_engine
{
	class Texture
	{
		/** @brief OpenGL texture object owned by this instance, or zero when unloaded. */
		uint texture_handle = 0;
	public:
		uint& handle();

		Texture() = default;

		Texture(const Texture&) = delete;

		Texture(Texture&&) = delete;

		~Texture();

		Texture(const char* name);

		void free();

		bool isNull();

		Texture& operator=(const Texture&) = delete;

		Texture& operator=(Texture&&) = delete;

		void load(const char* name);

		void bind(uint32 index = 0);

	};

}
