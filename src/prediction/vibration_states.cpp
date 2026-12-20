#include "vibration_prediction.h"

// ************* PROCESS VIBRATION SAMPLE (STATE MACHINE) ***************

void Predict::process_vib_sample(Machine &mach)
{

    switch (mach.state)
    {
    case MachineState::CALIBRATION:
        calibrate(mach);
        break;

    case MachineState::LEARNING:
        if (mach.baseline.start_learning)
        {
            learn(mach);
        }
        break;

    case MachineState::PREDICTING:

        monitor(mach);

        if (mach.monitoring.start_prediction)
        {
            MonitoringResult &res = mach.monitoring;
            res.health_index_growth = linear_regression(res.health_index_history);
            mach.days = predict_days_left(res.health_index_growth, mach);
        }

        break;

    default:
        break;
    }
}

// ********** RESET MACHINE **********

// Clear the settings and results of calibration, learning and prediction
void Predict::reset_machine(Machine &mach)
{
    MachineConfig &cfg = mach.config;

    cfg.min_noise_calibration_samples = 5;
    cfg.running_threshold_multiplier = 3.0;
    cfg.min_learning_measurements = 30;
    cfg.min_learning_time_h = 1.0;
    cfg.health_index_averaging_count = 5;
    cfg.warning_health_index = 1.5;
    cfg.alarm_health_index = 2.5;
    cfg.slope_time_measurement_h = 24.0;
    cfg.history_point_interval_min = 60.0;
    cfg.max_temperature = 40.0;

    mach.baseline = BaseLineStats{};
    mach.monitoring = MonitoringResult{};
    mach.state = MachineState::IDLE;
    mach.days = PredictionResult{};
}

// ********** RE-LEARN **********

// Clear the results of learning and prediction, keep the calibration settings
void Predict::relearn_machine(Machine &mach)
{
    BaseLineStats &base = mach.baseline;

    base.healthy_rms.reset();
    base.healthy_crest.reset();
    base.healthy_kurt.reset();
    base.healthy_rms_mean = 0.0;
    base.healthy_crest_mean = 0.0;
    base.healthy_kurt_mean = 0.0;
    base.start_learning = false;
    base.learning_finished = false;

    mach.monitoring = MonitoringResult{};
    mach.days = PredictionResult{};
    mach.state = MachineState::LEARNING;
}
