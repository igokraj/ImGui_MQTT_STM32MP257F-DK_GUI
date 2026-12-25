#include "imgui.h"
#include <string>
#include <cstring>
#include <filesystem>
#include "nlohmann/json.hpp"
#include <fstream>
#include "acess_pin.h"
#include <functional>

// window for setting a new pin
void Pin::draw_set_pin_window()
{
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

            save_pin();
        }
    }
    ImGui::Text("%s", set_pin_msg.c_str());
}

// window for logging with the saved pin
void Pin::draw_login_window()
{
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
    }
    ImGui::Text("%s", wrong_pin_msg.c_str());
}

// save the access pin to a .json file
void Pin::save_pin()
{
    nlohmann::ordered_json json;

    // TO DO
    // !!!!!!!
    // SHA-256

    json["pin"] = acess_pin;

    std::filesystem::path path = acess_pin_dir / "access_pin.json";

    std::ofstream json_file(path, std::ios::trunc);

    // write the pin to the file
    json_file << json.dump(4) << std::endl;
}

// load the access pin from a .json file
void Pin::load_pin()
{
    std::filesystem::path path = acess_pin_dir / "access_pin.json";
    std::ifstream file(path);

    if (!file.is_open())
    {
        return;
    }

    nlohmann::ordered_json j = nlohmann::ordered_json::parse(file, nullptr, false);
    if (j.is_discarded())
    {
        return;
    }

    // put json data into memory
    if (j.contains("pin") && j["pin"].is_string())
    {
        acess_pin = j["pin"].get<std::string>();
        pin_set = true;
    }
}

bool Pin::draw_change_pin()
{
    // step 1 - confirm the old pin
    if (!old_pin_confirmed)
    {
        ImGui::InputText("Enter old pin", user_old_pin, sizeof(user_old_pin),
                         ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_Password);
        ImGui::SetItemTooltip("Type your old access pin");
        ImGui::SameLine();
        if (ImGui::Button("Confirm"))
        {
            if (user_old_pin == acess_pin)
            {
                old_pin_confirmed = true;
                old_pin_msg.clear();
            }
            else
            {
                old_pin_msg = "Wrong pin!";
            }
        }
        ImGui::Text("%s", old_pin_msg.c_str());
        return false;
    }

    // step 2 - set the new pin
    ImGui::InputText("New pin", number, sizeof(number),
                     ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_Password);
    ImGui::SetItemTooltip("Type your new access pin (min. 4 numbers, max. 10 numbers)");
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
            save_pin();

            // clear the fields for the next change
            number[0] = '\0';
            user_old_pin[0] = '\0';
            old_pin_confirmed = false;
            set_pin_msg.clear();
            return true;
        }
    }
    ImGui::Text("%s", set_pin_msg.c_str());
    return false;
}
