#include "persistence/performance_journal.hpp"

#include <algorithm>
#include <limits>

namespace variasynth
{
namespace persistence
{

namespace
{

constexpr uint8_t kMagic[4] = {0x56U, 0x53U, 0x4cU, 0x4bU}; // VSLK
constexpr uint16_t kStorageSchemaVersion = 1U;
constexpr uint16_t kHeaderBytes          = 32U;
constexpr uint32_t kPayloadOffset        = kHeaderBytes;
constexpr uint32_t kRecordCrcOffset
    = kPayloadOffset + protocol::kPerformancePayloadBytes;
constexpr uint32_t kRecordBodyBytes      = kRecordCrcOffset + 4U;
constexpr uint32_t kCommitOffset
    = PerformanceJournal::kRecordBytes - 4U;
constexpr uint32_t kCommitMarker = 0x544d4356UL; // little-endian "VCMT"

static_assert(kRecordCrcOffset == 740U,
              "persistent record CRC offset drifted");
static_assert(kRecordBodyBytes < kCommitOffset,
              "persistent record body overlaps commit marker");

void StoreU16(uint8_t* output, uint16_t value)
{
    output[0] = static_cast<uint8_t>(value & 0xffU);
    output[1] = static_cast<uint8_t>((value >> 8U) & 0xffU);
}

void StoreU32(uint8_t* output, uint32_t value)
{
    for(uint8_t index = 0U; index < 4U; ++index)
    {
        output[index] = static_cast<uint8_t>(value & 0xffU);
        value >>= 8U;
    }
}

void StoreU64(uint8_t* output, uint64_t value)
{
    for(uint8_t index = 0U; index < 8U; ++index)
    {
        output[index] = static_cast<uint8_t>(value & 0xffU);
        value >>= 8U;
    }
}

uint16_t LoadU16(const uint8_t* input)
{
    return static_cast<uint16_t>(input[0])
           | static_cast<uint16_t>(
                 static_cast<uint16_t>(input[1]) << 8U);
}

uint32_t LoadU32(const uint8_t* input)
{
    uint32_t value = 0U;
    for(uint8_t index = 0U; index < 4U; ++index)
        value |= static_cast<uint32_t>(input[index]) << (index * 8U);
    return value;
}

uint64_t LoadU64(const uint8_t* input)
{
    uint64_t value = 0U;
    for(uint8_t index = 0U; index < 8U; ++index)
        value |= static_cast<uint64_t>(input[index]) << (index * 8U);
    return value;
}

bool IsErased(const std::array<uint8_t,
                               PerformanceJournal::kRecordBytes>& bytes)
{
    for(const uint8_t byte : bytes)
    {
        if(byte != 0xffU)
            return false;
    }
    return true;
}

bool EncodeRecord(const PerformanceState& performance,
                  uint64_t generation,
                  uint64_t revision,
                  std::array<uint8_t,
                             PerformanceJournal::kRecordBytes>* output)
{
    if(output == nullptr || generation == 0U || revision == 0U
       || !protocol::IsValidPerformanceState(performance))
        return false;

    output->fill(0xffU);
    std::copy(kMagic, kMagic + sizeof(kMagic), output->begin());
    StoreU16(output->data() + 4U, kStorageSchemaVersion);
    StoreU16(output->data() + 6U,
             protocol::kPerformanceSchemaVersion);
    StoreU16(output->data() + 8U, kHeaderBytes);
    StoreU16(output->data() + 10U,
             static_cast<uint16_t>(
                 protocol::kPerformancePayloadBytes));
    StoreU64(output->data() + 12U, generation);
    StoreU64(output->data() + 20U, revision);
    if(!protocol::EncodePerformance(
           performance,
           output->data() + kPayloadOffset,
           protocol::kPerformancePayloadBytes))
        return false;
    StoreU32(output->data() + 28U,
             protocol::Crc32(output->data() + kPayloadOffset,
                             protocol::kPerformancePayloadBytes));
    StoreU32(output->data() + kRecordCrcOffset,
             protocol::Crc32(output->data(), kRecordCrcOffset));
    return true;
}

bool DecodeRecord(
    const std::array<uint8_t,
                     PerformanceJournal::kRecordBytes>& bytes,
    JournalSnapshot* output)
{
    if(output == nullptr
       || LoadU32(bytes.data() + kCommitOffset) != kCommitMarker
       || !std::equal(kMagic, kMagic + sizeof(kMagic), bytes.begin())
       || LoadU16(bytes.data() + 4U) != kStorageSchemaVersion
       || LoadU16(bytes.data() + 6U)
              != protocol::kPerformanceSchemaVersion
       || LoadU16(bytes.data() + 8U) != kHeaderBytes
       || LoadU16(bytes.data() + 10U)
              != protocol::kPerformancePayloadBytes)
        return false;

    const uint64_t generation = LoadU64(bytes.data() + 12U);
    const uint64_t revision   = LoadU64(bytes.data() + 20U);
    const uint32_t fingerprint = LoadU32(bytes.data() + 28U);
    if(generation == 0U || revision == 0U
       || fingerprint
              != protocol::Crc32(bytes.data() + kPayloadOffset,
                                 protocol::kPerformancePayloadBytes)
       || LoadU32(bytes.data() + kRecordCrcOffset)
              != protocol::Crc32(bytes.data(), kRecordCrcOffset))
        return false;

    PerformanceState performance;
    if(!protocol::DecodePerformance(
           bytes.data() + kPayloadOffset,
           protocol::kPerformancePayloadBytes,
           &performance)
       || protocol::PerformanceFingerprint(performance) != fingerprint)
        return false;

    output->performance = performance;
    output->revision    = revision;
    output->generation  = generation;
    return true;
}

} // namespace

bool PerformanceJournal::ReadSlot(
    uint8_t slot,
    std::array<uint8_t, kRecordBytes>* bytes)
{
    return storage_ != nullptr && bytes != nullptr && slot < kSlotCount
           && storage_->Read(
               static_cast<uint32_t>(slot) * kRecordBytes,
               bytes->data(),
               bytes->size());
}

JournalOpenStatus PerformanceJournal::Open(JournalStorage* storage,
                                           JournalSnapshot* snapshot)
{
    if(storage == nullptr || snapshot == nullptr)
        return JournalOpenStatus::InvalidArgument;

    storage_          = storage;
    slot_erased_      = {};
    latest_slot_       = kNoSlot;
    latest_generation_ = 0U;
    latest_revision_   = 0U;
    diagnostics_       = {};
    *snapshot          = {};

    bool saw_non_erased = false;
    for(uint8_t slot = 0U; slot < kSlotCount; ++slot)
    {
        std::array<uint8_t, kRecordBytes> bytes = {};
        if(!ReadSlot(slot, &bytes))
        {
            storage_ = nullptr;
            return JournalOpenStatus::StorageError;
        }
        slot_erased_[slot] = IsErased(bytes);
        if(slot_erased_[slot])
            continue;

        saw_non_erased = true;
        JournalSnapshot candidate;
        if(!DecodeRecord(bytes, &candidate))
        {
            ++diagnostics_.rejected_records;
            continue;
        }
        ++diagnostics_.valid_records;
        if(latest_slot_ == kNoSlot
           || candidate.generation > latest_generation_)
        {
            latest_slot_       = slot;
            latest_generation_ = candidate.generation;
            latest_revision_   = candidate.revision;
            *snapshot          = candidate;
        }
    }

    if(latest_slot_ == kNoSlot)
    {
        return saw_non_erased ? JournalOpenStatus::NoValidRecord
                              : JournalOpenStatus::Empty;
    }
    return diagnostics_.rejected_records == 0U
               ? JournalOpenStatus::Loaded
               : JournalOpenStatus::RecoveredPrevious;
}

bool PerformanceJournal::FindErasedSlot(uint8_t* slot) const
{
    if(slot == nullptr)
        return false;
    const uint8_t start
        = latest_slot_ < kSlotCount
              ? static_cast<uint8_t>((latest_slot_ + 1U) % kSlotCount)
              : 0U;
    for(uint8_t offset = 0U; offset < kSlotCount; ++offset)
    {
        const uint8_t candidate
            = static_cast<uint8_t>((start + offset) % kSlotCount);
        if(slot_erased_[candidate])
        {
            *slot = candidate;
            return true;
        }
    }
    return false;
}

bool PerformanceJournal::PrepareDestination(uint8_t* slot)
{
    if(slot == nullptr || storage_ == nullptr)
        return false;
    if(FindErasedSlot(slot))
        return true;

    const uint8_t latest_sector
        = latest_slot_ < kSlotCount
              ? static_cast<uint8_t>(latest_slot_ / kSlotsPerSector)
              : 1U;
    const uint8_t erase_sector
        = static_cast<uint8_t>((latest_sector + 1U) % kSectorCount);
    if(!storage_->EraseSector(erase_sector))
        return false;

    const uint8_t first_slot
        = static_cast<uint8_t>(erase_sector * kSlotsPerSector);
    for(uint8_t index = 0U; index < kSlotsPerSector; ++index)
    {
        const uint8_t erased_slot
            = static_cast<uint8_t>(first_slot + index);
        slot_erased_[erased_slot] = true;
    }
    *slot = first_slot;
    return true;
}

bool PerformanceJournal::Save(const PerformanceState& performance,
                              uint64_t revision)
{
    if(storage_ == nullptr || revision == 0U
       || !protocol::IsValidPerformanceState(performance)
       || latest_generation_ == std::numeric_limits<uint64_t>::max()
       || (latest_slot_ < kSlotCount && revision <= latest_revision_))
        return false;

    uint8_t slot = kNoSlot;
    if(!PrepareDestination(&slot) || slot >= kSlotCount)
        return false;

    const uint64_t generation = latest_generation_ + 1U;
    std::array<uint8_t, kRecordBytes> bytes = {};
    if(!EncodeRecord(performance, generation, revision, &bytes))
        return false;

    const uint32_t offset = static_cast<uint32_t>(slot) * kRecordBytes;
    slot_erased_[slot] = false;
    // The generation is spent as soon as any byte of this record may reach
    // flash. A Save that reports failure can still leave a complete, valid
    // record behind; reusing its number would let that unacknowledged record
    // tie with a later acknowledged one and win recovery from a lower slot.
    latest_generation_ = generation;
    if(!storage_->Program(offset, bytes.data(), kRecordBodyBytes))
        return false;

    // The commit marker asserts that the body beneath it is complete, and a
    // backend's success result is not proof of that: the QSPI driver reports
    // only its final mode switch, not each page it programmed. Read the body
    // back before committing it.
    std::array<uint8_t, kRecordBytes> verified_bytes = {};
    if(!ReadSlot(slot, &verified_bytes)
       || !std::equal(bytes.begin(),
                      bytes.begin() + kRecordBodyBytes,
                      verified_bytes.begin()))
        return false;

    uint8_t commit_bytes[4] = {};
    StoreU32(commit_bytes, kCommitMarker);
    if(!storage_->Program(
           offset + kCommitOffset,
           commit_bytes,
           sizeof(commit_bytes)))
        return false;

    JournalSnapshot verified;
    if(!ReadSlot(slot, &verified_bytes)
       || !std::equal(bytes.begin(),
                      bytes.begin() + kRecordBodyBytes,
                      verified_bytes.begin())
       || LoadU32(verified_bytes.data() + kCommitOffset)
              != kCommitMarker
       || !DecodeRecord(verified_bytes, &verified)
       || verified.generation != generation
       || verified.revision != revision
       || protocol::PerformanceFingerprint(verified.performance)
              != protocol::PerformanceFingerprint(performance))
        return false;

    latest_slot_     = slot;
    latest_revision_ = revision;
    return true;
}

} // namespace persistence
} // namespace variasynth
