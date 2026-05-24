# XMind 使用说明

## 产物说明

本目录下已生成两份可交付文件：

- `AI_Agent_Engineering_Platform.xmind`
- `AI_Agent_Engineering_Platform_Outline.md`

其中：

- `.xmind` 文件可直接用 XMind 打开
- `.md` 文件是导入失败时的兜底大纲，也可直接复制到汇报材料中

## 打开方式

1. 打开 XMind
2. 选择“打开”或直接双击 `AI_Agent_Engineering_Platform.xmind`
3. 如出现兼容提示，选择继续导入即可

## 后续更新方式

如果你后面修改了 `xmind-content.json`，可以在当前目录重新执行：

```bash
node generate_xmind.mjs
```

系统会重新生成最新版本的：

- `AI_Agent_Engineering_Platform.xmind`
- `AI_Agent_Engineering_Platform_Outline.md`

## 推荐使用方式

- 对外展示：优先使用 `.xmind`
- 写汇报文稿：可参考 `.md` 大纲
- 后续继续扩展 Agent 蓝图：只改 `xmind-content.json`，再重新生成
