#include "imgui.h"
#include "mosquitto_client.h"

// ************* RECEIVED LOGS WINDOW ***************

void MQTTClient::draw_history_received()
{

    if (ImGui::Button("Clear##rec"))
    {
        history_rec.clear();
    }
    ImGui::SetItemTooltip("Clears only the list on the screen");
    ImGui::BeginChild("Received messages", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);

    for (const auto &m : history_rec)
    {
        ImGui::Text("[%s] %s : %s, QoS: %d", m.time.c_str(), m.topic.c_str(), m.payload.c_str(), m.qos);
    }

    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
}

// ************* PUBLISHED LOGS WINDOW ***************

void MQTTClient::draw_history_published()
{

    if (ImGui::Button("Clear##pub"))
    {
        history_pub.clear();
    }
    ImGui::SetItemTooltip("Clears only the list on the screen");
    ImGui::BeginChild("Published messages", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);

    for (const auto &m : history_pub)
    {
        ImGui::Text("[%s] %s : %s, Retain: %s, QoS: %d", m.time.c_str(), m.topic.c_str(), m.payload.c_str(), m.retain ? "true" : "false", m.qos);
    }

    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
}