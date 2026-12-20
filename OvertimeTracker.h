#pragma once
#include "LaMetricManager.h"
#include "RequestsServer.h"
#include "SmartThingsManager.h"
#include <optional>

namespace SA
{
  class OvertimeTracker
  {
  public:
    explicit OvertimeTracker(RequestsServer& server);

  private:
    void UpdateFrame(int remainingTime);

    std::optional<LaMetricFrameRequestHandle> m_frameRequestHandle;
    RequestsServer::ListenerHandle m_serverRequestHandle;
    SmartThingsManager::ListenerHandle m_listener;
  };
}
