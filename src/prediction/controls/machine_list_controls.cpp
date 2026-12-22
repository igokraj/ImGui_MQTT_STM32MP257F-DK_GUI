#include "vibration_prediction.h"
#include <string>
#include <cstdio>

// ********** ADD MACHINE **********

// adds machine to the machines vector
void Predict::add_machine()
{
    Machine new_machine; // default settings

    // before adding a new machine, this for loop searches for a free number
    // and if there is one, it gives this number to the new machine

    // for example, let's say we have machines: 1, 2, 3, 5, 6
    // so the new machine will get number 4 instead of 7
    if ((int)machines.size() < max_number_of_machines)
    {
        int id = -1;
        for (int option = 1; option <= max_number_of_machines; option++)
        {
            bool used = false;

            for (const Machine &m : machines)
            {
                if (m.config.machine_ID == std::to_string(option))
                {
                    used = true;
                    break;
                }
            }
            if (!used)
            {
                id = option;
                break;
            }
        }

        new_machine.config.machine_ID = std::to_string(id);

        char topic[32];
        snprintf(topic, sizeof(topic), "machine/ID%d/vib", id);
        new_machine.config.vib_machine_topic = topic;

        snprintf(topic, sizeof(topic), "machine/ID%d/temp", id);
        new_machine.config.temp_machine_topic = topic;

        machines.push_back(new_machine);
    }
    else
    {
        draw_error("You reached maximum number of machines");
    }
}

// ********** REMOVE MACHINE **********

// returns false if the machine can't be removed
// returns true if it was removed successfully
bool Predict::remove_machine(int clicked_machine)
{
    if (machines.size() <= 1)
    {
        draw_error("At least one machine must stay...");
        return false;
    }

    machines.erase(machines.begin() + clicked_machine);

    // selected machine was after the removed one -> it moved one place up

    /* EXAMPLE

    Let's say we have 4 people in the queue
    1. a
    2. b -> to be removed
    3. c
    4. d -> selected

    so...

    d was at the fourth spot and after the removal of b it is at the third spot

    that's why we need to manually change the selected number

    */
    if (selected_machine > clicked_machine)
    {
        selected_machine--;
    }

    // machine was the last one -> select the last one
    if (selected_machine >= (int)machines.size())
    {
        selected_machine = (int)machines.size() - 1;
    }

    return true;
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

    // log
    add_state_log(mach);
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

    // log
    add_state_log(mach);
}
