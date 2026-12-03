#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include <vector>

void Predict::start_learning(Machine &mach)
{
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;
    base.healthy_rms.reset();
    base.phase_start_time_s = get_time_s();
    base.start_learning = true;
}

void Predict::learn(Machine &mach)
{
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;

    if (!base.start_learning)
    {

        // add sample only if the machine is running
        double rms = mach.esp32_sample.rms_total();
        if (rms > base.running_rms_threshold)
        {
            base.healthy_rms.add_sample(rms);
        }

        double learning_time_h = (get_time_s() - base.phase_start_time_s) / 3600.0;

        // min. learning time must pass and specified number of samples must be taken to end the learning phase
        if (base.healthy_rms.sample_count() >= cfg.min_learning_measurements &&
            learning_time_h >= cfg.min_learning_time_h)
        {

            // calculate the mean of the healthy rms values
            base.healthy_rms_mean = base.healthy_rms.mean();
            base.learning_finished = true;
            mach.state = MachineState::PREDICTING;
        }
    }
}