#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"


// decide what to do with the sample based on the system state
void Predict::process_sample(Machine &mach)
{

    switch(mach.state)
    {
        case MachineState::CALIBRATION:
            calibrate(mach);
            break;

        case MachineState::LEARNING:
            // learn
            break;

        case MachineState::PREDICTING:
            // predict
            break;

        defualt:
            break;

    }

}






