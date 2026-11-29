#include "ready_file.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

int main()
{
    char directory[] = "ready-file-test.XXXXXX";
    if(::mkdtemp(directory) == nullptr)
    {
        std::cerr << "FAIL: temporary readiness directory could not be created\n";
        return EXIT_FAILURE;
    }

    const std::string path = std::string(directory) + "/receiver.ready";
    const bool first = variasynth::tools::SignalReady(path);
    const bool second = variasynth::tools::SignalReady(path);
    std::ifstream marker(path);
    std::string value;
    std::getline(marker, value);
    const bool cleanup_file = ::unlink(path.c_str()) == 0;
    const bool cleanup_directory = ::rmdir(directory) == 0;

    if(!first || second || value != "ready" || !cleanup_file
       || !cleanup_directory)
    {
        std::cerr << "FAIL: readiness publication must be atomic and refuse "
                     "an existing marker\n";
        return EXIT_FAILURE;
    }
    std::cout << "Readiness-file tests passed\n";
    return EXIT_SUCCESS;
}
