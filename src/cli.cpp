#include "log_system/cli.h"

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <thread>

namespace log_system {

namespace {

bool parseUnsigned(const char* text, unsigned int& value) {
    char* end = nullptr;
    errno = 0;
    const unsigned long parsed = std::strtoul(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || parsed == 0 ||
        parsed > std::numeric_limits<unsigned int>::max()) {
        return false;
    }
    value = static_cast<unsigned int>(parsed);
    return true;
}

}  // namespace

void printUsage(const char* program_name, std::ostream& err) {
    err << "用法: " << program_name << " [log_file] [db_file] [thread_count]\n"
        << "示例: " << program_name << " platform_server.log platform_metrics.db 8\n";
}

bool parseArgs(int argc, char* argv[], Config& config, std::ostream& err) {
    if (config.thread_count == 0) {
        config.thread_count = std::thread::hardware_concurrency();
        if (config.thread_count == 0) {
            config.thread_count = 4;
        }
    }

    if (argc > 4) {
        printUsage(argv[0], err);
        return false;
    }
    if (argc >= 2) {
        config.input_path = argv[1];
    }
    if (argc >= 3) {
        config.db_path = argv[2];
    }
    if (argc == 4 && !parseUnsigned(argv[3], config.thread_count)) {
        err << "线程数必须是正整数。\n";
        return false;
    }
    return true;
}

}  // namespace log_system
