#pragma once
#include <array>
#include <cstdint>
#include <optional>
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

        IUpdatable(Bucket bucket);
        virtual ~IUpdatable();
        virtual void Update() = 0;
        virtual unsigned long GetInterval() const = 0;
        virtual const char* GetName() const = 0;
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
    void Register( IUpdatable& updatable, IUpdatable::Bucket bucket );
    void Unregister( IUpdatable& updatable );

    unsigned long GetNextUpdateTimestamp() const;

  private:
    struct Entry
    {
      IUpdatable* m_updatable = nullptr;
      unsigned long m_nextUpdateTimestamp = 0u;
      std::optional<unsigned long> m_updateFinishedAt = std::nullopt;
    };

    using Bucket = std::vector<Entry>;
    std::array<Bucket, static_cast< uint8_t >(IUpdatable::Bucket::Count)> m_buckets;
  };
}