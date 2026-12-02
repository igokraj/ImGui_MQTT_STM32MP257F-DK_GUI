#pragma once
#include <cstdint>
#include <string>


enum class MachineState : std::uint8_t {
    IDLE,
    CALIBRATION,
    LEARNING,
    PREDICTING,
};

enum class HealtStatus : std::uint8_t {
    UNKNOWN,
    NORMAL,
    WARNING,
    ALARM,
};

struct machine_config
{
    

};

struct learning_result
{


};

struct monitoring
{



};

struct Machine
{
    machine_config config;
    learning_result result;
    monitoring monitoring;
    MachineState state = MachineState::IDLE;
};



class Predict {

public:
Predict();
~Predict();


private:




// Index of the state chosen in the list (0 = Waiting, 1 = Learning, 2 = Predicting)
int chosen_state = 0;



};


