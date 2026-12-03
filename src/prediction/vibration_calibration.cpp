#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"
#include <chrono>
#include "math.h"

// get current time in secons
static double get_time_s()
{
    auto duration = std::chrono::duration<double>(
    std::chrono::steady_clock::now().time_since_epoch());
    return duration.count();
}

// function called by user by pressing the button
void Predict::start_calibration(Machine &mach)
{
    mach.baseline.standstill_rms.reset();
    mach.baseline.phase_start_time_s = get_time_s();
    mach.baseline.is_finished = false;
    mach.state = MachineState::CALIBRATION;
}

void Predict::calibrate(Machine &mach)
{
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;

    base.standstill_rms.add_sample(mach.esp32_sample.rms_total());

    if (get_time_s() - base.phase_start_time_s > cfg.noise_calibration_time_s)
    {
        base.running_rms_threshold = base.standstill_rms.mean() * cfg.running_threshold_multiplier;
        base.phase_start_time_s = get_time_s();
        mach.state = MachineState::LEARNING;
    }
}
