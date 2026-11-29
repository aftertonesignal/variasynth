#include "engine/factory_defaults.hpp"
#include "persistence/performance_journal.hpp"
#include "protocol/device_endpoint.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{

namespace persistence = variasynth::persistence;
namespace protocol    = variasynth::protocol;

int failures = 0;

void StoreU32(uint8_t* output, uint32_t value)
{
    for(uint8_t index = 0U; index < 4U; ++index)
    {
        output[index] = static_cast<uint8_t>(value & 0xffU);
        value >>= 8U;
    }
}

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

variasynth::PerformanceState MakePerformance(uint8_t variant)
{
    variasynth::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    performance.programs[0U].modaline.parameters.aspect
        = 0.70f + static_cast<float>(variant % 10U) * 0.05f;
    performance.stereo_motion.mix
        = static_cast<float>(variant % 5U) * 0.05f;
    performance.midi_channels[0U]
        = static_cast<uint8_t>(variant % 16U);
    return performance;
}

bool SamePerformance(const variasynth::PerformanceState& first,
                     const variasynth::PerformanceState& second)
{
    std::array<uint8_t, protocol::kPerformancePayloadBytes> first_bytes = {};
    std::array<uint8_t, protocol::kPerformancePayloadBytes> second_bytes = {};
    return protocol::EncodePerformance(
               first, first_bytes.data(), first_bytes.size())
           && protocol::EncodePerformance(
               second, second_bytes.data(), second_bytes.size())
           && first_bytes == second_bytes;
}

class MemoryJournalStorage final : public persistence::JournalStorage
{
  public:
    MemoryJournalStorage() { bytes_.fill(0xffU); }

    bool Read(uint32_t offset,
              uint8_t* output,
              std::size_t size) override
    {
        if(fail_reads_ || output == nullptr
           || offset > bytes_.size()
           || size > bytes_.size() - offset)
            return false;
        std::copy(bytes_.begin() + offset,
                  bytes_.begin() + offset + size,
                  output);
        return true;
    }

    bool Program(uint32_t offset,
                 const uint8_t* bytes,
                 std::size_t size) override
    {
        if(bytes == nullptr || offset > bytes_.size()
           || size > bytes_.size() - offset)
            return false;
        for(std::size_t index = 0U; index < size; ++index)
        {
            if(program_budget_ == 0U)
                return false;
            const std::size_t address = offset + index;
            if(address >= dropped_begin_ && address < dropped_end_)
                continue;
            const uint8_t previous = bytes_[address];
            if((previous & bytes[index]) != bytes[index])
                return false;
            bytes_[address]
                = static_cast<uint8_t>(previous & bytes[index]);
            if(program_budget_ != Unlimited())
                --program_budget_;
        }
        // The data is durable either way; only the reported result differs.
        return size != misreported_program_bytes_;
    }

    /** Programs of exactly this size reach storage but report failure. */
    void MisreportProgramsOfSize(std::size_t bytes)
    {
        misreported_program_bytes_ = bytes;
    }

    /** Programs into this range report success but change nothing. */
    void DropProgramsInto(std::size_t begin, std::size_t end)
    {
        dropped_begin_ = begin;
        dropped_end_   = end;
    }

    bool EraseSector(uint8_t sector) override
    {
        if(sector >= persistence::PerformanceJournal::kSectorCount)
            return false;
        const std::size_t start
            = static_cast<std::size_t>(sector)
              * persistence::PerformanceJournal::kSectorBytes;
        for(std::size_t index = 0U;
            index < persistence::PerformanceJournal::kSectorBytes;
            ++index)
        {
            if(erase_budget_ == 0U)
                return false;
            bytes_[start + index] = 0xffU;
            if(erase_budget_ != Unlimited())
                --erase_budget_;
        }
        return true;
    }

    void SetProgramBudget(std::size_t bytes)
    {
        program_budget_ = bytes;
    }

    void SetEraseBudget(std::size_t bytes)
    {
        erase_budget_ = bytes;
    }

    void FailReads(bool fail) { fail_reads_ = fail; }

    bool ClearOneProgrammedBit(std::size_t begin, std::size_t end)
    {
        if(begin >= bytes_.size() || end > bytes_.size() || begin >= end)
            return false;
        for(std::size_t offset = begin; offset < end; ++offset)
        {
            const uint8_t byte = bytes_[offset];
            if(byte == 0U)
                continue;
            const uint8_t lowest_set_bit
                = static_cast<uint8_t>(byte & static_cast<uint8_t>(-byte));
            bytes_[offset]
                = static_cast<uint8_t>(byte
                                       & static_cast<uint8_t>(
                                           ~lowest_set_bit));
            return true;
        }
        return false;
    }

    void SetByteForFixture(std::size_t offset, uint8_t value)
    {
        if(offset < bytes_.size())
            bytes_[offset] = value;
    }

    void RecomputeChecksumsForFixture(uint8_t slot,
                                      bool recompute_fingerprint)
    {
        if(slot >= persistence::PerformanceJournal::kSlotCount)
            return;
        uint8_t* const record
            = bytes_.data()
              + static_cast<std::size_t>(slot)
                    * persistence::PerformanceJournal::kRecordBytes;
        if(recompute_fingerprint)
        {
            StoreU32(record + 28U,
                     protocol::Crc32(
                         record + 32U,
                         protocol::kPerformancePayloadBytes));
        }
        StoreU32(record + 740U,
                 protocol::Crc32(record, 740U));
    }

    const std::array<uint8_t,
                     persistence::PerformanceJournal::kStorageBytes>&
    Bytes() const
    {
        return bytes_;
    }

  private:
    static constexpr std::size_t Unlimited()
    {
        return std::numeric_limits<std::size_t>::max();
    }

    std::array<uint8_t,
               persistence::PerformanceJournal::kStorageBytes> bytes_;
    std::size_t program_budget_ = Unlimited();
    std::size_t erase_budget_   = Unlimited();
    std::size_t misreported_program_bytes_ = Unlimited();
    std::size_t dropped_begin_  = 0U;
    std::size_t dropped_end_    = 0U;
    bool fail_reads_            = false;
};

void TestEmptyAndExactRoundTrip()
{
    MemoryJournalStorage storage;
    const auto erased = storage.Bytes();
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    Expect(journal.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Empty,
           "erased journal must open as empty");
    Expect(storage.Bytes() == erased,
           "opening an empty journal must not mutate storage");

    const auto performance = MakePerformance(13U);
    Expect(journal.Save(performance, 42U),
           "valid complete Performance must save");

    persistence::PerformanceJournal reopened;
    Expect(reopened.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Loaded
               && snapshot.revision == 42U
               && snapshot.generation == 1U
               && SamePerformance(snapshot.performance, performance),
           "saved Performance and revision must reopen exactly");
}

void TestAcknowledgedAuthorityRebootsExactly()
{
    MemoryJournalStorage storage;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    const auto initial = MakePerformance(1U);
    const auto replacement = MakePerformance(13U);
    protocol::DeviceEndpoint endpoint(
        initial,
        1U,
        protocol::kDefaultDeviceCapabilities
            | protocol::kCapabilityPersistentPerformance);
    protocol::Frame request;
    protocol::Frame response;
    protocol::Acknowledgement acknowledgement;
    Expect(journal.Open(&storage, &snapshot)
                   == persistence::JournalOpenStatus::Empty
               && protocol::MakePerformanceUpdateRequest(
                   1U, 1U, replacement, &request)
               && endpoint.HandleRequest(request, &response)
               && protocol::ParseAcknowledgement(
                   response, &acknowledgement)
               && acknowledgement.revision == 2U
               && acknowledgement.performance_fingerprint
                      == protocol::PerformanceFingerprint(replacement)
               && journal.Save(endpoint.State(), acknowledgement.revision),
           "acknowledged authority must save its exact state and revision");

    persistence::PerformanceJournal reopened;
    Expect(reopened.Open(&storage, &snapshot)
                   == persistence::JournalOpenStatus::Loaded
               && snapshot.revision == acknowledgement.revision
               && SamePerformance(snapshot.performance, replacement),
           "simulated reboot must restore the acknowledged authority exactly");

    protocol::DeviceEndpoint rebooted(
        snapshot.performance,
        snapshot.revision,
        protocol::kDefaultDeviceCapabilities
            | protocol::kCapabilityPersistentPerformance);
    protocol::Capabilities capabilities;
    Expect(protocol::MakeDiscoverRequest(2U, &request)
               && rebooted.HandleRequest(request, &response)
               && protocol::ParseCapabilitiesResponse(
                   response, &capabilities)
               && capabilities.performance_revision == 2U
               && (capabilities.flags
                   & protocol::kCapabilityPersistentPerformance)
                      != 0U,
           "rebooted authority must disclose the durable revision contract");
}

void TestInvalidStateAndStorageFailureFailClosed()
{
    MemoryJournalStorage storage;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    Expect(journal.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Empty,
           "invalid-state fixture must open");
    const auto entry = storage.Bytes();
    auto invalid = MakePerformance(1U);
    invalid.midi_channels[0U] = 16U;
    Expect(!journal.Save(invalid, 2U) && storage.Bytes() == entry,
           "invalid complete state must fail before storage mutation");

    MemoryJournalStorage unreadable;
    unreadable.FailReads(true);
    persistence::PerformanceJournal failed_open;
    Expect(failed_open.Open(&unreadable, &snapshot)
               == persistence::JournalOpenStatus::StorageError
               && !failed_open.IsOpen(),
           "storage read failure must leave journal closed");

    MemoryJournalStorage corrupt;
    const uint8_t zero = 0U;
    Expect(corrupt.Program(0U, &zero, 1U),
           "corrupt fixture must consume one slot byte");
    persistence::PerformanceJournal no_valid;
    Expect(no_valid.Open(&corrupt, &snapshot)
               == persistence::JournalOpenStatus::NoValidRecord,
           "nonempty storage without a valid record must not look empty");
    const auto replacement = MakePerformance(9U);
    Expect(no_valid.Save(replacement, 2U),
           "factory recovery must be able to replace an all-invalid journal");
    persistence::PerformanceJournal recovered;
    Expect(recovered.Open(&corrupt, &snapshot)
               == persistence::JournalOpenStatus::RecoveredPrevious
               && snapshot.revision == 2U
               && SamePerformance(snapshot.performance, replacement),
           "a new complete record must recover an all-invalid journal");
}

void TestInterruptedBodyAndCommitRestorePrevious()
{
    MemoryJournalStorage baseline;
    persistence::PerformanceJournal first;
    persistence::JournalSnapshot snapshot;
    const auto previous = MakePerformance(2U);
    const auto candidate = MakePerformance(13U);
    Expect(first.Open(&baseline, &snapshot)
               == persistence::JournalOpenStatus::Empty
               && first.Save(previous, 10U),
           "cut-point baseline must contain one valid record");

    // The record body is 744 bytes and the commit marker is four bytes. Cut
    // after every possible programmed-byte count before the complete marker.
    for(std::size_t cut = 0U; cut < 748U; ++cut)
    {
        MemoryJournalStorage interrupted = baseline;
        interrupted.SetProgramBudget(cut);
        persistence::PerformanceJournal writer;
        Expect(writer.Open(&interrupted, &snapshot)
                   == persistence::JournalOpenStatus::Loaded
                   && !writer.Save(candidate, 11U),
               "truncated record or commit marker must fail Save");

        interrupted.SetProgramBudget(
            std::numeric_limits<std::size_t>::max());
        persistence::PerformanceJournal recovery;
        const auto status = recovery.Open(&interrupted, &snapshot);
        Expect((status == persistence::JournalOpenStatus::RecoveredPrevious
                || status == persistence::JournalOpenStatus::Loaded)
                   && snapshot.revision == 10U
                   && SamePerformance(snapshot.performance, previous),
               "interrupted save must restore the preceding complete record");
    }

    MemoryJournalStorage complete = baseline;
    persistence::PerformanceJournal writer;
    Expect(writer.Open(&complete, &snapshot)
               == persistence::JournalOpenStatus::Loaded
               && writer.Save(candidate, 11U),
           "complete body and marker must save candidate");
    persistence::PerformanceJournal recovery;
    Expect(recovery.Open(&complete, &snapshot)
               == persistence::JournalOpenStatus::Loaded
               && snapshot.revision == 11U
               && SamePerformance(snapshot.performance, candidate),
           "committed candidate must win even before any host acknowledgement");
}

void TestCorruptNewestFallsBack()
{
    MemoryJournalStorage storage;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    const auto first = MakePerformance(4U);
    const auto second = MakePerformance(5U);
    Expect(journal.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Empty
               && journal.Save(first, 20U)
               && journal.Save(second, 21U),
           "corruption fixture must contain two records");

    // The second record begins at 1 KiB. Clear a bit in its payload without
    // changing the stored CRC or marker.
    Expect(storage.ClearOneProgrammedBit(1024U + 32U,
                                         1024U + 740U),
           "corruption fixture must clear one programmed payload bit");
    persistence::PerformanceJournal recovered;
    Expect(recovered.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::RecoveredPrevious
               && snapshot.revision == 20U
               && SamePerformance(snapshot.performance, first),
           "corrupt newest payload must fall back to previous valid record");
}

void TestMalformedCommittedRecordsFailClosed()
{
    MemoryJournalStorage baseline;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    const auto previous = MakePerformance(6U);
    Expect(journal.Open(&baseline, &snapshot)
               == persistence::JournalOpenStatus::Empty
               && journal.Save(previous, 30U)
               && journal.Save(MakePerformance(7U), 31U),
           "malformed-record fixture must contain two committed records");

    auto ExpectPrevious = [&](MemoryJournalStorage& storage,
                              const char* message) {
        persistence::PerformanceJournal recovery;
        Expect(recovery.Open(&storage, &snapshot)
                   == persistence::JournalOpenStatus::RecoveredPrevious
                   && snapshot.revision == 30U
                   && SamePerformance(snapshot.performance, previous),
               message);
    };

    MemoryJournalStorage bad_marker = baseline;
    Expect(bad_marker.ClearOneProgrammedBit(1024U + 1020U,
                                             1024U + 1024U),
           "commit-marker fixture must change one programmed bit");
    ExpectPrevious(bad_marker,
                   "damaged commit marker must fall back atomically");

    MemoryJournalStorage bad_schema = baseline;
    bad_schema.SetByteForFixture(1024U + 4U, 2U);
    bad_schema.RecomputeChecksumsForFixture(1U, false);
    ExpectPrevious(bad_schema,
                   "unsupported storage schema must fall back atomically");

    MemoryJournalStorage invalid_range = baseline;
    constexpr std::size_t first_midi_channel_in_payload
        = protocol::kLegacyPerformancePayloadBytes;
    invalid_range.SetByteForFixture(
        1024U + 32U + first_midi_channel_in_payload, 16U);
    invalid_range.RecomputeChecksumsForFixture(1U, true);
    ExpectPrevious(invalid_range,
                   "CRC-valid out-of-range Performance must fail closed");

    MemoryJournalStorage bad_record_crc = baseline;
    Expect(bad_record_crc.ClearOneProgrammedBit(1024U + 740U,
                                                 1024U + 744U),
           "record-CRC fixture must change one programmed bit");
    ExpectPrevious(bad_record_crc,
                   "damaged record CRC must fall back atomically");
}

void TestRolloverAndInterruptedErasePreserveLatest()
{
    MemoryJournalStorage full;
    persistence::PerformanceJournal writer;
    persistence::JournalSnapshot snapshot;
    Expect(writer.Open(&full, &snapshot)
               == persistence::JournalOpenStatus::Empty,
           "rollover fixture must start empty");
    for(uint8_t index = 0U;
        index < persistence::PerformanceJournal::kSlotCount;
        ++index)
    {
        Expect(writer.Save(MakePerformance(index),
                           static_cast<uint64_t>(index) + 2U),
               "every erased journal slot must accept one record");
    }
    const auto previous = MakePerformance(7U);

    MemoryJournalStorage interrupted_erase = full;
    interrupted_erase.SetEraseBudget(100U);
    persistence::PerformanceJournal erase_writer;
    Expect(erase_writer.Open(&interrupted_erase, &snapshot)
               == persistence::JournalOpenStatus::Loaded
               && !erase_writer.Save(MakePerformance(8U), 10U),
           "interrupted old-sector erase must fail Save");
    interrupted_erase.SetEraseBudget(
        std::numeric_limits<std::size_t>::max());
    persistence::PerformanceJournal erase_recovery;
    const auto erase_status
        = erase_recovery.Open(&interrupted_erase, &snapshot);
    Expect((erase_status
                == persistence::JournalOpenStatus::RecoveredPrevious
            || erase_status == persistence::JournalOpenStatus::Loaded)
               && snapshot.revision == 9U
               && SamePerformance(snapshot.performance, previous),
           "interrupted erase must preserve newest record in other sector");

    persistence::PerformanceJournal rollover;
    Expect(rollover.Open(&full, &snapshot)
               == persistence::JournalOpenStatus::Loaded
               && rollover.Save(MakePerformance(8U), 10U),
           "full journal must erase only the non-latest sector and roll over");
    persistence::PerformanceJournal reopened;
    Expect(reopened.Open(&full, &snapshot)
               == persistence::JournalOpenStatus::Loaded
               && snapshot.generation == 9U && snapshot.revision == 10U
               && SamePerformance(snapshot.performance,
                                  MakePerformance(8U)),
           "rolled-over journal must restore the new complete record");
}

void TestFailedDurableSaveCannotOutrankLaterSave()
{
    // A backend can make a record durable and still report failure, for
    // example when the flash driver's closing mode switch fails after its
    // last page was programmed. That record was never acknowledged, so a
    // later acknowledged Save must win recovery.
    MemoryJournalStorage storage;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    const auto acknowledged = MakePerformance(3U);
    Expect(journal.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Empty
               && journal.Save(MakePerformance(1U), 2U),
           "failed-durable fixture must save its baseline");

    storage.MisreportProgramsOfSize(4U);
    Expect(!journal.Save(MakePerformance(2U), 3U),
           "a misreported commit marker must fail Save");
    storage.MisreportProgramsOfSize(
        std::numeric_limits<std::size_t>::max());
    Expect(journal.Save(acknowledged, 4U),
           "a retried Save must succeed after a reported failure");

    persistence::PerformanceJournal recovery;
    const auto status = recovery.Open(&storage, &snapshot);
    Expect(status == persistence::JournalOpenStatus::Loaded
               && snapshot.revision == 4U
               && SamePerformance(snapshot.performance, acknowledged),
           "an acknowledged Save must outrank an earlier record whose Save "
           "reported failure");
}

void TestCommitMarkerRequiresVerifiedBody()
{
    // The marker is the journal's statement that the body is complete. A
    // page that silently failed to program must stop the commit before the
    // marker is written, not rely on the record checksum afterwards.
    MemoryJournalStorage storage;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    const auto previous = MakePerformance(4U);
    Expect(journal.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Empty
               && journal.Save(previous, 5U),
           "unverified-body fixture must save its baseline");

    // The second flash page of the next record's body, in slot 1.
    const std::size_t slot_offset
        = persistence::PerformanceJournal::kRecordBytes;
    storage.DropProgramsInto(slot_offset + 256U, slot_offset + 512U);
    Expect(!journal.Save(MakePerformance(9U), 6U),
           "a silently dropped body page must fail Save");
    bool marker_erased = true;
    for(std::size_t index = 0U; index < 4U; ++index)
        marker_erased
            = marker_erased
              && storage.Bytes()[slot_offset + 1020U + index] == 0xffU;
    Expect(marker_erased,
           "no commit marker may be programmed over an unverified body");

    storage.DropProgramsInto(0U, 0U);
    persistence::PerformanceJournal recovery;
    const auto status = recovery.Open(&storage, &snapshot);
    Expect((status == persistence::JournalOpenStatus::RecoveredPrevious
            || status == persistence::JournalOpenStatus::Loaded)
               && snapshot.revision == 5U
               && SamePerformance(snapshot.performance, previous),
           "an uncommitted record must leave the previous one in force");
}

void TestRevisionMustAdvance()
{
    MemoryJournalStorage storage;
    persistence::PerformanceJournal journal;
    persistence::JournalSnapshot snapshot;
    Expect(journal.Open(&storage, &snapshot)
               == persistence::JournalOpenStatus::Empty
               && journal.Save(MakePerformance(1U), 8U),
           "revision fixture must save initial state");
    const auto before = storage.Bytes();
    Expect(!journal.Save(MakePerformance(2U), 8U)
               && !journal.Save(MakePerformance(2U), 7U)
               && storage.Bytes() == before,
           "durable protocol revision must advance monotonically");
}

} // namespace

int main()
{
    TestEmptyAndExactRoundTrip();
    TestAcknowledgedAuthorityRebootsExactly();
    TestInvalidStateAndStorageFailureFailClosed();
    TestInterruptedBodyAndCommitRestorePrevious();
    TestCorruptNewestFallsBack();
    TestMalformedCommittedRecordsFailClosed();
    TestRolloverAndInterruptedErasePreserveLatest();
    TestFailedDurableSaveCannotOutrankLaterSave();
    TestCommitMarkerRequiresVerifiedBody();
    TestRevisionMustAdvance();
    if(failures == 0)
        std::cout << "performance_journal_tests: pass\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
