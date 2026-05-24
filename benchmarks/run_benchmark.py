import os
import sqlite3
import subprocess
import sys
import time


def main() -> int:
    if len(sys.argv) < 3:
        print(
            "usage: python3 benchmarks/run_benchmark.py <log_system> <log_file> [db_file] [thread_count]"
        )
        return 1

    executable = sys.argv[1]
    log_file = sys.argv[2]
    db_file = sys.argv[3] if len(sys.argv) >= 4 else "benchmark.db"
    thread_count = sys.argv[4] if len(sys.argv) >= 5 else "8"

    if os.path.exists(db_file):
        os.remove(db_file)

    file_size = os.path.getsize(log_file)
    start = time.perf_counter()
    subprocess.run([executable, log_file, db_file, thread_count], check=True)
    elapsed = time.perf_counter() - start

    conn = sqlite3.connect(db_file)
    try:
        total_events = conn.execute("SELECT COUNT(*) FROM ErrorEvents").fetchone()[0]
        distinct_codes = conn.execute("SELECT COUNT(*) FROM ErrorSummary").fetchone()[0]
    finally:
        conn.close()

    throughput_mb_s = (file_size / (1024 * 1024)) / elapsed if elapsed > 0 else 0.0
    events_per_s = total_events / elapsed if elapsed > 0 else 0.0

    print("Benchmark Summary")
    print("=================")
    print(f"log file       : {log_file}")
    print(f"db file        : {db_file}")
    print(f"thread count   : {thread_count}")
    print(f"file size      : {file_size / (1024 * 1024):.2f} MB")
    print(f"elapsed        : {elapsed:.4f} s")
    print(f"throughput     : {throughput_mb_s:.2f} MB/s")
    print(f"error events   : {total_events}")
    print(f"distinct codes : {distinct_codes}")
    print(f"events / sec   : {events_per_s:.2f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
