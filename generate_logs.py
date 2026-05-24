import datetime
import random
import sys

# 基础配置
NUM_LINES = 5_000_000
OUTPUT_FILE = "platform_server.log"

# 业务字典
GAMES = ["1001", "1002", "1003", "1004"]
MODULES = ["LOGIN", "PAYMENT", "MATCHING", "CHAT"]
ERROR_CODES = {
    "PAYMENT": ["ERR_502", "ERR_401", "ERR_TIMEOUT"],
    "LOGIN": ["ERR_TOKEN_EXPIRED", "ERR_BANNED", "ERR_404"],
    "MATCHING": ["ERR_NO_NODE", "ERR_TIMEOUT"],
    "CHAT": ["ERR_DIRTY_WORD", "ERR_FREQ_LIMIT"]
}


def generate_log_line(start_time):
    time_increment = datetime.timedelta(milliseconds=random.randint(0, 50))
    current_time = start_time + time_increment

    # 模拟真实业务：80%是INFO，20%是各种报错
    level = random.choices(["INFO", "WARN", "ERROR"], weights=[80, 15, 5])[0]

    game_id = random.choice(GAMES)
    module = random.choice(MODULES)

    if level == "INFO":
        code = "SUCCESS"
        latency = random.randint(10, 100)
        msg = "Operation completed successfully"
    else:
        code = random.choice(ERROR_CODES[module])
        latency = random.randint(200, 2000)
        msg = "Module operation failed due to internal exception"

    log_time_str = current_time.strftime("%Y-%m-%d %H:%M:%S")
    return current_time, f"{log_time_str}|{level}|{game_id}|{module}|{code}|{latency}|{msg}\n"


if __name__ == "__main__":
    output_file = sys.argv[1] if len(sys.argv) >= 2 else OUTPUT_FILE
    num_lines = int(sys.argv[2]) if len(sys.argv) >= 3 else NUM_LINES

    print(f"开始生成 {num_lines} 行压测日志...")
    start_time = datetime.datetime(2026, 5, 1, 10, 0, 0)

    with open(output_file, "w", encoding="utf-8") as f:
        for i in range(num_lines):
            start_time, line = generate_log_line(start_time)
            f.write(line)
            if i % 1000000 == 0 and i > 0:
                print(f"已生成 {i} 行...")

    print(f"生成完毕！文件保存为: {output_file}")
