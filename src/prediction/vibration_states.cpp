#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"

void Predict::process_sample(Machine &mach)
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
        break;

    default:
        break;
    }
}

