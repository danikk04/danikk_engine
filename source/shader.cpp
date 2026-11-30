#include <danikk_engine/shader.h>
#include <danikk_engine/internal/data_manager.h>
#include <danikk_engine/internal/glexec.h>
#include <danikk_framework/array.h>
#include <filesystem>
#include <danikk_framework/format.h>
#include <glad/glad.h>

namespace danikk_engine
{
	using namespace internal;
	using namespace danikk_framework;

    static constexpr uint GL_LOG_SIZE = 256;
    static uint last_shader = 0;

    static constexpr const char* shader_layout = "#version 460 core\n";

    struct VirtualIncludeFile
    {
    	String name;
    	String data;
    };

    VirtualIncludeFile virtual_include_files[4];

	namespace internal
	{
		void initShaderCompiler()
		{
			index_t i = 0;
			virtual_include_files[i].name = "vert.glslh";
			virtual_include_files[i].data = formatCreate(
				"layout(location = %) in vec3 vertex_pos;"
				"layout(location = %) in vec3 vertex_normal;"
				"layout(location = %) in vec2 vertex_uv;"
				"out vec3 frag_normal;"
				"out vec2 frag_uv;",
				shader_layout_locations::vertex_pos,
				shader_layout_locations::vertex_normal,
				shader_layout_locations::vertex_uv);
			i++;
			virtual_include_files[i].name = "frag.glslh";
			virtual_include_files[i].data = formatCreate(
				"in vec3 frag_normal;"
				"in vec2 frag_uv;"
				"out vec4 out_color;");
			i++;
			virtual_include_files[i].name = "uniforms.glslh";
			virtual_include_files[i].data = formatCreate(
				"uniform layout(location = %) mat4 world;"
				"uniform layout(location = %) mat4 view;"
				"uniform layout(location = %) mat4 projection;"
				"uniform layout(location = %) mat2 uv;"
				"uniform layout(location = %) vec4 color;"
				"uniform layout(location = %) float time_factor;"
				"uniform sampler2D diffuse_texture;",
				shader_layout_locations::world,
				shader_layout_locations::view,
				shader_layout_locations::projection,
				shader_layout_locations::uv,
				shader_layout_locations::color,
				shader_layout_locations::time_factor);
			i++;
			virtual_include_files[i].name = "2d.glslh";
			virtual_include_files[i].data =
				"vec2 apply_uv(mat2 uv, vec2 vector)"
				"{"
				"return vec2(vector.x * uv[0].x + uv[1].x, vector.y * uv[0].y + uv[1].y);"
				"}"
				"vec4 apply_pos(mat4 pos, vec3 vector)"
				"{"
				"return vec4("
				"vector.x * pos[0].x - (1 - pos[0].x) * 0.5 + pos[1].x, "
				"vector.y * pos[0].y - (1 - pos[0].y) * 0.5 + pos[1].y, 0, 0.5);"
				"}";
			i++;
;
		}
	}

    size_t Shader::handle()
    {
    	return container->shader_data.handle;
    }

    Shader::Shader(Shader& other) : Asset(other.container){}

    Shader::Shader(AssetContainer* container) : Asset(container){}

    static inline const char* glShaderTypeToFileExt(uint type)
    {
    	if(type == GL_VERTEX_SHADER)
    	{
    		return "vert";
    	}
    	else if (type == GL_FRAGMENT_SHADER)
    	{
    		return "frag";
    	}
    	assert(type == GL_VERTEX_SHADER || type == GL_FRAGMENT_SHADER);
    	return "";
    }

	static size_t skipDirectiveWhitespace(const String& line, size_t position)
	{
		while(position < line.size() && (line[position] == ' ' || line[position] == '\t' || line[position] == '\r'))
		{
			++position;
		}
		return position;
	}

	// Track comments across lines so a commented-out include remains ordinary source.
	static size_t firstShaderToken(const String& line, bool& in_block_comment)
	{
		size_t first = String::npos;
		char quote = '\0';
		for(size_t position = 0; position < line.size(); ++position)
		{
			const char current = line[position];
			const char next = position + 1 < line.size() ? line[position + 1] : '\0';
			if(in_block_comment)
			{
				if(current == '*' && next == '/')
				{
					in_block_comment = false;
					++position;
				}
				continue;
			}
			if(quote != '\0')
			{
				if(current == quote)
				{
					quote = '\0';
				}
				continue;
			}
			if(current == '/' && next == '/')
			{
				break;
			}
			if(current == '/' && next == '*')
			{
				in_block_comment = true;
				++position;
				continue;
			}
			if(first == String::npos && current != ' ' && current != '\t' && current != '\r')
			{
				first = position;
			}
			if(first != String::npos && line[first] == '#' && (current == '"' || current == '<'))
			{
				quote = current == '<' ? '>' : current;
			}
		}
		return first;
	}

	static String resolveShaderInclude(const String& parent, const String& name)
	{
		const std::filesystem::path relative(name.c_string());
		const std::filesystem::path resolved = (std::filesystem::path(parent.c_string()).parent_path() / relative).lexically_normal();
		if(relative.has_root_path() || resolved.empty() || *resolved.begin() == "..")
		{
			formatFatalError("Shader include % escapes the shader directory in %", name, parent);
		}
		return String(resolved.generic_string());
	}

	static void expandShaderSource(const String& source, const String& path, uint source_id, String& output,
		Array<String, 32>& include_stack, DynamicArray<String>& source_paths)
	{
		if(include_stack.size() == include_stack.capacity())
		{
			formatFatalError("Shader include nesting limit exceeded at %", path);
		}
		for(const String& parent : include_stack)
		{
			if(parent == path)
			{
				formatFatalError("Cyclic shader include of % from %", path, include_stack[include_stack.size() - 1]);
			}
		}
		include_stack.push(path);
		bool in_block_comment = false;
		uint line_number = 1;
		for(size_t start = 0; start < source.size(); ++line_number)
		{
			const size_t newline = source.find('\n', start);
			const size_t end = newline == String::npos ? source.size() : newline;
			const String line(source.data() + start, end - start);
			start = end + 1;
			const size_t token = firstShaderToken(line, in_block_comment);
			const size_t directive = token == String::npos ? token : skipDirectiveWhitespace(line, token + 1);
			constexpr size_t include_length = sizeof("include") - 1;
			size_t argument = directive;
			if(token != String::npos && line[token] == '#' && line.compare(directive, include_length, "include") == 0)
			{
				argument = skipDirectiveWhitespace(line, directive + include_length);
			}
			if(argument == directive || (argument < line.size() && line[argument] != '"' && line[argument] != '<'))
			{
				output << line << '\n';
				continue;
			}
			if(argument >= line.size())
			{
				formatFatalError("Missing shader include name in % at line %", path, line_number);
			}
			const char opening = line[argument];
			const size_t closing = line.find(opening == '<' ? '>' : '"', argument + 1);
			if(closing == String::npos || closing == argument + 1)
			{
				formatFatalError("Invalid shader include in % at line %", path, line_number);
			}

			const String name(line.data() + argument + 1, closing - argument - 1);
			String include_path;
			String included_source;
			if(opening == '<')
			{
				for(const VirtualIncludeFile& file : virtual_include_files)
				{
					if(file.name == name)
					{
						include_path = file.name;
						included_source = file.data;
						break;
					}
				}
				if(include_path.empty())
				{
					formatFatalError("Unknown built-in shader include % in % at line %", name, path, line_number);
				}
			}
			else
			{
				include_path = resolveShaderInclude(path, name);
				String asset_path("shaders/");
				asset_path << include_path;
				if(!loadAssetToBuffer(asset_path.c_string()))
				{
					formatFatalError("Cannot load shader include % in % at line %", include_path, path, line_number);
				}
				included_source = String(asset_load_buffer.data(), asset_load_buffer.size());
			}
			const uint include_id = static_cast<uint>(source_paths.size());
			source_paths.push(include_path);
			output.append(line.data(), token);
			output << '\n';
			formatAppend(output, "#line 1 %\n", include_id);
			expandShaderSource(included_source, include_path, include_id, output, include_stack, source_paths);
			formatAppend(output, "#line % %\n", line_number, source_id);
			output.append(line.data() + closing + 1, line.size() - closing - 1);
			output << '\n';
		}
		include_stack.pop();
	}

    static uint compileShader(const char* shader_name, uint type)
    {
		uint shader;
		String path(shader_name);
		path << '.' << glShaderTypeToFileExt(type);
		String shader_process_buffer(shader_layout);
		Array<String, 32> include_stack;
		DynamicArray<String> source_paths;
		source_paths.push(path);
		shader_process_buffer << "#line 1 0\n";
		const String source(asset_load_buffer.data(), asset_load_buffer.size());
		expandShaderSource(source, path, 0, shader_process_buffer, include_stack, source_paths);

    	int success;
        char infoLog[GL_LOG_SIZE];
        const char* code = shader_process_buffer.c_string();

        glexec
		(
			shader = glCreateShader(type);
            glShaderSource(shader, 1, (const GLchar* const*)&code, NULL);
            glCompileShader(shader);
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
		)

        if (!success)
        {
        	glexec
        	(
                glGetShaderInfoLog(shader, GL_LOG_SIZE, NULL, infoLog);
            )

			for(size_t index = 0; index < source_paths.size(); ++index)
			{
				formatLogFatal("Shader source %: %", index, source_paths[index]);
			}
			formatLogFatal("log:%", infoLog);
			formatLogFatal("code:%", code);
			formatFatalError("Cant compile shader  %.%\n", shader_name, glShaderTypeToFileExt(type));
        }

    	return shader;
    }

    void Shader::load(const char* name)
    {
    	AssetContainer** container_ptr = assets.get(name);
    	AssetContainer* container;

    	formatLogInfo("Loading shader: %", name);

    	if(container_ptr == NULL)
    	{
        	int vertexShader;
        	int fragmentShader;
        	int program;

			if(!loadDataToBuffer("shaders", name, "vert", true))
			{
				formatFatalError("Cant load shader file  %.%\n", name, "vert");
			}

            vertexShader = compileShader(name, GL_VERTEX_SHADER);

			if(!loadDataToBuffer("shaders", name, "frag", true))
			{
				formatFatalError("Cant load shader file  %.%\n", name, "frag");
			}

            fragmentShader = compileShader(name, GL_FRAGMENT_SHADER);

            int success;
            char infoLog[GL_LOG_SIZE];

            glexec
        	(
                program = glCreateProgram();
                glAttachShader(program, vertexShader);
                glAttachShader(program, fragmentShader);
                glLinkProgram(program);
                glGetProgramiv(program, GL_LINK_STATUS, &success);
            	glDetachShader(program, vertexShader);
            	glDetachShader(program, fragmentShader);
                glDeleteShader(vertexShader);
                glDeleteShader(fragmentShader);
            )

            if (!success)
            {
                glexec
            	(
            		glGetProgramInfoLog(program, GL_LOG_SIZE, NULL, infoLog);
                )
                formatLogFatal("log:%", infoLog);
				formatFatalError("Cant link shader  %\n", name);
            }

    		container = new (structalloc<AssetContainer>()) AssetContainer(asset_type::texture, name);
            container->shader_data.handle = program;
        	assets.insert(name, container);
    	}
    	else
    	{
    		container = *container_ptr;
        	container->ref_count++;
    	}

    	new (this) Asset(container);
    }

    void Shader::operator=(Shader& other)
    {
    	new (this) Shader(other);
    }

    void Shader::operator=(Shader&& other)
	{
    	new (this) Shader(other);
	}

    void Shader::use(bool force)
    {
    	uint current_handle = handle();
    	if(last_shader != current_handle || force)
    	{
            glUseProgram(current_handle);
            last_shader = current_handle;
    	}
    }

    void Shader::unuse()
    {
    	last_shader = 0;
		glUseProgram(0);
    }
}
