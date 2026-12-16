#include "mosquitto.h"
#include "imgui.h"
#include "mosquitto_client.h"
#include <string>
#include <iostream>
#include <cstring>
#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <implot.h>
#include "vibration_prediction.h"
#include "colors/colors.h"

// ************* CONSTRUCTOR AND DESTRUCTOR ***************

MQTTClient::MQTTClient()
{
    mosquitto_lib_init();
    // Pass 'this' (address of this MQTTClient object) as user data.
    // libmosquitto stores it and gives it back as 'obj' in every callback.
    mosq = mosquitto_new(nullptr, true, this);
    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_message_callback_set(mosq, on_message);
    mosquitto_disconnect_callback_set(mosq, on_disconnect);
}

MQTTClient::~MQTTClient()
{
    mosquitto_disconnect(mosq);
    mosquitto_destroy(mosq);
    mosquitto_lib_cleanup();
}

// ************* CONNECTION ***************

bool MQTTClient::connect(const char *h, int p)
{
    host = h;
    port = p;
    last_attempt = std::chrono::steady_clock::now();
    return mosquitto_connect(mosq, host.c_str(), port, 60) == MOSQ_ERR_SUCCESS;
}

void MQTTClient::poll()
{
    if (!connected)
    {
        auto now = std::chrono::steady_clock::now();
        if (now - last_attempt > std::chrono::seconds(2))
        {
            last_attempt = now;
            mosquitto_connect(mosq, host.c_str(), port, 60);
        }
    }
    mosquitto_loop(mosq, 0, 1);
}

// ************* PUBLISH MESSAGES ***************

bool MQTTClient::publish(const char *topic, const char *message, int qos, bool retain)
{
    if (!connected)
        return false;

    int rc = mosquitto_publish(mosq, nullptr, topic,
                               (int)strlen(message), message,
                               qos, retain);
    if (rc != MOSQ_ERR_SUCCESS)
    {
        return false;
    }

    // Make a message for the logs
    std::time_t now = std::time(nullptr);
    std::tm *t = std::localtime(&now);
    char time[16];
    std::strftime(time, sizeof(time), "%H:%M:%S", t);

    Message_published m;
    m.time = time;
    m.topic = topic;
    m.payload = message;
    m.retain = retain;
    m.qos = qos;
    history_pub.push_back(m);

    if (history_pub.size() > 50)
    {
        history_pub.pop_front();
    }

    return true;
}

// ************* MQTT CALLBACKS ***************

/* Callback called when the client receives a CONNACK message from the broker. */
void MQTTClient::on_connect(struct mosquitto *mosq, void *obj, int reason_code)
{
    MQTTClient *self = static_cast<MQTTClient *>(obj);
    self->connected = (reason_code == 0);
    if (reason_code == 0)
    {

        // Subscribe to all of the topics in the vector
        for (const auto &t : self->sub_topics)
            mosquitto_subscribe(mosq, nullptr, t.c_str(), self->qos_sub);
    }
}

/* Callback called when the broker is disconnected. */
void MQTTClient::on_disconnect(struct mosquitto *mosq, void *obj, int reason_code)
{
    MQTTClient *self = static_cast<MQTTClient *>(obj);
    self->connected = false;
}

/* Callback called when the client receives a message. */
void MQTTClient::on_message(struct mosquitto *mosq, void *obj, const struct mosquitto_message *msg)
{

    MQTTClient *self = static_cast<MQTTClient *>(obj);
    self->last_topic = msg->topic;
    self->last_message.assign((const char *)msg->payload, msg->payloadlen);

    // Notification for the status diode
    self->msg_delivered = true;
    self->last_msg_time = std::chrono::steady_clock::now();

    // Make a message for the logs
    std::time_t now = std::time(nullptr);
    std::tm *t = std::localtime(&now);
    char time[16];
    std::strftime(time, sizeof(time), "%H:%M:%S", t);

    Message_received m;
    m.time = time;
    m.topic = msg->topic;
    m.payload = std::string((const char *)msg->payload, msg->payloadlen);
    m.qos = msg->qos;
    self->history_rec.push_back(m);

    if (self->history_rec.size() > 50)
    {
        self->history_rec.pop_front();
    }

    // push data for the prediction table and temperature display
    if (self->pred_)
    {
        self->pred_->pass_payload(m.topic, m.payload);
    }
}

// ************* MQTT MANAGE WINDOW ***************

void MQTTClient::draw()
{
    ImGui::SeparatorText("Status");

    if (connected)
    {
        ImGui::TextColored(ImVec4_green, "Connected");
        ImGui::Text("Connected to %s:%d", host.c_str(), port);
    }
    else
    {
        ImGui::TextColored(ImVec4_red, "Disconnected");
        ImGui::Text("Trying to connect to %s:%d...", host.c_str(), port);
    }

    // ********************************************************

    ImGui::Spacing();
    ImGui::SeparatorText("Subscription");

    // list of machine topics
    if (ImGui::BeginCombo("Available topics##sub", sub_input))
    {
        if (pred_ != nullptr)
        {
            const std::vector<Machine> &machines = pred_->get_machines();

            for (const Machine &mach : machines)
            {
                // two topics per machine
                const std::string *topics[2] =
                    {
                        &mach.config.vib_machine_topic,
                        &mach.config.temp_machine_topic};

                for (const std::string *topic : topics)
                {
                    bool selected = (*topic == sub_input);
                    if (ImGui::Selectable(topic->c_str(), selected))
                    {
                        // copy the chosen topic to the input field below
                        snprintf(sub_input, sizeof(sub_input), "%s", topic->c_str());
                    }
                }
            }
        }
        ImGui::EndCombo();
    }

    ImGui::Text("You can also type your topic below");
    ImGui::InputText("Topic##sub", sub_input, sizeof(sub_input));

    // Change QoS immediately after user sets it
    bool qos_changed = false;
    if (ImGui::RadioButton("QoS 0##sub", &qos_sub, 0))
    {
        qos_changed = true;
    }
    ImGui::SetItemTooltip("Max QoS the broker uses to deliver messages to you.\nReal QoS = lower of sender's and yours.");
    ImGui::SameLine();
    if (ImGui::RadioButton("QoS 1##sub", &qos_sub, 1))
    {
        qos_changed = true;
    }
    ImGui::SetItemTooltip("Max QoS the broker uses to deliver messages to you.\nReal QoS = lower of sender's and yours.");
    ImGui::SameLine();
    if (ImGui::RadioButton("QoS 2##sub", &qos_sub, 2))
    {
        qos_changed = true;
    }
    ImGui::SetItemTooltip("Max QoS the broker uses to deliver messages to you.\nReal QoS = lower of sender's and yours.");

    if (qos_changed && connected)
    {
        for (const auto &t : sub_topics)
            mosquitto_subscribe(mosq, nullptr, t.c_str(), qos_sub);
    }

    if (ImGui::Button("Subscribe"))
    {
        if (sub_input[0] == '\0')
            sub_status = "Subscription topic is empty";
        // "!= end" means that the element is already on the list
        else if (std::find(sub_topics.begin(), sub_topics.end(), sub_input) != sub_topics.end())
        {
            sub_status = "Already subscribed!";
        }
        else if (mosquitto_subscribe(mosq, nullptr, sub_input, qos_sub) == MOSQ_ERR_SUCCESS)
        {
            sub_topics.push_back(sub_input);
            sub_input[0] = '\0';
            sub_status = "Topic subscribed!";
        }
        else
        {
            sub_status = "Subscribe failed";
        }
    }
    if (!sub_status.empty())
    {
        ImGui::SameLine();
        ImGui::TextUnformatted(sub_status.c_str());
    }

    // ********************************************************

    ImGui::Spacing();
    ImGui::SeparatorText("Received messages");

    ImGui::Text("Status");

    // Draw a status diode which blinks once a message is delivered
    ImVec2 min = ImGui::GetItemRectMin();
    ImVec2 max = ImGui::GetItemRectMax();
    float radius = ImGui::GetTextLineHeight() * 0.5;
    float padding = ImGui::GetStyle().ItemSpacing.x;
    ImVec2 center = ImVec2(max.x + padding + radius, (min.y + max.y) * 0.5f);

    if (connected)
    {
        ImGui::GetWindowDrawList()->AddCircle(center, radius, ImU32_green);
        if (msg_delivered)
        {
            // Light the diode for 100 ms for every message delivered
            auto now = std::chrono::steady_clock::now();
            ImGui::GetWindowDrawList()->AddCircleFilled(center, radius, ImU32_green);
            if (now - last_msg_time >= std::chrono::milliseconds(100))
            {
                msg_delivered = false;
            }
        }
    }
    else
    {
        ImGui::GetWindowDrawList()->AddCircle(center, radius, ImU32_red);
    }

    ImGui::Text("Topic: %s", last_topic.c_str());
    ImGui::Text("Message: %s", last_message.c_str());

    // ********************************************************

    ImGui::Spacing();
    ImGui::SeparatorText("Publish");

    ImGui::InputText("Topic##pub", pub_topic, sizeof(pub_topic));
    ImGui::InputText("Message##pub", pub_message, sizeof(pub_message));

    int length_left = (int)(sizeof(pub_message) - 1 - strlen(pub_message));
    if (length_left > 0)
        ImGui::Text("Characters left: %d", length_left);
    else
        ImGui::Text("Message is too long!");

    ImGui::RadioButton("QoS 0##pub", &qos_pub, 0);
    ImGui::SetItemTooltip("0 = at most once");
    ImGui::SameLine();
    ImGui::RadioButton("QoS 1##pub", &qos_pub, 1);
    ImGui::SetItemTooltip("1 = at least once");
    ImGui::SameLine();
    ImGui::RadioButton("QoS 2##pub", &qos_pub, 2);
    ImGui::SetItemTooltip("2 = exactly once");

    // Choose to retain the message on the topic or not
    ImGui::SameLine();
    ImGui::Checkbox("Retain", &retain);
    ImGui::SetItemTooltip("Broker keeps the last message and sends it to new subscribers");

    if (ImGui::Button("Send"))
    {
        if (pub_message[0] == '\0' && pub_topic[0] == '\0')
            pub_status = "Message and Topic are empty";
        else if (pub_message[0] == '\0')
            pub_status = "Message is empty";
        else if (pub_topic[0] == '\0')
            pub_status = "Topic is empty";
        else if (publish(pub_topic, pub_message, qos_pub, retain))
        {
            // publish() adds the message to the logs
            pub_status = "Sent";
        }
        else
            pub_status = "Send failed";
    }

    if (!pub_status.empty())
    {
        ImGui::SameLine();
        ImGui::TextUnformatted(pub_status.c_str());
    }
}

// ************* SUBSCRIBED TOPICS WINDOW ***************

void MQTTClient::draw_subscriptions()
{
    for (size_t i = 0; i < sub_topics.size(); i++)
    {

        ImGui::PushID((int)i);
        bool unsubscribe = ImGui::Button("X");
        ImGui::SetItemTooltip("Unsubscribe");
        if (unsubscribe)
        {
            mosquitto_unsubscribe(mosq, nullptr, sub_topics[i].c_str());
            sub_topics.erase(sub_topics.begin() + i);
            ImGui::PopID();
            break;
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(sub_topics[i].c_str());
        ImGui::PopID();
    }
}

// ************* DEEP SLEEP INTERVAL WINDOW ***************

void MQTTClient::draw_deepsleep_interval()
{
    ImGui::SeparatorText("QoS and retain");

    // Remember the settings from before this frame to detect a change
    int previous_qos = qos_interval;
    bool previous_retain = interval_retain;
    int previous_interval = sleep_interval;

    ImGui::RadioButton("QoS 0##time", &qos_interval, 0);
    ImGui::SetItemTooltip("0 = at most once");
    ImGui::SameLine();
    ImGui::RadioButton("QoS 1##time", &qos_interval, 1);
    ImGui::SetItemTooltip("1 = at least once");
    ImGui::SameLine();
    ImGui::RadioButton("QoS 2##time", &qos_interval, 2);
    ImGui::SetItemTooltip("2 = exactly once");

    // Choose to retain the message on the topic or not
    ImGui::SameLine();
    ImGui::Checkbox("Retain", &interval_retain);
    ImGui::SetItemTooltip("Broker keeps the last message and sends it to new subscribers");

    ImGui::Spacing();
    ImGui::SeparatorText("Deep sleep interval");

    // Device which gets the interval
    const char *topics_time_pub[] = {"", "time/temperature", "time/vib"};
    int previous_topic = topic_pub_time_current;
    ImGui::Combo("Topic##time", &topic_pub_time_current, topics_time_pub, IM_COUNTOF(topics_time_pub));

    int intervals[] = {60, 300, 600, 900, 1800, 3600};
    for (int i = 0; i < IM_ARRAYSIZE(intervals); i++)
    {
        char label[16];
        snprintf(label, sizeof(label), "%d min", intervals[i] / 60);
        // Skip first "SameLine()"
        if (i > 0)
            ImGui::SameLine();
        ImGui::RadioButton(label, &sleep_interval, intervals[i]);
        ImGui::SetItemTooltip("ESP32 sleeps this long between measurements");
    }

    // Send again if the user changed the topic, interval, QoS or retain
    // (nothing is sent while the empty topic is selected)
    if (topic_pub_time_current != 0 &&
        (topic_pub_time_current != previous_topic ||
         sleep_interval != previous_interval ||
         qos_interval != previous_qos ||
         interval_retain != previous_retain))
    {
        char json[64];
        snprintf(json, sizeof(json), "{\"interval\": %d}", sleep_interval);
        publish(topics_time_pub[topic_pub_time_current], json, qos_interval, interval_retain);
    }
}
