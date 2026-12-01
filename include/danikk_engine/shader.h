#pragma once

#include <danikk_engine/danikk_engine.h>

namespace danikk_engine
{
	namespace shader_layout_locations
	{
		static constexpr uint vertex_pos = 0;
		static constexpr uint vertex_normal = 1;
		static constexpr uint vertex_uv = 2;

		static constexpr uint world = 3;
		static constexpr uint view = 4;
		static constexpr uint projection = 5;
		static constexpr uint uv = 6;
		static constexpr uint color = 7;
		static constexpr uint time_factor = 8;
		static constexpr uint alpha_discard_enabled = 9;
	}

	namespace internal
	{
		void initShaderCompiler();
	}

    class Shader
    {
        /** @brief Linked OpenGL program owned by this instance, or zero when unloaded. */
        uint32 program_handle = 0;
    private:
		uint32 handle() const;
    public:
        Shader() = default;
		~Shader();

        Shader(const Shader&) = delete;

        Shader(Shader&&) = delete;

        void load(const char* name);

		Shader& operator=(const Shader&) = delete;

		Shader& operator=(Shader&&) = delete;

        void use(bool force = false);

        void unuse();
    };
}
