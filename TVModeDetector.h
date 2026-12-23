#pragma once
#include "SmartThingsManager.h"
#include "UpdateManager.h"
#include <optional>

namespace SA
{
  class TVModeDetector : public IUpdatable
  {
  public:
    TVModeDetector();

    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 25.0f;
    }

    virtual const char* GetName() const override
    {
      return "TVModeDetector";
    }

  private:
    void UpdateTVMode();

    SmartThingsManager::ListenerHandle m_powerListener;
    SmartThingsManager::ListenerHandle m_channelListener;
    SmartThingsManager::ListenerHandle m_sourceListener;
	std::optional<bool> m_isTVOn;
	uint8_t m_isChannelNameEmpty : 1 = false;
	uint8_t m_isHDMI1 : 1 = false;
	uint8_t m_isEnabled : 1 = false;
  };
}
