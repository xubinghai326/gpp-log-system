# GPP Log System

一个面向游戏平台接入与高频日志监控场景的高性能 CLI 工具。项目使用 `C++17 + mmap + 多线程 + SQLite` 完成日志提取、并发清洗、结构化落盘，再通过标准 SQL 和轻量 Python 报表脚本做运营分析。

## 当前能力

- `Extract`：使用 `mmap` 对 GB 级日志做零拷贝读取。
- `Transform`：按换行边界切分数据块，多线程并发解析 `ERROR` 日志。
- `Load`：将结果落入 SQLite，包含两张表：
  - `ErrorSummary`：错误码聚合统计
  - `ErrorEvents`：错误明细事件，支持按时间、游戏、模块、错误码、延迟做 SQL 归因
- `Report`：使用标准库 Python 脚本导出文本报告和 CSV 汇总
- `Agent MVP`：新增 `AI版本异常分析Agent` 原型，对比新旧版本日志、配置风险与玩家反馈，输出异常模块定位与修复建议

## 目录结构

```text
.
├── CMakeLists.txt
├── README.md
├── analyze_metrics.py
├── benchmarks/
│   └── run_benchmark.py
├── generate_logs.py
├── include/
│   └── log_system/
├── src/
│   ├── cli.cpp
│   ├── database.cpp
│   ├── engine.cpp
│   └── main.cpp
├── platform_server.log
├── sample_queries.sql
└── tests/
    ├── fixtures/sample.log
    └── validate_pipeline.py
```

## 构建要求

- C++17 编译器
- CMake 3.16+
- SQLite3 开发库
- Python 3.9+

macOS 上如果缺少 SQLite3 开发库，可先安装：

```bash
brew install sqlite
```

## 构建方式

```bash
cmake -S . -B build
cmake --build build
```

生成的可执行文件默认位于：

```bash
./build/log_system
```

## 自动化验证

```bash
ctest --test-dir build --output-on-failure
```

当前内置了一个 `pipeline_smoke` 用例，会自动验证：

- 样例日志解析是否正确
- SQLite 两张表是否成功写入
- Python 报告是否成功导出

## 运行流程

### 1. 生成压测日志

默认生成 500 万行日志：

```bash
python3 generate_logs.py
```

也可以指定输出文件和行数：

```bash
python3 generate_logs.py custom.log 1000000
```

### 2. 解析日志并落库

```bash
./build/log_system platform_server.log platform_metrics.db 8
```

参数说明：

```text
log_system [log_file] [db_file] [thread_count]
```

如果不传参数，默认读取 `platform_server.log` 并输出到 `platform_metrics.db`。

### 3. 生成分析报告

```bash
python3 analyze_metrics.py platform_metrics.db report_output
```

输出内容：

- `report_output/report.txt`
- `report_output/error_summary.csv`
- `report_output/module_summary.csv`
- `report_output/game_summary.csv`
- `report_output/top_slow_errors.csv`

## Benchmark

```bash
python3 benchmarks/run_benchmark.py ./build/log_system platform_server.log benchmark.db 8
```

这个脚本会输出：

- 总耗时
- 日志吞吐量 `MB/s`
- 错误事件总数
- 每秒处理事件数

## AI版本异常分析Agent MVP

在现有日志处理能力基础上，新增一个面向游戏运营场景的异常分析 Agent 原型。

### 场景目标

当版本更新后玩家出现“闪退率暴涨”时，Agent 自动完成：

1. 分析日志
2. 对比新旧版本
3. 查异常配置
4. 聚类玩家反馈
5. 定位问题模块
6. 给出修复建议

### 输入样例

目录：

```text
agent/input/
├── old_version.log
├── new_version.log
├── config_risks.csv
└── player_feedbacks.txt
```

### 构建

```bash
cmake -S . -B build
cmake --build build
```

### 运行 Agent

```bash
./build/version_anomaly_agent ./agent/input
```

输出示例：

```text
[AI-Agent] 版本 1.3.0 相比 1.2.9 出现明显异常，疑似核心问题模块为 Render ，风险等级评估为 P0。
[AI-Agent] 风险等级: P0
[AI-Agent] 疑似问题模块: Render
```

输出文件会生成到：

```text
agent/output/version_anomaly_report.txt
agent/output/version_anomaly_report.json
agent/output/version_ops_ticket_summary.txt
```

其中：

- `version_anomaly_report.txt`
  - 面向研发/测试/技术复盘的详细文本报告
- `version_anomaly_report.json`
  - 面向平台接入、工作流流转、二次加工的结构化 JSON 报告
- `version_ops_ticket_summary.txt`
  - 面向运营值班、事故协同、公告准备的工单式摘要文本

### MVP 架构说明

- `Log Worker (C++)`
  - 负责日志清洗、错误码增量统计、热点模块识别
- `Config Worker`
  - 负责读取配置风险并纳入异常归因
- `Feedback Cluster Worker`
  - 负责对玩家反馈做简单聚类
- `Agent Summary Layer`
  - 负责汇总多源结果，输出面向运营的异常分析报告

### 为什么底层用 C++

- 日志处理是高频、批量、确定性的任务，适合用 `C++` 做高性能实现
- 现有项目已经具备 `mmap + 多线程 + SQLite` 的工程基础，适合继续扩展成 Worker 能力
- 相比把大规模日志直接交给 LLM，`C++` 更稳定、成本更低、结果更可验证

### 为什么 Agent 不直接做日志分析

- Agent 擅长“理解、调度、总结”，不擅长替代底层做大规模确定性计算
- 日志清洗、错误计数、版本对比这类任务本质是规则执行，不应该依赖概率模型
- 更合理的分工是：
  - `Agent / Manager` 负责识别问题、拆解任务、组织结果
  - `C++ Worker / Tool` 负责日志处理、统计、比对、导出

### 为什么要分 Manager 和 Worker

- `Manager` 负责理解复杂输入，判断该调用哪类能力
- `Worker` 负责把某一类任务按固定流程执行到底
- 这样做的好处是：
  - Manager 不依赖具体实现细节
  - Worker 可以逐步替换底层工具而不影响上层
  - 未来更容易扩展成多 Agent 协作平台

### 当前 MVP 做到哪一步

当前版本已经完成：

- 基于旧版/新版日志做异常对比
- 聚合错误码增量与热点模块
- 读取配置风险并纳入归因
- 聚类玩家反馈
- 输出三类结果：
  - 详细文本报告
  - JSON 结构化报告
  - 运营工单摘要

这说明项目已经不只是“日志清洗工具”，而是开始具备：

`版本异常分析 Worker + 多源结果汇总 + 运营可消费输出`

### 下一步准备做什么

- 把当前 `Version Anomaly Agent` 进一步拆成更明确的 `Manager + Worker` 结构
- 增加 `配置校验 Worker`、`舆情分析 Worker`、`公告生成 Worker`
- 为 JSON 报告补统一 schema，便于后续接工作流或前端平台
- 增加 RAG 检索，把历史事故和 FAQ 接入分析链路
- 最终把它扩展成一个面向游戏运营场景的 `AI Agent 工程化平台 MVP`

这个版本仍然是 MVP，但已经验证了一个关键方向：

`LLM/Manager 负责理解与调度，C++ Worker 负责高性能、确定性执行。`

## 数据库表设计

### `ErrorSummary`

| 字段 | 类型 | 说明 |
|---|---|---|
| `ErrorCode` | `TEXT` | 错误码 |
| `Frequency` | `INTEGER` | 该错误码出现次数 |

### `ErrorEvents`

| 字段 | 类型 | 说明 |
|---|---|---|
| `Id` | `INTEGER` | 自增主键 |
| `LogTime` | `TEXT` | 日志时间 |
| `GameId` | `TEXT` | 游戏 ID |
| `Module` | `TEXT` | 业务模块 |
| `ErrorCode` | `TEXT` | 错误码 |
| `LatencyMs` | `INTEGER` | 延迟 |

## 面试表达建议

- “我把日志处理拆成 Extract / Transform / Load 三层数据管道，避免把统计逻辑直接耦合在脚本里。”
- “解析阶段采用 `mmap + string_view + 多线程局部聚合`，减少拷贝并规避全局锁竞争。”
- “落盘阶段没有只保留聚合结果，而是同时保留错误事件明细，保证后续 SQL 归因分析的灵活性。”
- “报表侧我刻意做成轻依赖方案，避免线上或新机器因为数据分析库缺失而无法运行。”

## 已修复的关键问题

- 补充了 `mmap`、`fstat`、SQLite 预编译语句等关键错误处理。
- 修复了只落地聚合表、无法做多维 SQL 排查的问题。
- 补齐了 CMake 构建入口和项目说明。
- 去除了分析脚本对 `pandas/matplotlib` 的强依赖。
- 完成了 `include/ + src/ + tests/ + benchmarks/` 的工程化拆分。

## 后续可继续增强

- 增加线程池封装，替换当前按块直接起线程的实现。
- 为 `ErrorEvents` 增加批量插入缓冲策略，进一步提升大数据量落盘效率。
- 支持按时间窗口过滤、按模块输出单独报表。
- 增加单元测试和基准测试。

## 简历 PDF 生成环境

本目录也可作为简历 PDF 生成与排版环境使用，相关脚本位于 `resume_output/`。

### 初始化环境

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

### 生成简历 PDF

示例：

```bash
source .venv/bin/activate
python resume_output/build_resume_pdf_xingbugudi.py
```

如果后续需要生成其他岗位版本，只需运行 `resume_output/` 下对应的脚本即可。
