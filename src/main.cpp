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
#include "acess_pin.h"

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

// ************* GLFW ERROR CALLBACK ***************

static void glfw_error_callback(int error, const char *description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// ************* MAIN ***************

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

    // ---------- DEFAULT COLORS ----------

    // starting colour of the windows
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);

    // starting colour of the titles
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.04f, 0.04f, 0.04f, 1.00f);

    // starting colour of the buttons
    style.Colors[ImGuiCol_Button] = ImVec4(0.26f, 0.59f, 0.98f, 0.40f);

    // starting colour of the title of the active (clicked) window
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.29f, 0.48f, 1.00f);

    // starting colour of the buttons under the mouse
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);

    // starting colour of the buttons while clicked
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.06f, 0.53f, 0.98f, 1.00f);

    // starting colour of the selected item on the list and of the collapsing header
    style.Colors[ImGuiCol_Header] = ImVec4(0.26f, 0.59f, 0.98f, 0.31f);

    // starting colour of the input fields and combos
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);

    // ImGui::StyleColorsLight();
    style.FontSizeBase = 13.0f; // Default to 13.0f when unspecified, which allows crisp legacy font for non-4K screens.
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.WindowRounding = 6.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 9.0f;
    style.ChildRounding = 4.0f;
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

    // ---------- GUI STYLE ----------
    bool style_edit_displayed = false; // "Edit style" window is open
    ImVec4 background_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
    bool mode = false;           // false -> dark mode, true -> light mode
    bool default_colors = false; // "Default" button was clicked
    int font_size = 13;
    bool rounded = false; // "Rounded corners" checkbox

    // ---------- MACHINE STATE LOGS ----------
    bool logs_displayed = false; // "State logs" window is open

    // ---------- TEMPERATURE OR CURRENT PLOT ----------
    int chosen_option = 0; // 0 -> Temperature, 1 -> Current

    // ---------- ACCESS PIN ----------
    bool pin_set = false;
    bool pin_accepted = false;

    // ---------- OBJECTS ----------
    Calculator calc;
    Clock clk;
    MQTTClient mqtt;
    power pow;
    Predict pred;

    // ---------- POINTERS TO CLASSES ----------
    mqtt.set_predict(&pred);
    pred.set_mqtt(&mqtt);

    // ---------- LOAD APP DATA AND CONNECT TO MQTT ----------
    pred.load_program_data();        // fills sub_topics before connecting
    mqtt.connect("localhost", 1883); // on_connect subscribes the loaded topics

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

        // ********************** PIN SET - START **********************

        if (!pin_set)
        {
            ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.015f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(W * 0.112f, H * 0.105f), ImGuiCond_Always);
            ImGui::Begin("Access pin", NULL, ImGuiWindowFlags_NoMove);

            static char number[11] = "";
            static std::string set_pin_msg;

            ImGui::InputText("Pin", number, sizeof(number),
                             ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_Password);
            ImGui::SetItemTooltip("Type your access pin (min. 4 numbers, max. 10 numbers)");
            ImGui::SameLine();
            if (ImGui::Button("Set"))
            {
                if (strlen(number) < 4)
                {
                    set_pin_msg = "Minimum pin length is 4...";
                }
                else
                {
                    acess_pin = number;
                    pin_set = true;
                    pin_accepted = true;

                    // create a file with acces pin
                    std::filesystem::path acess_pin =
                        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "Acess_pin";
                }
            }
            ImGui::Text("%s", set_pin_msg.c_str());

            ImGui::End();
        }

        // ********************** PIN SET - END **********************

        // ********************** ENTER PIN - START **********************

        if (pin_set)
        {
            if (!pin_accepted)
            {

                static char user_input_pin[11] = "";
                static std::string wrong_pin_msg;

                ImGui::InputText("Pin", user_input_pin, sizeof(user_input_pin),
                                 ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_Password);
                ImGui::SetItemTooltip("Type your access pin (min. 4 numbers, max. 10 numbers)");
                if (ImGui::Button("Log in"))
                {
                    if (user_input_pin == acess_pin)
                    {
                        pin_accepted = true;
                    }
                    else
                    {
                        wrong_pin_msg = "Wrong pin!";
                    }
                    ImGui::Text("%s", wrong_pin_msg.c_str());
                }
            }
            else
            {
                // ********************** ENTER PIN - END **********************

                // ********************** 1) SYSTEM SHUTDOWN AND SAVE - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.015f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.112f, H * 0.105f), ImGuiCond_Always);
                ImGui::Begin("Shutdown, save", NULL, ImGuiWindowFlags_NoMove);

                pow.poweroff();

                if (ImGui::Button("Save"))
                {
                    pred.save_program_data(true);
                }
                ImGui::SetItemTooltip("Saves app data manually\nNote that machines in CALIBRATION or LEARNING phase will be returned to IDLE");

                ImGui::End();

                // ********************** 1) SYSTEM SHUTDOWN AND SAVE - END **********************

                // ********************** 2) TIME - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.131f, H * 0.015f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.112f, H * 0.105f), ImGuiCond_Always);
                ImGui::Begin("Time/date/day", NULL, ImGuiWindowFlags_NoMove);
                clk.draw();
                ImGui::End();

                // ********************** 2) TIME - END **********************

                // ********************** 3) COLOUR - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.130f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.112f, H * 0.110f), ImGuiCond_Always);
                ImGui::Begin("Styles", NULL, ImGuiWindowFlags_NoMove);

                if (ImGui::Button("EDIT"))
                {
                    style_edit_displayed = !style_edit_displayed;
                }

                if (style_edit_displayed)
                {
                    ImGui::SetNextWindowSize(ImVec2(W * 0.4f, H * 0.4f), ImGuiCond_FirstUseEver);
                    ImGui::Begin("Edit style", &style_edit_displayed);

                    /*
                    Features:
                    - reset colors
                    - switch between dark and light mode
                    - font size
                    */

                    bool mode_changed = ImGui::Checkbox("Light mode", &mode);
                    ImGui::SetItemTooltip("Switch between the light and dark colours");

                    ImGui::SeparatorText("Font");
                    if (ImGui::SliderInt("Font size", &font_size, 13, 16))
                    {
                        style._NextFrameFontSizeBase = font_size;
                    }

                    ImGui::SeparatorText("Rounding");
                    if (ImGui::Checkbox("Rounded corners", &rounded))
                    {
                        float rounding = rounded ? 12.0f : 0.0f;
                        style.FrameRounding = rounding;
                        style.GrabRounding = rounding;
                        style.ScrollbarRounding = rounding;
                        style.PopupRounding = rounding;
                        style.ChildRounding = rounding;
                        style.WindowRounding = rounding;
                    }

                    if (mode_changed || default_colors)
                    {
                        if (mode)
                        {
                            // LIGHT mode
                            ImGui::StyleColorsLight();
                            background_color = ImVec4(0.78f, 0.82f, 0.86f, 1.00f);
                            style.Colors[ImGuiCol_WindowBg] = ImVec4(0.95f, 0.95f, 0.96f, 1.00f);
                            style.Colors[ImGuiCol_TitleBg] = ImVec4(0.80f, 0.84f, 0.89f, 1.00f);
                            style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.55f, 0.67f, 0.82f, 1.00f);
                            style.Colors[ImGuiCol_Button] = ImVec4(0.40f, 0.60f, 0.85f, 0.50f);
                            style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.40f, 0.60f, 0.85f, 0.80f);
                            style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.25f, 0.45f, 0.75f, 1.00f);
                            style.Colors[ImGuiCol_Header] = ImVec4(0.40f, 0.60f, 0.85f, 0.35f);
                            style.Colors[ImGuiCol_FrameBg] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
                        }
                        else
                        {
                            // DARK: default ImGui dark colours
                            ImGui::StyleColorsDark();
                            background_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
                            style.Colors[ImGuiCol_WindowBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
                            style.Colors[ImGuiCol_TitleBg] = ImVec4(0.04f, 0.04f, 0.04f, 1.00f);
                            style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.29f, 0.48f, 1.00f);
                            style.Colors[ImGuiCol_Button] = ImVec4(0.26f, 0.59f, 0.98f, 0.40f);
                            style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);
                            style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.06f, 0.53f, 0.98f, 1.00f);
                            style.Colors[ImGuiCol_Header] = ImVec4(0.26f, 0.59f, 0.98f, 0.31f);
                            style.Colors[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
                        }
                    }
                    ImGui::SeparatorText("Custom colours:");

                    default_colors = ImGui::Button("Default");
                    ImGui::SetItemTooltip("Click to reset colors to default");

                    ImGui::ColorEdit3("Background", (float *)&background_color, ImGuiColorEditFlags_NoInputs);             // Edit 3 floats representing a color
                    ImGui::ColorEdit3("Windows", (float *)&style.Colors[ImGuiCol_WindowBg], ImGuiColorEditFlags_NoInputs); // changes the style directly (windows)
                    ImGui::ColorEdit3("Titles", (float *)&style.Colors[ImGuiCol_TitleBg], ImGuiColorEditFlags_NoInputs);   // changes the style directly (titles)
                    ImGui::ColorEdit3("Active title", (float *)&style.Colors[ImGuiCol_TitleBgActive], ImGuiColorEditFlags_NoInputs);
                    ImGui::ColorEdit3("Buttons", (float *)&style.Colors[ImGuiCol_Button], ImGuiColorEditFlags_NoInputs); // changes the style directly (buttons)
                    ImGui::ColorEdit3("Buttons hovered", (float *)&style.Colors[ImGuiCol_ButtonHovered], ImGuiColorEditFlags_NoInputs);
                    ImGui::ColorEdit3("Buttons clicked", (float *)&style.Colors[ImGuiCol_ButtonActive], ImGuiColorEditFlags_NoInputs);
                    ImGui::ColorEdit3("Selected item", (float *)&style.Colors[ImGuiCol_Header], ImGuiColorEditFlags_NoInputs);
                    ImGui::ColorEdit3("Input fields", (float *)&style.Colors[ImGuiCol_FrameBg], ImGuiColorEditFlags_NoInputs);

                    ImGui::End();
                }
                ImGui::End();

                // ********************** 3) COLOUR - END **********************

                // ********************** 4) MQTT - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.252f, H * 0.015f), ImGuiCond_Always);
                // Fixed size: if the content doesn't fit, a scrollbar appears instead of covering Deep Sleep
                ImGui::SetNextWindowSize(ImVec2(W * 0.263f, H * 0.450f), ImGuiCond_Always);
                ImGui::Begin("MQTT", NULL, ImGuiWindowFlags_NoMove);
                mqtt.draw();
                ImGui::End();

                // ********************** 4) MQTT - END **********************

                // ********************** 5) LOGS RECEIVED - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.638f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.234f, H * 0.347f), ImGuiCond_Always);
                ImGui::Begin("LOGS RECEIVED", NULL, ImGuiWindowFlags_NoMove);
                mqtt.draw_history_received();
                ImGui::End();

                // ********************** 5) LOGS RECEIVED - END **********************

                // ********************** 6) LOGS PUBLISHED - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.252f, H * 0.638f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.263f, H * 0.347f), ImGuiCond_Always);
                ImGui::Begin("LOGS PUBLISHED", NULL, ImGuiWindowFlags_NoMove);
                mqtt.draw_history_published();
                ImGui::End();

                // ********************** 6) LOGS PUBLISHED - END **********************

                // ********************** 7) SUBSCRIBED TOPICS - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.009f, H * 0.253f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.234f, H * 0.373f), ImGuiCond_Always);
                ImGui::Begin("SUBSCRIBED TOPICS", NULL, ImGuiWindowFlags_NoMove);
                mqtt.draw_subscriptions();
                ImGui::End();

                // ********************** 7) SUBSCRIBED TOPICS - END **********************

                // ********************** 8) TEMPERATURE OR CURRENT PLOT - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.524f, H * 0.015f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.465f, H * 0.400f), ImGuiCond_Always);
                ImGui::Begin("Temperature/Current", NULL, ImGuiWindowFlags_NoMove);

                // Two parameters in the same window, based on the user input

                const char *options[] = {"Temperature", "Current"};
                for (int i = 0; i < IM_ARRAYSIZE(options); i++)
                {
                    // Skip first "SameLine()"
                    if (i > 0)
                        ImGui::SameLine();
                    ImGui::RadioButton(options[i], &chosen_option, i);
                }

                if (chosen_option == 0)
                {
                    pred.draw_temp_table();
                }
                if (chosen_option == 1)
                {
                    pred.draw_current_table();
                }

                ImGui::End();

                // ********************** 8) TEMPERATURE OR CURRENT PLOT - END **********************

                // ********************** 11) DEEP SLEEP - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.252f, H * 0.475f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.263f, H * 0.150f), ImGuiCond_Always);
                ImGui::Begin("Deep Sleep Intervals", NULL, ImGuiWindowFlags_NoMove);
                mqtt.draw_deepsleep_interval();
                ImGui::End();

                // ********************** 11) DEEP SLEEP - END **********************

                // ********************** 12) VIBRATION PREDICTION CONFIG AND PLOT - START **********************

                ImGui::SetNextWindowPos(ImVec2(W * 0.524f, H * 0.430f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.465f, H * 0.555f), ImGuiCond_Always);
                ImGui::Begin("Vibration prediction", NULL, ImGuiWindowFlags_NoMove);

                pred.draw_config_table();
                pred.save_program_data(); // autosave, writes the file only every few minutes

                ImGui::End();

                // ********************** 12) VIBRATION PREDICTION CONFIG AND PLOT - END **********************

                // ********************** 13) CALCULATOR - START **********************

                // ImGui::SetNextWindowSize(ImVec2(600, 600));
                // // Set the position of the window at the start of the app
                // ImGui::SetNextWindowPos(ImVec2(30, 820), ImGuiCond_Once);
                // ImGui::SetNextWindowCollapsed(true, ImGuiCond_Once);
                // ImGui::Begin("Calculator app", NULL, ImGuiWindowFlags_NoResize);
                // calc.draw();
                // ImGui::End();

                // ********************** 13) CALCULATOR - END **********************

                // ********************** 14) MACHINE STATE LOGS - START **********************

                // small window with a button
                ImGui::SetNextWindowPos(ImVec2(W * 0.131f, H * 0.130f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(W * 0.112f, H * 0.110f), ImGuiCond_Always);
                ImGui::Begin("Machine logs", NULL, ImGuiWindowFlags_NoMove);

                // the button opens or closes the window with the logs
                if (ImGui::Button("STATE LOGS"))
                {
                    logs_displayed = !logs_displayed;
                }
                ImGui::SetItemTooltip("Shows the history of the machine states");

                ImGui::End();

                // window with the logs, X in its corner also closes it (sets logs_displayed = false)
                if (logs_displayed)
                {
                    ImGui::SetNextWindowSize(ImVec2(W * 0.4f, H * 0.4f), ImGuiCond_FirstUseEver);
                    ImGui::Begin("State logs", &logs_displayed);

                    pred.display_machine_logs();

                    ImGui::End();
                }

                // ********************** 14) MACHINE STATE LOGS - END **********************

                // Hand cursor over every clickable widget
                if (ImGui::IsAnyItemHovered() && ImGui::GetMouseCursor() == ImGuiMouseCursor_Arrow)
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

                // ********************** USER CODE END **********************
            }
        }

        // Rendering
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(background_color.x * background_color.w, background_color.y * background_color.w, background_color.z * background_color.w, background_color.w);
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
