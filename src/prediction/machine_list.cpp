#include "vibration_prediction.h"
#include <string>
#include <cstdio>

// ********** ADD MACHINE **********

// adds machine to the machines vector
void Predict::add_machine()
{
    Machine new_machine; // default settings

    // before adding new machine this for loop searches if theres is a
    // blank spot and if so it gives this blank spot number to the new machine

    // for example lets we have machines: 1, 2, 3, 5, 6
    // so another machines will be assigned number 4 instead of 7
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
