#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <danikk_engine/danikk_engine.h>
#include <danikk_engine/texture_methods.h>
#include <danikk_engine/internal/gl_object_manager.h>
#include <danikk_engine/shader.h>
#include <danikk_engine/mesh.h>
#include <danikk_engine/dynamic_mesh.h>

#include <danikk_framework/memory.h>

namespace danikk_engine
{
	using namespace danikk_engine::internal;

	Texture white_texture;
	Sprite white_sprite;

	AssetContainer white_texture_container(asset_type::texture, "white_texture");

	static constexpr uint vertices_size = sizeof(float) * 4 * 8;
	static constexpr uint indices_size = 6 * sizeof(gl_point_index_t);

	Mesh sprite_mesh;

    void setupDefaultTextureParameters(int filter)
    {
    	if(filter == texture_filters::linear)
    	{
	    	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			GLfloat maximum_anisotropy = 1.0f;
			glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maximum_anisotropy);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY,
				glm::min(4.0f, maximum_anisotropy));
    	}
    	else
    	{
	    	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    	}
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,  GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,  GL_REPEAT);
    }

	void initTextureRenderer()
	{

    	static const char* data =
			"\255\255\255\255";

		white_texture = Texture(&white_texture_container);
		white_texture.handle() = glGenTexture();
		glBindTexture(GL_TEXTURE_2D, white_texture.handle());
		setupDefaultTextureParameters(texture_filters::nearest);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, (const void*)data);
		glBindTexture(GL_TEXTURE_2D, 0);



		white_sprite = white_texture.createSprite();
	}

    void setWorldMatrix(const mat4& world)
    {
		glUniformMatrix4fv(shader_layout_locations::world, 1, 0, (float*)&world);
    }

    void setUVMatrix(const uv_matrix& uv)
    {
		glUniformMatrix2fv(shader_layout_locations::uv, 1, 0, (float*)&uv);
    }

    void setProjectionMatrix(const mat4& projection)
    {
		glUniformMatrix4fv(shader_layout_locations::projection, 1, 0, (float*)&projection);
    }

    void setViewMatrix(const mat4& view)
    {
		glUniformMatrix4fv(shader_layout_locations::view, 1, 0, (float*)&view);
    }

    void setDrawColor(const vec4& color)
    {
		glUniform4fv(shader_layout_locations::color, 1, (float*)&color);
    }

    void setFloatUniform(uint location, float value)
    {
		glUniform1f(location, value);
    }

    void setClearColor(const vec3& color)
    {
		glClearColor(color.r, color.g, color.b, 1.0f);
    }

    void setDepthWriteEnabled(bool enabled)
    {
		glDepthMask(enabled ? GL_TRUE : GL_FALSE);
    }

    void setDepthRange(float near_value, float far_value)
    {
		glDepthRange(near_value, far_value);
    }

    void setFaceCullingEnabled(bool enabled)
    {
		if(enabled) glEnable(GL_CULL_FACE);
		else glDisable(GL_CULL_FACE);
    }

    void setAlphaDiscardEnabled(bool enabled)
    {
		glUniform1i(shader_layout_locations::alpha_discard_enabled, enabled ? 1 : 0);
    }

    void bindTexture(uint handle, uint index)
    {
    	if(handle == 0)
    	{
    		handle = white_texture.container->texture_data.handle;
    	}
    	glActiveTexture(GL_TEXTURE0 + index);
    	glBindTexture(GL_TEXTURE_2D, handle);
    }

	void drawSpriteMesh()
	{
		sprite_mesh.draw();
	}
}
