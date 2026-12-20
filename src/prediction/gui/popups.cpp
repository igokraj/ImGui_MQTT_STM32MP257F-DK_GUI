#include "vibration_prediction.h"
#include "imgui.h"
#include "colors/colors.h"
#include <string>

// ********** DRAW ERROR POPUP **********

// msg != nullptr -> report a new error
// msg == nullptr -> just draw the popup (call once per frame)
// new error replaces the older one
void Predict::draw_error(const char *msg)
{
    static std::string error_msg; // remembered between calls
    static bool pending = false;

    if (msg != nullptr)
    {
        error_msg = msg;
        pending = true;
        return;
    }

    if (pending)
    {
        ImGui::OpenPopup("Error");
        pending = false;
    }

    if (ImGui::BeginPopupModal("Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ImVec4_red, "%s", error_msg.c_str());
        ImGui::Spacing();

        if (ImGui::Button("OK"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ********** DRAW INFO POPUP **********

// msg != nullptr -> report a new info popup
// msg == nullptr -> just draw the popup (call once per frame)
// new info popup replaces the older one
void Predict::draw_info(const char *msg)
{
    static std::string info_msg; // remembered between calls
    static bool pending = false;

    if (msg != nullptr)
    {
        info_msg = msg;
        pending = true;
        return;
    }

    if (pending)
    {
        ImGui::OpenPopup("Info");
        pending = false;
    }

    if (ImGui::BeginPopupModal("Info", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("%s", info_msg.c_str());
        ImGui::Spacing();

        if (ImGui::Button("OK"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
