#pragma once
#include <cstdint>
#include <string>
#include <cmath>
#include <deque>
#include <vector>
#include <chrono>
#include <algorithm>
#include "math.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <filesystem>

enum class MachineState : std::uint8_t
{
    IDLE,
    CALIBRATION,
    LEARNING,
    PREDICTING,
};

enum class HealthStatus : std::uint8_t
{
    UNKNOWN,
    NORMAL,
    WARNING,
    ALARM,
};

// get current time in seconds
static double get_time_s()
{
    auto duration = std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch());
    return duration.count();
}

// One message from ESP32 in JSON broken into variables
struct VibrationSample_received
{
    double rms[3] = {0.0, 0.0, 0.0};
    double crest[3] = {0.0, 0.0, 0.0};
    double kurt[3] = {0.0, 0.0, 0.0};

    // Return RMS of all axes as length of the vector
    double rms_total() const
    {
        return std::sqrt(rms[0] * rms[0] + rms[1] * rms[1] + rms[2] * rms[2]);
    }

    double crest_max() const
    {
        return std::max({crest[0], crest[1], crest[2]});
    }

    double kurt_max() const
    {
        return std::max({kurt[0], kurt[1], kurt[2]});
    }
};

/* Collects measurements of one value (e.g. RMS) and calculates their
mean and standard deviation */
struct RunningStatistics
{

    std::vector<double> samples;

    void add_sample(double value)
    {
        samples.push_back(value);
    }

    int sample_count() const
    {
        return (int)samples.size();
    }

    double mean() const
    {
        if (samples.empty())
            return 0.0;

        double sum = 0.0;
        for (double x : samples)
        {
            sum += x;
        }

        return sum / samples.size();
    }

    // standard deviation = sqrt( sum((x - mean)^2) / N )
    double standard_deviation() const
    {
        if (samples.empty())
        {
            return 0.0;
        }

        double m = mean();
        double sum_squared_diff = 0.0;

        for (double x : samples)
        {
            sum_squared_diff += (x - m) * (x - m);
        }

        return std::sqrt(sum_squared_diff / samples.size());
    }

    void reset()
    {
        samples.clear();
    }
};

// parameters set by the user manually
struct MachineConfig
{
    std::string machine_ID;
    std::string vib_machine_topic;
    std::string temp_machine_topic;

    // Standstill calibration
    int min_noise_calibration_samples = 5;
    /* How many times RMS must exceed the standstill noise
    to treat the machine as running */
    double running_threshold_multiplier = 3.0;

    // Learning
    int min_learning_measurements = 30;
    double min_learning_time_h = 1.0;

    // Monitoring - calculations
    int health_index_averaging_count = 5; // how many values are averaged

    // Monitoring - limits
    double warning_health_index = 1.5;        // vibration 1.5x higher than healthy -> warning
    double alarm_health_index = 2.5;          // vibration 2.5x higher than healthy -> alarm
    double history_point_interval_min = 60.0; // one history point per this many minutes
    double slope_time_measurement_h = 24.0;   // trend window: last this many hours are used for the slope

    // Temperature
    double max_temperature = 40.0; // temperature above this -> red dot (ALARM)
};

// Learning results (healthy machine baseline)
struct BaseLineStats
{

    RunningStatistics standstill_rms; // RMS with the machine stopped

    double running_rms_threshold = 0.0; // RMS above this -> machine is running

    RunningStatistics healthy_rms;   // RMS of the healthy machine while running
    RunningStatistics healthy_crest; // crest of the healthy machine while running
    RunningStatistics healthy_kurt;  // kurtosis of the healthy machine while running

    double healthy_rms_mean = 0.0;   // mean RMS of the healthy machine (result of learning)
    double healthy_crest_mean = 0.0; // mean crest of the healthy machine (result of learning)
    double healthy_kurt_mean = 0.0;  // mean kurtosis of the healthy machine (result of learning)

    double phase_start_time_s = 0.0; // start time of the current calibration or learning phase

    bool calibrating_finished = false; // flag set when calibrating is finished
    bool start_learning = false;       // flag set when machine is running and system is ready to learn
    bool learning_finished = false;    // flag set when learning is finished
};

struct HealthIndexPoint
{
    double time_s;
    double health_index;
};

struct MonitoringResult
{
    bool is_machine_running = false;
    double health_index = 0.0;          // current RMS / healthy RMS
    double health_index_averaged = 0.0; // average of the last few values
    HealthStatus health_status = HealthStatus::UNKNOWN;

    bool start_prediction = false;    // flag set when the history holds enough points for the trend window
    double health_index_growth = 0.0; // slope of the trend line

    std::deque<double> recent_health_index_values;     // used for averaging
    std::deque<HealthIndexPoint> health_index_history; // used for the trend

    bool plot_fitted = false; // fit the plot axes once
};

struct PredictionResult
{
    double days_left_warning = -1.0; // -1 = threshold will not be reached
    double days_left_alarm = -1.0;
};

struct TempData
{
    std::vector<double> values; // temperature history for the plot
    std::vector<double> times;
};

struct Machine
{
    MachineConfig config;
    BaseLineStats baseline;
    MonitoringResult monitoring;
    MachineState state = MachineState::IDLE;
    VibrationSample_received esp32_sample;
    PredictionResult days;
    TempData temp_data;
};

class MQTTClient;

class Predict
{

public:
    static const int machine_count = 5; // create five machines at the start of the app

    // Starting names and topics of the machines
    Predict()
    {

        for (int i = 0; i < machine_count; i++)
        {
            add_machine();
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
    }
    ~Predict() = default;

    // MQTT client (to read the subscribed topics)
    void set_mqtt(MQTTClient *p) { mqtt_ = p; }

    // Settings edited by the user
    void give_machine_data(Machine &mach);
    void draw_config_table();
    void draw_temp_table(); // temperature window: list of machines + plot

    // Receive message from the vibration sensor
    void pass_payload(const std::string &topic, const std::string &payload);
    void break_json(const std::string &msg, Machine &mach);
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

    // Reset
    void reset_machine(Machine &mach);

    // Relearn
    void relearn_machine(Machine &mach);

    // Error and info popup
    void draw_error(const char *msg = nullptr);
    void draw_info(const char *msg = nullptr);

    // Prediction plot
    void draw_prediction_plot(Machine &mach);

    // Save settings to json file
    void save_settings(Machine &mach, const std::string &name);

    // Get settings from json file
    void get_settings(Machine &mach, const std::string &name);

    // Delete settings file
    void delete_settings(const std::string &name, int position);

    // process mqtt msg in search of temp. value, draw temp. plot
    void add_temperature(Machine &mach, const std::string &payload);
    void draw_temp_plot(Machine &mach, const char *unit);

    // add or remove machine
    void add_machine();
    bool remove_machine(int clicked_machine);

    // getter for the MQTT class
    // first const blocks changes through the reference, the second makes sure
    // that this function does not change the Predict object
    const std::vector<Machine> &get_machines() const
    {
        return machines;
    }

    // Save all the app data
    void save_program_data(bool manual = false); // manual = true -> save now, without waiting for the timer

    // Load all the app data
    void load_program_data();
    

private:
    // MQTT client (to read the subscribed topics)
    MQTTClient *mqtt_ = nullptr;

    // all machines handled by the program
    std::vector<Machine> machines;

    // for choosing the machine on the general list
    int selected_machine = 0; // index of the machine shown in the details panel

    // for choosing the settings profile
    int selected_profile = -1; // index of the saved profile, -1 = none chosen

    // for removal of machines
    int machine_to_remove = -1; // index, none at the start

    // folder next to the program file (/proc/self/exe = link to the running program)
    std::filesystem::path settings_dir =
        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "User_settings_dir";

    // folder next to the program file (/proc/self/exe = link to the running program)
    std::filesystem::path program_data_dir =
        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "Program_data_dir";

    // max number of machines that can be handled by the program
    int max_number_of_machines = 15;

    // names of the profiles that have been saved to files
    std::vector<std::string> saved_profiles;

    // these values determine the interval between saves
    std::chrono::steady_clock::time_point last_save = std::chrono::steady_clock::now();
    static constexpr auto interval = std::chrono::minutes(5);

    // flag which makes sure that the data is loaded only once
    bool app_data_loaded = false;
};
