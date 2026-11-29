#pragma once

#include <cstddef>
#include <cstdint>

#include "per/qspi.h"
#include "persistence/performance_journal.hpp"

namespace variasynth
{
namespace platform
{

/** The final 64 KiB block is outside the boot-managed application payload. */
static constexpr uint32_t kPersistentControlPartitionOrigin = 0x907f0000UL;
static constexpr uint32_t kPersistentControlPartitionEnd    = 0x90800000UL;

static_assert(
    kPersistentControlPartitionEnd - kPersistentControlPartitionOrigin
        == 64U * 1024U,
    "persistent control partition must remain one aligned 64 KiB block");
static_assert(
    persistence::PerformanceJournal::kStorageBytes
        <= kPersistentControlPartitionEnd
               - kPersistentControlPartitionOrigin,
    "Performance journal exceeds persistent control partition");

/** QSPI-backed journal storage for the SRAM-executed Seed3 application. */
class QspiPerformanceStorage final : public persistence::JournalStorage
{
  public:
    bool Init(daisy::QSPIHandle* qspi);

    bool Read(uint32_t offset,
              uint8_t* output,
              std::size_t size) override;
    bool Program(uint32_t offset,
                 const uint8_t* bytes,
                 std::size_t size) override;
    bool EraseSector(uint8_t sector) override;

  private:
    bool Contains(uint32_t offset, std::size_t size) const;
    void Invalidate(uint32_t offset, std::size_t size) const;

    daisy::QSPIHandle* qspi_ = nullptr;
};

} // namespace platform
} // namespace variasynth
