#include "vibration_prediction.h"

// ************* PROCESS VIBRATION SAMPLE (STATE MACHINE) ***************

void Predict::process_vib_sample(Machine &mach)
{

    // remember the old state of the machine
    MachineState old_state = mach.state;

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

    // check if the machine state has changed 
    // if so, add this info to the file with logs
    if (mach.state != old_state)
    {
        add_state_log(mach);
    }
}


