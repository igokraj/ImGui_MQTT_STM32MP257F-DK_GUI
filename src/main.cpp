// Dear ImGui: standalone example application for GLFW + OpenGL 3, using programmable pipeline
// (GLFW is a cross-platform general purpose library for handling windows, inputs, OpenGL/Vulkan/Metal graphics context creation, etc.)

// Learn about Dear ImGui:
// - FAQ                  https://dearimgui.com/faq
// - Getting Started      https://dearimgui.com/getting-started
// - Documentation        https://dearimgui.com/docs (same as your local docs/ folder).
// - Introduction, links and more at the top of imgui.cpp

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <stdio.h>
#define GL_SILENCE_DEPRECATION
#if defined(IMGUI_IMPL_OPENGL_ES2)
#include <GLES2/gl2.h>
#endif
#include <GLFW/glfw3.h> // Will drag system OpenGL headers

// User includes
#include <string>
#include "calculator.h"
#include "clock.h"
#include "mosquitto_client.h"
#include "implot.h"
#include "poweroff.h"
#include "vibration_prediction.h"

// [Win32] Our example includes a copy of glfw3.lib pre-compiled with VS2010 to maximize ease of testing and compatibility with old VS compilers.
// To link with VS2010-era libraries, VS2015+ requires linking with legacy_stdio_definitions.lib, which we do using this pragma.
// Your own project should not be affected, as you are likely to link with a newer binary of GLFW that is adequate for your version of Visual Studio.
#if defined(_MSC_VER) && (_MSC_VER >= 1900) && !defined(IMGUI_DISABLE_WIN32_FUNCTIONS)
#pragma comment(lib, "legacy_stdio_definitions")
#endif

// This example can also compile and run with Emscripten! See 'Makefile.emscripten' for details.
#ifdef __EMSCRIPTEN__
#include "../libs/emscripten/emscripten_mainloop_stub.h"
#endif

static void glfw_error_callback(int error, const char *description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// Main code
int main(int, char **)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    // Select GL version + let the backend select a GLSL version
    const char *glsl_version = nullptr;
#if defined(IMGUI_IMPL_OPENGL_ES2)
    // GL ES 2.0 + GLSL 100 (WebGL 1.0)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
#elif defined(IMGUI_IMPL_OPENGL_ES3)
    // GL ES 3.0 + GLSL 300 es (WebGL 2.0)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
#elif defined(__APPLE__)
    // GL 3.2 + generally GLSL 150
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); // 3.2+ only
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);           // Required on Mac
#else
    // GL 3.0 + generally GLSL 130
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    // glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);  // 3.2+ only
    // glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);            // 3.0+ only
#endif

    // Create window with graphics context
    float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()); // Valid on GLFW 3.3+ only
    GLFWwindow *window = glfwCreateWindow((int)(1280 * main_scale), (int)(800 * main_scale), "STM32MP257F-DK GUI", nullptr, nullptr);
    if (window == nullptr)
        return 1;
    // Open the app on the whole screen (maximized, with the title bar)
    glfwMaximizeWindow(window);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable vsync

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImPlot::GetStyle().UseLocalTime = true;   // show local time instead of UTC
    ImPlot::GetStyle().Use24HourClock = true; // 21:46 instead of 9:46pm
    ImGuiIO &io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;  // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGuiStyle &style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    // ImGui::StyleColorsLight();
    // style.FontSizeBase = 16.0f;           // Default to 13.0f when unspecified, which allows crisp legacy font for non-4K screens.
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;
    style.SeparatorTextAlign = ImVec2(0.5f, 0.5f);

    // Setup scaling
    style.ScaleAllSizes(main_scale); // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi = main_scale; // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(window, true);
#ifdef __EMSCRIPTEN__
    ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
#endif
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Load Fonts
    // - If fonts are not explicitly loaded, Dear ImGui will select an embedded font: either AddFontDefaultVector() or AddFontDefaultBitmap().
    //   This selection is based on (style.FontSizeBase * style.FontScaleMain * style.FontScaleDpi) reaching a threshold.
    // - You can load multiple fonts and use ImGui::PushFont()/PopFont() to select them.
    // - If a file cannot be loaded, AddFont functions will return a nullptr. Please handle those errors in your code (e.g. use an assertion, display an error and quit).
    // - Read 'docs/FONTS.md' for more instructions and details.
    // - Use '#define IMGUI_ENABLE_FREETYPE' in your imconfig file to use FreeType for higher quality font rendering.
    // - Remember that in C/C++ if you want to include a backslash \ in a string literal you need to write a double backslash \\ !
    // - Our Emscripten build process allows embedding fonts to be accessible at runtime from the "fonts/" folder. See Makefile.emscripten for details.
    // io.Fonts->AddFontDefaultVector();
    // io.Fonts->AddFontDefaultBitmap();
    // io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf");
    // io.Fonts->AddFontFromFileTTF("../../misc/fonts/DroidSans.ttf");
    // io.Fonts->AddFontFromFileTTF("../../misc/fonts/Roboto-Medium.ttf");
    // io.Fonts->AddFontFromFileTTF("../../misc/fonts/Cousine-Regular.ttf");
    // ImFont* font = io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\ArialUni.ttf");
    // IM_ASSERT(font != nullptr);

    // Our state
    bool show_demo_window = true;
    bool show_another_window = false;
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

    // Main loop

    Calculator calc;
    Clock clk;
    MQTTClient mqtt;
    power pow;
    Predict pred;
    mqtt.connect("localhost", 1883);

#ifdef __EMSCRIPTEN__
    // For an Emscripten build we are disabling file-system access, so let's not attempt to do a fopen() of the imgui.ini file.
    // You may manually call LoadIniSettingsFromMemory() to load settings from your own storage.
    io.IniFilename = nullptr;
    EMSCRIPTEN_MAINLOOP_BEGIN
#else
    while (!glfwWindowShouldClose(window))
#endif
    {
        // Poll and handle events (inputs, window resize, etc.)
        // You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
        // - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application, or clear/overwrite your copy of the mouse data.
        // - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application, or clear/overwrite your copy of the keyboard data.
        // Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
        glfwPollEvents();
        mqtt.poll();
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
        {
            ImGui_ImplGlfw_Sleep(10);
            continue;
        }

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // ********************** USER CODE START **********************

        // Size of the app window
        const float W = io.DisplaySize.x;
        const float H = io.DisplaySize.y;

        // ********************** 1) SYSTEM SHUTDOWN - START **********************

        ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.015f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.080f, H * 0.105f), ImGuiCond_Always);
        ImGui::Begin("Shutdown", NULL, ImGuiWindowFlags_NoMove);
        pow.poweroff();
        ImGui::End();

        // ********************** 1) SYSTEM SHUTDOWN - END **********************

        // ********************** 2) TIME - START **********************

        ImGui::SetNextWindowPos(ImVec2(W * 0.098f, H * 0.015f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.145f, H * 0.105f), ImGuiCond_Always);
        ImGui::Begin("Time/date/day", NULL, ImGuiWindowFlags_NoMove);
        clk.draw();
        ImGui::End();

        // ********************** 2) TIME - END **********************

        // ********************** 3) COLOUR - START **********************

        ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.130f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.234f, H * 0.110f), ImGuiCond_Always);
        ImGui::Begin("Choose your colour!", NULL, ImGuiWindowFlags_NoMove);
        ImGui::ColorEdit3("Click here", (float *)&clear_color, ImGuiColorEditFlags_NoInputs); // Edit 3 floats representing a color
        ImGui::End();

        // ********************** 3) COLOUR - END **********************

        
        // ********************** 4) MQTT - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.252f, H * 0.015f), ImGuiCond_Always);
        // Fixed size: if the content doesn't fit, a scrollbar appears instead of covering Deep Sleep
        ImGui::SetNextWindowSize(ImVec2(W * 0.263f, H * 0.495f), ImGuiCond_Always);
        ImGui::Begin("MQTT", NULL, ImGuiWindowFlags_NoMove);
        mqtt.draw();
        ImGui::End();
        
        // ********************** 4) MQTT - END **********************
        
        // ********************** 5) LOGS RECEIVED - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.657f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.234f, H * 0.328f), ImGuiCond_Always);
        ImGui::Begin("LOGS RECEIVED", NULL, ImGuiWindowFlags_NoMove);
        mqtt.draw_history_received();
        ImGui::End();
        
        // ********************** 5) LOGS RECEIVED - END **********************
        
        // ********************** 6) LOGS PUBLISHED - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.252f, H * 0.657f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.263f, H * 0.328f), ImGuiCond_Always);
        ImGui::Begin("LOGS PUBLISHED", NULL, ImGuiWindowFlags_NoMove);
        mqtt.draw_history_published();
        ImGui::End();
        
        // ********************** 6) LOGS PUBLISHED - END **********************
        
        // ********************** 7) SUBSCRIBED TOPICS - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.253f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.234f, H * 0.392f), ImGuiCond_Always);
        ImGui::Begin("SUBSCRIBED TOPICS", NULL, ImGuiWindowFlags_NoMove);
        mqtt.draw_subscriptions();
        ImGui::End();
        
        // ********************** 7) SUBSCRIBED TOPICS - END **********************

        // ********************** 8) TEMPERATURE PLOT - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.524f, H * 0.015f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.465f, H * 0.313f), ImGuiCond_Always);
        ImGui::Begin("Temperature", NULL, ImGuiWindowFlags_NoMove);
        mqtt.draw_temp();
        ImGui::End();
        
        // ********************** 8) TEMPERATURE PLOT - END **********************

        // ********************** 13) VIBRATION PREDICTION - START **********************

        ImGui::SetNextWindowPos(ImVec2(W * 0.524f, H * 0.343f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(W * 0.465f, H * 0.642f), ImGuiCond_Always);
        ImGui::Begin("Vibration prediction", NULL, ImGuiWindowFlags_NoMove);
        pred.draw_config_table();
        ImGui::End();

        // ********************** 13) VIBRATION PREDICTION - END **********************
        
        // // ********************** 9) PRESSURE PLOT - START **********************
        
        // ImGui::SetNextWindowPos(ImVec2(W * 0.524f, H * 0.343f), ImGuiCond_Always);
        // ImGui::SetNextWindowSize(ImVec2(W * 0.465f, H * 0.313f), ImGuiCond_Always);
        // ImGui::Begin("Pressure", NULL, ImGuiWindowFlags_NoMove);
        // mqtt.draw_press();
        // ImGui::End();
        
        // // ********************** 9) PRESSURE PLOT - END **********************
        
        // // ********************** 10) HUMIDITY PLOT - START **********************
        
        // ImGui::SetNextWindowPos(ImVec2(W * 0.524f, H * 0.672f), ImGuiCond_Always);
        // ImGui::SetNextWindowSize(ImVec2(W * 0.465f, H * 0.313f), ImGuiCond_Always);
        // ImGui::Begin("Humidity", NULL, ImGuiWindowFlags_NoMove);
        // mqtt.draw_hum();
        // ImGui::End();
        
        // ********************** 10) HUMIDITY PLOT - END **********************
        
        // ********************** 11) DEEP SLEEP - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.252f, H * 0.520f), ImGuiCond_Always);
        // Window size fits its content
        ImGui::Begin("Deep Sleep Intervals", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
        mqtt.draw_deepsleep_intevral();
        ImGui::End();
        
        // ********************** 11) DEEP SLEEP - END **********************

        // ********************** 12) PREDICTION SETTINGS - START **********************
        
        ImGui::SetNextWindowPos(ImVec2(W * 0.300f, H * 0.600f), ImGuiCond_Always);
        // Window size fits its content
        ImGui::Begin("Vibration prediction", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);

        ImGui::End();
        
        // ********************** 11) PREDICTION SETTINGS - END **********************
        
        // ********************** 12) CALCULATOR - START **********************

        // ImGui::SetNextWindowSize(ImVec2(600, 600));
        // // Set the position of the window at the start of the app
        // ImGui::SetNextWindowPos(ImVec2(30, 820), ImGuiCond_Once);
        // ImGui::SetNextWindowCollapsed(true, ImGuiCond_Once);
        // ImGui::Begin("Calculator app", NULL, ImGuiWindowFlags_NoResize);
        // calc.draw();
        // ImGui::End();

        // ********************** 12) CALCULATOR - END **********************

        // Hand cursor over every clickable widget
        if (ImGui::IsAnyItemHovered() && ImGui::GetMouseCursor() == ImGuiMouseCursor_Arrow)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

        // ********************** USER CODE END **********************
        
        // Rendering
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }
#ifdef __EMSCRIPTEN__
    EMSCRIPTEN_MAINLOOP_END;
#endif

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    ImPlot::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
