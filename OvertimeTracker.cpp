#include "OvertimeTracker.h"
#include "Config.h"
#include "Utils.h"

namespace SA
{
  OvertimeTracker::OvertimeTracker(RequestsServer& server)
  {
    const auto onRequest = [this](const char* payload)
    {
      const auto remainingTime = Utils::ParseValue<int>(payload);
      if (!remainingTime)
      {
        Serial.printf("[%hs] Failed to parse the request.\n", __FUNCTION__);
        return;
      }

      UpdateFrame(*remainingTime);
    };

    const auto onSwitchChanged = [this, &server, onRequest](bool active)
    {
      if (active == m_serverRequestHandle.IsValid())
      {
        return;
      }

      if (active)
      {
        m_serverRequestHandle = server.RegisterListener("OvertimeTracker", onRequest);
      }
      else
      {
        m_serverRequestHandle = {};
        if (m_frameRequestHandle)
        {
          LaMetricManager::Get().RemoveFrame(*m_frameRequestHandle);
          m_frameRequestHandle.reset();
        }
      }
    };

    m_listener = SmartThingsManager::Get().RegisterValueChanged<bool>(Config::c_overtimeActivatorDevice, "switch/switch/value", onSwitchChanged, true);
    ASSERT(m_listener.IsValid());
  }

  void OvertimeTracker::UpdateFrame(int remainingTime)
  {
    LaMetricManager::Frame frame;
    if (remainingTime > 0)
    {
      const int remainingHours = remainingTime / 3600;
      const int remainingMinutes = remainingTime / 60 % 60;
      const int maxTime = 8 * 60 * 60;
      char textBuffer[64];
      snprintf(textBuffer, sizeof(textBuffer), "%dh %dm", remainingHours, remainingMinutes);
      frame.m_text = textBuffer;
      frame.m_icon = 51055;
      frame.m_goalData = {.m_start = 0, .m_current = maxTime - remainingTime, .m_end = maxTime};
    }
    else
    {
      frame.m_text = "OVER";
      frame.m_icon = 681;
    }

    if (m_frameRequestHandle)
    {
      LaMetricManager::Get().UpdateFrame(*m_frameRequestHandle, std::move(frame));
    }
    else
    {
      m_frameRequestHandle = LaMetricManager::Get().AddFrame(std::move(frame));
    }
  }
}
