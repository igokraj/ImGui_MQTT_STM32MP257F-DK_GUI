#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"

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

