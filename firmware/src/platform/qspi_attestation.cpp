#include <cstddef>
#include <cstdint>

#include "tusb.h"

#ifndef VARIASYNTH_BOOT_EXECUTION_ORIGIN
#error "QSPI attestation requires the boot-managed execution origin"
#endif

extern "C"
{
extern void* _sidata;
extern void* _sdata;
extern void* _edata;
}

namespace
{

constexpr uintptr_t kQspiApplicationOrigin = 0x90040000UL;
// The final aligned 64 KiB block is the persistent control partition and is
// deliberately excluded from application identity.
constexpr uintptr_t kQspiApplicationEnd    = 0x907f0000UL;
constexpr uint32_t  kQspiEraseSectorBytes  = 64U * 1024U;
constexpr uint8_t   kAttestationMarker     = 66U;

struct QspiAttestationState
{
    uint32_t crc             = 0U;
    uint32_t byte_count      = 0U;
    uint32_t last_frame_tick = 0U;
    uint8_t  message_index   = 0U;
    bool     valid           = false;
};

__attribute__((section(".dtcmram_bss")))
QspiAttestationState qspi_attestation;

uint32_t UpdateCrc32(uint32_t crc, uint8_t byte)
{
    crc ^= byte;
    for(uint8_t bit = 0U; bit < 8U; ++bit)
    {
        const uint32_t reflected_polynomial
            = (crc & 1U) != 0U ? 0xedb88320UL : 0U;
        crc = (crc >> 1U) ^ reflected_polynomial;
    }
    return crc;
}

bool ComputeQspiAttestation(uint32_t& crc, uint32_t& byte_count)
{
    const uintptr_t data_begin
        = reinterpret_cast<uintptr_t>(&_sdata);
    const uintptr_t data_end
        = reinterpret_cast<uintptr_t>(&_edata);
    const uintptr_t data_load
        = reinterpret_cast<uintptr_t>(&_sidata);
    if(data_end < data_begin)
        return false;

    const uintptr_t data_bytes = data_end - data_begin;
    if(data_load > UINTPTR_MAX - data_bytes)
        return false;
    const uintptr_t image_end = data_load + data_bytes;
    constexpr uintptr_t execution_origin
        = VARIASYNTH_BOOT_EXECUTION_ORIGIN;
    if(image_end <= execution_origin)
        return false;

    const uintptr_t image_bytes = image_end - execution_origin;
    if(image_bytes > UINT32_MAX
       || image_bytes > UINTPTR_MAX - (kQspiEraseSectorBytes - 1U))
        return false;
    const uintptr_t rounded_bytes
        = (image_bytes + (kQspiEraseSectorBytes - 1U))
          & ~(static_cast<uintptr_t>(kQspiEraseSectorBytes) - 1U);
    if(rounded_bytes == 0U
       || rounded_bytes > kQspiApplicationEnd - kQspiApplicationOrigin)
        return false;

    const volatile uint8_t* const storage
        = reinterpret_cast<const volatile uint8_t*>(
            kQspiApplicationOrigin);
    uint32_t measured = 0xffffffffUL;
    for(uintptr_t index = 0U; index < rounded_bytes; ++index)
        measured = UpdateCrc32(measured, storage[index]);

    crc        = measured ^ 0xffffffffUL;
    byte_count = static_cast<uint32_t>(rounded_bytes);
    return true;
}

bool TrySendMidiCc(uint8_t controller, uint8_t value)
{
    const uint8_t message[3] = {0xbf, controller, value};
    return tud_midi_stream_write(0, message, sizeof(message))
           == sizeof(message);
}

} // namespace

extern "C" void VariasynthQspiAttestationInit()
{
    qspi_attestation.crc             = 0U;
    qspi_attestation.byte_count      = 0U;
    qspi_attestation.last_frame_tick = 0U;
    qspi_attestation.message_index   = 0U;
    qspi_attestation.valid           = false;
    qspi_attestation.valid = ComputeQspiAttestation(
        qspi_attestation.crc, qspi_attestation.byte_count);
}

extern "C" void VariasynthQspiAttestationPump(uint32_t now)
{
    if(!tud_midi_mounted()
       || (qspi_attestation.message_index == 0U
           && now - qspi_attestation.last_frame_tick < 250U))
        return;

    while(qspi_attestation.message_index < 6U)
    {
        const uint8_t controller
            = static_cast<uint8_t>(92U + qspi_attestation.message_index);
        uint8_t value = 0U;
        switch(qspi_attestation.message_index)
        {
            case 0U:
                value = qspi_attestation.valid ? kAttestationMarker : 0U;
                break;
            case 1U:
                value = static_cast<uint8_t>(
                    qspi_attestation.crc & 0x7fU);
                break;
            case 2U:
                value = static_cast<uint8_t>(
                    (qspi_attestation.crc >> 7U) & 0x7fU);
                break;
            case 3U:
                value = static_cast<uint8_t>(
                    (qspi_attestation.crc >> 14U) & 0x7fU);
                break;
            case 4U:
                value = static_cast<uint8_t>(
                    (qspi_attestation.crc >> 21U) & 0x7fU);
                break;
            case 5U:
                value = static_cast<uint8_t>(
                    (qspi_attestation.crc >> 28U) & 0x0fU);
                break;
            default: return;
        }
        if(!TrySendMidiCc(controller, value))
            return;
        ++qspi_attestation.message_index;
    }

    qspi_attestation.message_index   = 0U;
    qspi_attestation.last_frame_tick = now;
}
