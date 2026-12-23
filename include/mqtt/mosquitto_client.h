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

class Predict;

class MQTTClient
{

public:
    MQTTClient();
    ~MQTTClient();

    // ---------- getters / setters ----------

    void set_predict(Predict *p) { pred_ = p; }

    // getter for the Predict class (to access the subscribed topics)
    const std::vector<std::string> &get_sub_topics() const
    {
        return sub_topics;
    }

    // setter (sets sub_topics in the MQTT class from the loaded data)
    // it is needed because load_program_data() is in the Predict class
    void set_subscribed_topics(std::vector<std::string> &loaded_topics)
    {
        sub_topics = loaded_topics;

        if (connected)
        {
            for (const std::string &t : sub_topics)
            {
                mosquitto_subscribe(mosq, nullptr, t.c_str(), qos_sub);
            }
        }
    }

    // ---------- mosquitto_client.cpp: connection ----------

    bool connect(const char *host, int port);
    void poll();
    bool publish(const char *topic, const char *message, int qos = 0, bool retain = false);

    // ---------- mosquitto_client.cpp: windows ----------

    void draw();
    void draw_subscriptions();
    void draw_deepsleep_interval();

    // ---------- mosquitto_logs.cpp: windows ----------

    void draw_history_received();
    void draw_history_published();

private:
    // Connection
    struct mosquitto *mosq = nullptr;
    std::string host = "localhost";
    int port = 1883;
    bool connected = false;
    std::chrono::steady_clock::time_point last_attempt; // last reconnect attempt

    // Callbacks
    static void on_disconnect(struct mosquitto *mosq, void *obj, int reason_code);
    static void on_connect(struct mosquitto *mosq, void *obj, int reason_code);
    static void on_message(struct mosquitto *mosq, void *obj, const struct mosquitto_message *msg);

    // Prediction module (receives MQTT messages)
    Predict *pred_ = nullptr;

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
};
