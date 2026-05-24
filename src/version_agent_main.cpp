#include <filesystem>
#include <iostream>
#include <string>

#include "log_system/agent/version_agent.h"
#include "log_system/engine.h"

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    const std::string base_dir =
        argc >= 2 ? argv[1] : "agent/input";

    const fs::path input_dir(base_dir);
    const fs::path old_log = input_dir / "old_version.log";
    const fs::path new_log = input_dir / "new_version.log";
    const fs::path config_csv = input_dir / "config_risks.csv";
    const fs::path feedback_txt = input_dir / "player_feedbacks.txt";
    const fs::path output_dir = "agent/output";
    const fs::path text_output_path = output_dir / "version_anomaly_report.txt";
    const fs::path json_output_path = output_dir / "version_anomaly_report.json";
    const fs::path ops_output_path = output_dir / "version_ops_ticket_summary.txt";

    log_system::ProcessingResult old_result;
    log_system::ProcessingResult new_result;
    std::string error_message;

    if (!log_system::processLogFile(old_log.string(), 4, old_result, error_message)) {
        std::cerr << "旧版本日志分析失败: " << error_message << "\n";
        return 1;
    }

    if (!log_system::processLogFile(new_log.string(), 4, new_result, error_message)) {
        std::cerr << "新版本日志分析失败: " << error_message << "\n";
        return 1;
    }

    std::vector<log_system::agent::ConfigRisk> config_risks;
    if (!log_system::agent::loadConfigRisks(config_csv.string(), config_risks, error_message)) {
        std::cerr << error_message << "\n";
        return 1;
    }

    std::vector<std::string> feedbacks;
    if (!log_system::agent::loadPlayerFeedbacks(feedback_txt.string(), feedbacks, error_message)) {
        std::cerr << error_message << "\n";
        return 1;
    }

    const log_system::agent::VersionComparisonInput input{
        old_result,
        new_result,
        config_risks,
        feedbacks,
        "1.2.9",
        "1.3.0",
    };

    const auto report = log_system::agent::analyzeVersionAnomaly(input);
    fs::create_directories(output_dir);
    if (!log_system::agent::writeVersionReport(report, text_output_path.string(), error_message)) {
        std::cerr << error_message << "\n";
        return 1;
    }
    if (!log_system::agent::writeVersionReportJson(report, json_output_path.string(), error_message)) {
        std::cerr << error_message << "\n";
        return 1;
    }
    if (!log_system::agent::writeOpsTicketSummary(report, ops_output_path.string(), error_message)) {
        std::cerr << error_message << "\n";
        return 1;
    }

    std::cout << "[AI-Agent] " << report.summary << "\n";
    std::cout << "[AI-Agent] 风险等级: " << report.risk_level << "\n";
    std::cout << "[AI-Agent] 疑似问题模块: " << report.suspected_module << "\n";
    std::cout << "✅ 文本报告: " << text_output_path.string() << "\n";
    std::cout << "✅ JSON报告: " << json_output_path.string() << "\n";
    std::cout << "✅ 运营工单摘要: " << ops_output_path.string() << "\n";
    return 0;
}
