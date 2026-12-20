#pragma once
#include "UpdateManager.h"
#include <functional>
#include <memory>
#include <queue>
#include <tuple>
#include <utility>

namespace SA
{
  class InstanceStorage
  {
  public:
    template<class T, class... Args>
    T& Add(Args&&... args)
    {
      static T s_instance(std::forward<Args>(args)...);
      return s_instance;
    }

    template<class T, class... Args>
    void AddDeferred(Args&&... args)
    {
      auto construct = [this, stored = std::tuple<Args...>(std::forward<Args>(args)...)]() mutable
      {
        const auto create = [this](auto&&... values)
        {
          Add<T>(std::forward<decltype(values)>(values)...);
        };

        std::apply(create, std::move(stored));
      };

      if (!m_startup)
      {
        m_startup = std::make_unique<StartupManager>(*this);
      }

      m_startup->Enqueue(std::move(construct));
    }

  private:
    class StartupManager : public IUpdatable
    {
    public:
      explicit StartupManager(InstanceStorage& storage)
        : IUpdatable(Bucket::Update)
        , m_storage(storage)
      {
      }

      void Enqueue(std::function<void()> construct)
      {
        m_pending.push(std::move(construct));
      }

      virtual void Update() override
      {
        m_pending.front()();
        m_pending.pop();
        if (m_pending.empty())
        {
          // Destroy and unregister this worker only after the callback returns.
          m_storage.m_startup.reset();
        }
      }

      virtual float GetInterval() const override
      {
        return 10.0f;
      }

      virtual const char* GetName() const override
      {
        return "StartupManager";
      }

    private:
      InstanceStorage& m_storage;
      std::queue<std::function<void()>> m_pending;
    };

    std::unique_ptr<StartupManager> m_startup;
  };
}
