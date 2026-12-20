#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace SA
{
  class IUpdatable
  {
  public:
    enum class Bucket : uint8_t
    {
      PreUpdate,
      Update,
      PostUpdate,
      Flush,
      Count
    };

    explicit IUpdatable(Bucket bucket, bool wakeScheduler = true);
    virtual ~IUpdatable();
    virtual void Update() = 0;
    virtual const char* GetName() const = 0;

    virtual float GetInterval() const
    {
      return 0.0f;
    }

    void SetUpdatesEnabled(bool enabled);
  };

  class CallbackUpdatable : public IUpdatable
  {
  public:
    CallbackUpdatable(Bucket bucket, std::function<void()> callback, float interval = 0.0f, bool wakeScheduler = false);

    virtual void Update() override
    {
      m_callback();
    }

    virtual const char* GetName() const override
    {
      return "CallbackUpdatable";
    }

    virtual float GetInterval() const override
    {
      return m_interval;
    }

  private:
    std::function<void()> m_callback;
    float m_interval = 0.0f;
  };

  class UpdateManager
  {
  public:
    static UpdateManager& Get()
    {
      static UpdateManager s_instance;
      return s_instance;
    }

    void Update();
    unsigned long GetNextUpdateTimestamp() const;

  private:
    friend class IUpdatable;
    void Register(IUpdatable& updatable, IUpdatable::Bucket bucket, bool wakeScheduler);
    void Unregister(IUpdatable& updatable);
    void SetUpdatesEnabled(IUpdatable& updatable, bool enabled);

    struct Entry
    {
      IUpdatable* m_updatable = nullptr;
      unsigned long m_nextUpdateTimestamp = 0;
      bool m_wakeScheduler = true;
      bool m_enabled = true;
      bool m_enablePending = false;

      bool IsActive() const
      {
        return m_updatable && m_enabled && !m_enablePending;
      }
    };

    using Bucket = std::vector<Entry>;

    struct PendingRegistration
    {
      IUpdatable::Bucket m_bucket;
      Entry m_entry;
    };

    Bucket& GetBucket(IUpdatable::Bucket bucket)
    {
      return m_buckets[static_cast<uint8_t>(bucket)];
    }

    std::pair<Bucket&, Entry&> FindEntry(const IUpdatable& updatable);
    static void RemoveUnregistered(Bucket& bucket);
    static bool IsScheduledBefore(const Entry& lhs, const Entry& rhs);

    std::array<Bucket, static_cast<uint8_t>(IUpdatable::Bucket::Count)> m_buckets;
    std::vector<PendingRegistration> m_pendingRegistrations;
    bool m_updating = false;
    bool m_loggedIdle = false;
  };
}
