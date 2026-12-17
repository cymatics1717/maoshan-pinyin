# 搜狗词库导入

`tools/sogou_dict.py` 只依赖 Python 标准库，负责把搜狗词库转换成 Rime 的
词典与联想表。

## 用法

| 来源 | 参数 | 说明 |
|---|---|---|
| 官网词库编号 | `--id N` | 打开详情页并解析下载链接 |
| 详情页 URL | `--url URL` | 同上 |
| 下载排行 | `--top N` | 扫描全部分类的「下载最多」页 |
| 词条数排名 | `--top-words N` | 与 `--top` 并集，词条数在 `--word-pool` 池中统计 |
| 分类 | `--category NAME\|ID` | 可重复，如 `--category 数学` |
| `.deb` | `--deb FILE` | 导入包内 `.scel`，识别 `sgim_*.bin` |
| `.apk` | `--apk FILE` | 提取 `.scel`，识别 `assets/raw/sgim_*.bin` |
| 单个 `.scel` | `--scel FILE` | 可重复 |

示例：

```sh
# 官网下载排行前 50 + 词条数前 20
scripts/import-sogou.sh --top 50 --top-words 20

# 数学、物理、计算机、哲学、电子工程各取前 10
scripts/import-sogou.sh --category 数学 --category 物理 --category 计算机 \
  --category 哲学 --category 电子工程 --category-top 10

# 从 Linux 安装包导入
scripts/import-sogou.sh --deb sogoupinyin_4.2.1.145_amd64.deb

# 只看安装包里有什么
python3 tools/sogou_dict.py --deb xxx.deb --inspect-only
```

输出到 `build/sogou/`（或 `--out` 指定目录）：

- `maoshan_pinyin.sogou.dict.yaml`：`词语<TAB>拼音<TAB>权重`
- `maoshan_pinyin.assoc.txt`：`上下文<TAB>候选词<TAB>权重`

`--merge` 会与已有输出按 `(词语, 拼音)` / `(上下文, 候选词)` 取最大权重合并。

## `.scel` 格式

已用真实文件验证：

- `0x00`：`0x1540` 魔数；
- `0x04`：类型，`0x44` → 词组区 `0x2628`，`0x45` → `0x26c4`；
- `0x130` 起：标题、分类、描述、样例（UTF-16LE）；
- `0x1540`：拼音表条目数，随后是 `(索引, 字节长度, UTF-16LE 拼音)`；
- 词组区：`(同音词数, 拼音索引字节数, 拼音索引...)`，然后每组
  `(词长, 词语, 扩展长度, 扩展数据)`；扩展数据前两字节是全局排序值；
- 末尾可能有 `DELTBL` 删除表。

权重映射：排序值越小越常用（实测「阿波罗」=477，「阿贝」=5570），
所以 `weight = 1 + 100 * (max_rank - rank) / (max_rank - 1)`，
每个词库归一到 1～101，便于多库合并。

联想表生成：对每个 2～6 字的词，取 1 字和 2 字前缀作为上下文，
得分 `weight / (len - 1)`（短词优先），每个上下文最多 12 条，
默认最多 20,000（可用 `--max-contexts` 调整）个上下文。

## 主词库 `.bin`：为什么不能导入

测试对象：

- `sogoupinyin_4.2.1.145_amd64.deb` 中的
  `.../share/shell/dict/PCPYDict/sgim_sys.bin`（4,438,030 字节）；
- APK 中的 `assets/raw/sgim_sys.bin`（3,944,936 字节）。

| 文件 | 魔数 | 含义 |
|---|---|---|
| `sgim_sys.bin` | `cc dd ee ff` | 私有词典容器 |
| `sgim_gd_bigram.bin` | `SGSB` | 二元语言模型 |
| `sgim_gd_asso_bt.bin` | `SABT` | 下一词联想模型 |
| `sgim_gd_cagram.bin` | `SCAB` | 候选/语法模型 |
| `sgim_gd_umodel.bin` | `SGUB` | 用户模型 |

`sgim_sys.bin` 头部是明文结构，但正文：

- 熵约 7.5；
- 没有连续的 UTF-16 词条文本（扫描到的 CJK 组合在文件中均匀分布，
  属于随机数据的巧合）；
- zlib / lzma / zstd / bzip2 / xz 等常见压缩流都解不出来；
- 搜狗自带的 `libSogouIme.so` 同时包含 zlib 与 AES 符号。

结论：正文经过压缩或加密，目前没有公开解析器。导入工具只做识别和报告，
不会生成不可靠的“转换结果”。deb 里的 `PCPYDict/scd/*.scel` 是可以正常导入的
细胞词库。

搜狗客户端自己导出的**用户词库备份**是另一类格式（`SGPU` 等），不是系统主词库。

## 实际导入记录

### 官网下载量前 20

```sh
python3 tools/sogou_dict.py --top 20 --out build/sogou
```

| # | 词库 | 下载量 |
|---|---|---|
| 1 | 医学词汇大全【官方推荐】 | 1,551,411 |
| 2 | 成语俗语【官方推荐】 | 1,376,083 |
| 3 | 计算机名词 | 1,352,235 |
| 4 | 宋词精选【官方推荐】 | 1,131,553 |
| 5 | 古诗词名句【官方推荐】 | 1,026,166 |
| 6 | 梦幻西游【官方推荐】 | 984,605 |
| 7 | 象棋【官方推荐】 | 913,491 |
| 8 | 道教词汇大全【官方推荐】 | 886,218 |
| 9 | 云南地名 | 833,531 |
| 10 | 计算机词汇大全【官方推荐】 | 673,968 |

合并后 617,430 条词条、99,062 条联想。

### 下载量前 50 + 词条数前 20

```sh
python3 tools/sogou_dict.py --top 50 --top-words 20 --out build/sogou
```

- 在下载量前 120 的词库池中统计词条数；
- 并集共 56 个词库；
- 词条数前几名：诗词名句大全 342,179、常用餐饮词汇 149,887、
  医学词汇大全 90,047、热门电影大全 60,351、中外药品名称大全 49,952；
- 合并后 1,160,806 条词条、247,554 条联想。

### 领域补充

```sh
python3 tools/sogou_dict.py \
  --category 数学 --category 物理 --category 计算机 \
  --category 哲学 --category 电子工程 \
  --category-top 10 --merge --out build/sogou
```

- 每类取下载量前 10，共 50 个词库；
- 与已有数据合并后 1,175,564 条词条、286,447 条联想。

## 版权

搜狗词库版权归搜狗所有。本仓库只包含导入工具，不附带任何词库数据。
