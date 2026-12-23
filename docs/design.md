# 插件设计

## 组件

| 组件名 | 类型 | 代码 | 作用 |
|---|---|---|---|
| `maoshan_predictor` | processor | `src/predictor.*` | 上屏后创建 `prediction` 段 |
| `maoshan_predict_translator` | translator | `src/predict_translator.*` | 把联想候选放进候选区 |
| `maoshan_editor` | processor | `src/maoshan_editor.*` | 微软拼音式 Esc：清空拼音 |
| `grammar` | grammar | `src/grammar.*` | 字符二元语言模型，改善整句分词 |
| （内部）`PredictEngine` | 共享对象 | `src/predict_engine.*` | 每个方案一份联想数据库，无会话状态 |
| （内部）`PredictDb` | 数据对象 | `src/predict_db.*` | 联想表加载、查询与学习 |

模块注册在 `src/maoshan_pinyin_module.cc`：

```cpp
RIME_REGISTER_MODULE(maoshan_pinyin)
```

作为外部插件编译出的文件名是 `librime-maoshan-pinyin.so`，
librime 的插件加载器会把它映射为模块 `maoshan_pinyin`。

## 数据流

```
用户上屏一个词
    │
    ▼
maoshan_predictor（监听 context update / select）
    │  1. 从 commit_history 取最近上屏文本
    │  2. 学习上一词 → 当前词的搭配
    │  3. 查询 PredictDb
    ▼
在组合中插入空的 prediction 段（tag: prediction, placeholder）
    │
    ▼
maoshan_predict_translator（处理带 prediction 标签的段）
    │  按本会话的上屏历史查询联想表，生成 SimpleCandidate
    ▼
候选区显示下一词
```

### Predictor 的状态

- 只在组合为空、`prediction` 开关打开时工作；
- 联想候选只属于当前会话：查询用的是该会话自己的上屏历史，
  不与其他窗口共享（`PredictEngine` 只持有联想数据库，不缓存候选）；
- 切换窗口或前端重置时会 abort 组合：清除联想段、清空本会话的上屏历史缓存与
  联想链状态，并抑制本次重新联想，输入栏里没有拼音时不会跟着用户跑到下一个窗口；
  候选窗口的显隐由前端决定，插件只能保证 abort 后候选区为空；
- 空格上屏当前高亮的联想词（与普通候选一致，微软拼音式）；`Tab` 不占用；
- 回车 / 退格：关闭联想候选窗，并让按键继续完成它本来的动作（回车发送或换行，
  退格删除），一次按键即可生效；Esc：只关闭联想候选窗；
- 连续选择联想候选时，`max_iterations` 限制链式联想次数；默认 `0` 表示不限制，
  与微软拼音一样可以一路联想下去，普通上屏后计数清零；
- 标点、原始输入（`raw`）、直通按键（`thru`）会打断联想；
- 用 `self_updating_` 标志防止在创建 prediction 段时递归触发自己。

### 编辑器按键

- 空格 / 数字键：上屏高亮或对应候选；
- 上下键：在候选间移动；
- 回车：一次即上屏原始拼音（`express_editor` 的 `commit_raw_input`，与微软拼音一致）；
- Esc：清空拼音。

### 联想表的查询顺序

`PredictDb::Lookup(context)`：

1. 完整上下文（例如刚上屏的「你好」）；
2. 上下文的最后两个 UTF-8 字符；
3. 上下文的最后一个 UTF-8 字符。

因此导入「医学」后可以联想出「医学成像」，只上屏「学」时也能使用同一批候选。

## 联想数据格式

静态表（`data/maoshan_pinyin.assoc.txt`，由导入工具生成）：

```
上下文<TAB>候选词<TAB>权重
```

用户学习表（`<用户目录>/maoshan_pinyin.assoc.txt.user`）：

```
上下文<TAB>候选词
```

每出现一次权重加 1000，因此用户习惯优先于静态表；加载时会聚合去重。
内存中每个上下文最多保留 `predictor/max_entries` 条（默认 64）。

## 方案配置

`data/maoshan_pinyin.schema.yaml` 的关键配置：

```yaml
translator:
  dictionary: maoshan_pinyin
  enable_completion: true     # 打字中的前缀补全
  max_sentences: 3            # 多整句候选
  sentence_cutoff_threshold: 0.05
  contextual_suggestions: true
  max_homophones: 16          # 每个词边保留的词条数（librime 默认 1）

grammar:
  lm_table: maoshan_pinyin.lm.txt
  scale: 0.5

predictor:
  db: maoshan_pinyin.assoc.txt
  max_candidates: 5
  max_iterations: 0          # 0 = 不限联想链长度
  max_entries: 64
```

`speller/algebra` 在上游 `pinyin_simp` 方案的基础上增加了：

- 简拼（首字母、`zh/ch/sh` → `z/c/s`）；
- `ü`/`v`、`ue`/`ve`、`un`/`uen`、`ui`/`uei`、`iu`/`iou` 等派生；
- 可选的模糊音：`zh/z`、`ch/c`、`sh/s`、`n/l`、`an/ang`、`en/eng`、`in/ing`。

模糊音默认关闭。模糊音规则会让 prism 变大，需要时取消 `# 模糊音` 后面规则的注释即可。

## 整句分词与语言模型

librime 的整句由 `poet` 在词图上做束搜索，默认打分是「词条权重之和 + 每个词固定
罚分」，没有上下文语言模型。两个问题会让长句候选变差：

1. `translator/max_homophones` 在 librime 中默认为 1，每条词边只保留一个词条；
   而用户词典的词条先入列，权重较低的 learned 词条会把系统词条挤掉。方案里
   把它调到 16。
2. 纯 unigram 打分更偏爱「少见但很长的词」，例如 `天旗镇` + `好` 会压过
   `天气` + `真好`。

`src/grammar.*` 注册了一个 `grammar` 组件（librime 的 `Poet` 会通过
`Grammar::Require("grammar")` 自动使用它），用字符二元语言模型给整句重新打分：

- 训练数据就是词库本身：每个词条把权重累加到相邻字符的二元组上；
- `P(c2|c1) = (count(c1c2) + α·P(c2)) / (count(c1) + α)`，未见过的组合回退到
  `B(c1) + U(c2)`；
- 打分时把整句相邻字符的 `log P` 加起来，`grammar/scale` 控制它在总权重中的
  比重（默认 0.5）；
- 只有方案里配置了 `grammar/lm_table` 时才启用，其它方案不受影响。

语言模型表由 `tools/build_lm.py` 生成到 `build/lm/maoshan_pinyin.lm.txt`，
`scripts/deploy.sh` 会把它复制到用户目录。文件格式（制表符分隔）：

```
U	字	log P(字)
B	字	log α/(count(字)+α)
G	字1字2	log P(字2|字1)
```

## 词库结构

```
maoshan_pinyin.dict.yaml        主词典，import_tables 合并下面两个
├── maoshan_pinyin.base        基础常用字词（来自 rime-pinyin-simp）
└── maoshan_pinyin.sogou     搜狗细胞词库导入结果（可替换/重新生成）
```

导入工具按 `(词语, 拼音)` 去重，权重取最大值；再次导入时用 `--merge`
可以保留已有数据。

## 已知限制

- 下一词联想是基于前缀和用户历史的统计，不是神经网络语言模型；
- 搜狗主词库 `.bin` 无法解析（见 `sogou-dictionaries.md`）；
- 词库规模较大（百万级词条）时，首次部署需要数十秒，之后增量部署很快。
