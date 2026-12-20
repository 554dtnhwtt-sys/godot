/* rglfw.c - samlar GLFW:s källfiler i en översättningsenhet för raylib.
   Skriven för ett tidigare spel (raylib 6.2 från gen2brain/raylib-go saknar rglfw.c). */
#if defined(_WIN32)
    #define _GLFW_WIN32
#elif defined(__linux__)
    #if !defined(_GLFW_X11) && !defined(_GLFW_WAYLAND)
        #define _GLFW_X11
    #endif
    #if !defined(_GNU_SOURCE)
        #define _GNU_SOURCE
    #endif
#endif

#include "external/glfw/src/init.c"
#include "external/glfw/src/platform.c"
#include "external/glfw/src/context.c"
#include "external/glfw/src/monitor.c"
#include "external/glfw/src/window.c"
#include "external/glfw/src/input.c"
#include "external/glfw/src/vulkan.c"
#include "external/glfw/src/egl_context.c"
#include "external/glfw/src/osmesa_context.c"

/* Null-plattformen (utan fönster) byggs inte in: svara att den inte finns. */
GLFWbool _glfwConnectNull(int platformID, _GLFWplatform* platform) { (void)platformID; (void)platform; return GLFW_FALSE; }

#if defined(_WIN32)
    #include "external/glfw/src/win32_init.c"
    #include "external/glfw/src/win32_module.c"
    #include "external/glfw/src/win32_monitor.c"
    #include "external/glfw/src/win32_window.c"
    #include "external/glfw/src/win32_joystick.c"
    #include "external/glfw/src/win32_time.c"
    #include "external/glfw/src/win32_thread.c"
    #include "external/glfw/src/wgl_context.c"
#elif defined(__linux__)
    #include "external/glfw/src/posix_module.c"
    #include "external/glfw/src/posix_thread.c"
    #include "external/glfw/src/posix_time.c"
    #include "external/glfw/src/posix_poll.c"
    #include "external/glfw/src/linux_joystick.c"
    #include "external/glfw/src/xkb_unicode.c"
    #include "external/glfw/src/x11_init.c"
    #include "external/glfw/src/x11_monitor.c"
    #include "external/glfw/src/x11_window.c"
    #include "external/glfw/src/glx_context.c"
#endif
