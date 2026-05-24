# GPP Log System Demo

这是当前 `GPP_Log_System` 项目的本地展示页，用来直观查看：

- 当前已经实现了哪些功能
- 这条 Agent Worker 的输入是什么
- 它如何处理
- 输出了哪些结果
- 哪些部分已经实现、哪些还没做、下一步优先级是什么

## 打开方式

直接双击打开：

- `demo/index.html`

或者在终端里启动一个本地静态服务：

```bash
cd /Users/majunjie/Documents/米哈游/GPP_Log_System
python3 -m http.server 4173
```

然后访问：

- `http://localhost:4173/demo/index.html`

## 推荐配合查看的文件

- `agent/input/config_risks.csv`
- `agent/input/player_feedbacks.txt`
- `agent/output/version_anomaly_report.txt`
- `agent/output/version_anomaly_report.json`
- `agent/output/version_ops_ticket_summary.txt`

## 说明

这个展示页对应的是当前项目里最完整的一条能力链路：

`Version Anomaly Worker`

它已经打通了：

- 输入
- C++ Tool / Engine 处理
- Worker 汇总
- 多格式输出

但它还不是完整的多 Worker Agent 平台。
