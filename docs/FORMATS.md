# 音频格式支持与接入计划

本文记录 AudioDeDRM 的格式支持状态、NCM/QMC 的调研结果，以及后续接入方式。
当前仅完成容器检测与占位入口，**没有实现 NCM/QMC 解密算法**。

## 状态总览

| 容器 | 扩展名 | 识别方式 | 解密 | 上游参考 |
| --- | --- | --- | --- | --- |
| KGM / KGMA | `.kgm` `.kgma` | 16 字节魔数 | 已实现 | unlock-music `kgm.ts`（MIT） |
| VPR | `.vpr` | 16 字节魔数 | 已实现 | unlock-music `kgm.ts`（MIT） |
| NCM | `.ncm` | 8 字节魔数 `CTENFDAM` | 计划中 | unlock-music `ncm.ts`（MIT）、ncmdump（MIT） |
| QMC | `.qmc0` `.qmc3` `.qmcflac` `.qmcogg` `.mflac` `.mgg` 等 | 文件扩展名 | 计划中 | unlock-music `qmc.ts` / `qmc_cipher`（MIT） |

## NCM（网易云音乐）

- 魔数：`43 54 45 4E 46 44 41 4D`（ASCII `CTENFDAM`）。
- 头部大致结构（仅记录，不在当前代码中使用）：
  1. 8 字节魔数；
  2. 2 字节保留；
  3. 4 字节密钥长度 + 密钥数据（逐字节 XOR `0x64`），AES-ECB 解密后跳过 17 字节前缀；
  4. 4 字节元数据长度 + 元数据（XOR `0x63`、Base64、AES 解密）；
  5. CRC、封面图、音频数据。
- 上游参考：
  - unlock-music `src/decrypt/ncm.ts`（MIT，Copyright © 2019-2021 MengYX）；
  - [taurusxin/ncmdump](https://github.com/taurusxin/ncmdump)（MIT）。
- 接入时需要：流式读取头部、解析密钥/元数据、按音频实际格式（MP3/FLAC）写出，并保留封面/标签（可选）。

## QMC（QQ 音乐 / Moo / TKM）

QMC 没有统一的稳定魔数，当前按扩展名识别。unlock-music 的映射包括：

| 扩展名 | 实际格式 | 版本 |
| --- | --- | --- |
| `qmc0` / `qmc3` | MP3 | v1 |
| `qmc2` | OGG | v1 |
| `qmcflac` | FLAC | v2（也可能混用 v1） |
| `qmcogg` | OGG | v2 |
| `mflac` / `mflac0` | FLAC | v2 |
| `mgg` / `mgg0` / `mgg1` / `mggl` | OGG | v2 |
| `tkm` | M4A | v1 |
| `bkcmp3` / `bkcflac` / `bkcogg` | MP3 / FLAC / OGG | v1 |

- v1 使用静态表 / 映射表 / RC4 等流密码；文件尾部可能带密钥。
- v2（`.mflac`、`.mgg` 等）需要从尾部提取加密密钥，结合 QQ 音乐相关元数据解密。
- 上游参考：[unlock-music](https://gitee.com/ix64/unlock-music) 的 `qmc.ts`、`qmc_cipher.ts`、`qmc_key.ts`（MIT）。
- 注意：QMC 的密钥/元数据逻辑比 NCM 复杂，且不同版本差异较大；实现前需要准备多种真实样本与回归测试。

## 代码接入设计

当前已落地的准备代码：

```text
src/core/container.h/.cpp
  dedrm::Container { Unknown, Kgm, Vpr, Ncm, Qmc }
  dedrm::detectContainer(data, fileName)   // 魔数优先；QMC 按扩展名
  dedrm::isPlanned(container)
  dedrm::plannedMessage(container)
```

`DecryptWorker` 与 CLI 已接入检测：

- KGM/VPR → 继续走现有 `kgm::Decryptor`；
- NCM/QMC → 明确提示“已识别，解密功能尚未实现”；
- 其他 → 提示当前仅支持 KGM/KGMA/VPR。

后续实现时建议抽一层统一分派：

```text
detectContainer()
   ├── Kgm/Vpr → kgm::Decryptor（现状）
   ├── Ncm     → ncm::Decryptor（待实现）
   └── Qmc     → qmc::Decryptor（待实现）
          ↓
   DecryptService（统一 Status/Format/Progress/Cancel）
          ↓
   GUI / CLI
```

每一步都需要：

1. 新增 `src/core/ncm/` 或 `src/core/qmc/` 模块，纯 C++、无 Qt 依赖；
2. 在 `DecryptService` 中按容器分派，保持进度与取消语义；
3. 在 `pathutils` 中补充对应扩展名与输出命名；
4. GUI 文件过滤器加入新扩展名；
5. 用合成样本 + 合法获取的真实样本做回归测试（不提交版权音频）。

## 本轮准备内容

- 增加 `dedrm::detectContainer` 与 NCM 魔数检测；
- 增加 QMC 扩展名识别（含 `mflac`/`mgg`/`bkc*` 等）；
- GUI/CLI 对 NCM/QMC 返回“计划中”的明确提示；
- 单元测试覆盖 KGM/NCM 魔数优先级、QMC 扩展名、计划状态；
- 未加入任何 NCM/QMC 解密算法、密钥或真实样本。

## 许可证

- unlock-music：MIT，Copyright © 2019-2021 MengYX；
- ncmdump：MIT；
- 本项目：GPL-3.0-or-later，与上述 MIT 许可兼容。

实现时需在 `THIRD_PARTY_NOTICES.md` 中继续保留对应版权与许可声明。
