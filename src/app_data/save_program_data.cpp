#include "vibration_prediction.h"
#include "imgui.h"
#include "nlohmann/json.hpp"
#include <chrono>
#include <fstream>
#include "mqtt/mosquitto_client.h"

// state as text, so the file is readable and does not depend on the enum order
static const char *state_to_text(MachineState state)
{
    switch (state)
    {
    case MachineState::IDLE:
        return "IDLE";
    case MachineState::CALIBRATION:
        return "CALIBRATION";
    case MachineState::LEARNING:
        return "LEARNING";
    case MachineState::PREDICTING:
        return "PREDICTING";
    }
    return "IDLE";
}

// ************* SAVE ALL ***************

// save all program data into one json file
void Predict::save_program_data(bool manual)
{
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    if (now - last_save >= interval || manual)
    {
        // reset timer at the start, because the rest of the function
        // can fail, which would result in the timer not being reset
        last_save = now;

        nlohmann::ordered_json head;

        // get subscribed topics
        if (mqtt_ != nullptr)
        {
            head["sub_topics"] = mqtt_->get_sub_topics();
        }

        for (const Machine &mach : machines)
        {
            nlohmann::ordered_json m;
            m["machine_ID"] = mach.config.machine_ID;
            m["vib_machine_topic"] = mach.config.vib_machine_topic;
            m["temp_machine_topic"] = mach.config.temp_machine_topic;

            // current state of the machine (IDLE / CALIBRATION / LEARNING / PREDICTING)
            m["state"] = state_to_text(mach.state);

            // settings in section "config"
            m["config"]["min_noise_calibration_samples"] = mach.config.min_noise_calibration_samples;
            m["config"]["running_threshold_multiplier"] = mach.config.running_threshold_multiplier;
            m["config"]["min_learning_measurements"] = mach.config.min_learning_measurements;
            m["config"]["min_learning_time_h"] = mach.config.min_learning_time_h;
            m["config"]["health_index_averaging_count"] = mach.config.health_index_averaging_count;
            m["config"]["warning_health_index"] = mach.config.warning_health_index;
            m["config"]["alarm_health_index"] = mach.config.alarm_health_index;
            m["config"]["slope_time_measurement_h"] = mach.config.slope_time_measurement_h;
            m["config"]["history_point_interval_min"] = mach.config.history_point_interval_min;
            m["config"]["max_temperature"] = mach.config.max_temperature;

            // results of calibration and learning in section "baseline"
            m["baseline"]["running_rms_threshold"] = mach.baseline.running_rms_threshold;
            m["baseline"]["healthy_rms_mean"] = mach.baseline.healthy_rms_mean;
            m["baseline"]["healthy_crest_mean"] = mach.baseline.healthy_crest_mean;
            m["baseline"]["healthy_kurt_mean"] = mach.baseline.healthy_kurt_mean;
            m["baseline"]["calibrating_finished"] = mach.baseline.calibrating_finished;
            m["baseline"]["learning_finished"] = mach.baseline.learning_finished;

            head["machines"].push_back(m); // add this machine to the array in head
        }

        std::filesystem::path path = program_data_dir / ("app_data.json");

        std::ofstream app_data_file(path);
        if (!app_data_file.is_open())
        {
            draw_error("Failed to save app data settings...");
            return;
        }
        // write the data of the whole program to the file
        app_data_file << head.dump(4) << std::endl;

        // info only for the manual save (the autosave works in the background)
        if (manual)
        {
            draw_info("App data saved");
        }
    }
}

// ************* LOAD ALL ***************

// load all program data from one json file
void Predict::load_program_data()
{
    if (!app_data_loaded)
    {
        app_data_loaded = true; // try only once

        // load saved settings profiles (before the app data, so it works also without app_data.json)
        saved_profiles.clear();
        for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(settings_dir))
        {
            if (entry.path().extension() == ".json")
            {
                // stem returns IDx in IDx.json file as string
                saved_profiles.push_back(entry.path().stem().string());
            }
        }

        std::filesystem::path path = program_data_dir / ("app_data.json");

        if (!std::filesystem::exists(path))
        {
            return; // first start, nothing saved yet
        }

        std::ifstream file(path);

        if (!file.is_open())
        {
            draw_error("Failed to load app data...");
            return;
        }

        nlohmann::ordered_json j;

        try
        {
            // json to store data
            j = nlohmann::ordered_json::parse(file);

            // subscribed MQTT topics, on_connect subscribes them after connecting
            if (mqtt_ != nullptr && j.contains("sub_topics") && j["sub_topics"].is_array())
            {
                std::vector<std::string> topics = j["sub_topics"].get<std::vector<std::string>>();
                mqtt_->set_subscribed_topics(topics);
            }

            // remove default data, but only if the file has machines to replace them
            // (otherwise the program would have 0 machines)
            if (j.contains("machines") && j["machines"].is_array() && !j["machines"].empty())
            {
                machines.clear();
            }

            // go through all the machines in the JSON file
            for (const nlohmann::ordered_json &m : j["machines"])
            {

                // create a new machine
                Machine mach;

                // name and topics
                if (m.contains("machine_ID") && m["machine_ID"].is_string())
                {
                    mach.config.machine_ID = m["machine_ID"].get<std::string>();
                }
                if (m.contains("vib_machine_topic") && m["vib_machine_topic"].is_string())
                {
                    mach.config.vib_machine_topic = m["vib_machine_topic"].get<std::string>();
                }
                if (m.contains("temp_machine_topic") && m["temp_machine_topic"].is_string())
                {
                    mach.config.temp_machine_topic = m["temp_machine_topic"].get<std::string>();
                }

                // settings from section "config"
                if (m.contains("config"))
                {
                    if (m["config"].contains("min_noise_calibration_samples") && m["config"]["min_noise_calibration_samples"].is_number_integer())
                    {
                        mach.config.min_noise_calibration_samples = m["config"]["min_noise_calibration_samples"].get<int>();
                    }
                    if (m["config"].contains("running_threshold_multiplier") && m["config"]["running_threshold_multiplier"].is_number())
                    {
                        mach.config.running_threshold_multiplier = m["config"]["running_threshold_multiplier"].get<double>();
                    }
                    if (m["config"].contains("min_learning_measurements") && m["config"]["min_learning_measurements"].is_number_integer())
                    {
                        mach.config.min_learning_measurements = m["config"]["min_learning_measurements"].get<int>();
                    }
                    if (m["config"].contains("min_learning_time_h") && m["config"]["min_learning_time_h"].is_number())
                    {
                        mach.config.min_learning_time_h = m["config"]["min_learning_time_h"].get<double>();
                    }
                    if (m["config"].contains("health_index_averaging_count") && m["config"]["health_index_averaging_count"].is_number_integer())
                    {
                        mach.config.health_index_averaging_count = m["config"]["health_index_averaging_count"].get<int>();
                    }
                    if (m["config"].contains("warning_health_index") && m["config"]["warning_health_index"].is_number())
                    {
                        mach.config.warning_health_index = m["config"]["warning_health_index"].get<double>();
                    }
                    if (m["config"].contains("alarm_health_index") && m["config"]["alarm_health_index"].is_number())
                    {
                        mach.config.alarm_health_index = m["config"]["alarm_health_index"].get<double>();
                    }
                    if (m["config"].contains("slope_time_measurement_h") && m["config"]["slope_time_measurement_h"].is_number())
                    {
                        mach.config.slope_time_measurement_h = m["config"]["slope_time_measurement_h"].get<double>();
                    }
                    if (m["config"].contains("history_point_interval_min") && m["config"]["history_point_interval_min"].is_number())
                    {
                        mach.config.history_point_interval_min = m["config"]["history_point_interval_min"].get<double>();
                    }
                    if (m["config"].contains("max_temperature") && m["config"]["max_temperature"].is_number())
                    {
                        mach.config.max_temperature = m["config"]["max_temperature"].get<double>();
                    }
                }

                // results of calibration and learning from section "baseline"
                if (m.contains("baseline"))
                {
                    if (m["baseline"].contains("running_rms_threshold") && m["baseline"]["running_rms_threshold"].is_number())
                    {
                        mach.baseline.running_rms_threshold = m["baseline"]["running_rms_threshold"].get<double>();
                    }
                    if (m["baseline"].contains("healthy_rms_mean") && m["baseline"]["healthy_rms_mean"].is_number())
                    {
                        mach.baseline.healthy_rms_mean = m["baseline"]["healthy_rms_mean"].get<double>();
                    }
                    if (m["baseline"].contains("healthy_crest_mean") && m["baseline"]["healthy_crest_mean"].is_number())
                    {
                        mach.baseline.healthy_crest_mean = m["baseline"]["healthy_crest_mean"].get<double>();
                    }
                    if (m["baseline"].contains("healthy_kurt_mean") && m["baseline"]["healthy_kurt_mean"].is_number())
                    {
                        mach.baseline.healthy_kurt_mean = m["baseline"]["healthy_kurt_mean"].get<double>();
                    }
                    if (m["baseline"].contains("calibrating_finished") && m["baseline"]["calibrating_finished"].is_boolean())
                    {
                        mach.baseline.calibrating_finished = m["baseline"]["calibrating_finished"].get<bool>();
                    }
                    if (m["baseline"].contains("learning_finished") && m["baseline"]["learning_finished"].is_boolean())
                    {
                        mach.baseline.learning_finished = m["baseline"]["learning_finished"].get<bool>();
                    }
                }

                // state of the machine
                // if the app was shut down during calibration or learning -> return to IDLE
                if (m.contains("state") && m["state"].is_string())
                {
                    std::string state = m["state"].get<std::string>();

                    if (state == "PREDICTING")
                    {
                        mach.state = MachineState::PREDICTING;
                    }
                    else if (state == "CALIBRATION" || state == "LEARNING")
                    {
                        mach.state = MachineState::IDLE;
                        mach.baseline = BaseLineStats{}; // clear remaining calibration/learning data
                    }
                    // if the machine was IDLE, nothing to do (a new machine is IDLE by default)
                }

                // add this machine to the program
                machines.push_back(mach);
            }

            selected_machine = 0;

            draw_info("Program data loaded");
        }
        catch (const nlohmann::ordered_json::exception &)
        {
            draw_error("Failed to get data from json");
            return;
        }
    }
}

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

    json["name"] = name;

    json["min_noise_calibration_samples"] = cfg.min_noise_calibration_samples;
    json["running_threshold_multiplier"] = cfg.running_threshold_multiplier;
    json["min_learning_measurements"] = cfg.min_learning_measurements;
    json["min_learning_time_h"] = cfg.min_learning_time_h;
    json["health_index_averaging_count"] = cfg.health_index_averaging_count;
    json["warning_health_index"] = cfg.warning_health_index;
    json["alarm_health_index"] = cfg.alarm_health_index;
    json["slope_time_measurement_h"] = cfg.slope_time_measurement_h;
    json["history_point_interval_min"] = cfg.history_point_interval_min;
    json["max_temperature"] = cfg.max_temperature;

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

   
        // fix the chosen profile (explanation belowe)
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

// get user settings from json file (for example to put it into another machine settings)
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
