#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace variasynth
{
namespace platform
{

/**
 * Fixed-capacity single-producer/single-consumer queue.
 *
 * The producer owns head_ and the consumer owns tail_. The release/acquire
 * pairs publish and retire complete trivially-copyable values without locks,
 * allocation, retries, or interrupt masking.
 */
template <typename Value, std::size_t Capacity>
class SpscQueue
{
  public:
    static_assert(Capacity >= 2, "SPSC queue capacity must be at least two");
    static_assert((Capacity & (Capacity - 1U)) == 0U,
                  "SPSC queue capacity must be a power of two");
    static_assert(Capacity <= 0x7fffffffU,
                  "SPSC queue capacity must fit monotonic index distance");
    static_assert(std::is_trivially_copyable<Value>::value,
                  "SPSC queue values must be trivially copyable");
    // uint32_t is unsigned int on the host and unsigned long on the target.
    static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_LONG_LOCK_FREE == 2,
                  "SPSC queue indices must be always lock-free");

    bool Push(const Value& value)
    {
        const uint32_t head = head_.load(std::memory_order_relaxed);
        const uint32_t tail = tail_.load(std::memory_order_acquire);
        if(head - tail >= Capacity)
            return false;

        values_[head & kIndexMask] = value;
        head_.store(head + 1U, std::memory_order_release);
        return true;
    }

    bool Pop(Value& value)
    {
        const uint32_t tail = tail_.load(std::memory_order_relaxed);
        const uint32_t head = head_.load(std::memory_order_acquire);
        if(tail == head)
            return false;

        value = values_[tail & kIndexMask];
        tail_.store(tail + 1U, std::memory_order_release);
        return true;
    }

    /** Consumer-only lookahead; does not retire the returned value. */
    bool Peek(Value& value) const
    {
        const uint32_t tail = tail_.load(std::memory_order_relaxed);
        const uint32_t head = head_.load(std::memory_order_acquire);
        if(tail == head)
            return false;
        value = values_[tail & kIndexMask];
        return true;
    }

    std::size_t Size() const
    {
        const uint32_t head = head_.load(std::memory_order_acquire);
        const uint32_t tail = tail_.load(std::memory_order_acquire);
        const uint32_t size = head - tail;
        return size > Capacity ? Capacity : static_cast<std::size_t>(size);
    }

    std::size_t ConsumerDiscardAll()
    {
        const uint32_t tail = tail_.load(std::memory_order_relaxed);
        const uint32_t head = head_.load(std::memory_order_acquire);
        tail_.store(head, std::memory_order_release);
        const uint32_t discarded = head - tail;
        return discarded > Capacity ? Capacity
                                    : static_cast<std::size_t>(discarded);
    }

  private:
    static constexpr uint32_t kIndexMask
        = static_cast<uint32_t>(Capacity - 1U);

    Value                 values_[Capacity] = {};
    std::atomic<uint32_t> head_{0};
    std::atomic<uint32_t> tail_{0};
};

} // namespace platform
} // namespace variasynth
