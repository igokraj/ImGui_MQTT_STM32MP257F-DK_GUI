#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"

// ************* START CALIBRATION ***************

// called when the user presses the button
void Predict::start_calibration(Machine &mach)
{
    mach.baseline.standstill_rms.reset();

    mach.baseline.phase_start_time_s = get_time_s();
    mach.baseline.calibrating_finished = false;
    mach.baseline.learning_finished = false;
    mach.baseline.start_learning = false;
    mach.state = MachineState::CALIBRATION;

    // log
    add_state_log(mach);
}

// ************* CALIBRATION ***************

void Predict::calibrate(Machine &mach)
{
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;

    base.standstill_rms.add_sample(mach.esp32_sample.rms_total());

    if (base.standstill_rms.sample_count() >= cfg.min_noise_calibration_samples)
    {
        // look at the rms_threshold only to check if the machine is running
        base.running_rms_threshold = base.standstill_rms.mean() * cfg.running_threshold_multiplier;

        base.phase_start_time_s = get_time_s();
        mach.baseline.calibrating_finished = true;
        mach.state = MachineState::LEARNING;
    }
}
