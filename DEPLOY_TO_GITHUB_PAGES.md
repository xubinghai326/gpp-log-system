# 发布到 GitHub Pages

当前仓库已经准备好了 GitHub Pages 入口文件：

- `docs/index.html`

## 1. 创建仓库

在 GitHub 上创建一个新仓库，例如：

- `gpp-log-system`

## 2. 上传本地项目

如果你使用 GitHub Desktop：

1. `File -> Add local repository`
2. 选择本目录：
   - `/Users/majunjie/Documents/米哈游/GPP_Log_System`
3. 如果提示不是 Git 仓库，选择 `create a repository here`
4. 填写仓库名并提交第一次 commit
5. 点击 `Publish repository`

## 3. 开启 GitHub Pages

上传完成后，在 GitHub 仓库页面操作：

1. 进入 `Settings`
2. 点击左侧 `Pages`
3. `Build and deployment` 里选择：
   - `Source`: `Deploy from a branch`
4. 选择分支：
   - `main`
5. 选择目录：
   - `/docs`
6. 点击 `Save`

## 4. 访问地址

几分钟后会生成公开链接，格式通常是：

```text
https://你的GitHub用户名.github.io/仓库名/
```

例如：

```text
https://yourname.github.io/gpp-log-system/
```

## 5. 当前 Pages 展示内容

当前 Pages 首页是：

- `docs/index.html`

它会展示：

- 当前 Agent MVP 做了什么
- 输入是什么
- 输出是什么
- 已实现 / 未实现 / 下一步优先级

## 6. 注意

- GitHub Pages 只能展示静态内容，不能直接运行本地 C++ 可执行程序
- 所以线上展示的是：
  - 项目说明
  - 输入输出样例
  - 架构与能力展示
- 真正运行 Agent 仍然需要在本地执行：

```bash
cmake -S . -B build
cmake --build build
./build/version_anomaly_agent ./agent/input
```
