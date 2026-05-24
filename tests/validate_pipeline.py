import os
import sqlite3
import subprocess
import sys
import tempfile


def assert_equal(actual, expected, message):
    if actual != expected:
        raise AssertionError(f"{message}: expected {expected!r}, got {actual!r}")


def main() -> int:
    if len(sys.argv) != 4:
        raise SystemExit("usage: validate_pipeline.py <log_system> <fixture_log> <analyze_script>")

    executable, fixture_log, analyze_script = sys.argv[1:4]

    with tempfile.TemporaryDirectory(prefix="gpp-log-test-") as temp_dir:
        db_path = os.path.join(temp_dir, "pipeline.db")
        report_dir = os.path.join(temp_dir, "report")

        subprocess.run([executable, fixture_log, db_path, "2"], check=True)

        conn = sqlite3.connect(db_path)
        try:
            summary = dict(
                conn.execute(
                    "SELECT ErrorCode, Frequency FROM ErrorSummary ORDER BY ErrorCode ASC"
                ).fetchall()
            )
            assert_equal(
                summary,
                {
                    "ERR_DIRTY_WORD": 1,
                    "ERR_TIMEOUT": 2,
                    "ERR_TOKEN_EXPIRED": 1,
                },
                "unexpected summary counts",
            )

            total_events = conn.execute("SELECT COUNT(*) FROM ErrorEvents").fetchone()[0]
            assert_equal(total_events, 4, "unexpected error event count")
        finally:
            conn.close()

        subprocess.run([sys.executable, analyze_script, db_path, report_dir], check=True)

        for filename in (
            "report.txt",
            "error_summary.csv",
            "module_summary.csv",
            "game_summary.csv",
            "top_slow_errors.csv",
        ):
            path = os.path.join(report_dir, filename)
            if not os.path.exists(path):
                raise AssertionError(f"missing report artifact: {filename}")

    print("pipeline smoke test passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
