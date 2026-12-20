#pragma once
#include "UpdateManager.h"
#include <optional>

class NetworkClientSecure;

namespace SA
{
  class TVModeDetector : public IUpdatable
  {
    public:
      TVModeDetector()
        : IUpdatable(Bucket::Update)
      {
      }

      virtual void Update() override;
      virtual float GetInterval() const override
      {
        return 10.0f;
      }

      virtual const char* GetName() const override
      {
        return "TVModeDetector";
      }
    private:
      std::optional<bool> m_isEnabled;
  };
}