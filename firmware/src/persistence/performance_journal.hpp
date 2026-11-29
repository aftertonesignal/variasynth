#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "protocol/state_protocol.hpp"

namespace variasynth
{
namespace persistence
{

/** Fixed NOR-flash surface owned by the persistent Performance journal. */
class JournalStorage
{
  public:
    virtual ~JournalStorage() = default;

    virtual bool Read(uint32_t offset,
                      uint8_t* output,
                      std::size_t size) = 0;
    virtual bool Program(uint32_t offset,
                         const uint8_t* bytes,
                         std::size_t size) = 0;
    virtual bool EraseSector(uint8_t sector) = 0;
};

enum class JournalOpenStatus : uint8_t
{
    Empty,
    Loaded,
    RecoveredPrevious,
    NoValidRecord,
    StorageError,
    InvalidArgument,
};

struct JournalSnapshot
{
    PerformanceState performance;
    uint64_t         revision   = 0U;
    uint64_t         generation = 0U;
};

struct JournalDiagnostics
{
    /** Counts observed during the most recent Open scan. */
    uint8_t valid_records    = 0U;
    uint8_t rejected_records = 0U;
};

/**
 * Power-loss-safe, fieldwise journal for one complete Performance.
 *
 * Two independent 4 KiB erase sectors contain four 1 KiB records each. A
 * record body is programmed first and its commit marker last. The journal is
 * opened and saved only from non-render platform code.
 */
class PerformanceJournal
{
  public:
    static constexpr uint32_t kSectorBytes  = 4096U;
    static constexpr uint8_t  kSectorCount  = 2U;
    static constexpr uint32_t kRecordBytes  = 1024U;
    static constexpr uint8_t  kSlotsPerSector
        = static_cast<uint8_t>(kSectorBytes / kRecordBytes);
    static constexpr uint8_t kSlotCount
        = static_cast<uint8_t>(kSectorCount * kSlotsPerSector);
    static constexpr uint32_t kStorageBytes
        = kSectorBytes * kSectorCount;

    JournalOpenStatus Open(JournalStorage* storage,
                           JournalSnapshot* snapshot);

    /** Save one newer protocol revision and verify it from storage. */
    bool Save(const PerformanceState& performance, uint64_t revision);

    bool IsOpen() const { return storage_ != nullptr; }
    bool HasSnapshot() const { return latest_slot_ < kSlotCount; }
    uint64_t LatestGeneration() const { return latest_generation_; }
    uint64_t LatestRevision() const { return latest_revision_; }
    JournalDiagnostics Diagnostics() const { return diagnostics_; }

  private:
    static constexpr uint8_t kNoSlot = kSlotCount;

    bool ReadSlot(uint8_t slot,
                  std::array<uint8_t, kRecordBytes>* bytes);
    bool FindErasedSlot(uint8_t* slot) const;
    bool PrepareDestination(uint8_t* slot);

    JournalStorage* storage_ = nullptr;
    std::array<bool, kSlotCount> slot_erased_ = {};
    uint8_t  latest_slot_       = kNoSlot;
    uint64_t latest_generation_ = 0U;
    uint64_t latest_revision_   = 0U;
    JournalDiagnostics diagnostics_;
};

static_assert(PerformanceJournal::kSectorBytes
                      % PerformanceJournal::kRecordBytes
                  == 0U,
              "persistent journal records must divide an erase sector");
static_assert(PerformanceJournal::kStorageBytes == 8192U,
              "persistent journal storage geometry drifted");

} // namespace persistence
} // namespace variasynth
