#pragma once

#include <string>
#include <vector>

#include "log_system/engine.h"

namespace log_system::agent {

struct ConfigRisk {
    std::string config_type;
    std::string config_key;
    std::string severity;
    std::string issue;
    std::string suggested_fix;
};

struct FeedbackCluster {
    std::string topic;
    int count = 0;
    std::vector<std::string> samples;
};

struct VersionComparisonInput {
    ProcessingResult old_version;
    ProcessingResult new_version;
    std::vector<ConfigRisk> config_risks;
    std::vector<std::string> player_feedbacks;
    std::string old_version_tag;
    std::string new_version_tag;
};

struct ErrorDelta {
    std::string error_code;
    int old_count = 0;
    int new_count = 0;
    int delta = 0;
    double growth_ratio = 0.0;
};

struct ModuleInsight {
    std::string module;
    int old_count = 0;
    int new_count = 0;
    int delta = 0;
    double avg_latency_ms = 0.0;
};

struct VersionAnomalyReport {
    std::string old_version_tag;
    std::string new_version_tag;
    std::string summary;
    std::string suspected_module;
    std::string risk_level;
    std::vector<ErrorDelta> top_error_deltas;
    std::vector<ModuleInsight> hot_modules;
    std::vector<ConfigRisk> major_config_risks;
    std::vector<FeedbackCluster> feedback_clusters;
    std::vector<std::string> repair_suggestions;
};

bool loadConfigRisks(const std::string& input_path,
                     std::vector<ConfigRisk>& config_risks,
                     std::string& error_message);

bool loadPlayerFeedbacks(const std::string& input_path,
                         std::vector<std::string>& feedbacks,
                         std::string& error_message);

VersionAnomalyReport analyzeVersionAnomaly(const VersionComparisonInput& input);

bool writeVersionReport(const VersionAnomalyReport& report,
                        const std::string& output_path,
                        std::string& error_message);

bool writeVersionReportJson(const VersionAnomalyReport& report,
                            const std::string& output_path,
                            std::string& error_message);

bool writeOpsTicketSummary(const VersionAnomalyReport& report,
                           const std::string& output_path,
                           std::string& error_message);

}  // namespace log_system::agent
