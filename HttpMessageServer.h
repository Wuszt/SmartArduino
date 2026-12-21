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
  class HttpMessageServer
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
      friend class HttpMessageServer;
      explicit ListenerHandle(std::shared_ptr<Listener> listener)
        : m_listener(std::move(listener))
      {
      }

      std::shared_ptr<Listener> m_listener;
    };

    HttpMessageServer();
    ~HttpMessageServer();
    [[nodiscard]] ListenerHandle RegisterListener(String name, std::function<void(const char*)> callback);
    bool UnregisterListener(ListenerHandle& handle);

  private:
    struct Listener
    {
      HttpMessageServer& m_server;
      String m_name;
      std::function<void(const char*)> m_callback;
    };

    struct PendingMessage
    {
      String m_payload;
      std::vector<std::weak_ptr<Listener>> m_listeners;
    };

    bool QueueMessage(const char* body);
    void DispatchMessages();

    Mutex m_mutex;
    std::vector<std::shared_ptr<Listener>> m_listeners;
    std::vector<PendingMessage> m_pending;
    CallbackUpdatable m_dispatch;
    std::unique_ptr<AsyncWebServer> m_server;
  };
}
