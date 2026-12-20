#pragma once
#include "SmartThingsEvents.h"
#include <WString.h>
#include <NetworkClientSecure.h>
#include <atomic>

namespace SA::SmartThings::Internal
{
  class SmartThingsStream
  {
  public:
    using TokenProvider = std::function<String(NetworkClientSecure&)>;

    explicit SmartThingsStream(TokenProvider provider)
      : m_router([this]()
        {
          m_deviceIDsChanged = true;
        })
      , m_tokenProvider(std::move(provider))
    {
    }

    ~SmartThingsStream();

    EventRouter& GetRouter()
    {
      return m_router;
    }

    void ProcessEvents();

  private:
    enum class WorkerState : uint8_t
    {
      NotStarted,
      Running,
      Stopping,
      Stopped
    };

    void Run();
    EventRouter m_router;
    TokenProvider m_tokenProvider;
    std::atomic<WorkerState> m_workerState{WorkerState::NotStarted};
    std::atomic<bool> m_deviceIDsChanged{true};
  };
} // namespace SA::SmartThings::Internal
