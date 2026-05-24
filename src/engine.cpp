#include "log_system/engine.h"

#include <charconv>
#include <cstring>
#include <fcntl.h>
#include <string_view>
#include <sys/mman.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace log_system {

namespace {

using LocalMap = std::unordered_map<std::string_view, std::uint64_t>;

struct ParsedEventView {
    std::string_view log_time;
    std::string_view game_id;
    std::string_view module;
    std::string_view error_code;
    int latency_ms = 0;
};

struct WorkerResult {
    LocalMap error_counts;
    std::vector<ParsedEventView> events;
};

std::vector<std::string_view> splitByPipe(std::string_view line) {
    std::vector<std::string_view> fields;
    fields.reserve(7);

    std::size_t start = 0;
    while (start <= line.size()) {
        const std::size_t pos = line.find('|', start);
        if (pos == std::string_view::npos) {
            fields.emplace_back(line.substr(start));
            break;
        }
        fields.emplace_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return fields;
}

int parseLatency(std::string_view field) {
    int latency = 0;
    const char* begin = field.data();
    const char* end = field.data() + field.size();
    const auto [ptr, ec] = std::from_chars(begin, end, latency);
    if (ec != std::errc() || ptr != end) {
        return 0;
    }
    return latency;
}

void parseChunk(std::string_view chunk, WorkerResult& result) {
    const char* current = chunk.data();
    const char* end = current + chunk.size();

    while (current < end) {
        const char* line_end =
            static_cast<const char*>(std::memchr(current, '\n', static_cast<std::size_t>(end - current)));
        if (line_end == nullptr) {
            line_end = end;
        }

        const std::string_view line(current, static_cast<std::size_t>(line_end - current));
        if (!line.empty() && line.find("|ERROR|") != std::string_view::npos) {
            const std::vector<std::string_view> fields = splitByPipe(line);
            if (fields.size() >= 7) {
                const ParsedEventView event{
                    fields[0],
                    fields[2],
                    fields[3],
                    fields[4],
                    parseLatency(fields[5]),
                };
                result.error_counts[event.error_code]++;
                result.events.push_back(event);
            }
        }

        current = (line_end < end) ? line_end + 1 : end;
    }
}

std::vector<std::string_view> buildAlignedChunks(const char* data,
                                                 std::size_t total_size,
                                                 unsigned int thread_count) {
    std::vector<std::string_view> chunks;
    if (total_size == 0 || thread_count == 0) {
        return chunks;
    }

    chunks.reserve(thread_count);
    const std::size_t base_size = total_size / thread_count;
    std::size_t current_start = 0;

    for (unsigned int index = 0; index < thread_count && current_start < total_size; ++index) {
        if (index == thread_count - 1) {
            chunks.emplace_back(data + current_start, total_size - current_start);
            break;
        }

        std::size_t current_end = current_start + base_size;
        if (current_end >= total_size) {
            chunks.emplace_back(data + current_start, total_size - current_start);
            break;
        }

        while (current_end < total_size && data[current_end] != '\n') {
            ++current_end;
        }

        chunks.emplace_back(data + current_start, current_end - current_start);
        current_start = (current_end < total_size) ? current_end + 1 : total_size;
    }

    return chunks;
}

}  // namespace

bool processLogFile(const std::string& input_path,
                    unsigned int thread_count,
                    ProcessingResult& result,
                    std::string& error_message) {
    result = {};
    error_message.clear();

    if (thread_count == 0) {
        thread_count = std::thread::hardware_concurrency();
        if (thread_count == 0) {
            thread_count = 4;
        }
    }

    const int fd = open(input_path.c_str(), O_RDONLY);
    if (fd == -1) {
        error_message = "日志文件不存在: " + input_path;
        return false;
    }

    struct stat file_stat {};
    if (fstat(fd, &file_stat) != 0) {
        error_message = "读取文件元数据失败: " + std::string(std::strerror(errno));
        close(fd);
        return false;
    }

    if (file_stat.st_size == 0) {
        error_message = "日志文件为空，无法分析。";
        close(fd);
        return false;
    }

    const std::size_t total_size = static_cast<std::size_t>(file_stat.st_size);
    const void* mapped = mmap(nullptr, total_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (mapped == MAP_FAILED) {
        error_message = "mmap 失败: " + std::string(std::strerror(errno));
        close(fd);
        return false;
    }

    const char* mmap_data = static_cast<const char*>(mapped);
    const std::vector<std::string_view> chunks =
        buildAlignedChunks(mmap_data, total_size, thread_count);

    std::vector<WorkerResult> worker_results(chunks.size());
    std::vector<std::thread> threads;
    threads.reserve(chunks.size());

    for (std::size_t index = 0; index < chunks.size(); ++index) {
        threads.emplace_back(parseChunk, chunks[index], std::ref(worker_results[index]));
    }
    for (auto& thread : threads) {
        thread.join();
    }

    std::size_t total_events = 0;
    for (const auto& worker_result : worker_results) {
        total_events += worker_result.events.size();
    }

    result.file_size_bytes = total_size;
    result.worker_count = static_cast<unsigned int>(chunks.size());
    result.events.reserve(total_events);

    for (const auto& worker_result : worker_results) {
        for (const auto& [error_view, count] : worker_result.error_counts) {
            result.error_counts[std::string(error_view)] += count;
        }
        for (const auto& event : worker_result.events) {
            result.events.push_back(ErrorEvent{
                std::string(event.log_time),
                std::string(event.game_id),
                std::string(event.module),
                std::string(event.error_code),
                event.latency_ms,
            });
        }
    }

    munmap(const_cast<char*>(mmap_data), total_size);
    close(fd);
    return true;
}

}  // namespace log_system
