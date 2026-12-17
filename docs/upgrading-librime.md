# 升级 librime

本插件是 librime 的扩展插件，必须和所加载的 librime 一起升级。
当前验证版本：**librime 1.18.0**（librime 的 SOVERSION 为 1）。

## 集成方式

有两种构建方式，升级流程略有不同：

| 方式 | 场景 | 命令 |
|---|---|---|
| 独立插件（推荐） | 插件仓库独立于 librime | `scripts/build.sh` |
| 内嵌插件 | 把本目录放进 `librime/plugins/` | 按 librime 的构建方式编译 |

独立插件通过 `find_package(Rime)` 找到已安装的 librime，需要私有头文件
（安装 librime 时加 `-DINSTALL_PRIVATE_HEADERS=ON`）。也可以用
`-DRIME_SOURCE_DIR=/path/to/librime`（必要时加
`-DRIME_BUILD_DIR=/path/to/librime/build`）直接对源码树构建。

内嵌方式下，把整个仓库目录复制或软链到 `librime/plugins/maoshan-pinyin`，
librime 的 `plugins/CMakeLists.txt` 会自动发现它；本仓库的 `CMakeLists.txt`
检测到父工程定义了 `rime_library` 就会走内嵌模式。

## 升级步骤

1. **确认新版本**
   ```sh
   git -C librime fetch --tags
   git -C librime tag --sort=-v:refname | head
   ```

2. **查看变更**
   - `librime/CHANGELOG.md`
   - 特别关注 `src/rime/component.h`、`processor.h`、`translator.h`、
     `context.h`、`composition.h`、`service.h`、`resource.h`、
     `deployer.h` 的改动。

3. **重建并安装 librime**
   ```sh
   cmake -S librime -B librime/build \
     -DCMAKE_BUILD_TYPE=Release \
     -DCMAKE_INSTALL_PREFIX=/usr/local \
     -DENABLE_EXTERNAL_PLUGINS=ON \
     -DINSTALL_PRIVATE_HEADERS=ON
   cmake --build librime/build -j$(nproc)
   sudo cmake --install librime/build
   sudo ldconfig
   ```

4. **重新构建插件**
   ```sh
   rm -rf build
   scripts/build.sh
   cd build && ctest --output-on-failure
   ```

5. **重新安装并部署**
   ```sh
   sudo cmake --install build
   scripts/deploy.sh ~/.config/ibus/rime
   # 重启 ibus-rime 引擎
   ```

6. **更新版本文档**
   - 本文件顶部的“当前验证版本”；
   - `README.md` 的依赖说明；
   - `docs/architecture.md` 中的源码行号（升级后可能偏移）。

## 本插件依赖的 librime 接口

| 接口 | 用途 |
|---|---|
| `Class<T, Arg>` / `Component` | 组件注册 |
| `Processor`、`Translator` | 组件基类 |
| `Context` 的 `update_notifier` / `select_notifier` | 联想触发 |
| `Context::commit_history()` | 已上屏文本 |
| `Composition::AddSegment()`、`Segment::tags` | prediction 段 |
| `Service::CreateResourceResolver()` | 定位联想表 |
| `Deployer::user_data_dir` | 用户学习表路径 |
| `FifoTranslation`、`SimpleCandidate` | 候选输出 |
| `RIME_REGISTER_MODULE` | 模块导出 |

升级后如果这些接口改名或改了签名，编译错误会直接指出位置。

## ABI 注意事项

- 外部插件和 librime 必须由兼容的编译器/标准库构建，升级 librime 后
  **必须重新编译插件**，不能只替换 `.so`；
- 插件文件名决定模块名：`librime-maoshan-pinyin.so` →
  `maoshan-pinyin` → 模块 `maoshan_pinyin`，需与
  `RIME_REGISTER_MODULE(maoshan_pinyin)` 一致；
- 插件目录由 librime 的 `RIME_PLUGINS_DIR` 决定，默认是
  `<librime 所在 lib 目录>/rime-plugins`。

## 常见问题

| 现象 | 原因 | 处理 |
|---|---|---|
| `librime private headers not found` | librime 安装时没有私有头文件 | 重装 librime 加 `-DINSTALL_PRIVATE_HEADERS=ON`，或传 `-DRIME_SOURCE_DIR` |
| 启动日志 `module 'maoshan_pinyin' is not provided` | 插件文件缺失或模块名不一致 | 检查 `.so` 文件名和 `RIME_REGISTER_MODULE` |
| 启动日志 `error creating processor: 'maoshan_predictor'` | 插件未加载 | 检查插件目录、librime 是否 `ENABLE_EXTERNAL_PLUGINS=ON` |
| `undefined symbol` | ABI 不匹配 | 用当前 librime 的头文件和库重新编译 |
| 联想表不生效 | `predictor/db` 路径不对 | 文件应放在用户目录或共享数据目录；默认 `maoshan_pinyin.assoc.txt` |

## 升级检查清单

- [ ] 记录新版本号
- [ ] 阅读 CHANGELOG 中与组件/上下文/资源相关的改动
- [ ] 重建并安装 librime（外部插件 + 私有头文件）
- [ ] 重新构建插件并通过 `ctest`
- [ ] 重新部署并重启引擎
- [ ] 检查引擎日志无 error / warning
- [ ] 更新 README、本文件与 architecture.md
