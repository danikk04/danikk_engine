#include <cstdlib>
#include <unistd.h>
#include <chrono>
#include <thread>
#include <mutex>
#include <functional>
#include <atomic>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <danikk_framework/danikk_framework.h>
#include <danikk_framework/path_buffer.h>
#include <danikk_framework/trace.h>
#include <danikk_framework/argv.h>
#include <danikk_framework/filesystem.h>
#include <danikk_framework/log.h>
#include <danikk_framework/datetime.h>
#include <danikk_framework/array.h>
#include <danikk_framework/thread.h>
#include <danikk_framework/memory.h>
#include <danikk_framework/glm.h>

#include <danikk_framework/misc/time_counter.h>
#include <danikk_framework/misc/main.h>

#include <danikk_engine/danikk_engine.h>
#include <danikk_engine/render_statistics.h>
#include <danikk_engine/texture.h>
#include <danikk_engine/input.h>
#include <danikk_engine/internal/data_manager.h>
#include <danikk_engine/internal/gl_object_manager.h>
#include <danikk_engine/internal/glexec.h>
#include <danikk_engine/internal/error.h>
#include <danikk_engine/font.h>
#include <danikk_engine/sprite.h>
#include <danikk_engine/gui.h>
#include <danikk_engine/dynamic_mesh.h>
#include <danikk_engine/internal/asset.h>

#include <GL/gl.h>

using namespace danikk_framework;
using namespace std::this_thread;
using namespace std::chrono;
using std::thread;
using std::mutex;

namespace danikk_engine_game
{
	void begin();
	void frame();
	void pre_begin();
	void end();
}

namespace danikk_engine
{
	using namespace internal;

	GLFWwindow* window;

	vec2 cursor_pos;
	vec2 last_cursor_pos;
	vec2 cursor_delta;
	float mouse_sensivity = 10.0f;

	float target_fps = 60.0f;
	float target_fd = 1.0f / target_fps;

    TimeCounter fps_counter;
    static float game_time = 0;
    static double ms_timestamp_seconds = 0.0;
    static uint32 ms_timestamp = 1;
    static uint32 frame_count = 0;
    static bool cursor_captured = true;

    thread_local bool is_main_thread = false;
    bool gl_thing_execute_requied = false;
    mutex gl_operation_mutex;
    std::function<void()> gl_thing;
    std::atomic<bool> gl_context_active = true;

    ivec2 window_size = uvec2(1440, 900);
	ivec2 framebuffer_size = ivec2(1440, 900);

	float screen_ratio_gz;
	float screen_ratio_lz;

	struct button_state
	{
		uint32 change_frame;
		uint32 state;

		int getState()
		{
	    	if(state)
	    	{
	        	if(change_frame == frame_count)
	        	{
	        		return button_states::press;
	        	}
	        	else
	        	{
	        		return button_states::hold;
	        	}
	    	}
	    	else
	    	{
	        	if(change_frame == frame_count)
	        	{
	        		return button_states::release;
	        	}
	        	else
	        	{
	        		return button_states::free;
	        	}
	    	}
		}
	};

	button_state mouse_button_states[8]{ button_states::free };
	button_state keyboard_button_states[400]{ button_states::free };
    float mouse_scroll_delta = 0.0f;

	float getMouseSensivity()
	{
		return mouse_sensivity;
	}

	int getKeyboardState(int button)
	{
        return keyboard_button_states[button].getState();
	}

	int getMouseState(int button)
	{
    	return mouse_button_states[button].getState();
	}

	float getMouseScrollDelta()
	{
		return mouse_scroll_delta;
	}

    /**
     * @brief Recalculates normalized GUI rectangles after a window or framebuffer resize.
     * @param element Root element whose descendants are updated before another input event.
     */
    static void recalculateGuiLayout(GUIElement& element)
    {
        if(element.parent != nullptr)
        {
            element.absolute_size = element.parent->absolute_size * element.relative_size
                + getPixelSize() * element.pixel_size;
            element.absolute_pos = element.parent->absolute_pos
                + applyAnchor(element.pos, element.absolute_size, element.parent->absolute_size, element.anchor);
        }
        element.flags.set(GUIElementFlags::absolute_recalc, false);
        for(GUIElement* child : element.childs)
        {
            recalculateGuiLayout(*child);
        }
    }

    static void updateCursorPosition(GLFWwindow* window, double x, double y)
    {
        int32 width = 0;
        int32 height = 0;
        glfwGetWindowSize(window, &width, &height);
        if(width <= 0 || height <= 0) return;
        window_size = ivec2(width, height);
        cursor_pos = vec2(static_cast<float>(x / width), 1.0f - static_cast<float>(y / height));
    }

    static void cursorPositionCallback(GLFWwindow* window, double x, double y)
    {
        updateCursorPosition(window, x, y);
    }

    static void windowSizeCallback(GLFWwindow* window, int width, int height)
    {
        if(width <= 0 || height <= 0) return;
        window_size = ivec2(width, height);
        double cursor_x = 0.0;
        double cursor_y = 0.0;
        glfwGetCursorPos(window, &cursor_x, &cursor_y);
        updateCursorPosition(window, cursor_x, cursor_y);
        last_cursor_pos = cursor_pos;
        cursor_delta = vec2(0.0f);
        recalculateGuiLayout(gui_root);
    }

    void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
    {
        double cursor_x = 0.0;
        double cursor_y = 0.0;
        glfwGetCursorPos(window, &cursor_x, &cursor_y);
        updateCursorPosition(window, cursor_x, cursor_y);
    	button_state* currentMouseButton = &mouse_button_states[button];
		currentMouseButton->change_frame = frame_count;
    	if(action == GLFW_RELEASE)
    	{
    		currentMouseButton->state = false;
    	}
    	else if (action == GLFW_PRESS)
    	{
    		currentMouseButton->state = true;
    	}
    	if(button == mouse_buttons::left)
    	{
    		for(GUIElement* ch : gui_root.childs)
    		{
    			ch->handleClick(currentMouseButton->state);
    		}
    	}
    }

	static void scrollCallback(GLFWwindow* window, double x_offset, double y_offset)
	{
		(void)window;
		(void)x_offset;
		mouse_scroll_delta += static_cast<float>(y_offset);
	}

    static void errorCallback(int error, const char* description)
    {
        (void)error;
        log("GLFW  ", description);
    }

    static void glDebugMessageCallbackFunc(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam)
    {
    	(void)source;
    	(void)type;
    	(void)id;
    	(void)severity;
    	(void)length;
    	(void)userParam;
    	log("GL", message);
    }

    static void framebufferSizeCallback(GLFWwindow* window, int width, int height)
    {
        (void)window;
        if(width <= 0 || height <= 0) return;
        framebuffer_size = ivec2(width, height);
        screen_ratio_gz = static_cast<float>(width) / static_cast<float>(height);
        screen_ratio_lz = static_cast<float>(height) / static_cast<float>(width);
        glViewport(0, 0, width, height);
        recalculateGuiLayout(gui_root);
    }

    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
    	button_state* currentMouseButton = &keyboard_button_states[key];
		currentMouseButton->change_frame = frame_count;
    	if(action == GLFW_RELEASE)
    	{
    		currentMouseButton->state = false;
    	}
    	else if (action == GLFW_PRESS)
    	{
    		currentMouseButton->state = true;
    	}
    }

    static void charCallback(GLFWwindow* window, unsigned int codepoint)
    {
        (void)window;
        (void)codepoint;
    }

    static void windowRefreshCallback(GLFWwindow* window)
    {
        (void)window;
        glfwPollEvents();
    }

    static void initGraphics()
    {
	checkRSSBegin("Init GLFW and create window");
	assert(glfwInit());

        glfwSetErrorCallback(errorCallback);

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, gl_version_major);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, gl_version_minor);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
        glfwWindowHint(GLFW_DECORATED, true);
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);

        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);

        window_size = ivec2(mode->width, mode->height);

        window = glfwCreateWindow(window_size.x, window_size.y, "danikk engine game", NULL, NULL);

        if (!window)
        {
        	fatalError("Cant create window");
        }

        //const GLFWvidmode* mode;
        //mode = glfwGetVideoMode(NULL);
        //window_size = uvec2(mode->width, mode->height);

        glfwGetWindowSize(window, &window_size.x, &window_size.y);
        glfwGetFramebufferSize(window, &framebuffer_size.x, &framebuffer_size.y);

        screen_ratio_gz = static_cast<float>(framebuffer_size.x) / static_cast<float>(framebuffer_size.y);
        screen_ratio_lz = static_cast<float>(framebuffer_size.y) / static_cast<float>(framebuffer_size.x);

        glfwMakeContextCurrent((GLFWwindow*)window);
        glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
        glfwSetWindowSizeCallback(window, windowSizeCallback);
        glfwSetKeyCallback(window, keyCallback);
        glfwSetWindowRefreshCallback(window, windowRefreshCallback);
        glfwSetCharCallback(window, charCallback);
        glfwSetCursorPosCallback(window, cursorPositionCallback);
        glfwSetMouseButtonCallback(window, mouseButtonCallback);
		glfwSetScrollCallback(window, scrollCallback);
        if(cursor_captured)
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }

	checkRSSEnd();
	checkRSSBegin("Init GLAD and load OpenGL");
	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        {
        	fatalError("Cant inir glad");
        }
	checkRSSEnd();
	checkRSSBegin("Minor engine graphics init");

		#define display_gl_thing(name) formatLogInfo("% : %", #name , (char*)glGetString(name));
			display_gl_thing(GL_VENDOR)
			display_gl_thing(GL_VERSION)
			display_gl_thing(GL_RENDERER)
		#undef display_gl_thing

	    glDebugMessageCallback(glDebugMessageCallbackFunc, 0);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
		//glEnable(GL_TEXTURE_2D);
		//glEnable(GL_TEXTURE0);
		glEnable(GL_BLEND);
		glEnable(GL_DEPTH_TEST);
		glEnable(GL_CULL_FACE);
		glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        //glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glfwSwapBuffers(window);

		initGlObjectManager();
		initBuiltInMeshes();
		initTextureRenderer();

		gui_root.absolute_size = vec2(1.0f);

		glfwSetWindowSize(window, window_size.x+1, window_size.y);
        glViewport(0, 0, framebuffer_size.x, framebuffer_size.y);
	checkRSSEnd();
    }

    void exit()
    {
        glfwSetWindowShouldClose(window, true);
    }

    void setWindowTitle(const String& title)
    {
    	glfwSetWindowTitle(window, title.c_string());
    }

    float gameTime()
    {
    	return game_time;
    }

    uint32 getMsTimestamp()
    {
        return ms_timestamp;
    }

    float getTimeFactor()
    {
    	return glm::cos(game_time * 2.0f * pi);
    }

    float getTargetFPS()
    {
    	return target_fps;
    }

    float getTargetFrameDelay()
    {
    	return target_fd;
    }

    uint64 frameCount()
    {
    	return frame_count;
    }

    vec2 getPixelSize()
    {
        return vec2(1.0f / framebuffer_size.x, 1.0f / framebuffer_size.y);
    }

    vec2 getCursorPos()
    {
    	return cursor_pos;
    }

    vec2 getCursorDelta()
    {
    	return cursor_delta;
    }

    void setCursorCaptured(bool captured)
    {
        if(cursor_captured == captured) return;
        cursor_captured = captured;

        if(window)
        {
            glfwSetInputMode(window, GLFW_CURSOR,
                captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);

            double cursor_x = 0.0;
            double cursor_y = 0.0;
            glfwGetCursorPos(window, &cursor_x, &cursor_y);
            updateCursorPosition(window, cursor_x, cursor_y);
            last_cursor_pos = cursor_pos;
            cursor_delta = vec2(0.0f);
        }
    }

    namespace internal
	{
		void _glexec(std::function<void()> func)
		{
			if(!gl_context_active.load()) return;
			if(is_main_thread)
			{
				func();
			}
			else
			{
				gl_operation_mutex.lock();
				gl_thing = func;
				gl_thing_execute_requied = true;
				gl_operation_mutex.lock();
				gl_operation_mutex.unlock();
			}
		}

		void setGlContextActive(bool active)
		{
			gl_context_active.store(active);
		}
	}

    static void baseInit()
    {
    	traceSegfault();

    	log_config.log_to_dir = false;
    	log_config.log_to_file = true;
        configureLog();
        argv::log();
        formatLogInfo("BIT : %", sizeof(size_t) * 8);

	    danikk_framework::default_random.init();


    	cwdToExd();
        formatLogInfo("CWD : %", getExecutableDirectory().c_string());
        is_main_thread = true;
    }

	static FrameProfileCallback frame_profile_callback = nullptr;

	void setFrameProfileCallback(FrameProfileCallback callback)
	{
		frame_profile_callback = callback;
	}

	template<typename Function>
	static void profileFramePhase(FrameProfileCallback callback, const char* name, const Function& action)
	{
		if(callback == nullptr)
		{
			action();
			return;
		}
		const auto start = steady_clock::now();
		action();
		const auto elapsed = duration_cast<nanoseconds>(steady_clock::now() - start);
		callback(FrameProfileEvent::measured_scope, name, static_cast<uint64>(elapsed.count()));
	}

	static void clearFrameBuffers()
	{
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}

	static void drawGui()
	{
		glDisable(GL_DEPTH_TEST);
		for(GUIElement* child : gui_root.childs)
		{
			child->recursiveDraw();
		}
		glEnable(GL_DEPTH_TEST);
	}

	static void presentFrame()
	{
		glfwSwapBuffers(window);
	}

	static void mainLoop()
	{
		while(!glfwWindowShouldClose(window))
		{
			const FrameProfileCallback profile = frame_profile_callback;
			if(profile != nullptr)
			{
				profile(FrameProfileEvent::begin_frame, nullptr, 0);
			}
			mouse_scroll_delta = 0.0f;
			profileFramePhase(profile, "glfwPollEvents", glfwPollEvents);
			glUniform1f(shader_layout_locations::time_factor, game_time);
			profileFramePhase(profile, "glClear", clearFrameBuffers);
			beginRenderStatisticsFrame();
			danikk_engine_game::frame();

			cursor_delta = cursor_pos - last_cursor_pos;
			last_cursor_pos = cursor_pos;

			profileFramePhase(profile, "danikk_engine::drawGui", drawGui);
			profileFramePhase(profile, "glfwSwapBuffers", presentFrame);
			fps_counter.check();
			glUniform1f(shader_layout_locations::time_factor, sin(game_time));
			if(gl_thing_execute_requied)
			{
				profileFramePhase(profile, "danikk_engine::serviceGraphicsWork", gl_thing);
				gl_thing_execute_requied = false;
				gl_operation_mutex.unlock();
			}
			game_time += target_fd;
			ms_timestamp_seconds += static_cast<double>(getTargetFrameDelay());
			ms_timestamp = static_cast<uint32>(static_cast<uint64>(ms_timestamp_seconds * 1000.0));
			frame_count++;
			if(profile != nullptr)
			{
				profile(FrameProfileEvent::end_frame, nullptr, 0);
			}
		}
	}
}

using namespace danikk_engine;
using namespace danikk_engine_game;

DECLARE_MAIN
{
	baseInit();
	pre_begin();
	initAssetTypes();
	initDataManager();
	initShaderCompiler();
	initGraphics();
	begin();
	mainLoop();
	glfwMakeContextCurrent(window);
	danikk_engine_game::end();
	danikk_engine::internal::setGlContextActive(false);
	glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
