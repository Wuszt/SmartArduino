#pragma once
#include "SmartThingsManager.h"

namespace SA
{
  class LaMetricBluetoothController
  {
  public:
    LaMetricBluetoothController();

  private:
    SmartThingsManager::ListenerHandle m_listener;
  };
}
