#pragma once
#include <string>
#include <filesystem>

class Pin
{
public:
    Pin()
    {
        if (!std::filesystem::exists(acess_pin_dir))
        {
            std::filesystem::create_directories(acess_pin_dir);
        }
        else
        {
            // load pin at the start of the app only if file already exist
            load_pin();
        }
    }
    ~Pin() = default;

    // window for setting a new pin
    void draw_set_pin_window();

    // window for logging with the saved pin
    void draw_login_window();

    // change pin and load it into .json file
    bool draw_change_pin();

    // getters
    bool is_set() const
    {
        return pin_set;
    }

    bool is_accepted() const
    {
        return pin_accepted;
    }

private:
    // save the access pin to a .json file
    void save_pin();
    // load the access pin from a .json file
    void load_pin();
    

    // folder next to the program file (/proc/self/exe = link to the running program)
    std::filesystem::path acess_pin_dir =
        std::filesystem::read_symlink("/proc/self/exe").parent_path() / "access_pin_dir";

    bool pin_set = false;
    bool pin_accepted = false;
    std::string acess_pin;

    // set pin window
    char number[11] = "";
    std::string set_pin_msg;

    // log in window
    char user_input_pin[11] = "";
    std::string wrong_pin_msg;

    // change pin window
    char user_old_pin[11] = "";
    std::string old_pin_msg;
    bool old_pin_confirmed = false;
};