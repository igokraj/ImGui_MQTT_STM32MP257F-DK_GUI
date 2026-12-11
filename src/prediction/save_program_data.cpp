#include "vibration_prediction.h"
#include "imgui.h"
#include "nlohmann/json.hpp"
#include <chrono>
#include <fstream>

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
void Predict::save_program_data()
{
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    if (now - last_save >= interval)
    {
        // reset timer at the start, because the rest of the function
        // can fail, which would result in the timer not being reset
        last_save = now;

        nlohmann::ordered_json head;

        head["next_id"] = next_id;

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
    }
}

// ************* LOAD ALL ***************

// load all program data from one json file
void Predict::load_program_data()
{
}
