# 本地部署记录

环境：Ubuntu 26.04，ibus-rime 1.6.0，系统 librime 1.16.1。

## 1. 升级 librime 到 1.18.0

apt 源中没有比 1.16.1 更新的版本，因此从 librime 源码构建并安装到
`/usr/local`。`/usr/local/lib` 在动态库搜索顺序中优先于
`/usr/lib/x86_64-linux-gnu`，所以 ibus-rime 会加载新版本，而 dpkg 包不受影响。

```sh
cmake -S librime -B librime/build-release \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TEST=OFF \
  -DCMAKE_INSTALL_PREFIX=/usr/local \
  -DENABLE_EXTERNAL_PLUGINS=ON \
  -DINSTALL_PRIVATE_HEADERS=ON
cmake --build librime/build-release -j$(nproc)
sudo cmake --install librime/build-release
sudo ldconfig
```

- `ENABLE_EXTERNAL_PLUGINS=ON`：让 librime 从
  `/usr/local/lib/rime-plugins` 加载外部插件；
- `INSTALL_PRIVATE_HEADERS=ON`：独立构建插件需要 `rime/*.h` 私有头文件。

验证：

```sh
ldd /usr/lib/ibus-rime/ibus-engine-rime | grep rime
# => /usr/local/lib/librime.so.1
readlink -f /usr/local/lib/librime.so.1
# => /usr/local/lib/librime.so.1.18.0
```

## 2. 构建并安装茅山拼音插件

```sh
cd maoshan-pinyin
scripts/build.sh
sudo cmake --install build
```

安装结果：

- `/usr/local/lib/rime-plugins/librime-maoshan-pinyin.so`
- `/usr/local/share/rime-data/maoshan_pinyin.*`（方案与词典模板）

插件加载日志：

```
loading plugins from /usr/local/lib/rime-plugins
loading plugin 'maoshan_pinyin' from .../librime-maoshan-pinyin.so
registering component: maoshan_predictor
registering component: maoshan_predict_translator
loaded plugin: maoshan_pinyin
```

## 3. 部署数据到用户目录

用户目录：`~/.config/ibus/rime`。

```sh
scripts/import-sogou.sh --top 50 --top-words 20
scripts/deploy.sh ~/.config/ibus/rime
```

`default.custom.yaml` 的 `schema_list` 中加入：

```yaml
- schema: maoshan_pinyin
```

并把 `maoshan_pinyin` 设为当前方案（`rime_deployer --set-active-schema`）。

### 输入框显示拼音

`scripts/deploy.sh` 还会把 `data/ibus_rime.custom.yaml` 复制到用户目录：

```yaml
patch:
  style/preedit_style: composition
```

ibus-rime 默认的 `preview` 会把转换后的汉字直接画在输入框里，看起来像已经上屏；
`composition` 则和 Windows / macOS 拼音一样，输入框里只显示拼音，汉字只在候选窗
中出现。修改后需要重启 ibus 才会生效。

安装了新的插件 `.so` 之后需要重启 ibus（`ibus restart`），引擎进程才会加载新插件。

部署产物（词库规模约 117 万条时）：

- `maoshan_pinyin.table.bin`：约 48 MB
- `maoshan_pinyin.prism.bin`：约 39 KB
- `maoshan_pinyin.reverse.bin`：约 100 KB

## 4. 从旧的 pinyin_simp 部署迁移

旧的 `pinyin_simp.*` 文件已移动到 `build/backup-pinyin-simp`
（用户数据目录中的旧文件不再使用）。迁移时保留了：

- `pinyin_simp.userdb` → `maoshan_pinyin.userdb`
- `pinyin_simp.assoc.txt.user` → `maoshan_pinyin.assoc.txt.user`
- `pinyin_simp.sogou.dict.yaml` → `maoshan_pinyin.sogou.dict.yaml`
- `pinyin_simp.assoc.txt` → `maoshan_pinyin.assoc.txt`

## 5. 验证

- ibus-rime 引擎进程已映射新的
  `/home/wayne/.config/ibus/rime/build/maoshan_pinyin.table.bin`；
- 引擎日志无 error / warning；
- 外部插件 `maoshan_pinyin` 正常加载，联想组件注册成功；
- `user.yaml` 中 `previously_selected_schema: maoshan_pinyin`。

## 6. 回退

```sh
# 恢复系统 librime
sudo rm /usr/local/lib/librime.so*
sudo ldconfig

# 恢复旧方案数据
mv build/backup-pinyin-simp/pinyin_simp.* ~/.config/ibus/rime/
```

插件本身可以保留或删除
`/usr/local/lib/rime-plugins/librime-maoshan-pinyin.so`。
