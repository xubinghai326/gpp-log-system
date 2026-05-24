#pragma once

#include <ostream>
#include <string>

namespace log_system {

struct Config {
    std::string input_path = "platform_server.log";
    std::string db_path = "platform_metrics.db";
    unsigned int thread_count = 0;
};

void printUsage(const char* program_name, std::ostream& err);
bool parseArgs(int argc, char* argv[], Config& config, std::ostream& err);

}  // namespace log_system
