#pragma once
#include "LaMetricManager.h"
#include "HttpMessageServer.h"
#include "SmartThingsManager.h"
#include <optional>

namespace SA
{
  class OvertimeTracker
  {
  public:
    explicit OvertimeTracker(HttpMessageServer& server);

  private:
    void UpdateFrame(int remainingTime);

    std::optional<LaMetricFrameRequestHandle> m_frameRequestHandle;
    HttpMessageServer::ListenerHandle m_messageListenerHandle;
    SmartThingsManager::ListenerHandle m_listener;
  };
}
