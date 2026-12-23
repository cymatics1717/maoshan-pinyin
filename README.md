# 茅山拼音（Maoshan Pinyin）

面向简体中文的 Rime 拼音方案与扩展插件。

- **拼音方案 `maoshan_pinyin`**：全拼、简拼、整句、用户词频学习、前缀补全（模糊音默认关闭，可按需开启）；
- **微软拼音式按键**：空格选词、回车先保留拼音再上屏、Esc 清空、联想可连续上屏；
- **上屏联想**：`maoshan_predictor` + `maoshan_predict_translator`，静态联想表
  与用户历史学习；
- **整句分词**：字符二元语言模型（`grammar` 组件）给整句候选重新打分；
- **搜狗词库导入**：官网词库下载、`.deb` / `.apk` 安装包提取、`.scel` 解析；
- 文档、脚本和测试都在本仓库内，可独立于 librime 源码树构建。

## 目录

```
maoshan-pinyin/
├── CMakeLists.txt              同时支持独立构建和作为 librime 内嵌插件构建
├── src/                        联想、语言模型组件与模块注册
├── data/                       方案、主词典、基础词库、联想表占位
├── tools/sogou_dict.py         搜狗词库下载/解析/导入
├── tools/build_lm.py           生成整句分词用的字符二元语言模型
├── scripts/
│   ├── build.sh                独立构建
│   ├── import-sogou.sh         导入搜狗词库到 build/sogou
│   └── deploy.sh               部署到 Rime 用户目录并重新部署
├── tests/predict_db_test.cc    联想数据库测试
└── docs/
    ├── architecture.md         librime 拼音引擎原理
    ├── design.md               本插件的设计
    ├── sogou-dictionaries.md   搜狗词库导入与 .bin 分析
    ├── deployment.md           本地部署记录
    └── upgrading-librime.md    升级 librime 的步骤
```

## 依赖

- librime 1.18.0（已在 1.18.0 上验证）
- C++17 编译器、CMake 3.10+
- Python 3.8+（导入工具，仅标准库）

独立构建时需要 librime 的私有头文件：安装 librime 时加
`-DINSTALL_PRIVATE_HEADERS=ON`，或配置时传
`-DRIME_SOURCE_DIR=/path/to/librime`（同时可传 `-DRIME_BUILD_DIR` 指向已生成的
`rime/build_config.h`）。

## 快速开始

```sh
# 1. 构建（独立插件）
scripts/build.sh

# 2. 安装插件（默认安装到 /usr/local/lib/rime-plugins）
sudo cmake --install build

# 3. 导入词库（可选；下载内容缓存在 build/sogou-cache，--refresh 可强制更新）
scripts/import-sogou.sh --top 50 --top-words 20
scripts/import-sogou.sh --category 数学 --category 物理 --category 计算机

# 4. 部署到 Rime 用户目录
scripts/deploy.sh ~/.config/ibus/rime
```

然后在 `default.custom.yaml` 的 `schema_list` 中加入：

```yaml
- schema: maoshan_pinyin
```

并重新部署（`scripts/deploy.sh` 会自动调用 `rime_deployer`）。

## 文档

- [librime 拼音架构](docs/architecture.md)
- [插件设计](docs/design.md)
- [搜狗词库导入](docs/sogou-dictionaries.md)
- [本地部署](docs/deployment.md)
- [升级 librime](docs/upgrading-librime.md)

## 授权

- 本项目代码：BSD-3-Clause（与 Rime 生态一致）；
- `data/maoshan_pinyin.base.dict.yaml` 来自
  [rime/rime-pinyin-simp](https://github.com/rime/rime-pinyin-simp)，
  Apache-2.0，见 `LICENSE.rime-pinyin-simp`；
- 联想组件架构参考 [rime/librime-predict](https://github.com/rime/librime-predict)
  （BSD-3-Clause）；
- 搜狗词库版权归搜狗所有，本仓库不附带任何搜狗词库数据。
