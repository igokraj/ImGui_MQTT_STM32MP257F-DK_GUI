#include <cstdlib>
#include <cstdio>
#include "imgui.h"
#include "poweroff.h"

// ************* POWEROFF BUTTON ***************

void power::poweroff()
{
    const char *popup_name = "Confirm system shutdown";

    if (ImGui::Button("Poweroff"))
    {
        ImGui::OpenPopup(popup_name);
    }
    ImGui::SetItemTooltip("Shuts down Linux on the board");


    if (ImGui::BeginPopupModal(popup_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Are you sure you want to power off?");

        if (ImGui::Button("Yes"))
        {
#ifdef TARGET_BOARD
            std::system("systemctl poweroff");
#else
            printf("[TEST] poweroff\n");
#endif
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }
}