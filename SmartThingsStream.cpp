#include "SmartThingsStream.h"
#include "Config.h"
#include "StringDict.h"
#include "Asserts.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <cstdio>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace SA::SmartThings::Internal
{
  namespace
  {
    constexpr const char* c_userAgent = "SmartArduino";
    constexpr unsigned long c_retryInterval = 5000;
    constexpr int c_localError = -1;

    enum class StreamState
    {
      Disconnected,
      Connected,
      ReconnectRequested,
      Suspended
    };

    bool Due(unsigned long now, unsigned long deadline)
    {
      return static_cast<int32_t>(now - deadline) >= 0;
    }

    std::optional<DeviceEvent> ReadDeviceEvent(const char* data)
    {
      const StringDict dict(data, "/root/deviceEvent/");
      const auto changed = dict.GetValue<bool>("stateChange");
      ASSERT(changed);
      if (!*changed)
      {
        return {};
      }

      const auto deviceID = dict.GetValue<const char*>("deviceId");
      ASSERT(deviceID);
      const auto component = dict.GetValue<const char*>("componentId");
      ASSERT(component);
      const auto capability = dict.GetValue<const char*>("capability");
      ASSERT(capability);
      const auto attribute = dict.GetValue<const char*>("attribute");
      ASSERT(attribute);

      const auto value = dict.GetValue<const char*>("value");
      if (!value || strcmp(*value, "null") == 0)
      {
        return {};
      }

      char keyBuffer[c_maxEventBytes + 1];
      snprintf(keyBuffer, sizeof(keyBuffer), "%s/%s/value", *capability, *attribute);
      return DeviceEvent{{*deviceID, *component, keyBuffer}, *value};
    }
  }

  SmartThingsStream::~SmartThingsStream()
  {
    WorkerState expected = WorkerState::Running;
    if (m_workerState.compare_exchange_strong(expected, WorkerState::Stopping))
    {
      while (m_workerState.load() != WorkerState::Stopped)
      {
        vTaskDelay(pdMS_TO_TICKS(20));
      }
    }
  }

  void SmartThingsStream::ProcessEvents()
  {
    const auto runWorker = [](void* context)
    {
      auto& self = *static_cast<SmartThingsStream*>(context);
      self.Run();
      self.m_workerState = WorkerState::Stopped;
      vTaskDelete(nullptr);
    };

    if (m_workerState.load() == WorkerState::NotStarted && m_router.HasListeners())
    {
      m_workerState = WorkerState::Running;
      VERIFY(xTaskCreate(runWorker, "SmartThingsSSE", 12288, this, 1, nullptr) == pdPASS);
    }

    m_router.Dispatch();
  }

  void SmartThingsStream::Run()
  {
    NetworkClientSecure controlClient;
    NetworkClientSecure streamClient;
    controlClient.setCACert(Config::c_smartThingsRootCA);
    streamClient.setCACert(Config::c_smartThingsRootCA);
    controlClient.setHandshakeTimeout(5);
    streamClient.setHandshakeTimeout(5);
    HTTPClient stream;
    std::optional<SseBodyDecoder> decoder;
    std::vector<String> desired;
    std::vector<String> active;
    String token;
    String subscriptionID;
    StreamState state = StreamState::Disconnected;
    unsigned long nextAttempt = millis();
    unsigned activationDenials = 0;

    const auto suspend = [&](int httpCode)
    {
      stream.end();
      state = StreamState::Suspended;
      Serial.printf("[SmartThings SSE] Suspended (HTTP %d). Check paid plan, sse/device-read scopes and credentials; correct and reboot.\n", httpCode);
    };

    const auto retry = [&]
    {
      stream.end();
      state = StreamState::Disconnected;
      nextAttempt = millis() + c_retryInterval;
    };

    const auto request = [&](const char* method, const char* path, const String& body, String* response)
    {
      token = m_tokenProvider(controlClient);
      if (token.isEmpty())
      {
        return c_localError;
      }

      HTTPClient https;
      https.setUserAgent(c_userAgent);
      https.setReuse(false);
      {
        char urlBuffer[256];
        snprintf(urlBuffer, sizeof(urlBuffer), "%s%s", Config::c_smartThingsURL, path);
        if (!https.begin(controlClient, urlBuffer))
        {
          return c_localError;
        }
      }

      {
        char headerBuffer[256];
        snprintf(headerBuffer, sizeof(headerBuffer), "Bearer %s", token.c_str());
        https.addHeader("Authorization", headerBuffer);
      }

      https.addHeader("Content-Type", "application/json");
      const int httpCode = https.sendRequest(method, body);
      if (httpCode >= 200 && httpCode < 300 && response)
      {
        *response = https.getString();
      }

      https.end();
      return httpCode;
    };

    const auto openStream = [&](const String& registrationURL)
    {
      stream.setUserAgent(c_userAgent);
      stream.setReuse(false);
      const char* headers[] = {"Transfer-Encoding", "Content-Type"};
      stream.collectHeaders(headers, 2);
      if (!stream.begin(streamClient, registrationURL))
      {
        return c_localError;
      }

      {
        char headerBuffer[256];
        snprintf(headerBuffer, sizeof(headerBuffer), "Bearer %s", token.c_str());
        stream.addHeader("Authorization", headerBuffer);
      }

      stream.addHeader("Accept", "text/event-stream");
      return stream.GET();
    };

    const auto onEvent = [&](const std::string& event, const std::string& data)
    {
      if (event == "CONTROL_EVENT" && data == "goodbye")
      {
        state = StreamState::ReconnectRequested;
      }
      else if (event == "DEVICE_EVENT")
      {
        if (auto parsed = ReadDeviceEvent(data.c_str()))
        {
          m_router.Push(std::move(*parsed));
        }
      }
    };

    while (m_workerState.load() == WorkerState::Running && state != StreamState::Suspended)
    {
      vTaskDelay(pdMS_TO_TICKS(1000));
      const unsigned long now = millis();
      if (m_deviceIDsChanged.exchange(false))
      {
        desired = m_router.GetDeviceIDs();
      }

      if (state == StreamState::Connected)
      {
        for (size_t budget = 0; budget < c_maxEventBytes && streamClient.available() > 0; ++budget)
        {
          const int byte = streamClient.read();
          if (byte < 0)
          {
            break;
          }

          VERIFY(decoder->Feed(static_cast<char>(byte)));
        }

        if (desired.empty() || state == StreamState::ReconnectRequested || decoder->IsDone() || WiFi.status() != WL_CONNECTED || (!stream.connected() && streamClient.available() == 0))
        {
          retry();
          decoder.reset();
        }
      }

      if (state == StreamState::Disconnected && !subscriptionID.isEmpty())
      {
        if (!Due(now, nextAttempt))
        {
          continue;
        }

        char pathBuffer[256];
        snprintf(pathBuffer, sizeof(pathBuffer), "/sse/subscriptions/%s", subscriptionID.c_str());
        const int httpCode = request("DELETE", pathBuffer, "", nullptr);
        const auto action = ClassifySseResponse(httpCode, true);
        if (action == SseAction::Suspend)
        {
          suspend(httpCode);
          continue;
        }

        if (action == SseAction::Retry)
        {
          retry();
          continue;
        }

        subscriptionID = "";
        continue;
      }

      if (desired.empty() || WiFi.status() != WL_CONNECTED || !Due(now, nextAttempt))
      {
        continue;
      }

      if (state == StreamState::Disconnected)
      {
        String response;
        const int httpCode = request("POST", "/sse/subscriptions", SubscriptionBody(desired, true), &response);
        const auto action = ClassifySseResponse(httpCode, false);
        if (action == SseAction::Suspend)
        {
          suspend(httpCode);
          continue;
        }

        if (action != SseAction::Success)
        {
          Serial.printf("[SmartThings SSE] Connection failed (HTTP %d); retrying in 5 seconds.\n", httpCode);
          retry();
          continue;
        }

        const StringDict dict(response.c_str(), "/root/");
        const auto id = dict.GetValue<const char*>("subscriptionId");
        const auto url = dict.GetValue<const char*>("registrationUrl");
        ASSERT(id);
        ASSERT(url);
        subscriptionID = *id;
        const String registrationURL = *url;
        if (!IsTrustedRegistrationUrl(registrationURL))
        {
          suspend(c_localError);
          continue;
        }

        const int activation = openStream(registrationURL);
        const auto activationAction = ClassifySseResponse(activation, true);
        if (activation == HTTP_CODE_FORBIDDEN && ++activationDenials >= 2)
        {
          suspend(activation);
          continue;
        }

        if (activationAction == SseAction::Suspend)
        {
          suspend(activation);
          continue;
        }

        if (activation != HTTP_CODE_OK)
        {
          retry();
          continue;
        }

        String contentType = stream.header("Content-Type");
        contentType.toLowerCase();
        String encoding = stream.header("Transfer-Encoding");
        encoding.toLowerCase();
        if (!contentType.startsWith("text/event-stream") || (!encoding.isEmpty() && encoding != "chunked" && encoding != "identity"))
        {
          suspend(c_localError);
          continue;
        }

        decoder.emplace(encoding == "chunked", onEvent);
        active = desired;
        state = StreamState::Connected;
        activationDenials = 0;
        Serial.println("[SmartThings SSE] Connected.");
      }
      else if (state == StreamState::Connected && desired != active)
      {
        char pathBuffer[256];
        snprintf(pathBuffer, sizeof(pathBuffer), "/sse/subscriptions/%s", subscriptionID.c_str());
        const int httpCode = request("PUT", pathBuffer, SubscriptionBody(desired, false), nullptr);
        const auto action = ClassifySseResponse(httpCode, true);
        if (action == SseAction::Success)
        {
          active = desired;
        }
        else if (action == SseAction::Suspend)
        {
          suspend(httpCode);
        }
        else
        {
          retry();
        }
      }
    }

    stream.end();
  }
}
