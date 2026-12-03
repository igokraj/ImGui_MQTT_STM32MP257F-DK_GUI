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

    // PLOTS
    if (m.topic == "home/temperature")
        self->add_val(self->temp_data, m.payload);

    if (self->p_)
    {
        self->p_->pass_payload(m.topic, m.payload);
    }
    
    // else if (m.topic == "home/preassure")
    //     self->add_val(self->press_data, m.payload);
    // else if (m.topic == "home/humidity")
    //     self->add_val(self->hum_data, m.payload);
}


void MQTTClient::draw()
{
    ImGui::SeparatorText("Status");

    if (connected)
    {
        ImGui::TextColored(ImVec4(0, 1, 0, 1), "Connected");
        ImGui::Text("Connected to %s:%d", host.c_str(), port);
    }
    else
    {
        ImGui::TextColored(ImVec4(1, 0, 0, 1), "Disconnected");
        ImGui::Text("Trying to connect to %s:%d...", host.c_str(), port);
    }

    // ********************************************************

    ImGui::Spacing();
    ImGui::SeparatorText("Subscription");

    const char *topics_sub[] = {"", "machine/temperature", "machine/vib", "machine/ID01/vib", "machine/ID02/vib", "machine/ID03/vib"};
    if (ImGui::Combo("Available topics##sub", &topic_current, topics_sub, IM_COUNTOF(topics_sub)))
    {
        snprintf(sub_input, sizeof(sub_input), "%s", topics_sub[topic_current]);
    }

    ImGui::Text("You can also type your topic below");
    ImGui::InputText("Topic##sub", sub_input, sizeof(sub_input));

    // Change QoS immediately after user sets it
    bool qos_changed = false;
    if (ImGui::RadioButton("QoS 0##sub", &qos_sub, 0))
    {
        qos_changed = true;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("QoS 1##sub", &qos_sub, 1))
    {
        qos_changed = true;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("QoS 2##sub", &qos_sub, 2))
    {
        qos_changed = true;
    }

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
    float radius = 15.0f;
    float padding = 10.0f;
    ImVec2 center = ImVec2(max.x + padding + radius, (min.y + max.y) * 0.5f);

    if (connected)
    {
        ImGui::GetWindowDrawList()->AddCircle(center, radius, IM_COL32(0, 255, 0, 255)); // green
        if (msg_delivered)
        {
            // Light the diode for 100 ms for every message delivered
            auto now = std::chrono::steady_clock::now();
            ImGui::GetWindowDrawList()->AddCircleFilled(center, radius, IM_COL32(0, 255, 0, 255));
            if (now - last_msg_time >= std::chrono::milliseconds(100))
            {
                msg_delivered = false;
            }
        }
    }
    else
    {
        ImGui::GetWindowDrawList()->AddCircle(center, radius, IM_COL32(255, 0, 0, 255)); // red
    }

    ImGui::Text("Topic: %s", last_topic.c_str());
    ImGui::Text("Message: %s", last_message.c_str());

    // ********************************************************

    ImGui::Spacing();
    ImGui::SeparatorText("Publish");

    // const char *topics_pub[] = {""};
    // if (ImGui::Combo("Available topics##pub", &topic_pub_current, topics_pub, IM_COUNTOF(topics_pub)))
    // {
    //     snprintf(pub_topic, sizeof(pub_topic), "%s", topics_pub[topic_pub_current]);
    // }

    // ImGui::Text("You can also type your topic below");
    ImGui::InputText("Topic##pub", pub_topic, sizeof(pub_topic));
    ImGui::InputText("Message##pub", pub_message, sizeof(pub_message));

    int length_left = (int)(sizeof(pub_message) - 1 - strlen(pub_message));
    if (length_left > 0)
        ImGui::Text("Characters left: %d", length_left);
    else
        ImGui::Text("Message is too long!");

    ImGui::RadioButton("QoS 0##pub", &qos_pub, 0);
    ImGui::SameLine();
    ImGui::RadioButton("QoS 1##pub", &qos_pub, 1);
    ImGui::SameLine();
    ImGui::RadioButton("QoS 2##pub", &qos_pub, 2);

    // Choose to retain the message on the topic or not
    ImGui::SameLine();
    ImGui::Checkbox("Retain", &retain);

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

// LOG WINDOW RECEIVED
void MQTTClient::draw_history_received()
{

    if (ImGui::Button("Clear##rec"))
    {
        history_rec.clear();
    }
    ImGui::BeginChild("Received messages", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);

    for (const auto &m : history_rec)
    {
        ImGui::Text("[%s] %s : %s, QoS: %d", m.time.c_str(), m.topic.c_str(), m.payload.c_str(), m.qos);
    }

    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
}

// LOG WINDOW PUBLISHED
void MQTTClient::draw_history_published()
{

    if (ImGui::Button("Clear##pub"))
    {
        history_pub.clear();
    }
    ImGui::BeginChild("Published messages", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);

    for (const auto &m : history_pub)
    {
        ImGui::Text("[%s] %s : %s, Retain: %s, QoS: %d", m.time.c_str(), m.topic.c_str(), m.payload.c_str(), m.retain ? "true" : "false", m.qos);
    }

    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
}

// WINDOW WITH THE SUBSCRIBED TOPICS
void MQTTClient::draw_subscriptions()
{
    for (size_t i = 0; i < sub_topics.size(); i++)
    {

        ImGui::PushID((int)i);
        if (ImGui::Button("X"))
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

// General function for plots
void MQTTClient::draw_plot(const char *topic, const char *unit, PlotData &data)
{
    if (data.values.empty())
    {
        ImGui::Text("Waiting for data on %s...", topic);
        return;
    }

    ImGui::Text("Current: %.2f %s", data.values.back(), unit);

    if (ImPlot::BeginPlot(topic, ImVec2(-1, -1), ImPlotFlags_NoLegend))
    {
        ImPlot::SetupAxes("Time", unit, ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Time);
        ImPlot::PlotLine(topic, data.times.data(), data.values.data(), (int)data.values.size());
        ImPlot::EndPlot();
    }
}

// General function for the collection of data
void MQTTClient::add_val(PlotData &data, const std::string &payload)
{
    char *end;
    double value = std::strtod(payload.c_str(), &end);
    // If 'end' didn't move or there is text after the number -> not a number
    if (end == payload.c_str() || *end != '\0')
    {
        return;
    }

    data.values.push_back(value);
    data.times.push_back((double)std::time(nullptr));

    // Keep only the last 100 values
    if (data.values.size() > 100)
    {
        data.values.erase(data.values.begin());
        data.times.erase(data.times.begin());
    }
}

void MQTTClient::draw_deepsleep_intevral()
{
    ImGui::SeparatorText("QoS and retain");

    // Remember the settings from before this frame to detect a change
    int previous_qos = qos_interval;
    bool previous_retain = interval_retain;
    int previous_interval = sleep_interval;

    ImGui::RadioButton("QoS 0##time", &qos_interval, 0);
    ImGui::SameLine();
    ImGui::RadioButton("QoS 1##time", &qos_interval, 1);
    ImGui::SameLine();
    ImGui::RadioButton("QoS 2##time", &qos_interval, 2);

    // Choose to retain the message on the topic or not
    ImGui::SameLine();
    ImGui::Checkbox("Retain", &interval_retain);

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
