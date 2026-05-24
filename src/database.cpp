#include "log_system/database.h"

#include <sqlite3.h>

namespace log_system {

namespace {

bool executeSql(sqlite3* db, const char* sql, std::string& error_message) {
    char* sqlite_error = nullptr;
    const int rc = sqlite3_exec(db, sql, nullptr, nullptr, &sqlite_error);
    if (rc != SQLITE_OK) {
        error_message = sqlite_error != nullptr ? sqlite_error : "unknown sqlite error";
        sqlite3_free(sqlite_error);
        return false;
    }
    return true;
}

}  // namespace

bool saveToDatabase(const std::string& db_path,
                    const ProcessingResult& result,
                    std::string& error_message) {
    error_message.clear();

    sqlite3* db = nullptr;
    if (sqlite3_open(db_path.c_str(), &db) != SQLITE_OK) {
        error_message = db != nullptr ? sqlite3_errmsg(db) : "无法初始化 SQLite";
        if (db != nullptr) {
            sqlite3_close(db);
        }
        return false;
    }

    const bool schema_ready =
        executeSql(db, "PRAGMA journal_mode = WAL;", error_message) &&
        executeSql(db, "PRAGMA synchronous = NORMAL;", error_message) &&
        executeSql(db, "CREATE TABLE IF NOT EXISTS ErrorSummary ("
                       "ErrorCode TEXT PRIMARY KEY,"
                       "Frequency INTEGER NOT NULL);", error_message) &&
        executeSql(db, "CREATE TABLE IF NOT EXISTS ErrorEvents ("
                       "Id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "LogTime TEXT NOT NULL,"
                       "GameId TEXT NOT NULL,"
                       "Module TEXT NOT NULL,"
                       "ErrorCode TEXT NOT NULL,"
                       "LatencyMs INTEGER NOT NULL);", error_message) &&
        executeSql(db, "CREATE INDEX IF NOT EXISTS idx_error_events_code ON ErrorEvents(ErrorCode);",
                   error_message) &&
        executeSql(db, "CREATE INDEX IF NOT EXISTS idx_error_events_game ON ErrorEvents(GameId);",
                   error_message) &&
        executeSql(db, "CREATE INDEX IF NOT EXISTS idx_error_events_module ON ErrorEvents(Module);",
                   error_message) &&
        executeSql(db, "CREATE INDEX IF NOT EXISTS idx_error_events_time ON ErrorEvents(LogTime);",
                   error_message) &&
        executeSql(db, "BEGIN TRANSACTION;", error_message) &&
        executeSql(db, "DELETE FROM ErrorSummary;", error_message) &&
        executeSql(db, "DELETE FROM ErrorEvents;", error_message);

    if (!schema_ready) {
        sqlite3_close(db);
        return false;
    }

    sqlite3_stmt* summary_stmt = nullptr;
    sqlite3_stmt* event_stmt = nullptr;
    const char* summary_sql =
        "INSERT INTO ErrorSummary (ErrorCode, Frequency) VALUES (?, ?);";
    const char* event_sql =
        "INSERT INTO ErrorEvents (LogTime, GameId, Module, ErrorCode, LatencyMs) "
        "VALUES (?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(db, summary_sql, -1, &summary_stmt, nullptr) != SQLITE_OK ||
        sqlite3_prepare_v2(db, event_sql, -1, &event_stmt, nullptr) != SQLITE_OK) {
        error_message = sqlite3_errmsg(db);
        sqlite3_finalize(summary_stmt);
        sqlite3_finalize(event_stmt);
        executeSql(db, "ROLLBACK;", error_message);
        sqlite3_close(db);
        return false;
    }

    bool success = true;

    for (const auto& [error_code, count] : result.error_counts) {
        sqlite3_bind_text(summary_stmt, 1, error_code.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(summary_stmt, 2, static_cast<sqlite3_int64>(count));
        if (sqlite3_step(summary_stmt) != SQLITE_DONE) {
            error_message = sqlite3_errmsg(db);
            success = false;
            break;
        }
        sqlite3_reset(summary_stmt);
        sqlite3_clear_bindings(summary_stmt);
    }

    for (const auto& event : result.events) {
        if (!success) {
            break;
        }

        sqlite3_bind_text(event_stmt, 1, event.log_time.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(event_stmt, 2, event.game_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(event_stmt, 3, event.module.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(event_stmt, 4, event.error_code.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(event_stmt, 5, event.latency_ms);

        if (sqlite3_step(event_stmt) != SQLITE_DONE) {
            error_message = sqlite3_errmsg(db);
            success = false;
            break;
        }
        sqlite3_reset(event_stmt);
        sqlite3_clear_bindings(event_stmt);
    }

    sqlite3_finalize(summary_stmt);
    sqlite3_finalize(event_stmt);

    if (success) {
        success = executeSql(db, "COMMIT;", error_message);
    } else {
        executeSql(db, "ROLLBACK;", error_message);
    }

    sqlite3_close(db);
    return success;
}

}  // namespace log_system
