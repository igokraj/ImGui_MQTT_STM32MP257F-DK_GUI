#include "vibration_prediction.h"
#include "nlohmann/json.hpp"
#include <string>

// ************* BREAK JSON FROM ESP32 ***************

void Predict::break_json(const std::string &msg, Machine &mach)
{
    // Shorter name for the last sample of this machine
    Sample_received &sample = mach.esp32_sample;

    // Text -> JSON (false = no exception if the text is not a valid JSON)
    nlohmann::ordered_json j = nlohmann::ordered_json::parse(msg, nullptr, false);

    if (j.is_discarded())
    {
        return;
    }

    // Names of the fields in the JSON for the X, Y, Z axes (must be the same as in the ESP32 code)
    const char *rms[3] = {"rms_x", "rms_y", "rms_z"};
    const char *crest[3] = {"crest_x", "crest_y", "crest_z"};
    const char *kurt[3] = {"kurt_x", "kurt_y", "kurt_z"};

    // break vibration data
    for (int axis = 0; axis < 3; axis++)
    {
        if (j.contains(rms[axis]) && j[rms[axis]].is_number())
        {
            sample.rms[axis] = j[rms[axis]].get<double>();
        }

        if (j.contains(crest[axis]) && j[crest[axis]].is_number())
        {
            sample.crest[axis] = j[crest[axis]].get<double>();
        }

        if (j.contains(kurt[axis]) && j[kurt[axis]].is_number())
        {
            sample.kurt[axis] = j[kurt[axis]].get<double>();
        }
    }

    // break current data
    if (j.contains("curr") && j["curr"].is_number())
    {
        sample.current = j["curr"].get<double>();
    }

    // break temp data
    if (j.contains("temp") && j["temp"].is_number())
    {
        sample.temp = j["temp"].get<double>();
    }
}

// ************* PASS MQTT MESSAGE TO THE MACHINE ***************

void Predict::pass_payload(const std::string &topic, const std::string &payload)
{
    for (int i = 0; i < (int)machines.size(); i++)
    {
        // message is for this machine -> process it
        if (topic == machines[i].config.machine_topic)
        {
            break_json(payload, machines[i]);

            // perform an action based on the state of the system
            process_vib_sample(machines[i]);

            // pass current data
            add_current(machines[i]);

            // pass temp data
            add_temperature(machines[i]);

            return;
        }
    }
}
