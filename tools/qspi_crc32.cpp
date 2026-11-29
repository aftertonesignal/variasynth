#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>

namespace
{

constexpr uint64_t kEraseSectorBytes = 64ULL * 1024ULL;
// The Daisy alternate exposes 7,936 KiB after its reserved boot sectors. The
// final 64 KiB is Variasynth's separately owned persistent control partition.
constexpr uint64_t kQspiCapacityBytes = 7872ULL * 1024ULL;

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

bool AttestedBytesForImage(uint64_t image_bytes,
                           uint64_t& attested_bytes)
{
    if(image_bytes == 0ULL || image_bytes > kQspiCapacityBytes)
        return false;
    attested_bytes
        = ((image_bytes + kEraseSectorBytes - 1ULL)
           / kEraseSectorBytes)
          * kEraseSectorBytes;
    return attested_bytes != 0ULL
           && attested_bytes <= kQspiCapacityBytes;
}

bool SelfTest()
{
    static constexpr char test_vector[] = "123456789";
    uint32_t crc = 0xffffffffUL;
    for(char byte : test_vector)
    {
        if(byte == '\0')
            break;
        crc = UpdateCrc32(crc, static_cast<uint8_t>(byte));
    }
    uint64_t attested_bytes = 0ULL;
    return (crc ^ 0xffffffffUL) == 0xcbf43926UL
           && !AttestedBytesForImage(0ULL, attested_bytes)
           && AttestedBytesForImage(1ULL, attested_bytes)
           && attested_bytes == kEraseSectorBytes
           && AttestedBytesForImage(kQspiCapacityBytes,
                                    attested_bytes)
           && attested_bytes == kQspiCapacityBytes
           && !AttestedBytesForImage(kQspiCapacityBytes + 1ULL,
                                     attested_bytes);
}

bool MeasureFile(const std::string& path,
                 uint64_t&          image_bytes,
                 uint64_t&          attested_bytes,
                 uint32_t&          result)
{
    std::ifstream input(path, std::ios::binary);
    if(!input)
        return false;

    input.seekg(0, std::ios::end);
    const std::streamoff end = input.tellg();
    if(end <= 0)
        return false;
    image_bytes = static_cast<uint64_t>(end);
    if(!AttestedBytesForImage(image_bytes, attested_bytes))
        return false;

    input.seekg(0, std::ios::beg);
    uint32_t crc = 0xffffffffUL;
    char     buffer[4096];
    uint64_t consumed = 0ULL;
    while(input && consumed < image_bytes)
    {
        input.read(buffer, sizeof(buffer));
        const std::streamsize count = input.gcount();
        if(count <= 0)
            break;
        for(std::streamsize index = 0; index < count; ++index)
            crc = UpdateCrc32(
                crc, static_cast<uint8_t>(buffer[index]));
        consumed += static_cast<uint64_t>(count);
    }
    if(consumed != image_bytes)
        return false;

    for(uint64_t index = image_bytes; index < attested_bytes; ++index)
        crc = UpdateCrc32(crc, 0xffU);
    result = crc ^ 0xffffffffUL;
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    if(argc == 2 && std::string(argv[1]) == "--self-test")
    {
        if(!SelfTest())
        {
            std::cerr << "CRC-32/ISO-HDLC self-test failed\n";
            return EXIT_FAILURE;
        }
        std::cout << "CRC-32/ISO-HDLC self-test passed\n";
        return EXIT_SUCCESS;
    }
    if(argc != 2)
    {
        std::cerr << "Usage: qspi_crc32 <application.bin> | --self-test\n";
        return EXIT_FAILURE;
    }

    uint64_t image_bytes    = 0ULL;
    uint64_t attested_bytes = 0ULL;
    uint32_t crc            = 0U;
    if(!MeasureFile(argv[1], image_bytes, attested_bytes, crc))
    {
        std::cerr << "Unable to measure QSPI application image: "
                  << argv[1] << '\n';
        return EXIT_FAILURE;
    }

    std::cout << "image_bytes=" << image_bytes << '\n';
    std::cout << "attested_bytes=" << attested_bytes << '\n';
    std::cout << "crc32=0x" << std::hex << std::setw(8)
              << std::setfill('0') << crc << std::dec << '\n';
    std::cout << "cc92=66\n";
    std::cout << "cc93=" << (crc & 0x7fU) << '\n';
    std::cout << "cc94=" << ((crc >> 7U) & 0x7fU) << '\n';
    std::cout << "cc95=" << ((crc >> 14U) & 0x7fU) << '\n';
    std::cout << "cc96=" << ((crc >> 21U) & 0x7fU) << '\n';
    std::cout << "cc97=" << ((crc >> 28U) & 0x0fU) << '\n';
    return EXIT_SUCCESS;
}
