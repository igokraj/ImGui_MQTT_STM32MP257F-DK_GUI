#include "imgui.h"
#include <string>
#include <cstring>
#include <filesystem>
#include "nlohmann/json.hpp"
#include <fstream>
#include "acess_pin.h"
#include <functional>
#include "machine.h"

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

            // clear variables
            number[0] = '\0';
            set_pin_msg.clear();
        }
    }
    ImGui::Text("%s", set_pin_msg.c_str());
}

// window for logging in with the saved pin
void Pin::draw_login_window()
{
    // app was closed during the blocking -> block it again
    if (app_should_be_blocked)
    {
        block_start_s = get_time_s();
        ImGui::OpenPopup("Blocked...");
        app_should_be_blocked = false;
    }

    ImGui::InputText("Pin", user_input_pin, sizeof(user_input_pin),
                     ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_Password);
    ImGui::SetItemTooltip("Type your access pin (min. 4 numbers, max. 10 numbers)");
    if (ImGui::Button("Log in"))
    {
        if (user_input_pin == acess_pin)
        {
            pin_accepted = true;

            // clear variables
            user_input_pin[0] = '\0';
            wrong_pin_msg.clear();
            wrong_tries_counter = 3;
        }
        else
        {
            wrong_pin_msg = "Wrong pin!";
            wrong_tries_counter--;

            // no tries left -> block the app
            if (wrong_tries_counter <= 0)
            {
                create_block_file();
                block_start_s = get_time_s();
                ImGui::OpenPopup("Blocked...");
            }
        }
    }
    ImGui::Text("%s", wrong_pin_msg.c_str());

    // draw block popup every frame
    draw_block_popup();

    // chances left
    ImGui::Text("Chances left: %s", std::to_string(wrong_tries_counter).c_str());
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
                wrong_tries_counter = 3;
            }
            else
            {
                old_pin_msg = "Wrong pin!";

                wrong_tries_counter--;

                // no tries left -> block the app
                if (wrong_tries_counter <= 0)
                {
                    create_block_file();
                    block_start_s = get_time_s();
                    ImGui::OpenPopup("Blocked...");
                }
            }
        }
        ImGui::Text("%s", old_pin_msg.c_str());

        // draw block popup every frame
        draw_block_popup();

        // chances left
        ImGui::Text("Chances left: %s", std::to_string(wrong_tries_counter).c_str());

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

            // clear the fields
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

void Pin::draw_block_popup()
{
    // block popup
    if (ImGui::BeginPopupModal("Blocked...", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
    {
        // minutes left (rounded up, so 4.5 min left -> "5 minutes")
        double passed_min = (get_time_s() - block_start_s) / 60.0;
        int min_left = app_blocked_min - (int)passed_min;

        if (min_left < 2)
        {
            ImGui::Text("App is blocked for %d minute...", min_left);
        }
        else
        {
            ImGui::Text("App is blocked for %d minutes...", min_left);
        }

        // block time is over -> give 3 tries again
        if (passed_min >= app_blocked_min)
        {
            wrong_tries_counter = 3;
            wrong_pin_msg.clear();

            remove_block_file();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void Pin::create_block_file()
{
    std::filesystem::path path = acess_pin_dir / "block.txt";

    std::ofstream block_file(path, std::ios::trunc);

    if (block_file.is_open())
    {
        block_file << "App should be blocked";
        block_file.close();
    }
}

void Pin::remove_block_file()
{
    std::filesystem::path path = acess_pin_dir / "block.txt";

    std::filesystem::remove(path);
}
