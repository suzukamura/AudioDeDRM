# unlock-music（第三方来源说明）

本目录保存 AudioDeDRM 所复用代码的许可证与来源信息。

## 来源

- 项目：unlock-music（音乐解锁）
- 镜像仓库：<https://gitee.com/ix64/unlock-music>
- 版本：`v1.10.0`
- 提交：`1f7ac44829e575b427252dae2947b96cc7a6fa3e`（2022-01-21）
- 许可证：MIT（见同目录 `LICENSE`，Copyright © 2019-2021 MengYX）

原 GitHub 仓库（`unlock-music/unlock-music`）已于 2022 年 11 月因 DMCA 通知下架；
本项目使用的材料来自上述 Gitee 镜像。MIT 许可证本身仍然有效。

## 使用的文件

| 上游文件 | 本项目位置 | 说明 |
| --- | --- | --- |
| `src/decrypt/kgm.ts` | `src/core/kgmdecryptor.cpp`、`src/core/kgmtables.h` | KGM/VPR 算法与常量表，已用 C++ 重写 |
| `public/static/kgm.mask` | `resources/kgm.mask` | 4 MiB 掩码表，原样使用 |
| `src/decrypt/ncm.ts` | `src/core/ncm/ncmdecryptor.cpp` | NCM 算法，已用 C++ 重写 |
| `src/decrypt/qmc.ts`、`qmc_cipher.ts`、`qmc_key.ts` | `src/core/qmc/qmcdecryptor.cpp` | QMC v1/v2 算法，已用 C++ 重写 |
| `src/decrypt/qmc_cipher.ts` | `src/core/qmc/qmc_tables.h` | QMC 静态密码表 |
| `src/utils/tea.ts` | `src/core/qmc/qmcdecryptor.cpp` | 腾讯 TEA 派生密钥逻辑 |
| `testdata/mflac*`、`mgg_*` | `tests/fixtures/qmc/` | map/RC4 测试向量 |

掩码文件校验：

```text
sha256  bab00c803a80e1c48bf9b64ab40d12fcb37544e4e3e02faadaea73f76f498fc1
size    4194304 bytes
```

## 修改说明

- 解密逻辑由 TypeScript 移植为 C++20，覆盖 KGM/VPR、NCM、QMC v1/v2，保持字节级一致的算法语义；
- 增加了文件头长度校验、64 MiB 负载上限检查、格式嗅探、分块进度回调与取消；
- 常量表由脚本从上游 `kgm.ts` 解析生成（`src/core/kgmtables.h` 头部有标注）；
- 掩码表以 Qt 资源形式内嵌，未做修改；
- QMC 静态表由脚本从 `qmc_cipher.ts` 解析生成；
- 测试向量取自上游 `testdata/`，仅用于算法回归，不含音乐。

## 许可证文本

完整 MIT 文本见 [LICENSE](LICENSE)。
