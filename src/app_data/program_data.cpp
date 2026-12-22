#include "vibration_prediction.h"
#include "imgui.h"
#include "nlohmann/json.hpp"
#include <chrono>
#include <fstream>
#include "mqtt/mosquitto_client.h"

// state as text
const char* Predict::state_to_string(MachineState state)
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

// health status as text
const char* Predict::health_status_to_string(HealthStatus status)
{
    switch (status)
    {
    case HealthStatus::UNKNOWN:
        return "UNKNOWN";
    case HealthStatus::NORMAL:
        return "NORMAL";
    case HealthStatus::WARNING:
        return "WARNING";
    case HealthStatus::ALARM:
        return "ALARM";
    }
    return "UNKNOWN";
}


// MachineConfig to json (settings only, without ID and topics)
nlohmann::ordered_json config_to_json(const MachineConfig &cfg)
{
    nlohmann::ordered_json json;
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

    return json;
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
            m["state"] = state_to_string(mach.state);

            // settings in section "config"
            m["config"] = config_to_json(mach.config);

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
                // stem() returns "IDx" from the "IDx.json" file name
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
