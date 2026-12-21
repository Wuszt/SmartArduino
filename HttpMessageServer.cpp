#include "HttpMessageServer.h"
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace SA
{
  HttpMessageServer::ListenerHandle& HttpMessageServer::ListenerHandle::operator=(ListenerHandle&& other)
  {
    if (this != &other)
    {
      ListenerHandle previous(std::move(*this));
      m_listener = std::move(other.m_listener);
    }

    return *this;
  }

  HttpMessageServer::ListenerHandle::~ListenerHandle()
  {
    if (IsValid())
    {
      VERIFY(m_listener->m_server.UnregisterListener(*this));
    }
  }

  HttpMessageServer::HttpMessageServer()
    : m_dispatch(IUpdatable::Bucket::Update, [this]()
      {
        DispatchMessages();
      })
    , m_server(std::make_unique<AsyncWebServer>(80))
  {
    m_dispatch.SetUpdatesEnabled(false);
    constexpr size_t c_maxBodyBytes = 1024;
    const auto onBody = [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total)
    {
      if (total > c_maxBodyBytes)
      {
        return;
      }

      if (index == 0)
      {
        // AsyncWebServer frees this buffer when the request ends, including on disconnect.
        request->_tempObject = malloc(total + 1);
      }

      if (auto* buffer = static_cast<char*>(request->_tempObject))
      {
        memcpy(buffer + index, data, len);
        buffer[index + len] = '\0';
      }
    };

    const auto onRequest = [this](AsyncWebServerRequest* request)
    {
      if (request->contentLength() > c_maxBodyBytes)
      {
        request->send(413);
        return;
      }

      if (!request->_tempObject || !QueueMessage(static_cast<const char*>(request->_tempObject)))
      {
        request->send(503);
        return;
      }

      request->send(200, "text/plain", "OK");
    };

    m_server->on("/api", HTTP_POST, onRequest, nullptr, onBody);
    m_server->begin();
  }

  HttpMessageServer::~HttpMessageServer()
  {
    m_server->end();
    ASSERT(m_listeners.empty());
  }

  HttpMessageServer::ListenerHandle HttpMessageServer::RegisterListener(String name, std::function<void(const char*)> callback)
  {
    ASSERT(callback);
    auto listener = std::make_shared<Listener>(*this, std::move(name), std::move(callback));
    {
      SCOPE_LOCK(m_mutex);
      m_listeners.push_back(listener);
    }

    m_dispatch.SetUpdatesEnabled(true);
    return ListenerHandle(std::move(listener));
  }

  bool HttpMessageServer::UnregisterListener(ListenerHandle& handle)
  {
    if (!handle.IsValid() || &handle.m_listener->m_server != this)
    {
      return false;
    }

    {
      SCOPE_LOCK(m_mutex);
      VERIFY(std::erase(m_listeners, handle.m_listener) == 1);
      if (m_listeners.empty())
      {
        m_pending.clear();
        m_dispatch.SetUpdatesEnabled(false);
      }
    }

    handle.m_listener.reset();
    return true;
  }

  bool HttpMessageServer::QueueMessage(const char* body)
  {
    const std::string_view message(body);
    const auto separator = message.find(':');
    if (separator == std::string_view::npos)
    {
      return true;
    }

    const auto name = message.substr(0, separator);
    PendingMessage pending;
    SCOPE_LOCK(m_mutex);
    for (const auto& listener : m_listeners)
    {
      if (name == listener->m_name.c_str())
      {
        pending.m_listeners.push_back(listener);
      }
    }

    if (pending.m_listeners.empty())
    {
      return true;
    }

    constexpr size_t c_maxPendingMessages = 16;
    if (m_pending.size() >= c_maxPendingMessages)
    {
      return false;
    }

    pending.m_payload = body + separator + 1;
    m_pending.push_back(std::move(pending));
    return true;
  }

  void HttpMessageServer::DispatchMessages()
  {
    std::vector<PendingMessage> pending;
    {
      SCOPE_LOCK(m_mutex);
      pending.swap(m_pending);
    }

    for (const auto& message : pending)
    {
      for (const auto& target : message.m_listeners)
      {
        if (const auto listener = target.lock())
        {
          listener->m_callback(message.m_payload.c_str());
        }
      }
    }
  }
}
