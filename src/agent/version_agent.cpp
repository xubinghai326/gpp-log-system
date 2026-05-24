#include "log_system/agent/version_agent.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_map>

namespace log_system::agent {

namespace {

std::vector<std::string> splitLine(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream stream(line);
    std::string cell;
    while (std::getline(stream, cell, ',')) {
        parts.push_back(cell);
    }
    return parts;
}

std::string trim(const std::string& value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return "";
    }
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

std::string escapeJson(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size() + 8);
    for (char ch : value) {
        switch (ch) {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }
    return escaped;
}

std::vector<ErrorDelta> buildErrorDeltas(const ProcessingResult& old_result,
                                         const ProcessingResult& new_result) {
    std::unordered_map<std::string, int> old_counts;
    for (const auto& [code, count] : old_result.error_counts) {
        old_counts[code] = static_cast<int>(count);
    }

    std::vector<ErrorDelta> deltas;
    deltas.reserve(new_result.error_counts.size());
    for (const auto& [code, count] : new_result.error_counts) {
        const int new_count = static_cast<int>(count);
        const int old_count = old_counts.count(code) ? old_counts[code] : 0;
        const int delta = new_count - old_count;
        const double growth_ratio = old_count == 0 ? (new_count > 0 ? 999.0 : 0.0)
                                                   : static_cast<double>(new_count) / static_cast<double>(old_count);
        deltas.push_back(ErrorDelta{code, old_count, new_count, delta, growth_ratio});
    }

    std::sort(deltas.begin(), deltas.end(), [](const ErrorDelta& lhs, const ErrorDelta& rhs) {
        if (lhs.delta != rhs.delta) {
            return lhs.delta > rhs.delta;
        }
        return lhs.growth_ratio > rhs.growth_ratio;
    });
    return deltas;
}

std::vector<ModuleInsight> buildModuleInsights(const ProcessingResult& old_result,
                                               const ProcessingResult& new_result) {
    struct ModuleStat {
        int count = 0;
        long long latency_sum = 0;
    };

    std::unordered_map<std::string, ModuleStat> old_stats;
    std::unordered_map<std::string, ModuleStat> new_stats;

    for (const auto& event : old_result.events) {
        auto& stat = old_stats[event.module];
        stat.count += 1;
        stat.latency_sum += event.latency_ms;
    }
    for (const auto& event : new_result.events) {
        auto& stat = new_stats[event.module];
        stat.count += 1;
        stat.latency_sum += event.latency_ms;
    }

    std::vector<ModuleInsight> modules;
    modules.reserve(new_stats.size());
    for (const auto& [module, stat] : new_stats) {
        const int old_count = old_stats.count(module) ? old_stats[module].count : 0;
        const int new_count = stat.count;
        const int delta = new_count - old_count;
        const double avg_latency =
            new_count == 0 ? 0.0 : static_cast<double>(stat.latency_sum) / static_cast<double>(new_count);
        modules.push_back(ModuleInsight{module, old_count, new_count, delta, avg_latency});
    }

    std::sort(modules.begin(), modules.end(), [](const ModuleInsight& lhs, const ModuleInsight& rhs) {
        if (lhs.delta != rhs.delta) {
            return lhs.delta > rhs.delta;
        }
        return lhs.avg_latency_ms > rhs.avg_latency_ms;
    });
    return modules;
}

std::vector<FeedbackCluster> clusterFeedbacks(const std::vector<std::string>& feedbacks) {
    std::unordered_map<std::string, FeedbackCluster> clusters;
    for (const auto& feedback : feedbacks) {
        std::string topic = "general_negative";
        if (feedback.find("闪退") != std::string::npos || feedback.find("crash") != std::string::npos) {
            topic = "crash_feedback";
        } else if (feedback.find("卡死") != std::string::npos || feedback.find("黑屏") != std::string::npos) {
            topic = "freeze_feedback";
        } else if (feedback.find("补偿") != std::string::npos || feedback.find("数值") != std::string::npos) {
            topic = "compensation_feedback";
        }

        auto& cluster = clusters[topic];
        cluster.topic = topic;
        cluster.count += 1;
        if (cluster.samples.size() < 3) {
          cluster.samples.push_back(feedback);
        }
    }

    std::vector<FeedbackCluster> result;
    result.reserve(clusters.size());
    for (auto& [_, cluster] : clusters) {
        result.push_back(cluster);
    }
    std::sort(result.begin(), result.end(), [](const FeedbackCluster& lhs, const FeedbackCluster& rhs) {
        return lhs.count > rhs.count;
    });
    return result;
}

std::string inferRiskLevel(const std::vector<ErrorDelta>& deltas,
                           const std::vector<ConfigRisk>& config_risks,
                           const std::vector<FeedbackCluster>& clusters) {
    const int top_delta = deltas.empty() ? 0 : deltas.front().delta;
    const bool has_critical_config =
        std::any_of(config_risks.begin(), config_risks.end(), [](const ConfigRisk& risk) {
            return risk.severity == "critical" || risk.severity == "high";
        });
    const int crash_feedback_count =
        clusters.empty() ? 0 : (clusters.front().topic == "crash_feedback" ? clusters.front().count : 0);

    if (top_delta >= 20 || has_critical_config || crash_feedback_count >= 3) {
        return "P0";
    }
    if (top_delta >= 8) {
        return "P1";
    }
    return "P2";
}

std::vector<std::string> buildRepairSuggestions(const VersionAnomalyReport& report) {
    std::vector<std::string> suggestions;
    if (!report.hot_modules.empty()) {
        suggestions.push_back("优先检查模块 " + report.hot_modules.front().module + " 的版本改动、异常堆栈与资源加载路径。");
    }
    for (const auto& risk : report.major_config_risks) {
        suggestions.push_back("核查配置 " + risk.config_type + ":" + risk.config_key + " ，问题为 " + risk.issue +
                              " ，建议 " + risk.suggested_fix + "。");
    }
    if (!report.feedback_clusters.empty()) {
        suggestions.push_back("同步客服与社区团队，围绕 " + report.feedback_clusters.front().topic +
                              " 建立统一回复口径，并持续观察反馈趋势。");
    }
    suggestions.push_back("对比旧版本与新版本同模块日志分布，必要时执行灰度回滚或关闭问题开关。");
    return suggestions;
}

}  // namespace

bool loadConfigRisks(const std::string& input_path,
                     std::vector<ConfigRisk>& config_risks,
                     std::string& error_message) {
    config_risks.clear();
    error_message.clear();

    std::ifstream file(input_path);
    if (!file.is_open()) {
        error_message = "无法打开配置风险文件: " + input_path;
        return false;
    }

    std::string line;
    bool first_line = true;
    while (std::getline(file, line)) {
        if (first_line) {
            first_line = false;
            continue;
        }
        if (trim(line).empty()) {
            continue;
        }
        const auto fields = splitLine(line);
        if (fields.size() < 5) {
            error_message = "配置风险文件格式错误: " + line;
            return false;
        }
        config_risks.push_back(ConfigRisk{
            trim(fields[0]),
            trim(fields[1]),
            trim(fields[2]),
            trim(fields[3]),
            trim(fields[4]),
        });
    }
    return true;
}

bool loadPlayerFeedbacks(const std::string& input_path,
                         std::vector<std::string>& feedbacks,
                         std::string& error_message) {
    feedbacks.clear();
    error_message.clear();

    std::ifstream file(input_path);
    if (!file.is_open()) {
        error_message = "无法打开玩家反馈文件: " + input_path;
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        const auto content = trim(line);
        if (!content.empty()) {
            feedbacks.push_back(content);
        }
    }
    return true;
}

VersionAnomalyReport analyzeVersionAnomaly(const VersionComparisonInput& input) {
    VersionAnomalyReport report;
    report.old_version_tag = input.old_version_tag;
    report.new_version_tag = input.new_version_tag;
    report.top_error_deltas = buildErrorDeltas(input.old_version, input.new_version);
    report.hot_modules = buildModuleInsights(input.old_version, input.new_version);
    report.major_config_risks = input.config_risks;
    report.feedback_clusters = clusterFeedbacks(input.player_feedbacks);
    report.suspected_module = report.hot_modules.empty() ? "unknown" : report.hot_modules.front().module;
    report.risk_level =
        inferRiskLevel(report.top_error_deltas, report.major_config_risks, report.feedback_clusters);

    std::ostringstream summary;
    summary << "版本 " << input.new_version_tag << " 相比 " << input.old_version_tag
            << " 出现明显异常，疑似核心问题模块为 " << report.suspected_module
            << " ，风险等级评估为 " << report.risk_level << "。";
    report.summary = summary.str();
    report.repair_suggestions = buildRepairSuggestions(report);
    return report;
}

bool writeVersionReport(const VersionAnomalyReport& report,
                        const std::string& output_path,
                        std::string& error_message) {
    error_message.clear();
    std::ofstream file(output_path);
    if (!file.is_open()) {
        error_message = "无法写入异常分析报告: " + output_path;
        return false;
    }

    file << "AI版本异常分析报告\n";
    file << "====================\n\n";
    file << "摘要: " << report.summary << "\n";
    file << "风险等级: " << report.risk_level << "\n";
    file << "疑似问题模块: " << report.suspected_module << "\n\n";

    file << "1. Top异常错误码变化\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(report.top_error_deltas.size(), 5); ++i) {
        const auto& delta = report.top_error_deltas[i];
        file << "  - " << delta.error_code << ": old=" << delta.old_count
             << ", new=" << delta.new_count << ", delta=" << delta.delta
             << ", growth=" << std::fixed << std::setprecision(2) << delta.growth_ratio << "x\n";
    }

    file << "\n2. 热点模块\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(report.hot_modules.size(), 5); ++i) {
        const auto& module = report.hot_modules[i];
        file << "  - " << module.module << ": delta=" << module.delta
             << ", avg_latency=" << std::fixed << std::setprecision(2) << module.avg_latency_ms << " ms\n";
    }

    file << "\n3. 配置风险\n";
    for (const auto& risk : report.major_config_risks) {
        file << "  - [" << risk.severity << "] " << risk.config_type << ":" << risk.config_key
             << " -> " << risk.issue << " | 建议: " << risk.suggested_fix << "\n";
    }

    file << "\n4. 玩家反馈聚类\n";
    for (const auto& cluster : report.feedback_clusters) {
        file << "  - " << cluster.topic << " (" << cluster.count << ")\n";
        for (const auto& sample : cluster.samples) {
            file << "      * " << sample << "\n";
        }
    }

    file << "\n5. 修复建议\n";
    for (const auto& suggestion : report.repair_suggestions) {
        file << "  - " << suggestion << "\n";
    }
    return true;
}

bool writeVersionReportJson(const VersionAnomalyReport& report,
                            const std::string& output_path,
                            std::string& error_message) {
    error_message.clear();
    std::ofstream file(output_path);
    if (!file.is_open()) {
        error_message = "无法写入 JSON 异常分析报告: " + output_path;
        return false;
    }

    file << "{\n";
    file << "  \"report_type\": \"version_anomaly\",\n";
    file << "  \"old_version\": \"" << escapeJson(report.old_version_tag) << "\",\n";
    file << "  \"new_version\": \"" << escapeJson(report.new_version_tag) << "\",\n";
    file << "  \"summary\": \"" << escapeJson(report.summary) << "\",\n";
    file << "  \"risk_level\": \"" << escapeJson(report.risk_level) << "\",\n";
    file << "  \"suspected_module\": \"" << escapeJson(report.suspected_module) << "\",\n";

    file << "  \"top_error_deltas\": [\n";
    for (std::size_t i = 0; i < report.top_error_deltas.size(); ++i) {
        const auto& delta = report.top_error_deltas[i];
        file << "    {\n";
        file << "      \"error_code\": \"" << escapeJson(delta.error_code) << "\",\n";
        file << "      \"old_count\": " << delta.old_count << ",\n";
        file << "      \"new_count\": " << delta.new_count << ",\n";
        file << "      \"delta\": " << delta.delta << ",\n";
        file << "      \"growth_ratio\": " << std::fixed << std::setprecision(2) << delta.growth_ratio << "\n";
        file << "    }" << (i + 1 < report.top_error_deltas.size() ? "," : "") << "\n";
    }
    file << "  ],\n";

    file << "  \"hot_modules\": [\n";
    for (std::size_t i = 0; i < report.hot_modules.size(); ++i) {
        const auto& module = report.hot_modules[i];
        file << "    {\n";
        file << "      \"module\": \"" << escapeJson(module.module) << "\",\n";
        file << "      \"old_count\": " << module.old_count << ",\n";
        file << "      \"new_count\": " << module.new_count << ",\n";
        file << "      \"delta\": " << module.delta << ",\n";
        file << "      \"avg_latency_ms\": " << std::fixed << std::setprecision(2) << module.avg_latency_ms << "\n";
        file << "    }" << (i + 1 < report.hot_modules.size() ? "," : "") << "\n";
    }
    file << "  ],\n";

    file << "  \"config_risks\": [\n";
    for (std::size_t i = 0; i < report.major_config_risks.size(); ++i) {
        const auto& risk = report.major_config_risks[i];
        file << "    {\n";
        file << "      \"config_type\": \"" << escapeJson(risk.config_type) << "\",\n";
        file << "      \"config_key\": \"" << escapeJson(risk.config_key) << "\",\n";
        file << "      \"severity\": \"" << escapeJson(risk.severity) << "\",\n";
        file << "      \"issue\": \"" << escapeJson(risk.issue) << "\",\n";
        file << "      \"suggested_fix\": \"" << escapeJson(risk.suggested_fix) << "\"\n";
        file << "    }" << (i + 1 < report.major_config_risks.size() ? "," : "") << "\n";
    }
    file << "  ],\n";

    file << "  \"feedback_clusters\": [\n";
    for (std::size_t i = 0; i < report.feedback_clusters.size(); ++i) {
        const auto& cluster = report.feedback_clusters[i];
        file << "    {\n";
        file << "      \"topic\": \"" << escapeJson(cluster.topic) << "\",\n";
        file << "      \"count\": " << cluster.count << ",\n";
        file << "      \"samples\": [\n";
        for (std::size_t j = 0; j < cluster.samples.size(); ++j) {
            file << "        \"" << escapeJson(cluster.samples[j]) << "\""
                 << (j + 1 < cluster.samples.size() ? "," : "") << "\n";
        }
        file << "      ]\n";
        file << "    }" << (i + 1 < report.feedback_clusters.size() ? "," : "") << "\n";
    }
    file << "  ],\n";

    file << "  \"repair_suggestions\": [\n";
    for (std::size_t i = 0; i < report.repair_suggestions.size(); ++i) {
        file << "    \"" << escapeJson(report.repair_suggestions[i]) << "\""
             << (i + 1 < report.repair_suggestions.size() ? "," : "") << "\n";
    }
    file << "  ]\n";
    file << "}\n";
    return true;
}

bool writeOpsTicketSummary(const VersionAnomalyReport& report,
                           const std::string& output_path,
                           std::string& error_message) {
    error_message.clear();
    std::ofstream file(output_path);
    if (!file.is_open()) {
        error_message = "无法写入运营工单摘要: " + output_path;
        return false;
    }

    file << "【运营异常协同工单摘要】\n\n";
    file << "事故类型：版本异常 / 闪退风险\n";
    file << "影响版本：" << report.new_version_tag << "（对比基线版本 " << report.old_version_tag << "）\n";
    file << "风险等级：" << report.risk_level << "\n";
    file << "疑似问题模块：" << report.suspected_module << "\n\n";

    file << "一、问题摘要\n";
    file << report.summary << "\n\n";

    file << "二、关键异常表现\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(report.top_error_deltas.size(), 3); ++i) {
        const auto& delta = report.top_error_deltas[i];
        file << "- 错误码 " << delta.error_code << " 新增/上升明显，旧版 " << delta.old_count
             << " 次，新版 " << delta.new_count << " 次，变化量 " << delta.delta << "。\n";
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(report.hot_modules.size(), 2); ++i) {
        const auto& module = report.hot_modules[i];
        file << "- 模块 " << module.module << " 为重点关注对象，异常增量 " << module.delta
             << "，平均耗时 " << std::fixed << std::setprecision(2) << module.avg_latency_ms << " ms。\n";
    }
    file << "\n";

    file << "三、配置与玩家反馈补充\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(report.major_config_risks.size(), 3); ++i) {
        const auto& risk = report.major_config_risks[i];
        file << "- 配置风险[" << risk.severity << "] " << risk.config_type << ":" << risk.config_key
             << "，问题：" << risk.issue << "。\n";
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(report.feedback_clusters.size(), 2); ++i) {
        const auto& cluster = report.feedback_clusters[i];
        file << "- 玩家反馈主题：" << cluster.topic << "，样本数 " << cluster.count << "。\n";
    }
    file << "\n";

    file << "四、建议动作\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(report.repair_suggestions.size(), 4); ++i) {
        file << "- " << report.repair_suggestions[i] << "\n";
    }
    file << "\n";

    file << "五、建议协同对象\n";
    file << "- 客户端 / 渲染研发：核查核心异常模块与版本改动\n";
    file << "- 配置同学：检查高风险配置项与资源引用\n";
    file << "- 测试同学：复现重点场景并验证回滚/修复方案\n";
    file << "- 运营 / 社区 / 客服：准备统一口径并观察反馈变化\n";
    return true;
}

}  // namespace log_system::agent
