#include "platform/qspi_performance_storage.hpp"

#include <cstring>
#include <limits>

namespace variasynth
{
namespace platform
{

namespace
{

constexpr uint32_t kQspiMemoryOrigin = 0x90000000UL;
constexpr uint32_t kCacheLineBytes   = 32U;
constexpr uint32_t kPartitionOffset
    = kPersistentControlPartitionOrigin - kQspiMemoryOrigin;

} // namespace

bool QspiPerformanceStorage::Init(daisy::QSPIHandle* qspi)
{
    qspi_ = qspi;
    return qspi_ != nullptr
           && qspi_->GetStatus() == daisy::QSPIHandle::Status::GOOD
           && qspi_->GetConfig().mode
                  == daisy::QSPIHandle::Config::Mode::MEMORY_MAPPED;
}

bool QspiPerformanceStorage::Contains(uint32_t offset,
                                      std::size_t size) const
{
    return offset <= persistence::PerformanceJournal::kStorageBytes
           && size
                  <= persistence::PerformanceJournal::kStorageBytes
                         - offset
           && size <= std::numeric_limits<uint32_t>::max();
}

void QspiPerformanceStorage::Invalidate(uint32_t offset,
                                        std::size_t size) const
{
    if(size == 0U)
        return;
    const uintptr_t begin
        = static_cast<uintptr_t>(kPersistentControlPartitionOrigin)
          + offset;
    const uintptr_t aligned_begin
        = begin & ~(static_cast<uintptr_t>(kCacheLineBytes) - 1U);
    const uintptr_t end = begin + size;
    const uintptr_t aligned_end
        = (end + kCacheLineBytes - 1U)
          & ~(static_cast<uintptr_t>(kCacheLineBytes) - 1U);
    SCB_InvalidateDCache_by_Addr(
        reinterpret_cast<void*>(aligned_begin),
        static_cast<int32_t>(aligned_end - aligned_begin));
    __DSB();
    __ISB();
}

bool QspiPerformanceStorage::Read(uint32_t offset,
                                  uint8_t* output,
                                  std::size_t size)
{
    if(qspi_ == nullptr || (output == nullptr && size != 0U)
       || !Contains(offset, size))
        return false;
    if(size == 0U)
        return true;
    Invalidate(offset, size);
    const auto* source = static_cast<const uint8_t*>(
        qspi_->GetData(kPartitionOffset + offset));
    if(source == nullptr)
        return false;
    std::memcpy(output, source, size);
    return true;
}

bool QspiPerformanceStorage::Program(uint32_t offset,
                                     const uint8_t* bytes,
                                     std::size_t size)
{
    if(qspi_ == nullptr || bytes == nullptr || size == 0U
       || !Contains(offset, size))
        return false;
    // libDaisy's QSPI API predates const-correct write buffers. It does not
    // mutate this source storage.
    const auto result = qspi_->Write(
        kPersistentControlPartitionOrigin + offset,
        static_cast<uint32_t>(size),
        const_cast<uint8_t*>(bytes));
    Invalidate(offset, size);
    return result == daisy::QSPIHandle::Result::OK;
}

bool QspiPerformanceStorage::EraseSector(uint8_t sector)
{
    if(qspi_ == nullptr
       || sector >= persistence::PerformanceJournal::kSectorCount)
        return false;
    const uint32_t offset
        = static_cast<uint32_t>(sector)
          * persistence::PerformanceJournal::kSectorBytes;
    const auto result = qspi_->Erase(
        kPersistentControlPartitionOrigin + offset,
        kPersistentControlPartitionOrigin + offset
            + persistence::PerformanceJournal::kSectorBytes);
    Invalidate(offset, persistence::PerformanceJournal::kSectorBytes);
    return result == daisy::QSPIHandle::Result::OK;
}

} // namespace platform
} // namespace variasynth
