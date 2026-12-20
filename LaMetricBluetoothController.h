#pragma once
#include "UpdateManager.h"
#include <optional>

class NetworkClientSecure;

namespace SA
{
  class LaMetricBluetoothController : public IUpdatable
  {
  public:
    LaMetricBluetoothController()
      : IUpdatable(Bucket::Update)
    {
    }

    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 60.0f;
    }

    virtual const char* GetName() const override
      {
        return "LaMetricBluetoothController";
      }
  
  private:
    std::optional<bool> m_shouldBeEnabled;
  };
}