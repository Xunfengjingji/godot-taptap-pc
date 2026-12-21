# godot-taptap-pc

Godot 4.3 ~ 4.7+ Windows GDExtension 插件，封装 TapTap 官方 PC C++ SDK (`tapsdk-pc-cpp` v4.6.1)，注册单例 `TapTapPC`，100% 对齐 `TapTapManager`（`addons/taptap_android/scripts/tap_tap_manager.gd`）预留的全部 PC 接口（登录、云存档、实名防沉迷、正版/DLC 校验、成就）。

## 使用方法（免装本机 VS）

1. 将本仓库推送到 GitHub（或直接上传文件到新仓库）；
2. 打开仓库顶部的 **Actions** 页面，等待 `Build TapTapPC GDExtension (Windows)` 跑完变成绿色对勾（约 3~5 分钟）；
3. 点进该次构建，拉到最底部 **Artifacts**，下载 `godot-taptap-pc-windows-x86_64.zip`；
4. 解压得到 `taptap_pc.gdextension` 和 `bin/`（含 2 个桥接 `.dll` + `taptap_api.dll`），放到 Godot 项目的 `addons/taptap_pc/` 目录；
5. 在 `TapTapBridge.gd` 里把 TapTap 开发者中心 → 游戏服务 → 应用配置 → PC 端 **Client Public Key** 填进 `TapTapManager.init_sdk(CLIENT_ID, CLIENT_TOKEN, CLIENT_PUBLIC_KEY)` 第 3 个参数；
6. 导出 Windows 包后，通过 **TapTap 电脑版** 启动游戏即可直接使用 TapTap 官方云存档与手机端无缝互通。
