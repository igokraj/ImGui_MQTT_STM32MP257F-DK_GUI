#include "vibration_prediction.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <string>

// ********** SAVE MACHINE SETTINGS TO FILE **********

// save user settings into json file
void Predict::save_settings(Machine &mach, const std::string &name)
{

    // return error if there is already a profile with this name
    for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(settings_dir))
    {
        if (entry.path().filename() == name + ".json")
        {
            draw_error("There is already an existing profile\nDelete the existing one to create it");
            return;
        }
    }

    MachineConfig &cfg = mach.config;

    nlohmann::ordered_json json;

    json = config_to_json(cfg);
    json["name"] = name;

    std::filesystem::path path = settings_dir / (name + ".json");

    std::ofstream json_file(path);
    if (!json_file.is_open())
    {
        draw_error("Failed to save settings...");
        return;
    }
    // write the machine profile to its own file
    json_file << json.dump(4) << std::endl;

    // store the name of the saved profile so it can be accessed later
    // (tells which files we have)
    saved_profiles.push_back(name);

    draw_info("Successfully saved settings for machine\nIt is now available in the list below");
}

// ********** DELETE MACHINE SETTINGS FILE **********

// delete the json file with settings and remove it from the saved profiles list
void Predict::delete_settings(const std::string &name, int position)
{

    // path to the saved profiles
    std::filesystem::path path = settings_dir / (name + ".json");

    // remove a file with settings if it exists
    if (std::filesystem::exists(path))
    {
        // remove file
        std::filesystem::remove(path);

        // remove position from the vector
        saved_profiles.erase(saved_profiles.begin() + position);

   
        // fix the chosen profile (explanation below)
        if (selected_profile == position)
        {
            selected_profile = -1; // the chosen profile was removed
        }
        else if (selected_profile > position)
        {
            selected_profile--; // profiles after it moved one place up
        }


        /* EXAMPLE

    Let's say we have 4 people in the queue
    1. a
    2. b -> to be removed
    3. c
    4. d -> selected

    so...

    d was at the fourth spot and after the removal of b it is at the third spot

    that's why we need to manually change the selected number

    */
   

        draw_info("Successfully removed settings for machine");
    }
    else
    {
        draw_error("This file does not exist");
    }
}

// ********** GET MACHINE SETTINGS FROM FILE **********

// get user settings from json file (for example to put them into the settings of another machine)
void Predict::get_settings(Machine &mach, const std::string &name)
{

    MachineConfig &cfg = mach.config;

    std::filesystem::path path = settings_dir / (name + ".json");
    std::ifstream file(path);

    if (!file.is_open())
    {
        draw_error("Failed to open file...");
        return;
    }

    nlohmann::ordered_json j;

    try
    {
        j = nlohmann::ordered_json::parse(file);

        // put json data into machine settings (wrong value -> setting stays as it was)

        // int values
        if (j.contains("min_noise_calibration_samples") && j["min_noise_calibration_samples"].is_number_integer())
        {
            cfg.min_noise_calibration_samples = j["min_noise_calibration_samples"].get<int>();
        }
        if (j.contains("min_learning_measurements") && j["min_learning_measurements"].is_number_integer())
        {
            cfg.min_learning_measurements = j["min_learning_measurements"].get<int>();
        }
        if (j.contains("health_index_averaging_count") && j["health_index_averaging_count"].is_number_integer())
        {
            cfg.health_index_averaging_count = j["health_index_averaging_count"].get<int>();
        }

        // double values
        if (j.contains("running_threshold_multiplier") && j["running_threshold_multiplier"].is_number())
        {
            cfg.running_threshold_multiplier = j["running_threshold_multiplier"].get<double>();
        }
        if (j.contains("min_learning_time_h") && j["min_learning_time_h"].is_number())
        {
            cfg.min_learning_time_h = j["min_learning_time_h"].get<double>();
        }
        if (j.contains("warning_health_index") && j["warning_health_index"].is_number())
        {
            cfg.warning_health_index = j["warning_health_index"].get<double>();
        }
        if (j.contains("alarm_health_index") && j["alarm_health_index"].is_number())
        {
            cfg.alarm_health_index = j["alarm_health_index"].get<double>();
        }
        if (j.contains("slope_time_measurement_h") && j["slope_time_measurement_h"].is_number())
        {
            cfg.slope_time_measurement_h = j["slope_time_measurement_h"].get<double>();
        }
        if (j.contains("history_point_interval_min") && j["history_point_interval_min"].is_number())
        {
            cfg.history_point_interval_min = j["history_point_interval_min"].get<double>();
        }
        if (j.contains("max_temperature") && j["max_temperature"].is_number())
        {
            cfg.max_temperature = j["max_temperature"].get<double>();
        }

        draw_info("Successfully loaded settings");
    }
    catch (const nlohmann::ordered_json::exception &)
    {
        draw_error("Failed to get data from json");
        return;
    }
}
