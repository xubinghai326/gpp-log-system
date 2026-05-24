#pragma once

#include <string>

#include "log_system/engine.h"

namespace log_system {

bool saveToDatabase(const std::string& db_path,
                    const ProcessingResult& result,
                    std::string& error_message);

}  // namespace log_system
