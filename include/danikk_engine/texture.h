#pragma once

#include <danikk_engine/danikk_engine.h>
#include <danikk_engine/texture_methods.h>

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

		Texture(const char* name, int filter = texture_filters::nearest);

		void free();

		bool isNull();

		Texture& operator=(const Texture&) = delete;

		Texture& operator=(Texture&&) = delete;

		void load(const char* name, int filter = texture_filters::nearest);

		void bind(uint32 index = 0);

		void draw(const mat4& model, const mat4& uv, const vec4& color = vec4(1));
	};

	extern Texture white_texture;
}
