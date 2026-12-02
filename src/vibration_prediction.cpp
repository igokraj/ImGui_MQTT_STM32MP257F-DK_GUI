#include "vibration_prediction.h"
#include "imgui.h"



void Predict::draw()
{



    ImGui::SeparatorText("Choose state");

    ImGui::Spacing();

    // Same order as in enum class Status
    const char *system_states[] = {"Waiting...", "Learning...", "Predicting..."};
    if (ImGui::Combo("State", &chosen_state, system_states, IM_COUNTOF(system_states)))
    {
        // Index from the list -> state of the system
        status = static_cast<Status>(chosen_state);
    }

    ImGui::Text("Current state: %s", system_states[chosen_state]);

}