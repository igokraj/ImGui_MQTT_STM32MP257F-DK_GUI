#include "vibration_prediction.h"
#include "imgui.h"
#include "nlohmann/json.hpp"
#include <chrono>
#include <fstream>
#include <ctime>

// called after the state of the machine has changed
// it handles LEARNING, PREDICTION states
void Predict::add_state_log(Machine &mach)
{
    
    // path to file
    std::filesystem::path path = state_logs_dir / ("StateLogs.txt");

    // get current time
    char date[256];
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", std::localtime(&in_time_t));

    // make log msg
    char log[512];
    snprintf(log, sizeof(log), "Machine: %s | Time: %s | New state: %s",
             mach.config.machine_ID.c_str(),
             date,
             state_to_string(mach.state));

#ifdef TARGET_BOARD

    // add log to the file

    std::ofstream file(path, std::ios::app);

    if (file.is_open())
    {
        file << log << "\n";
        file.close();
    }
    else
    {
        draw_error("Failed to open log file...");
    }
#else
    printf("\"%s\" >> %s\n", log, path.c_str());
#endif
}


// called after the HealthStatus of the machine has changed
// it handles WARNING, ALARM states
void Predict::add_health_status_log(Machine &mach)
{
    // path to file
    std::filesystem::path path = state_logs_dir / ("StateLogs.txt");

    // get current time
    char date[256];
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", std::localtime(&in_time_t));

    // make log msg
    char log[512];
    snprintf(log, sizeof(log), "Machine: %s | Time: %s | New health status: %s",
             mach.config.machine_ID.c_str(),
             date,
             health_status_to_string(mach.monitoring.health_status));

#ifdef TARGET_BOARD

    // add log to the file

    std::ofstream file(path, std::ios::app);

    if (file.is_open())
    {
        file << log << "\n";
        file.close();
    }
    else
    {
        draw_error("Failed to open log file...");
    }
#else
    printf("\"%s\" >> %s\n", log, path.c_str());
#endif
}