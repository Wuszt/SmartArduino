#pragma once
#include "UpdateManager.h"
#include <Locks.h>
#include <WString.h>
#include <functional>
#include <memory>
#include <vector>

class AsyncWebServer;

namespace SA
{
  class RequestsServer
  {
    struct Listener;

  public:
    class ListenerHandle
    {
    public:
      ListenerHandle() = default;
      ListenerHandle(const ListenerHandle&) = delete;
      ListenerHandle& operator=(const ListenerHandle&) = delete;
      ListenerHandle(ListenerHandle&& other) = default;
      ListenerHandle& operator=(ListenerHandle&& other);
      ~ListenerHandle();

      bool IsValid() const
      {
        return m_listener != nullptr;
      }

    private:
      friend class RequestsServer;
      explicit ListenerHandle(std::shared_ptr<Listener> listener)
        : m_listener(std::move(listener))
      {
      }

      std::shared_ptr<Listener> m_listener;
    };

    RequestsServer();
    ~RequestsServer();
    [[nodiscard]] ListenerHandle RegisterListener(String name, std::function<void(const char*)> callback);
    bool UnregisterListener(ListenerHandle& handle);

  private:
    struct Listener
    {
      RequestsServer& m_server;
      String m_name;
      std::function<void(const char*)> m_callback;
    };

    struct PendingRequest
    {
      String m_payload;
      std::vector<std::weak_ptr<Listener>> m_listeners;
    };

    bool QueueRequest(const char* body);
    void DispatchRequests();

    Mutex m_mutex;
    std::vector<std::shared_ptr<Listener>> m_listeners;
    std::vector<PendingRequest> m_pending;
    CallbackUpdatable m_dispatch;
    std::unique_ptr<AsyncWebServer> m_server;
  };
}
