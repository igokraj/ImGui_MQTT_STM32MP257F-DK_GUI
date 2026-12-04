#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include <vector>




void Predict::monitor(Machine &mach)
{

    MonitoringResult &res = mach.monitoring;
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;


    double rms = mach.esp32_sample.rms_total();
    res.is_machine_running = rms > base.running_rms_threshold;

    if (res.is_machine_running)
    {
        // calculate how much the current rms exceeds the healthy_rms
        // and put it in a queue for averaging
        res.health_index = rms / base.healthy_rms_mean;
        res.recent_health_index_values.push_back(res.health_index);

        // average the last "health_index_averaging_count" values
        if ((int)res.recent_health_index_values.size() > cfg.health_index_averaging_count)
        {
            res.recent_health_index_values.pop_front();
        }

        double sum = 0.0;

        for (double value : res.recent_health_index_values)
        {
            sum += value;
        }
        res.health_index_averaged = sum / res.recent_health_index_values.size();

        // return state of the machine based on the value above
        res.health_status = give_machine_state(res.health_index_averaged, cfg);

        double now = get_time_s();
        // min -> s
        double interval_s = cfg.history_point_interval_min * 60.0;

        // put the average health index in the history queue once 
        // in a set period (cfg.history_point_interval_min)
        if (res.health_index_history.empty() ||
        now - res.health_index_history.back().time_s >= interval_s)
        {
            HealthIndexPoint point;
            point.time_s = now;
            point.health_index = res.health_index_averaged;
            res.health_index_history.push_back(point);

        }
    }

}

// return machine state based on average health_index in the monitor(...) function
HealthStatus Predict::give_machine_state(double average, MachineConfig &cfg)
{
    if (average >= cfg.alarm_health_index)
    {
        return HealthStatus::ALARM;
    }
    else if (average >= cfg.warning_health_index)
    {
        return HealthStatus::WARNING;
    }
    else
    {
        return HealthStatus::NORMAL;
    }
}