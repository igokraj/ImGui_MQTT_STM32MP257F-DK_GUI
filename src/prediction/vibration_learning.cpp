#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include <vector>

// ************* START LEARNING ***************

void Predict::start_learning(Machine &mach)
{
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;
    base.healthy_rms.reset();
    base.healthy_kurt.reset();
    base.healthy_crest.reset();
    base.phase_start_time_s = get_time_s();
    base.start_learning = true;
}

// ************* LEARNING ***************

void Predict::learn(Machine &mach)
{
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;

    double rms = mach.esp32_sample.rms_total();
    double kurt = mach.esp32_sample.kurt_max();
    double crest = mach.esp32_sample.crest_max();

    // add sample only if the machine is running
    // look at the rms_threshold only to check if the machine is running
    if (rms > base.running_rms_threshold)
    {

        base.healthy_rms.add_sample(rms);
        base.healthy_kurt.add_sample(kurt);
        base.healthy_crest.add_sample(crest);
    }

    double learning_time_h = (get_time_s() - base.phase_start_time_s) / 3600.0;

    // min. learning time must pass and the specified number of samples must be taken to end the learning phase
    if (base.healthy_rms.sample_count() >= cfg.min_learning_measurements &&
        base.healthy_kurt.sample_count() >= cfg.min_learning_measurements &&
        base.healthy_crest.sample_count() >= cfg.min_learning_measurements &&
        learning_time_h >= cfg.min_learning_time_h)
    {
        // calculate the mean of the healthy rms, kurt, crest values
        base.healthy_rms_mean = base.healthy_rms.mean();
        base.healthy_kurt_mean = base.healthy_kurt.mean();
        base.healthy_crest_mean = base.healthy_crest.mean();
        base.learning_finished = true;
        mach.state = MachineState::PREDICTING;
    }
}