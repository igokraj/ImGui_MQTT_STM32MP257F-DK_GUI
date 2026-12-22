#include "vibration_prediction.h"
#include <vector>

// ************* MONITORING ***************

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

        // remember the old status of the machine
        HealthStatus old_health_status = res.health_status;

        // return state of the machine based on the value above
        res.health_status = give_machine_state(res.health_index_averaged, cfg);

        // check if the state has changed
        if (res.health_status != old_health_status)
        {
            add_health_status_log(mach);
        }

        double now = get_time_s();
        // min -> s
        double point_interval_s = cfg.history_point_interval_min * 60.0;
        // h -> s
        double slope_interval_s = cfg.slope_time_measurement_h * 3600.0;

        // required points to start prediction
        int points_in_window = (int)(cfg.slope_time_measurement_h * 60 / cfg.history_point_interval_min);

        // put the average health index in the history queue once
        // in a set period (cfg.history_point_interval_min)
        if (res.health_index_history.empty() ||
            now - res.health_index_history.back().time_s >= point_interval_s)
        {
            HealthIndexPoint point;
            point.time_s = now;
            point.health_index = res.health_index_averaged;
            res.health_index_history.push_back(point);

            // keep only the points from the slope window (at least 2 for the line)
            while ((int)res.health_index_history.size() > points_in_window &&
                   res.health_index_history.size() > 2)
            {
                res.health_index_history.pop_front();
            }

            if ((int)res.health_index_history.size() >= points_in_window)
            {
                res.start_prediction = true;
            }
        }
    }
}

// ************* MACHINE HEALTH STATUS ***************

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

// ************* LINEAR REGRESSION ***************

double Predict::linear_regression(const std::deque<HealthIndexPoint> &history)
{
    int n = (int)history.size();

    // at least 2 points are needed for a line
    if (n < 2)
    {
        return 0.0;
    }

    // linear regression formula
    // a = (n·Σxy − Σx·Σy) / (n·Σx² − (Σx)²)
    // y -> health_index
    // x -> time_s

    double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_x2 = 0.0;

    double t0 = history.front().time_s;

    for (const HealthIndexPoint &p : history)
    {
        double x = (p.time_s - t0) / 3600.0;
        double y = p.health_index;

        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
    }

    // a -> function slope
    double a = (n * sum_xy - sum_x * sum_y) / (n * sum_x2 - sum_x * sum_x);

    return a;
}

// ************* PREDICT DAYS LEFT ***************

// return days left either for warning or alarm status based on the linear
// regression function slope
PredictionResult Predict::predict_days_left(double a, Machine &mach)
{
    MachineConfig &cfg = mach.config;
    MonitoringResult &res = mach.monitoring;

    // time = (threshold - current) / a
    // a -> health_index growth per hour

    PredictionResult days;

    double current = res.health_index_averaged;

    // threshold already exceeded
    if (current >= cfg.warning_health_index)
        days.days_left_warning = 0.0;
    if (current >= cfg.alarm_health_index)
        days.days_left_alarm = 0.0;

    // health_index is not growing -> no threshold will be reached
    if (a <= 0.0)
    {
        return days;
    }

    if (current < cfg.warning_health_index)
        days.days_left_warning = ((cfg.warning_health_index - current) / a) / 24.0;
    if (current < cfg.alarm_health_index)
        days.days_left_alarm = ((cfg.alarm_health_index - current) / a) / 24.0;

    return days;
}
