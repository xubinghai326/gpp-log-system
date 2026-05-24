#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>

#include "log_system/cli.h"
#include "log_system/database.h"
#include "log_system/engine.h"

int main(int argc, char* argv[]) {
    log_system::Config config;
    if (!log_system::parseArgs(argc, argv, config, std::cerr)) {
        return 1;
    }

    const auto start_time = std::chrono::high_resolution_clock::now();

    log_system::ProcessingResult result;
    std::string error_message;
    if (!log_system::processLogFile(config.input_path, config.thread_count, result, error_message)) {
        std::cerr << error_message << "\n";
        return 1;
    }

    if (!log_system::saveToDatabase(config.db_path, result, error_message)) {
        std::cerr << "写入数据库失败: " << error_message << "\n";
        return 1;
    }

    const auto end_time = std::chrono::high_resolution_clock::now();
    const std::chrono::duration<double, std::milli> elapsed = end_time - start_time;
    const double file_size_mb =
        static_cast<double>(result.file_size_bytes) / (1024.0 * 1024.0);

    std::cout << "[INFO] 载入日志文件: " << config.input_path << "\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "[INFO] 文件大小: " << file_size_mb << " MB\n";
    std::cout << "[INFO] 启动工作线程: " << result.worker_count << "\n";
    std::cout << "[INFO] 错误事件总数: " << result.events.size() << "\n";
    std::cout << "[INFO] 错误码种类数: " << result.error_counts.size() << "\n";
    std::cout << "✅ 结构化数据已落盘至 " << config.db_path
              << " ，总计耗时: " << elapsed.count() << " ms\n";
    return 0;
}
