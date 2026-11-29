#pragma once

#include <atomic>
#include <cstdint>
#include <type_traits>

namespace variasynth
{
namespace platform
{

/**
 * One-slot single-producer/single-consumer request/result exchange.
 *
 * The large request is published once and consumed by reference, so an audio
 * callback never copies it onto its stack. The producer cannot reuse storage
 * until it has observed and released the matching result. Every operation is
 * fixed-cost and contains no retry loop.
 */
template <typename Request, typename Result>
class RequestResponseMailbox
{
  public:
    static_assert(std::is_trivially_copyable<Request>::value,
                  "mailbox requests must be trivially copyable");
    static_assert(std::is_trivially_copyable<Result>::value,
                  "mailbox results must be trivially copyable");
    static_assert(ATOMIC_CHAR_LOCK_FREE == 2,
                  "mailbox state must be always lock-free");

    bool ProducerSubmit(const Request& request)
    {
        if(state_.load(std::memory_order_acquire) != kIdle)
            return false;
        request_ = request;
        state_.store(kRequestReady, std::memory_order_release);
        return true;
    }

    bool ProducerCancelSubmitted()
    {
        uint8_t expected = kRequestReady;
        return state_.compare_exchange_strong(expected,
                                              kIdle,
                                              std::memory_order_acq_rel,
                                              std::memory_order_acquire);
    }

    bool ConsumerAcquire(const Request** request)
    {
        if(request == nullptr)
            return false;
        uint8_t expected = kRequestReady;
        if(!state_.compare_exchange_strong(expected,
                                           kConsumerOwned,
                                           std::memory_order_acq_rel,
                                           std::memory_order_acquire))
            return false;
        *request = &request_;
        return true;
    }

    bool ConsumerPublish(const Result& result)
    {
        if(state_.load(std::memory_order_acquire) != kConsumerOwned)
            return false;
        result_ = result;
        state_.store(kResultReady, std::memory_order_release);
        return true;
    }

    bool ProducerAcquireResult(const Request** request, Result* result) const
    {
        if(request == nullptr || result == nullptr
           || state_.load(std::memory_order_acquire) != kResultReady)
            return false;
        *request = &request_;
        *result  = result_;
        return true;
    }

    bool ProducerReleaseResult()
    {
        if(state_.load(std::memory_order_acquire) != kResultReady)
            return false;
        state_.store(kIdle, std::memory_order_release);
        return true;
    }

    bool Busy() const
    {
        return state_.load(std::memory_order_acquire) != kIdle;
    }

  private:
    static constexpr uint8_t kIdle          = 0U;
    static constexpr uint8_t kRequestReady  = 1U;
    static constexpr uint8_t kConsumerOwned = 2U;
    static constexpr uint8_t kResultReady   = 3U;

    Request              request_ = {};
    Result               result_  = {};
    std::atomic<uint8_t> state_{kIdle};
};

} // namespace platform
} // namespace variasynth
