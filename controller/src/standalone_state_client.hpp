#pragma once

#include <juce_events/juce_events.h>

#include <atomic>
#include <cstdint>
#include <memory>

namespace variasynth
{
struct Program;
struct PerformanceState;

namespace protocol
{
struct Frame;
}

namespace controller
{

/**
 * Message-thread owner for the Standalone application's device-authoritative
 * state session. This class is never called from AudioProcessor::processBlock.
 * It opens one unique Variasynth Analog source/destination pair, performs the
 * ordinary capability/query sequence, and then proves the maximum 848-byte
 * outbound request without mutating device state.
 */
class StandaloneStateClient final : private juce::Timer
{
  public:
    enum class Status : uint8_t
    {
        Stopped,
        Searching,
        Connecting,
        VerifyingMaximumFrame,
        Ready,
        UpdatingProgram,
        UpdatingPerformance,
        Reconciling,
        NoDevice,
        AmbiguousDevice,
        TransportError,
        ProtocolError,
        TimedOut,
    };

    StandaloneStateClient();
    ~StandaloneStateClient() override;

    void Start();
    void Reconnect();
    void Stop();

    Status CurrentStatus() const
    {
        return status_.load(std::memory_order_acquire);
    }
    uint64_t Revision() const
    {
        return revision_.load(std::memory_order_acquire);
    }
    uint32_t Fingerprint() const
    {
        return fingerprint_.load(std::memory_order_acquire);
    }
    uint32_t RejectedTransfers() const
    {
        return rejected_.load(std::memory_order_acquire);
    }

    bool ReadProgram(uint8_t part, Program* output) const;
    bool RequestProgram(uint8_t part, const Program& proposal);
    bool ReadPerformance(PerformanceState* output) const;
    bool RequestPerformance(const PerformanceState& proposal);

    static bool PacketizationSelfTest();

  private:
    void timerCallback() override;
    void TryOpen();
    void DrainFrames();
    void HandleProtocolFrame(const protocol::Frame& frame);
    void BeginMaximumProbe();
    void BeginReconciliation();
    void PublishReady();
    void Fail(Status status);
    void SetDeadline();

    static constexpr uint32_t kProtocolTimeoutMilliseconds = 5000U;
    static constexpr uint32_t kSearchIntervalMilliseconds = 1000U;
    static constexpr uint32_t kServiceIntervalMilliseconds = 20U;
    static constexpr uint32_t kReadyPollMilliseconds = 500U;
    /** Pause before repeating a query the device declined as Busy. */
    static constexpr uint32_t kBusyRetryMilliseconds = 100U;

    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::atomic<Status> status_{Status::Stopped};
    std::atomic<uint64_t> revision_{0U};
    std::atomic<uint32_t> fingerprint_{0U};
    std::atomic<uint32_t> rejected_{0U};

    StandaloneStateClient(const StandaloneStateClient&) = delete;
    StandaloneStateClient& operator=(const StandaloneStateClient&) = delete;
};

} // namespace controller
} // namespace variasynth
