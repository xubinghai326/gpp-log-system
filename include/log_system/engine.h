#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace log_system {

struct ErrorEvent {
    std::string log_time;
    std::string game_id;
    std::string module;
    std::string error_code;
    int latency_ms = 0;
};

using ErrorCountMap = std::unordered_map<std::string, std::uint64_t>;

struct ProcessingResult {
    ErrorCountMap error_counts;
    std::vector<ErrorEvent> events;
    std::size_t file_size_bytes = 0;
    unsigned int worker_count = 0;
};

bool processLogFile(const std::string& input_path,
                    unsigned int thread_count,
                    ProcessingResult& result,
                    std::string& error_message);

}  // namespace log_system
