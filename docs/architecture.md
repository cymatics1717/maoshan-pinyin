# librime 拼音技术框架与实现原理

本文按 librime 1.18.0 的源码整理。librime 是输入法引擎，本身不内置拼音方案；
拼音能力由 **schema（方案配置）+ dictionary（词库）+ 引擎组件** 组合而成。

## 一、总体：两阶段、三层

```
部署期（compile / deploy）
  schema.yaml ─┐
               ├─ Config ─→ DictCompiler ─┬─ .table.bin    码 → 词条（词、词频）
  dict.yaml  ──┘                            ├─ .prism.bin    拼写 → 音节（含代数结果）
                                            └─ .reverse.bin  词 → 码（反查）

运行期（runtime）
  键盘事件 → processors → segmentors → translators → filters → menu/candidates
                                          │
                                          ├─ Dictionary（table + prism）
                                          ├─ UserDictionary（.userdb，LevelDB）
                                          └─ Poet（整句/语言模型/上下文）

  上屏（commit）→ Memory → UserDictionary.UpdateEntry（词频学习）
```

关键文件：

| 层 | 文件 |
|---|---|
| 部署 | `src/rime/lever/deployment_tasks.cc`、`src/rime/dict/dict_compiler.cc` |
| 词库编译 | `src/rime/dict/entry_collector.cc`、`table.cc`、`prism.cc` |
| 运行期 | `src/rime/gear/script_translator.cc`、`poet.cc`、`speller.cc` |
| 切分 | `src/rime/algo/syllabifier.cc`、`calculus.cc`、`algebra.cc` |
| 学习 | `src/rime/gear/memory.cc`、`src/rime/dict/user_dictionary.cc` |

## 二、核心对象模型

| 概念 | 定义位置 | 含义 |
|---|---|---|
| `Syllabary` | `dict/vocabulary.h` | 音节字符串集合，如 `{ni, hao, zhong}` |
| `SyllableId` | `dict/vocabulary.h` | 音节在 syllabary 中的整数编号 |
| `Code` | `dict/vocabulary.h` | `vector<SyllableId>`，一个词的音节编码 |
| `Prism` | `dict/prism.h` | Darts 双数组 trie：拼写串 → spelling id；spelling map 再映射到一个或多个音节及属性 |
| `Table` | `dict/table.h` | 多层索引（最多 3 音节索引 + tail）+ 词条表 + 字符串表 |
| `ReverseDb` | `dict/reverse_db.h` | 反查表（词 → 编码） |
| `SyllableGraph` | `algo/syllabifier.h` | 输入串的切分 DAG：顶点=位置，边=音节，`indices` 是转置索引 |
| `SpellingProperties` | `algo/spelling.h` | 一个拼写的属性：类型、credibility、是否纠错、提示 |
| `DictEntry / Phrase / Sentence` | `dict/vocabulary.h`、`gear/translator_commons.h` | 词条 / 候选短语 / 整句候选 |

`SpellingType` 的优先级顺序（`algo/spelling.h`，数值越小越优）：

```
kNormalSpelling (0) < kFuzzySpelling (1) < kAbbreviation (2)
< kCompletion (3) < kAmbiguousSpelling (4) < kInvalidSpelling (5)
```

## 三、拼写代数：拼音方案的核心

拼音的模糊音、简拼、ü/v 互转、纠错、重排，全部由 `speller/algebra` 驱动，
实现在 `src/rime/algo/calculus.cc` + `algebra.cc`。

### 1. 部署期：对 syllabary 做投影

`DictCompiler::BuildPrism()`（`dict_compiler.cc:482`）读取 `speller/algebra`，
对每个标准音节执行 `Projection::Apply(Script*)`：

- 每个音节生成一个或多个 `Spelling`；
- 每个 `Spelling` 带 `SpellingProperties`（类型、credibility、是否 correction）；
- 结果写入 `.prism.bin` 的 spelling map。

因此运行时不需要“识别模糊音”的专门代码：模糊音、简拼只是 prism 里的另一条拼写键。

### 2. 规则语义

| 规则 | 作用 | 对属性的影响 |
|---|---|---|
| `xlit/a/b/` | 字符映射（如 ü→v） | 无 |
| `xform/正则/替换/` | 正则改写 | 无 |
| `erase/正则/` | 删除某些拼写 | 只减不增（`addition=false`） |
| `derive/正则/替换/` | 派生新拼写，保留原拼写 | 类型继承 |
| `fuzz/.../.../` | 模糊音派生 | `kFuzzySpelling`，credibility += log(0.5) |
| `abbrev/.../.../` | 简拼派生 | `kAbbreviation`，credibility += log(0.5) |
| `derive/.../.../correction` | 纠错派生 | `is_correction=true`，credibility += log(0.01) |
| `reorder/字母序/` | 重排输入字母（宫保拼音用） | 打破前缀单调性 |

组合规则在 `SpellingProperties::Compose/Update`（`algo/spelling.cc`）：
类型取最模糊、权重累加、纠错标记合并。

### 3. 典型拼音方案

`data/minimal/luna_pinyin.schema.yaml`：

```yaml
speller:
  alphabet: zyxwvutsrqponmlkjihgfedcba
  delimiter: " '"
  algebra:
    - erase/^xx$/
    - abbrev/^([a-z]).+$/$1/          # 首字母简拼：zhong→z
    - abbrev/^([zcs]h).+$/$1/         # zh/ch/sh→z/c/s
    - derive/^([nl])ve$/$1ue/correction
    - derive/^([jqxy])u/$1v/correction
    - derive/un$/uen/correction
```

注意：`abbrev` 是 **派生**（原全拼仍保留），所以“全拼优先、简拼次之、补全最后”
的排序由 credibility 和类型共同决定。

## 四、音节切分：SyllableGraph

入口：`ScriptSyllabifier::BuildSyllableGraph()` →
`Syllabifier::BuildSyllableGraph()`（`algo/syllabifier.cc:32`）。

### 1. 构造 DAG

用按 `SpellingType` 排序的优先队列做最短路式遍历：

1. 从位置 0 出发；
2. 跳过前导分隔符（`'`、空格）；
3. 对剩余输入做 `prism.CommonPrefixSearch()`，得到所有可匹配的拼写前缀；
4. 每个匹配通过 `SpellingAccessor` 展开为若干 `(syllable_id, properties)`，
   记录边 `[start, end)`；
5. 边上的 `SpellingType` 沿路径取“最差者”（`std::max`）；
6. 同一位置只保留最优类型的顶点。

### 2. 剪枝

从最远可达位置倒推，删除无法连通或类型劣于最优路径的边/顶点；
模糊拼写有“豁免权”，不会被普通拼写剪掉（`syllabifier.cc:172-219`）。

### 3. 歧义音节接头

`CheckOverlappedSpellings()`（`:274`）：若 `Z = YX` 同时成立，
把中间接头标成 `kAmbiguousSpelling`，用于惩罚 `niju'ede` 这类错误切分。

### 4. 补全（completion）

`enable_completion` 打开时，若输入没有完全解析
（`farthest < input.length()`），用 `prism.ExpandSearch()` 把剩余输入当作前缀扩展：

- 新边类型设为 `kCompletion`；
- credibility 加 `log(0.05) ≈ -3.0`（`syllabifier.cc:29`）。

这就是“打 `ni` 也能出 `你好`”的机制，也解释了补全候选为何排在精确候选之后。

### 5. 纠错（corrector）

`enable_correction` 时，`Corrector::ToleranceSearch()`（编辑距离/近邻搜索，
`dict/corrector.cc`）给出容错拼写，credibility 加 `log(0.01)`，并标 `is_correction`。

### 6. 转置索引

`Transpose()`（`:308`）把 `edges[start][end][syllable_id]` 转成
`indices[start][syllable_id] = [properties...]`，供词典查询与 DFS 使用。

## 五、词典查询：Prism + Table

### 1. Table 的结构

- `Code::kIndexCodeMaxLength = 3`（`dict/vocabulary.h`），索引只取编码前 3 个音节；
- 三层索引：`HeadIndex`（第 1 音节）→ `TrunkIndex`（第 2、3 音节）→
  `TailIndex`（剩余编码 + 词条）；
- 词条 `table::Entry{text, weight}`，文本去重存在字符串表里；
- 存储的 weight 是 `log(weight) + log(1e8)`；运行时 `DictEntryIterator::Peek()`
  减去 `kS = log(1e8)` 还原（`dict/dictionary.cc:214`）。

### 2. 按图查询

`Table::Query()`（`dict/table.cc:666`）以 `(position, TableQuery)` 队列在
`SyllableGraph` 上 BFS：

- 每走一个音节，`TableQuery::Advance()` 下潜一层；
- 到第 3 层后，剩余编码由 `TailIndex` 的 `extra_code` 处理；
- `TableAccessor` 返回同码词条序列。

`Dictionary::Lookup()`（`dict/dictionary.cc:342`）把结果汇总成
`DictEntryCollector = map<end_pos, DictEntryIterator>`，并按权重/精确匹配排序。

### 3. 预测式查询（长词补全）

`Dictionary::LookupWords(..., predictive=true, ...)`（`:378`）用
`prism.ExpandSearch()` 扩展编码前缀，并通过 `match_extra_code()` 在音节图上匹配剩余编码。
`ScriptTranslation::Evaluate()` 在输入到达末尾时传 `predict_word=true`；
用户词典最多预测 4 个音节（`script_translator.cc:474`）。

## 六、翻译器与候选排序

`ScriptTranslator::Query()`（`script_translator.cc:215`）创建 `ScriptTranslation`。

### 1. 先查精确词，再考虑整句

`ScriptTranslation::Evaluate()`（`:464`）：

1. 切分得到 `consumed`；
2. 查系统词典 `phrase_`、用户词典 `user_phrase_`；
3. 若存在“可靠”的精确匹配（`has_exact_match_phrase` 且不是纠错），不造句；
4. 否则只要有至少 2 个音节，就调用 `Poet` 造句。

### 2. 候选顺序

`PrepareCandidate()`（`:602`）：

- 整句候选优先；
- 再比较用户词与系统词：编码更长者优先；等长时用户词优先；然后比较权重；
- 候选质量：

```cpp
set_quality(exp(entry->weight) + initial_quality
            + entry->quality_len / full_code_length);
```

`quality_len` 是“全拼匹配长度积分”，奖励真正全拼匹配的词，惩罚简拼/模糊路径。

### 3. 候选展示

- `preedit`：`ScriptSyllabifier::GetPreeditString()` 用 DFS 还原音节边界并插入分隔符；
- `comment`：`spelling_hints` 打开时显示原始拼写；
- `max_homophones` 限制同音词数量；
- `DistinctTranslation` 去重。

## 七、造句：Poet

`Poet`（`gear/poet.cc`）是长句拼音输入的核心：

1. `PrepareForMakingSentence()` 对图上每个起点，把用户词典（最多 5 音节）与
   系统词典的查询结果合并成 `WordGraph`（`map<start, map<end, DictEntryList>>`）。
2. `Poet::MakeSentence()`：
   - 无语言模型：`DynamicProgramming`，标准 Viterbi，每个终点只保留一条最优路径；
   - 有语言模型（`grammar` 组件）：`BeamSearch`，每个末词保留最多 7 条候选
     （`kMaxLineCandidates`）。
3. 路径得分：

```cpp
weight = candidate.weight
       + Grammar::Evaluate(context, entry->text, entry->weight, is_rear, grammar);
```

`Grammar::Evaluate()`（`gear/grammar.h`）在没有 grammar 时加固定惩罚
`log(1e-6) ≈ -13.8`；有 grammar 时由插件（如 librime-octagram 的 n-gram 模型）打分。

4. 上下文：`Line::context()` 只回看两个词；句首使用 `preceding_text`。
5. `max_sentences > 1` 时用 `Poet::MakeSentences()`：beam 宽度 `max_sentences*3`，
   按权重降序输出，并用 `sentence_cutoff_threshold` 截断明显更差的句子。

因此：整句效果 = 词库词频 + 语言模型（Grammar）。

## 八、用户词典与学习

`Memory`（`gear/memory.h`）监听 commit：

- `ScriptTranslator::Memorize()` → `UpdateElements()` + `user_dict_->UpdateEntry(commit_entry, 1)`；
- `UpdateEntry()`（`dict/user_dictionary.cc:434`）以 `"code\ttext"` 为 key 写入 LevelDB：
  - `commits`：累计上屏次数；
  - `tick`：逻辑时钟；
  - `dee`：衰减证据值。

权重公式（`algo/dynamics.h`）：

```cpp
formula_d(d, t, da, ta) = d + da * exp((ta - t) / 200);   // 时间衰减
formula_p(s, u, t, d)   = ...;                            // 频率→概率
weight = log(formula_p(0, commits / present_tick, present_tick, dee)) + credibility;
```

效果是“越打越准”：用户词会随时间衰减，但反复使用会持续加权。

## 九、联想/补全/上下文在本仓库中的位置

| 能力 | 机制 | 代码 |
|---|---|---|
| 打字中的前缀补全 | `enable_completion` / `enable_word_completion` → 预测式查询 | `syllabifier.cc:221`、`dictionary.cc:378` |
| 长词联想（输入未结束时） | `predict_word=true`，用户词典最多预测 4 音节 | `script_translator.cc:467-477` |
| 整句预测 | `Poet` + `Grammar` | `poet.cc` |
| 上下文加权 | `contextual_suggestions` → `ContextualTranslation` 重新打分 | `contextual_translation.cc`、`poet.cc:57` |
| 上屏后的“下一词联想” | 核心没有 predictor；`key_binder` 只定义了 `predicting` 条件 | `key_binder.cc:25,265` |
| 上一词联想 | `history_translator` | `history_translator.cc` |
| 已上屏历史 | `commit_history()` | `context.h` |

结论：打字时的补全/整句/上下文加权已具备；**上屏后的下一词联想需要新增
predictor 组件**（`maoshan-pinyin` 仓库提供了 `maoshan_predictor` 与
`maoshan_predict_translator`）。

## 十、简体化与过滤器

- `simplifier` 过滤器 + OpenCC（`gear/opencc.cc`）：

```yaml
filters:
  - simplifier@zh_simp
zh_simp:
  option_name: zh_simp
  opencc_config: t2s.json   # 繁体 → 简体
```

- `charset_filter`：限制字符集；
- `single_char_filter`：排除单字候选；
- `uniquifier`：去重。

「简体拼音」主要是词库本身以简体字为主 + simplifier 兜底，
而不是引擎有单独的简体模式。

## 十一、配置项与代码的对应关系

| schema 配置 | 代码位置 | 作用 |
|---|---|---|
| `speller/alphabet` | `speller.cc:75` | 允许的按键 |
| `speller/delimiter` | `speller.cc:76` | 音节分隔符 |
| `speller/algebra` | `dict_compiler.cc:482` | 部署期生成拼写与属性 |
| `speller/max_code_length` | `speller.cc:79` | 自动上屏/清空阈值 |
| `speller/auto_select` | `speller.cc:80` | 唯一候选自动上屏 |
| `translator/dictionary` | `dictionary.cc:512` | 使用哪个 `.table.bin` |
| `translator/prism` | `dictionary.cc:521` | 使用哪个 `.prism.bin` |
| `translator/enable_completion` | `translator_commons.cc` | 前缀补全 |
| `translator/enable_correction` | `script_translator.cc:194` | 纠错 |
| `translator/contextual_suggestions` | `translator_commons.cc:123` | 上下文重排 |
| `translator/max_sentences` | `translator_commons.cc:130` | 多句候选 |
| `translator/sentence_cutoff_threshold` | `translator_commons.cc:132` | 句子截断阈值 |
| `translator/enable_user_dict` | `memory.cc` | 是否学习 |
| `translator/preedit_format` / `comment_format` | `TranslatorOptions` | 显示格式 |

## 十二、简体拼音 + 搜狗词库 + 联想的落点

1. **简体拼音方案**：`maoshan_pinyin.schema.yaml` + 基础词库；`script_translator` +
   `simplifier`（t2s）+ `enable_completion` + `enable_user_dict`；`speller/algebra`
   加入简拼、ü/v 派生（模糊音默认关闭）；打开 `max_sentences` 与
   `contextual_suggestions`。
2. **搜狗词库导入**：官方可下载的是细胞词库 `.scel`（格式：0x1540 魔数、拼音表、
   词组表，每条含词语/拼音索引/排序值），转成 `词语\t拼音\t权重` 并合并进主词典。
   搜狗主词库 `sgim_sys.bin` 是私有容器格式（头部明文，正文压缩/加密），
   没有公开解析器，导入工具只能识别并报告，不能保证导入。
3. **联想**：打字中用 `enable_completion` + 用户词典预测；上屏后用
   `maoshan_predictor` + `maoshan_predict_translator`（本仓库插件）；长句接
   `Grammar`（octagram `.gram`）才能接近搜狗的整句体验。

## 延伸阅读

- `docs/design.md`：茅山拼音插件的组件与联想数据设计
- `docs/sogou-dictionaries.md`：搜狗词库导入与主词库 `.bin` 的分析结论
- `docs/deployment.md`：构建、部署到 ibus-rime、系统 librime 升级记录
- `docs/upgrading-librime.md`：升级 librime 的步骤与兼容性检查
