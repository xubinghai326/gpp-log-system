import csv
import os
import sqlite3
import sys
from typing import Iterable, List, Sequence, Tuple

DB_PATH = "platform_metrics.db"
REPORT_DIR = "report_output"


def fetch_all(conn: sqlite3.Connection, sql: str, params: Sequence = ()) -> List[Tuple]:
    cursor = conn.execute(sql, params)
    rows = cursor.fetchall()
    cursor.close()
    return rows


def write_csv(path: str, headers: Iterable[str], rows: Iterable[Sequence]) -> None:
    with open(path, "w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(list(headers))
        writer.writerows(rows)


def ensure_output_dir(path: str) -> None:
    os.makedirs(path, exist_ok=True)


def generate_operations_report(db_path: str = DB_PATH, report_dir: str = REPORT_DIR) -> int:
    ensure_output_dir(report_dir)

    if not os.path.exists(db_path):
        print(f"未找到数据库文件: {db_path}")
        return 1

    print("正在生成平台日志监控报告...\n")
    conn = sqlite3.connect(db_path)

    try:
        summary_rows = fetch_all(
            conn,
            """
            SELECT ErrorCode, Frequency
            FROM ErrorSummary
            ORDER BY Frequency DESC, ErrorCode ASC
            """,
        )

        event_count_row = fetch_all(conn, "SELECT COUNT(*) FROM ErrorEvents")
        total_error_events = event_count_row[0][0] if event_count_row else 0

        if not summary_rows:
            print("数据库中没有统计结果。请先运行 C++ 主程序完成日志入库。")
            return 1

        total_errors = sum(row[1] for row in summary_rows)
        print(f"总错误事件数: {total_error_events:,}")
        print(f"错误码类型数: {len(summary_rows):,}")
        print(f"聚合错误总量: {total_errors:,}\n")

        print("Top 5 错误码:")
        for error_code, frequency in summary_rows[:5]:
            percentage = (frequency / total_errors) * 100 if total_errors else 0.0
            print(f"  {error_code:<20} {frequency:>8,} 次  {percentage:>6.2f}%")

        module_rows = fetch_all(
            conn,
            """
            SELECT Module, COUNT(*) AS ErrorCount, AVG(LatencyMs) AS AvgLatency
            FROM ErrorEvents
            GROUP BY Module
            ORDER BY ErrorCount DESC, Module ASC
            """,
        )
        game_rows = fetch_all(
            conn,
            """
            SELECT GameId, COUNT(*) AS ErrorCount
            FROM ErrorEvents
            GROUP BY GameId
            ORDER BY ErrorCount DESC, GameId ASC
            """,
        )
        slow_rows = fetch_all(
            conn,
            """
            SELECT LogTime, GameId, Module, ErrorCode, LatencyMs
            FROM ErrorEvents
            ORDER BY LatencyMs DESC, LogTime ASC
            LIMIT 20
            """,
        )

        write_csv(
            os.path.join(report_dir, "error_summary.csv"),
            ["ErrorCode", "Frequency"],
            summary_rows,
        )
        write_csv(
            os.path.join(report_dir, "module_summary.csv"),
            ["Module", "ErrorCount", "AvgLatencyMs"],
            module_rows,
        )
        write_csv(
            os.path.join(report_dir, "game_summary.csv"),
            ["GameId", "ErrorCount"],
            game_rows,
        )
        write_csv(
            os.path.join(report_dir, "top_slow_errors.csv"),
            ["LogTime", "GameId", "Module", "ErrorCode", "LatencyMs"],
            slow_rows,
        )

        report_path = os.path.join(report_dir, "report.txt")
        with open(report_path, "w", encoding="utf-8") as report:
            report.write("平台日志监控报告\n")
            report.write("================\n\n")
            report.write(f"总错误事件数: {total_error_events:,}\n")
            report.write(f"错误码类型数: {len(summary_rows):,}\n")
            report.write(f"聚合错误总量: {total_errors:,}\n\n")
            report.write("Top 10 错误码:\n")
            for error_code, frequency in summary_rows[:10]:
                percentage = (frequency / total_errors) * 100 if total_errors else 0.0
                report.write(f"- {error_code}: {frequency:,} 次 ({percentage:.2f}%)\n")

        print(f"\n报告目录已生成: {report_dir}")
        print("包含文件:")
        print("  - report.txt")
        print("  - error_summary.csv")
        print("  - module_summary.csv")
        print("  - game_summary.csv")
        print("  - top_slow_errors.csv")
        return 0
    finally:
        conn.close()


if __name__ == "__main__":
    db_path = sys.argv[1] if len(sys.argv) >= 2 else DB_PATH
    report_dir = sys.argv[2] if len(sys.argv) >= 3 else REPORT_DIR
    raise SystemExit(generate_operations_report(db_path, report_dir))
