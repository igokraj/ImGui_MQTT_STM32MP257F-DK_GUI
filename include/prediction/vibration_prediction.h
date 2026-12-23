#pragma once
#include <string>
#include <deque>
#include <vector>
#include <chrono>
#include <filesystem>
#include "nlohmann/json.hpp"

#include "machine.h"

class MQTTClient;

// MachineConfig -> json (settings only, without ID and topics), defined in program_data.cpp
nlohmann::ordered_json config_to_json(const MachineConfig &cfg);

class Predict
{

public:
    static const int machine_count = 5; // create five machines at the start of the app

    // Starting names and topics of the machines
    Predict()
    {

        // app starts with machine_count available machines
        for (int i = 0; i < machine_count; i++)
        {
            add_machine();
        }

        // add the available machine IDs for log filtration
        IDs.push_back("All");
        for (int i = 1; i <= max_number_of_machines; i++)
        {
            std::string ID = "ID" + std::to_string(i);
            IDs.push_back(ID);
        }

        // create a dir for the machine settings files
        if (!std::filesystem::exists(settings_dir))
        {
            std::filesystem::create_directories(settings_dir);
        }

        // create a dir for the saves of the app data
        if (!std::filesystem::exists(program_data_dir))
        {
            std::filesystem::create_directories(program_data_dir);
        }

        // create a dir for the state logs .txt file
        if (!std::filesystem::exists(state_logs_dir))
        {
            std::filesystem::create_directories(state_logs_dir);
        }
    }
    ~Predict() = default;

    // ---------- getters / setters ----------

    // MQTT client (to read the subscribed topics)
    void set_mqtt(MQTTClient *p) { mqtt_ = p; }

    // getter for the MQTT class
    // first const blocks changes through the reference, the second makes sure
    // that this function does not change the Predict object
    const std::vector<Machine> &get_machines() const
    {
        return machines;
    }

    // ---------- gui/ (vibration_settings.cpp, popups.cpp, prediction_plot.cpp) ----------

    // Settings edited by the user
    void give_machine_data(Machine &mach);
    void draw_config_table();
    void draw_machine_list(); // left part of the vibration window: list of machines
    void draw_machine_details(Machine &mach); // right part of the vibration window: machine details
    void draw_additional_options(Machine &mach); // bottom part of the vibration window with additional options

    // Error and info popup
    void draw_error(const char *msg = nullptr);
    void draw_info(const char *msg = nullptr);

    // Prediction plot
    void draw_prediction_plot(Machine &mach);

    // ---------- process_mqtt_msg.cpp ----------

    // Receive message from the vibration sensor
    void pass_payload(const std::string &topic, const std::string &payload);
    void break_json(const std::string &msg, Machine &mach);

    // ---------- states/ ----------

    void process_vib_sample(Machine &mach);

    // Calibration
    void start_calibration(Machine &mach);
    void calibrate(Machine &mach);

    // Learning
    void start_learning(Machine &mach);
    void learn(Machine &mach);

    // Monitor
    void monitor(Machine &mach);
    HealthStatus give_machine_state(double average, MachineConfig &cfg);

    // Linear regression function
    double linear_regression(const std::deque<HealthIndexPoint> &history);
    PredictionResult predict_days_left(double a, Machine &mach);

    // ---------- controls/ ----------

    // add or remove machine
    void add_machine();
    bool remove_machine(int clicked_machine);

    // Reset
    void reset_machine(Machine &mach);

    // Relearn
    void relearn_machine(Machine &mach);

    // ---------- temperature/ and current/ ----------

    void draw_temp_table(); // temperature window: list of machines + plot
    void draw_current_table(); // current window: list of machines + plot

    // process mqtt msg in search of temp. value, draw temp. plot
    void add_temperature(Machine &mach);
    void draw_temp_plot(Machine &mach, const char *unit);

    // process mqtt msg in search of current value, draw current plot
    void add_current(Machine &mach);
    void draw_current_plot(Machine &mach, const char *unit);

    // ---------- app_data/ ----------

    // Save all the app data
    void save_program_data(bool manual = false); // manual = true -> save now, without waiting for the timer

    // Load all the app data
    void load_program_data();

    // Save settings to json file
    void save_settings(Machine &mach, const std::string &name);

    // Get settings from json file
    void get_settings(Machine &mach, const std::string &name);

    // Delete settings file
    void delete_settings(const std::string &name, int position);

    // convert state and health status into string
    const char* state_to_string(MachineState state);
    const char* health_status_to_string(HealthStatus status);

    // add a log to the .txt file after the state or health status
    // of the machine has changed
    void add_state_log(Machine &mach);
    void add_health_status_log(Machine &mach);

    // display logs
    void display_machine_logs();

private:
    // MQTT client (to read the subscribed topics)
    MQTTClient *mqtt_ = nullptr;

    // ---------- machines ----------

    // all machines handled by the program
    std::vector<Machine> machines;

    // max number of machines that can be handled by the program
    int max_number_of_machines = 15;

    // ---------- choice in the GUI ----------

    // for choosing the machine on the general list
    int selected_machine = 0; // index of the machine shown in the details panel

    // for choosing the settings profile
    int selected_profile = -1; // index of the saved profile, -1 = none chosen

    // for removal of machines
    int machine_to_remove = -1; // index, none at the start

    // ---------- folders ----------

    // folders next to the program file (/proc/self/exe = link to the running program)
    std::filesystem::path settings_dir =
        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "User_settings_dir";

    std::filesystem::path program_data_dir =
        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "Program_data_dir";

    std::filesystem::path state_logs_dir =
        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "State_logs_dir";

    // ---------- saving ----------

    // names of the profiles that have been saved to files
    std::vector<std::string> saved_profiles;

    // these values determine the interval between saves
    std::chrono::steady_clock::time_point last_save = std::chrono::steady_clock::now();
    static constexpr auto interval = std::chrono::minutes(5);

    // flag which makes sure that the data is loaded only once
    bool app_data_loaded = false;

    // ---------- logs ----------

    // lines of the log file kept in memory
    std::vector<std::string> state_logs;

    // file content loaded only once
    bool state_logs_loaded = false;

    // possible IDs (based on the max number of machines)
    std::vector<std::string> IDs;
    char filtrate_input[128] = "";
};
