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
            // load pin at the start of the app only if the file already exists
            load_pin();

            // check if the app should be blocked
            // because it had been closed during the blocking
            if (std::filesystem::exists(acess_pin_dir / "block.txt"))
            {
                app_should_be_blocked = true;
            }
        }
    }
    ~Pin() = default;

    // window for setting a new pin
    void draw_set_pin_window();

    // window for logging in with the saved pin
    void draw_login_window();

    // change the pin and save it to the .json file
    bool draw_change_pin();

    // draw block popup after too many wrong pins
    void draw_block_popup();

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

    // creates a block .txt file which indicates that the app should
    // still be blocked after reset
    void create_block_file();

    // removes the same block file
    void remove_block_file();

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
    int wrong_tries_counter = 3;
    int app_blocked_min = 3;    // how long the app is blocked after 3 wrong tries
    double block_start_s = 0.0; // time when the block started
    bool app_should_be_blocked = false;


    // change pin window
    char user_old_pin[11] = "";
    std::string old_pin_msg;
    bool old_pin_confirmed = false;
};