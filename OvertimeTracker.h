#include "UpdateManager.h"
#include <Arduino.h>
#include <memory>
#include <optional>

namespace SA
{
  namespace SmartThings::Internal
  {
    class RequestsServer;
    class RequestsServerListenerHandle;
  }

  class LaMetricFrameRequestHandle;
  
  class OvertimeTracker : public IUpdatable
  {
  public:
    OvertimeTracker(SmartThings::Internal::RequestsServer& server);
    ~OvertimeTracker();
    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 60.0f + random(0, 10);
    }

    virtual const char* GetName() const override
    {
      return "OvertimeTracker";
    }

  private:
    std::unique_ptr<SmartThings::Internal::RequestsServerListenerHandle> m_serverRequestHandle;
    std::unique_ptr<LaMetricFrameRequestHandle> m_frameRequestHandle;
    SmartThings::Internal::RequestsServer& m_server;
    std::optional<int> m_remainingTime = 0;
  };
}