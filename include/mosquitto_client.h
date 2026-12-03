#pragma once
#include <string>
#include <mosquitto.h>
#include <chrono>
#include <deque>
#include <vector>

struct Message_received
{
    std::string time;
    std::string topic;
    std::string payload;
    int qos;
};

struct Message_published
{
    std::string time;
    std::string topic;
    std::string payload;
    bool retain;
    int qos;
};

struct PlotData
{
    std::vector<double> values;
    std::vector<double> times;
};

class Predict;

class MQTTClient
{

public:
    MQTTClient();
    ~MQTTClient();

    void set_predict(Predict *p) { p_ = p; }

    bool publish(const char *topic, const char *message, int qos = 0, bool retain = false);
    bool connect(const char *host, int port);
    void poll();
    void draw();
    void draw_history_received();
    void draw_history_published();
    void draw_subscriptions();
    void draw_deepsleep_intevral();
    void draw_plot(const char *topic, const char *unit, PlotData &data);
    void draw_temp() 
    { 
        draw_plot("home/temperature", "C", temp_data); 
    }
    // void draw_press() 
    // { 
    //     draw_plot("home/preassure", "hPa", press_data); 
    // }
    // void draw_hum()
    // {
    //     draw_plot("home/humidity", "%", hum_data);
    // }
    void add_val(PlotData &data, const std::string &payload);

private:

    // Connection
    struct mosquitto *mosq = nullptr;
    std::string host = "localhost";
    int port = 1883;
    bool connected = false;
    std::chrono::steady_clock::time_point last_attempt; // last reconnect attempt

    // Prediction module (receives MQTT messages)
    Predict *p_ = nullptr;

    // Last received message
    std::string last_topic;
    std::string last_message;

    // Status diode
    bool msg_delivered = false;
    std::chrono::steady_clock::time_point last_msg_time;
    std::chrono::steady_clock::time_point blink_ms;

    // Subscribe
    char sub_input[128] = "";
    int topic_current = 0; // selected topic in the list
    int qos_sub = 0;
    std::vector<std::string> sub_topics;
    std::string sub_status;

    // Publish
    char pub_topic[128] = "";
    char pub_message[256] = "";
    // int topic_pub_current = 0; // selected topic in the list
    int qos_pub = 0;
    bool retain = false;
    std::string pub_status;

    // Deep Sleep Interval
    int topic_pub_time_current = 0; // selected topic in the list
    int sleep_interval = 60;
    int qos_interval = 0;
    bool interval_retain = false;
    std::string time_status;

    // Logs
    std::deque<Message_received> history_rec;
    std::deque<Message_published> history_pub;

    // Plots
    PlotData temp_data;
    // PlotData press_data;
    // PlotData hum_data;

    // Callbacks
    static void on_disconnect(struct mosquitto *mosq, void *obj, int reason_code);
    static void on_connect(struct mosquitto *mosq, void *obj, int reason_code);
    static void on_message(struct mosquitto *mosq, void *obj, const struct mosquitto_message *msg);
};